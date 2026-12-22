#include "Benchmark.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>
namespace wf
{
std::string benchmark()
{
    std::ostringstream out;
    out << "test,backend,block,median_us,p95_us,max_us,block_budget_us,max_abs_error\n";
    for (int block : {128, 256, 512, 1024})
        for (int mode = 0; mode < 3; ++mode)
            for (int chain = 0; chain < 2; ++chain)
            {
                std::vector<float> input(block), data(block), reference(block);
                for (int i = 0; i < block; ++i)
                    input[i] = 0.3f * std::sin(float(i) * 0.1f);
                Engine engine, ref;
                engine.prepare(48000);
                ref.prepare(48000);
                Parameters p;
                p.filters = p.gate = p.compressor = p.echo = true;
                p.backend = Backend(mode);
                auto rp = p;
                rp.backend = Backend::Reference;
                std::vector<double> times;
                times.reserve(300);
                float error = 0;
                for (int repeat = 0; repeat < 350; ++repeat)
                {
                    data = input;
                    reference = input;
                    float *pointer = data.data();
                    float *refPointer = reference.data();
                    const auto start = std::chrono::steady_clock::now();
                    if (chain)
                        engine.process(&pointer, 1, block, p);
                    else
                        for (int batch = 0; batch < 128; ++batch)
                        {
                            if (mode == 0)
                                gain_reference(pointer, block, 1.0f);
                            else if (mode == 1)
                                gain_scalar(pointer, block, 1.0f);
                            else
                                gain_simd(pointer, block, 1.0f);
                        }
                    double us =
                        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start)
                            .count();
                    if (chain)
                        ref.process(&refPointer, 1, block, rp);
                    else
                        us /= 128;
                    if (repeat >= 50)
                        times.push_back(us);
                    for (int i = 0; i < block; ++i)
                        error = std::max(error, std::abs(data[i] - reference[i]));
                }
                std::sort(times.begin(), times.end());
                out << (chain ? "chain" : "gain") << ',' << mode << ',' << block << ',' << times[150] << ','
                    << times[285] << ',' << times.back() << ',' << block / 0.048 << ',' << error << '\n';
            }
    return out.str();
}
} // namespace wf
