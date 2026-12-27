#include "simulator.hpp"
#include "workloads.hpp"
#include "benchmark_checks.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}
void near(float actual, float expected, float tolerance = 0.0001f) {
    require(std::isfinite(actual) && std::abs(actual - expected) <= tolerance * (1 + std::abs(expected)),
            "numerical mismatch: " + std::to_string(actual) + " vs " + std::to_string(expected));
}
template<class Exception, class Function> void throws(Function function) {
    try { function(); } catch (const Exception&) { return; }
    throw std::runtime_error("expected exception not thrown");
}

void instructions() {
    rvv::Simulator s({});
    require(s.vlmax() == 4 && s.setvl(99) == 4, "VL selection");
    const std::vector<float> a{1, 2, 3, 4, 5, 6, 7};
    std::vector<float> out(7, -1);
    s.load(0, a, 0, 2);
    s.mul_scalar(1, 0, 2);
    s.add(1, 1, 0);
    s.store(1, out, 0, 2);
    for (std::size_t i{}; i < 4; i++) near(out[i * 2], a[i * 2] * 3);
    near(s.reduce_sum(0, 1), 17);
    s.setvl(2);
    s.load(0, a, 1);
    s.setvl(4);
    s.store(0, out, 0);
    near(out[0], 2); near(out[1], 3); near(out[2], 5); near(out[3], 7);
    std::vector<std::uint32_t> offsets{24, 0, 8, 4};
    s.load_indices(0, offsets, 0);
    s.gather(1, a, 0, 0);
    s.store(1, out, 0);
    near(out[0], 7); near(out[1], 1); near(out[2], 3); near(out[3], 2);
    throws<std::out_of_range>([&] { s.load(0, a, 5); });
    throws<std::out_of_range>([&] { s.add(32, 0, 1); });
    offsets[1] = 3;
    s.load_indices(0, offsets, 0);
    throws<std::out_of_range>([&] { s.gather(1, a, 0, 0); });
    require(s.setvl(0) == 0, "zero VL");
    s.load(0, a, 999);
    throws<std::invalid_argument>([] { rvv::Simulator invalid({128, 0, 8, 3, 5}); });
}

void performance() {
    rvv::Simulator s({128, 2, 8, 3, 5});
    std::vector<float> memory(4, 1);
    s.setvl(4); s.load(0, memory, 0); s.mul_scalar(1, 0, 2);
    require(s.statistics().instructions == 3, "instruction count");
    require(s.statistics().bytes == 16, "memory byte count");
    require(s.statistics().cycles == 15, "cycle formula");
    rvv::Simulator narrow({128, 2, 4, 3, 5});
    narrow.setvl(4); narrow.load(0, memory, 0);
    require(narrow.statistics().cycles == 11, "memory bandwidth affects cycles");
}

void benchmark_checks() {
    const benchmark::Result finite{{1, 2}};
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    const auto inf = std::numeric_limits<float>::infinity();
    const auto largest = std::numeric_limits<float>::max();
    throws<std::runtime_error>([&] { benchmark::check_equal({{nan, 2}}, finite); });
    throws<std::runtime_error>([&] { benchmark::check_equal({{1, nan}}, finite); });
    throws<std::runtime_error>([&] { benchmark::check_equal(finite, {{inf, 2}}); });
    throws<std::runtime_error>([&] { benchmark::check_equal({{largest, largest}}, {{-largest, -largest}}); });
    throws<std::runtime_error>([] { benchmark::speedup(0, 0); });
    throws<std::runtime_error>([] { benchmark::speedup(0, 1); });
    throws<std::runtime_error>([] { benchmark::speedup(1, 0); });
    rvv::Simulator sim({});
    workloads::fft(sim, {{3, -2}}, 1);
    throws<std::runtime_error>([&] { benchmark::speedup(sim.statistics().cycles, sim.statistics().cycles); });
}

void convolution_cost() {
    rvv::Simulator sim({});
    auto result = workloads::convolution(sim, {2, 3, 4, 5, 6}, {2}, 4);
    require(result == std::vector<float>({4, 6, 8, 10, 12}), "single-tap convolution");
    require(sim.statistics().instructions == 8, "convolution instruction count");
    require(sim.statistics().bytes == 40, "convolution memory traffic");
    require(sim.statistics().cycles == 43, "convolution cycle count");
}

