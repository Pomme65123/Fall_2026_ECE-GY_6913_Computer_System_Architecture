#pragma once

#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace benchmark {
using Result = std::vector<std::complex<float>>;

inline void check_equal(const Result& a, const Result& b) {
    if (a.size() != b.size()) throw std::runtime_error("benchmark output size mismatch");
    for (std::size_t i{}; i < a.size(); i++) {
        if (!std::isfinite(a[i].real()) || !std::isfinite(a[i].imag()) ||
            !std::isfinite(b[i].real()) || !std::isfinite(b[i].imag()) ||
            std::abs(std::complex<double>(a[i]) - std::complex<double>(b[i])) >
                0.0001 * (1 + std::abs(std::complex<double>(a[i]))))
            throw std::runtime_error("benchmark outputs differ at index " + std::to_string(i));
    }
}

inline double speedup(std::uint64_t baseline, std::uint64_t cycles) {
    if (baseline == 0 || cycles == 0)
        throw std::runtime_error("cannot calculate speedup with zero modeled cycles");
    return static_cast<double>(baseline) / cycles;
}
}
