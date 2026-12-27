#include "simulator.hpp"
#include "workloads.hpp"
#include "benchmark_checks.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using benchmark::Result;
Result complex_result(const std::vector<float>& values) {
    return Result(values.begin(), values.end());
}

Result run(const std::string& name, rvv::Simulator& sim, std::size_t chunk) {
    if (name == "convolution") {
        std::vector<float> input(1024), kernel(9);
        for (std::size_t i{}; i < input.size(); i++) input[i] = static_cast<float>(i % 13) / 13 - 0.5f;
        for (std::size_t i{}; i < kernel.size(); i++) kernel[i] = static_cast<float>(i + 1) / 9;
        return complex_result(workloads::convolution(sim, input, kernel, chunk));
    }
    if (name == "fully_connected") {
        constexpr std::size_t rows = 64, cols = 256;
        std::vector<float> matrix(rows * cols), input(cols);
        for (std::size_t i{}; i < matrix.size(); i++) matrix[i] = static_cast<float>(i % 17) / 17 - 0.5f;
        for (std::size_t i{}; i < cols; i++) input[i] = static_cast<float>(i % 7) / 7 - 0.5f;
        return complex_result(workloads::fully_connected(sim, matrix, input, rows, chunk));
    }
    if (name == "fft") {
        std::vector<std::complex<float>> input(256);
        for (std::size_t i{}; i < input.size(); i++)
            input[i] = {static_cast<float>(i % 11) / 11, static_cast<float>(i % 7) / 7};
        return workloads::fft(sim, input, chunk);
    }
    if (name == "spmv") {
        constexpr std::size_t rows = 128, cols = 256, per_row = 12;
        std::vector<std::size_t> ptr(rows + 1);
        std::vector<std::uint32_t> columns(rows * per_row);
        std::vector<float> values(rows * per_row), x(cols);
        for (std::size_t row{}; row <= rows; row++) ptr[row] = row * per_row;
        for (std::size_t i{}; i < values.size(); i++) {
            columns[i] = static_cast<std::uint32_t>((i * 17 + i / per_row) % cols);
            values[i] = static_cast<float>(i % 9) / 9 - 0.5f;
        }
        for (std::size_t i{}; i < cols; i++) x[i] = static_cast<float>(i % 13) / 13;
        return complex_result(workloads::spmv(sim, ptr, columns, values, x, chunk));
    }
    throw std::invalid_argument("unknown workload");
}

}

int main() {
    try {
        std::cout << "workload,configuration,instructions,bytes,estimated_cycles,speedup_vs_baseline\n";
        for (const std::string name : {"convolution", "fully_connected", "fft", "spmv"}) {
            rvv::Simulator baseline({128, 2, 8, 3, 5});
            auto reference = run(name, baseline, 1);
            benchmark::check_equal(reference, reference);
            const auto base_cycles = baseline.statistics().cycles;
            for (int config{}; config < 3; config++) {
                rvv::Simulator optimized(config == 2 ? rvv::Hardware{256, 4, 16, 3, 5}
                                                     : rvv::Hardware{128, 2, 8, 3, 5});
                const rvv::Statistics* stats = &baseline.statistics();
                if (config != 0) {
                    auto output = run(name, optimized, optimized.vlmax());
                    benchmark::check_equal(reference, output);
                    stats = &optimized.statistics();
                }
                const char* label = config == 0 ? "baseline_vl1" : config == 1 ? "vectorized_128" : "vectorized_256";
                const auto speedup = benchmark::speedup(base_cycles, stats->cycles);
                std::cout << name << ',' << label << ',' << stats->instructions << ','
                          << stats->bytes << ',' << stats->cycles << ',' << std::fixed
                          << std::setprecision(3) << speedup << '\n';
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Benchmark failed: " << e.what() << '\n';
        return 1;
    }
}
