#include "workloads.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace workloads
{
    namespace
    {
        void check_chunk(std::size_t chunk)
        {
            if (chunk == 0)
                throw std::invalid_argument("chunk must be positive");
        }
    }

    std::vector<float> convolution(rvv::Simulator &sim, const std::vector<float> &input,
                                   const std::vector<float> &kernel, std::size_t chunk)
    {
        check_chunk(chunk);
        if (kernel.empty())
            throw std::invalid_argument("convolution kernel is empty");
        if (kernel.size() > input.size())
            return {};
        std::vector<float> output(input.size() - kernel.size() + 1, 0.0f);
        for (std::size_t i{}; i < output.size();)
        {
            const auto vl = sim.setvl(std::min(chunk, output.size() - i));
            sim.load(1, input, i);
            sim.mul_scalar(0, 1, kernel[0]);
            for (std::size_t k = 1; k < kernel.size(); k++)
            {
                sim.load(1, input, i + k);
                sim.mul_scalar(1, 1, kernel[k]);
                sim.add(0, 0, 1);
            }
            sim.store(0, output, i);
            i += vl;
        }
        return output;
    }

    std::vector<float> fully_connected(rvv::Simulator &sim, const std::vector<float> &matrix,
                                       const std::vector<float> &input, std::size_t rows,
                                       std::size_t chunk)
    {
        check_chunk(chunk);
        if ((input.size() != 0 && rows > std::numeric_limits<std::size_t>::max() / input.size()) ||
            matrix.size() != rows * input.size())
            throw std::invalid_argument("invalid fully connected matrix dimensions");
        std::vector<float> output(rows, 0.0f);
        for (std::size_t row{}; row < rows; row++)
        {
            float sum{};
            for (std::size_t i{}; i < input.size();)
            {
                const auto vl = sim.setvl(std::min(chunk, input.size() - i));
                sim.load(0, matrix, row * input.size() + i);
                sim.load(1, input, i);
                sim.mul(0, 0, 1);
                sum = sim.reduce_sum(0, sum);
                i += vl;
            }
            output[row] = sum;
        }
        return output;
    }

    std::vector<std::complex<float>> fft(rvv::Simulator &sim,
                                         const std::vector<std::complex<float>> &input,
                                         std::size_t chunk)
    {
        check_chunk(chunk);
        const auto n = input.size();
        if (n == 0 || (n & (n - 1)) != 0)
            throw std::invalid_argument("FFT size must be a nonzero power of two");
        std::vector<float> real(n), imag(n);
        std::size_t reversed{};
        for (std::size_t i{}; i < n; i++)
        {
            real[reversed] = input[i].real();
            imag[reversed] = input[i].imag();
            if (i + 1 < n)
            {
                auto bit = n >> 1;
                while (reversed & bit)
                {
                    reversed ^= bit;
                    bit >>= 1;
                }
                reversed ^= bit;
            }
        }
        constexpr double pi = 3.14159265358979323846;
        for (std::size_t length = 2; length <= n;)
        {
            const auto half = length / 2;
            std::vector<float> wr(half), wi(half);
            for (std::size_t j{}; j < half; j++)
            {
                const double angle = -2.0 * pi * static_cast<double>(j) / static_cast<double>(length);
                wr[j] = static_cast<float>(std::cos(angle));
                wi[j] = static_cast<float>(std::sin(angle));
            }
            for (std::size_t base{}; base < n; base += length)
            {
                for (std::size_t j{}; j < half;)
                {
                    const auto vl = sim.setvl(std::min(chunk, half - j));
                    sim.load(0, real, base + j);
                    sim.load(1, imag, base + j);
                    sim.load(2, real, base + half + j);
                    sim.load(3, imag, base + half + j);
                    sim.load(4, wr, j);
                    sim.load(5, wi, j);
                    sim.mul(6, 2, 4);
                    sim.mul(7, 3, 5);
                    sim.sub(6, 6, 7);
                    sim.mul(7, 2, 5);
                    sim.mul(8, 3, 4);
                    sim.add(7, 7, 8);
                    sim.add(8, 0, 6);
                    sim.add(9, 1, 7);
                    sim.sub(0, 0, 6);
                    sim.sub(1, 1, 7);
                    sim.store(8, real, base + j);
                    sim.store(9, imag, base + j);
                    sim.store(0, real, base + half + j);
                    sim.store(1, imag, base + half + j);
                    j += vl;
                }
            }
            if (length == n)
                break;
            length *= 2;
        }
        std::vector<std::complex<float>> output(n);
        for (std::size_t i{}; i < n; i++)
            output[i] = {real[i], imag[i]};
        return output;
    }

    std::vector<float> spmv(rvv::Simulator &sim, const std::vector<std::size_t> &row_ptr,
                            const std::vector<std::uint32_t> &column,
                            const std::vector<float> &values, const std::vector<float> &x,
                            std::size_t chunk)
    {
        check_chunk(chunk);
        if (row_ptr.empty() || row_ptr.front() != 0 || row_ptr.back() != values.size() ||
            values.size() != column.size())
            throw std::invalid_argument("invalid CSR dimensions");
        for (std::size_t i = 1; i < row_ptr.size(); i++)
            if (row_ptr[i] < row_ptr[i - 1] || row_ptr[i] > values.size())
                throw std::invalid_argument("invalid CSR row pointers");
        std::vector<std::uint32_t> offsets(column.size());
        for (std::size_t i{}; i < column.size(); i++)
        {
            if (column[i] >= x.size() ||
                column[i] > std::numeric_limits<std::uint32_t>::max() / sizeof(float))
                throw std::invalid_argument("invalid CSR column");
            offsets[i] = column[i] * static_cast<std::uint32_t>(sizeof(float));
        }
        std::vector<float> output(row_ptr.size() - 1, 0.0f);
        for (std::size_t row{}; row < output.size(); row++)
        {
            float sum{};
            for (std::size_t i = row_ptr[row]; i < row_ptr[row + 1];)
            {
                const auto vl = sim.setvl(std::min(chunk, row_ptr[row + 1] - i));
                sim.load(0, values, i);
                sim.load_indices(2, offsets, i);
                sim.gather(1, x, 0, 2);
                sim.mul(0, 0, 1);
                sum = sim.reduce_sum(0, sum);
                i += vl;
            }
            output[row] = sum;
        }
        return output;
    }
}
