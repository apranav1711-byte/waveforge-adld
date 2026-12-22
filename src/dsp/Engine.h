#pragma once
#include "Gain.h"
#include <array>
#include <cstdint>
#include <vector>

namespace wf
{
enum class Backend
{
    Reference,
    Scalar,
    Simd
};
struct Parameters
{
    bool filters = false, gate = false, compressor = false, echo = false, bypass = false, noise = false;
    float gainDb = -6, highpass = 80, lowpass = 12000, gateDb = -40, thresholdDb = -18;
    float ratio = 4, attackMs = 10, releaseMs = 120, delayMs = 250, feedback = 0.3f, wet = 0.25f,
          noiseDb = -40;
    Backend backend = Backend::Simd;
};
// Keep these layouts stable: offsets are documented in Kernels.asm.
struct FilterState
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};
struct DelayState
{
    float *buffer = nullptr;
    uint32_t size = 0, position = 0;
    float feedback = 0, wet = 0;
};
extern "C" void filter_asm(float *, uint32_t, FilterState *);
extern "C" void delay_asm(float *, uint32_t, DelayState *);
extern "C" void gain_simd(float *, uint32_t, float);
extern "C" void clip_simd(float *, uint32_t, float);
extern "C" void clip_scalar(float *, uint32_t, float);
void filterReference(float *, uint32_t, FilterState &);
void delayReference(float *, uint32_t, DelayState &);
class Engine
{
  public:
    void prepare(double sampleRate);
    void reset();
    void process(float *const *channels, int channelCount, int count, const Parameters &);
    bool clipped = false;
    float peak = 0, reductionDb = 0;

  private:
    double rate = 48000;
    std::array<FilterState, 2> hp, lp;
    std::array<std::vector<float>, 2> delay;
    std::array<DelayState, 2> delayState;
    std::array<float, 2> envelope{}, gateGain{};
    float gain = 0.5011872f;
    uint32_t random = 42;
    int delayLength = 0;
    Parameters previous;
};
} // namespace wf
