#pragma once
#include <cstdint>

// Windows x64 ABI: buffer RCX, count EDX, gain XMM2, step XMM3.
extern "C" void gain_scalar(float *buffer, std::uint32_t count, float gain);
extern "C" void gain_ramp_scalar(float *buffer, std::uint32_t count, float gain, float step);
void gain_reference(float *buffer, std::uint32_t count, float gain, float step = 0.0f);
