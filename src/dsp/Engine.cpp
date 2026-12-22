#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
namespace wf
{
static_assert(offsetof(FilterState, z1) == 20 && offsetof(DelayState, wet) == 20);
static float dbGain(float db)
{
    return std::pow(10.0f, db / 20.0f);
}
void filterReference(float *data, uint32_t n, FilterState &s)
{
    for (uint32_t i = 0; i < n; ++i)
    {
        const float x = data[i], y = s.b0 * x + s.z1;
        s.z1 = (s.b1 * x - s.a1 * y) + s.z2;
        s.z2 = s.b2 * x - s.a2 * y;
        data[i] = y;
    }
}
void delayReference(float *data, uint32_t n, DelayState &s)
{
    for (uint32_t i = 0; i < n; ++i)
    {
        float x = data[i], delayed = s.buffer[s.position];
        s.buffer[s.position] = x + delayed * s.feedback;
        data[i] = x + (delayed - x) * s.wet;
        if (++s.position >= s.size)
            s.position = 0;
    }
}
static void coefficients(FilterState &s, double rate, float frequency, bool high)
{
    const double w = 6.283185307179586 * std::clamp(double(frequency), 10.0, rate * 0.45) / rate;
    const double c = std::cos(w), alpha = std::sin(w) / 1.4142135623730951, a0 = 1 + alpha;
    s.b0 = float((high ? 1 + c : 1 - c) / (2 * a0));
    s.b1 = float((high ? -(1 + c) : 1 - c) / a0);
    s.b2 = s.b0;
    s.a1 = float(-2 * c / a0);
    s.a2 = float((1 - alpha) / a0);
}
void Engine::prepare(double sampleRate)
{
    rate = std::max(8000.0, sampleRate);
    for (auto &b : delay)
        b.assign(size_t(rate * 1.1) + 1, 0);
    reset();
}
void Engine::reset()
{
    hp = {};
    lp = {};
    envelope = {};
    gateGain = {};
    random = 42;
    delayLength = 0;
    for (int c = 0; c < 2; ++c)
    {
        std::fill(delay[c].begin(), delay[c].end(), 0.0f);
        delayState[c] = {};
    }
    gain = dbGain(-6);
    peak = 0;
    reductionDb = 0;
    clipped = false;
    previous = {};
}
void Engine::process(float *const *channels, int channelCount, int n, const Parameters &p)
{
    if (n <= 0 || delay[0].empty())
        return;
    const auto count = uint32_t(n);
    const bool assembly = p.backend != Backend::Reference;
    peak = 0;
    clipped = false;
    reductionDb = 0;
    const int requested = std::clamp(int(rate * p.delayMs / 1000), 1, int(delay[0].size()));
    if (requested != delayLength || p.echo != previous.echo)
    {
        delayLength = requested;
        for (int c = 0; c < 2; ++c)
        {
            std::fill(delay[c].begin(), delay[c].end(), 0.0f);
            delayState[c].position = 0;
        }
    }
    const float target = dbGain(p.gainDb), step = (target - gain) / n;
    const float attack = std::exp(-1.0f / (float(rate) * std::max(0.1f, p.attackMs) * 0.001f));
    const float release = std::exp(-1.0f / (float(rate) * std::max(1.0f, p.releaseMs) * 0.001f));
    for (int c = 0; c < std::min(channelCount, 2); ++c)
    {
        auto *data = channels[c];
        if (!p.bypass)
        {
            if (p.noise)
                for (int i = 0; i < n; ++i)
                {
                    random = 1664525u * random + 1013904223u;
                    data[i] += (float(random >> 8) / 8388608.0f - 1) * dbGain(p.noiseDb);
                }
            if (p.filters != previous.filters)
            {
                hp[c].z1 = hp[c].z2 = lp[c].z1 = lp[c].z2 = 0;
            }
            if (p.filters)
            {
                coefficients(hp[c], rate, p.highpass, true);
                coefficients(lp[c], rate, p.lowpass, false);
                if (assembly)
                {
                    filter_asm(data, count, &hp[c]);
                    filter_asm(data, count, &lp[c]);
                }
                else
                {
                    filterReference(data, count, hp[c]);
                    filterReference(data, count, lp[c]);
                }
            }
            if (p.gate || p.compressor)
                for (int i = 0; i < n; ++i)
                {
                    const float absolute = std::abs(data[i]);
                    const float coefficient = absolute > envelope[c] ? attack : release;
                    envelope[c] = coefficient * envelope[c] + (1 - coefficient) * absolute;
                    float multiplier = 1;
                    if (p.gate)
                    {
                        const float desired = envelope[c] >= dbGain(p.gateDb) ? 1.0f : 0.0f;
                        const float k = desired > gateGain[c] ? attack : release;
                        gateGain[c] = k * gateGain[c] + (1 - k) * desired;
                        multiplier *= gateGain[c];
                    }
                    if (p.compressor)
                    {
                        const float level = 20 * std::log10(std::max(envelope[c], 1e-10f));
                        const float reduction =
                            std::max(0.0f, level - p.thresholdDb) * (1 - 1 / std::max(1.0f, p.ratio));
                        reductionDb = std::max(reductionDb, reduction);
                        multiplier *= dbGain(-reduction);
                    }
                    data[i] *= multiplier;
                }
            if (p.echo)
            {
                auto &s = delayState[c];
                s.buffer = delay[c].data();
                s.size = uint32_t(delayLength);
                s.feedback = std::clamp(p.feedback, 0.0f, 0.85f);
                s.wet = std::clamp(p.wet, 0.0f, 1.0f);
                if (assembly)
                    delay_asm(data, count, &s);
                else
                    delayReference(data, count, s);
            }
        }
        // Output gain and protection stay active during effects bypass.
        if (!assembly)
            gain_reference(data, count, gain, step);
        else if (step != 0)
            gain_ramp_scalar(data, count, gain, step);
        else if (p.backend == Backend::Simd)
            gain_simd(data, count, gain);
        else
            gain_scalar(data, count, gain);
        for (int i = 0; i < n; ++i)
        {
            peak = std::max(peak, std::abs(data[i]));
            if (std::abs(data[i]) > 0.98f)
                clipped = true;
        }
        if (p.backend == Backend::Simd)
            clip_simd(data, count, 0.98f);
        else if (assembly)
            clip_scalar(data, count, 0.98f);
        else
            for (int i = 0; i < n; ++i)
                data[i] = std::clamp(data[i], -0.98f, 0.98f);
    }
    gain = target;
    previous = p;
}
} // namespace wf
