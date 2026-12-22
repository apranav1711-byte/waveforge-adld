#include "dsp/Gain.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>
int main()
{
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> random(-1.0f, 1.0f);
    int checks = 0;
    gain_scalar(nullptr, 0, 1.0f);
    gain_ramp_scalar(nullptr, 0, 1.0f, 0.01f);
    for (auto n : {0u, 1u, 3u, 4u, 7u, 255u, 256u, 511u, 4096u})
        for (float gain : {0.0f, 0.01f, 0.5f, 1.0f, -0.75f, 2.0f})
            for (float step : {0.0f, 0.0001f, -0.0001f})
            {
                std::vector<float> actual(n + 2, 12345.0f);
                for (unsigned i = 1; i <= n; ++i)
                    actual[i] = random(rng);
                auto expected = actual;
                gain_reference(expected.data() + 1, n, gain, step);
                if (step == 0)
                    gain_scalar(actual.data() + 1, n, gain);
                else
                    gain_ramp_scalar(actual.data() + 1, n, gain, step);
                for (unsigned i = 0; i < n + 2; ++i)
                    if (std::abs(actual[i] - expected[i]) > 1e-6f)
                    {
                        std::cerr << "Mismatch n=" << n << " index=" << i << '\n';
                        return 1;
                    }
                ++checks;
            }
    std::cout << checks << " gain/ramp cases passed, including boundary guards and zero-length buffers.\n";
}
