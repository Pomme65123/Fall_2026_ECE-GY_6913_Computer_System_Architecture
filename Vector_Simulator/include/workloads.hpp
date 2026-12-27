#pragma once

#include "simulator.hpp"
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace workloads {
std::vector<float> convolution(rvv::Simulator& sim, const std::vector<float>& input,
                               const std::vector<float>& kernel, std::size_t chunk);
std::vector<float> fully_connected(rvv::Simulator& sim, const std::vector<float>& matrix,
                                   const std::vector<float>& input, std::size_t rows,
                                   std::size_t chunk);
std::vector<std::complex<float>> fft(rvv::Simulator& sim,
                                     const std::vector<std::complex<float>>& input,
                                     std::size_t chunk);
std::vector<float> spmv(rvv::Simulator& sim, const std::vector<std::size_t>& row_ptr,
                        const std::vector<std::uint32_t>& column,
                        const std::vector<float>& values, const std::vector<float>& x,
                        std::size_t chunk);
} // namespace workloads
