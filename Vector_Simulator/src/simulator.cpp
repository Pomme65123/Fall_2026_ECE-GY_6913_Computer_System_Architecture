#include "simulator.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace rvv
{
    namespace
    {
        std::size_t divide_up(std::size_t n, std::size_t d)
        {
            return n / d + (n % d != 0);
        }

        void check_range(std::size_t size, std::size_t base, std::size_t stride,
                         std::size_t count)
        {
            if (count == 0)
                return;
            if (base >= size || (count - 1 != 0 && stride > (size - 1 - base) / (count - 1)))
                throw std::out_of_range("vector memory access out of range");
        }
    }

    Simulator::Simulator(Hardware hardware) : hardware_(hardware)
    {
        if (hardware.vlen_bits < 32 || hardware.vlen_bits % 32 != 0 ||
            hardware.lanes == 0 || hardware.memory_bytes_per_cycle == 0)
            throw std::invalid_argument("invalid vector hardware configuration");
        for (auto &reg : registers_)
            reg.resize(vlmax());
        for (auto &reg : indices_)
            reg.resize(vlmax());
    }

    std::size_t Simulator::vlmax() const { return hardware_.vlen_bits / 32; }
    const Statistics &Simulator::statistics() const { return stats_; }

    std::size_t Simulator::setvl(std::size_t avl)
    {
        vl_ = std::min(avl, vlmax());
        stats_.instructions++;
        stats_.cycles++;
        return vl_;
    }

    void Simulator::check_register(std::size_t reg) const
    {
        if (reg >= registers_.size())
            throw std::out_of_range("invalid vector register");
    }

    void Simulator::charge_arithmetic()
    {
        stats_.instructions++;
        stats_.cycles += 1 + hardware_.arithmetic_latency + divide_up(vl_, hardware_.lanes);
    }

    void Simulator::charge_memory()
    {
        stats_.instructions++;
        const auto bytes = vl_ * sizeof(float);
        stats_.bytes += bytes;
        stats_.cycles += 1 + hardware_.memory_latency +
                         std::max(divide_up(vl_, hardware_.lanes),
                                  divide_up(bytes, hardware_.memory_bytes_per_cycle));
    }

    void Simulator::load(std::size_t vd, const std::vector<float> &memory,
                         std::size_t base, std::size_t stride)
    {
        check_register(vd);
        check_range(memory.size(), base, stride, vl_);
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = memory[base + i * stride];
        charge_memory();
    }

    void Simulator::store(std::size_t vs, std::vector<float> &memory,
                          std::size_t base, std::size_t stride)
    {
        check_register(vs);
        check_range(memory.size(), base, stride, vl_);
        for (std::size_t i{}; i < vl_; i++)
            memory[base + i * stride] = registers_[vs][i];
        charge_memory();
    }

    void Simulator::load_indices(std::size_t vd, const std::vector<std::uint32_t> &memory,
                                 std::size_t base)
    {
        check_register(vd);
        check_range(memory.size(), base, 1, vl_);
        for (std::size_t i{}; i < vl_; i++)
            indices_[vd][i] = memory[base + i];
        charge_memory();
    }

    void Simulator::gather(std::size_t vd, const std::vector<float> &memory,
                           std::size_t base, std::size_t index_register)
    {
        check_register(vd);
        check_register(index_register);
        for (std::size_t i{}; i < vl_; i++)
        {
            const auto offset = indices_[index_register][i];
            if (offset % sizeof(float) != 0 || base >= memory.size() ||
                offset / sizeof(float) >= memory.size() - base)
                throw std::out_of_range("invalid indexed vector memory access");
        }
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = memory[base + indices_[index_register][i] / sizeof(float)];
        charge_memory();
    }

    void Simulator::add(std::size_t vd, std::size_t vs1, std::size_t vs2)
    {
        check_register(vd);
        check_register(vs1);
        check_register(vs2);
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = registers_[vs1][i] + registers_[vs2][i];
        charge_arithmetic();
    }

    void Simulator::sub(std::size_t vd, std::size_t vs1, std::size_t vs2)
    {
        check_register(vd);
        check_register(vs1);
        check_register(vs2);
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = registers_[vs1][i] - registers_[vs2][i];
        charge_arithmetic();
    }

    void Simulator::mul(std::size_t vd, std::size_t vs1, std::size_t vs2)
    {
        check_register(vd);
        check_register(vs1);
        check_register(vs2);
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = registers_[vs1][i] * registers_[vs2][i];
        charge_arithmetic();
    }

    void Simulator::mul_scalar(std::size_t vd, std::size_t vs, float scalar)
    {
        check_register(vd);
        check_register(vs);
        for (std::size_t i{}; i < vl_; i++)
            registers_[vd][i] = registers_[vs][i] * scalar;
        charge_arithmetic();
    }

    float Simulator::reduce_sum(std::size_t vs, float initial)
    {
        check_register(vs);
        for (std::size_t i{}; i < vl_; i++)
            initial += registers_[vs][i];
        charge_arithmetic();
        return initial;
    }

}