void kernels(std::size_t chunk, rvv::Hardware hardware = {}) {
    rvv::Simulator sim(hardware);
    const std::vector<float> in{1, -2, 3, 0, 5, 2, -1, 4, 1, -3, 2};
    const std::vector<float> filter{2, -1, 0.5f};
    auto conv = workloads::convolution(sim, in, filter, chunk);
    require(conv.size() == in.size() - filter.size() + 1, "convolution shape");
    for (std::size_t i{}; i < conv.size(); i++) {
        float expected{};
        for (std::size_t j{}; j < filter.size(); j++) expected += in[i + j] * filter[j];
        near(conv[i], expected);
    }
    require(workloads::convolution(sim, {1}, filter, chunk).empty(), "short convolution");
    const std::vector<float> matrix{1, 2, 3, 4, 5, -1, 2, -3, 4, -5, 0, 1, 0, 1, 0};
    const std::vector<float> x{2, -1, 3, 2, -2};
    auto fc = workloads::fully_connected(sim, matrix, x, 3, chunk);
    for (std::size_t row{}; row < 3; row++) {
        float expected{};
        for (std::size_t j{}; j < x.size(); j++) expected += matrix[row * x.size() + j] * x[j];
        near(fc[row], expected);
    }
    const std::vector<std::size_t> row_ptr{0, 2, 2, 5, 6};
    const std::vector<std::uint32_t> columns{4, 1, 0, 3, 3, 2};
    const std::vector<float> values{2, -1, 3, 4, -2, 0.5f};
    auto sparse = workloads::spmv(sim, row_ptr, columns, values, x, chunk);
    require(sparse.size() == 4, "SpMV shape");
    for (std::size_t row{}; row < sparse.size(); row++) {
        float expected{};
        for (auto k = row_ptr[row]; k < row_ptr[row + 1]; k++) expected += values[k] * x[columns[k]];
        near(sparse[row], expected);
    }
    std::vector<std::complex<float>> signal(16);
    for (std::size_t i{}; i < signal.size(); i++)
        signal[i] = {static_cast<float>(i % 5) - 2, static_cast<float>(i % 3) - 1};
    auto spectrum = workloads::fft(sim, signal, chunk);
    constexpr double pi = 3.14159265358979323846;
    for (std::size_t k{}; k < signal.size(); k++) {
        std::complex<double> expected(0, 0);
        for (std::size_t j{}; j < signal.size(); j++) {
            double angle = -2 * pi * static_cast<double>(j * k) / signal.size();
            expected += std::complex<double>(signal[j]) * std::complex<double>(std::cos(angle), std::sin(angle));
        }
        near(spectrum[k].real(), static_cast<float>(expected.real()));
        near(spectrum[k].imag(), static_cast<float>(expected.imag()));
    }
    auto one = workloads::fft(sim, {{3, -2}}, chunk);
    near(one[0].real(), 3); near(one[0].imag(), -2);
}

void invalid_inputs() {
    rvv::Simulator s({});
    throws<std::invalid_argument>([&] { workloads::convolution(s, {1}, {}, 1); });
    throws<std::invalid_argument>([&] { workloads::fully_connected(s, {1}, {1, 2}, 1, 1); });
    throws<std::invalid_argument>([&] { workloads::fft(s, {}, 1); });
    throws<std::invalid_argument>([&] { workloads::fft(s, {{1, 0}, {2, 0}, {3, 0}}, 1); });
    throws<std::invalid_argument>([&] { workloads::spmv(s, {0, 2, 1}, {0}, {1}, {1}, 1); });
    throws<std::invalid_argument>([&] { workloads::spmv(s, {0, 1}, {1}, {1}, {1}, 1); });
    throws<std::invalid_argument>([&] { workloads::convolution(s, {1}, {1}, 0); });
}
}

int main() {
    try {
        instructions(); performance(); benchmark_checks(); convolution_cost();
        kernels(1); kernels(3); kernels(100);
        kernels(100, {256, 4, 16, 3, 5}); invalid_inputs();
        std::cout << "All simulator and workload tests passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failure: " << e.what() << '\n';
        return 1;
    }
}
