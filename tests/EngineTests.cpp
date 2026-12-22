#include "dsp/Benchmark.h"
#include "dsp/Engine.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
static void require(bool pass, const char *message)
{
    if (!pass)
        throw std::runtime_error(message);
}
static float rms(const std::vector<float> &v, size_t start = 0)
{
    double sum = 0;
    for (size_t i = start; i < v.size(); ++i)
        sum += v[i] * v[i];
    return float(std::sqrt(sum / (v.size() - start)));
}
static std::vector<float> render(std::vector<float> data, wf::Parameters p, int block = 257,
                                 double rate = 48000)
{
    wf::Engine engine;
    engine.prepare(rate);
    for (size_t i = 0; i < data.size(); i += block)
    {
        float *ptr = data.data() + i;
        engine.process(&ptr, 1, int(std::min(size_t(block), data.size() - i)), p);
    }
    return data;
}
int main(int argc, char **argv)
try
{
    if (argc == 3 && std::string(argv[1]) == "--benchmark")
    {
        std::ofstream f(argv[2]);
        f << wf::benchmark();
        return f ? 0 : 1;
    }
    std::mt19937 rng(18);
    std::uniform_real_distribution<float> random(-2, 2);
    for (unsigned n : {0u, 1u, 3u, 4u, 5u, 17u, 480u, 511u, 1025u})
    {
        std::vector<float> source(n + 2, 999);
        for (unsigned i = 1; i <= n; ++i)
            source[i] = random(rng);
        for (float gain : {0.0f, 0.5f, 1.0f, -0.3f})
        {
            auto a = source, b = source;
            wf::gain_simd(a.data() + 1, n, gain);
            gain_reference(b.data() + 1, n, gain);
            require(a == b, "SIMD gain or guard mismatch");
        }
        auto a = source, b = source;
        wf::clip_simd(a.data() + 1, n, 0.98f);
        wf::clip_scalar(b.data() + 1, n, 0.98f);
        for (unsigned i = 1; i <= n; ++i)
            require(a[i] == std::clamp(source[i], -0.98f, 0.98f) && a[i] == b[i], "clip mismatch");
        require(a.front() == 999 && a.back() == 999, "SIMD overwrote guard");
    }
    wf::gain_simd(nullptr, 0, 1);
    wf::clip_simd(nullptr, 0, 1);
    std::vector<float> signal(48000);
    for (auto &x : signal)
        x = random(rng) * 0.3f;
    for (double rate : {22050.0, 44100.0, 48000.0, 96000.0})
    {
        wf::Parameters p;
        p.filters = p.gate = p.compressor = p.echo = true;
        p.backend = wf::Backend::Reference;
        auto reference = render(signal, p, 257, rate);
        for (auto backend : {wf::Backend::Scalar, wf::Backend::Simd})
        {
            p.backend = backend;
            auto actual = render(signal, p, 257, rate);
            for (size_t i = 0; i < signal.size(); ++i)
                require(std::isfinite(actual[i]) && std::abs(reference[i] - actual[i]) < 2e-5f,
                        "chain backend disagreement");
        }
    }
    wf::Parameters p;
    p.gainDb = -6;
    p.filters = true;
    std::vector<float> low(48000), mid(48000), high(48000);
    for (int i = 0; i < 48000; ++i)
    {
        low[i] = 0.2f * std::sin(6.2831853f * 20 * i / 48000);
        mid[i] = 0.2f * std::sin(6.2831853f * 1000 * i / 48000);
        high[i] = 0.2f * std::sin(6.2831853f * 18000 * i / 48000);
    }
    auto l = render(low, p), m = render(mid, p), h = render(high, p);
    require(rms(l, 24000) < rms(m, 24000) * 0.15f, "highpass response incorrect");
    require(rms(h, 24000) < rms(m, 24000) * 0.3f, "lowpass response incorrect");
    p = {};
    p.gate = true;
    p.gateDb = -30;
    std::vector<float> quiet(48000, 0.001f);
    auto gated = render(quiet, p);
    require(rms(gated, 24000) < 1e-7f, "gate did not close");
    p = {};
    p.compressor = true;
    p.thresholdDb = -20;
    p.ratio = 4;
    std::vector<float> loud(48000, 0.5f);
    auto compressed = render(loud, p);
    require(std::abs(compressed.back() - 0.5f * std::pow(10.0f, -6.0f / 20) * std::pow(5.0f, -0.75f)) < 1e-4f,
            "compressor steady state incorrect");
    // Exact echo arrival, feedback and ring wrap with a known impulse.
    for (bool assembly : {false, true})
    {
        std::vector<float> ring(5), data(17);
        data[0] = 1;
        wf::DelayState s{ring.data(), 5, 0, 0.5f, 1};
        if (assembly)
            wf::delay_asm(data.data(), 17, &s);
        else
            wf::delayReference(data.data(), 17, s);
        require(data[0] == 0 && data[5] == 1 && data[10] == 0.5f && data[15] == 0.25f && s.position == 2,
                "echo impulse timing incorrect");
    }
    p = {};
    p.echo = true;
    p.delayMs = 10;
    p.wet = 1;
    auto whole = render(signal, p, 480);
    auto split = render(signal, p, 127);
    for (size_t i = 480; i < signal.size(); ++i)
        require(std::abs(whole[i] - split[i]) < 1e-6f, "steady processing depends on block split");
    // Stereo state isolation.
    wf::Engine engine;
    engine.prepare(48000);
    std::vector<float> left(4800), right(4800);
    left[0] = 1;
    float *pointers[] = {left.data(), right.data()};
    engine.process(pointers, 2, 4800, p);
    require(rms(right) == 0, "cross-channel leakage");
    p = {};
    p.gainDb = 12;
    auto clipped = render(loud, p);
    require(*std::max_element(clipped.begin(), clipped.end()) <= 0.98f, "output exceeded clip ceiling");
    std::cout << "PASS: SIMD tails/guards, filter response, gate, compressor, echo timing, stereo isolation, "
                 "block continuity, four sample rates, all backends.\n";
    return 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
