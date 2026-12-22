#include "dsp/Gain.h"
void gain_reference(float *buffer, std::uint32_t count, float gain, float step)
{
    for (std::uint32_t i = 0; i < count; ++i)
    {
        buffer[i] *= gain;
        gain += step;
    }
}
