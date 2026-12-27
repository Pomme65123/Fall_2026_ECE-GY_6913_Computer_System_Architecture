#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rvv {

struct Hardware {
    std::size_t vlen_bits = 128;
    std::size_t lanes = 2;
    std::size_t memory_bytes_per_cycle = 8;
    std::size_t arithmetic_latency = 3;
    std::size_t memory_latency = 5;
};

struct Statistics {
    std::uint64_t instructions{};
    std::uint64_t cycles{};
    std::uint64_t bytes{};
};

// Educational e32, m1 subset. Float and index registers are separate banks.
class Simulator {
public:
    explicit Simulator(Hardware hardware);
    std::size_t setvl(std::size_t avl);
    std::size_t vlmax() const;
    const Statistics& statistics() const;

    void load(std::size_t vd, const std::vector<float>& memory,
              std::size_t base, std::size_t stride = 1);
    void store(std::size_t vs, std::vector<float>& memory,
               std::size_t base, std::size_t stride = 1);
    void load_indices(std::size_t vd, const std::vector<std::uint32_t>& memory,
                      std::size_t base);
    void gather(std::size_t vd, const std::vector<float>& memory,
                std::size_t base, std::size_t index_register);
    void add(std::size_t vd, std::size_t vs1, std::size_t vs2);
    void sub(std::size_t vd, std::size_t vs1, std::size_t vs2);
    void mul(std::size_t vd, std::size_t vs1, std::size_t vs2);
    void mul_scalar(std::size_t vd, std::size_t vs, float scalar);
    float reduce_sum(std::size_t vs, float initial);

private:
    Hardware hardware_;
    Statistics stats_;
    std::size_t vl_{};
    std::array<std::vector<float>, 32> registers_;
    std::array<std::vector<std::uint32_t>, 32> indices_;

    void check_register(std::size_t reg) const;
    void charge_arithmetic();
    void charge_memory();
};

} // namespace rvv
