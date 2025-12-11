#pragma once

#include <cstdint>

struct Cache;



struct CpuResult {
    std::uint64_t instr_count = 0;
};

struct CPU {
    std::uint32_t pc = 0;
    std::uint32_t x[32]{};

    CPU() {
        x[0] = 0;
    }

    std::uint32_t get_pc() const { return pc; }
    void set_pc(std::uint32_t value) { pc = value; }

    std::uint32_t& ra() { return x[1]; }
    const std::uint32_t& ra() const { return x[1]; }

    void write_reg(std::uint32_t idx, std::uint32_t value) {
        if (idx == 0) {
            return;
        }
        if (idx < 32) {
            x[idx] = value;
        }
    }

    std::uint32_t read_reg(std::uint32_t idx) const {
        if (idx < 32) {
            return x[idx];
        }
        return 0;
    }
};

CpuResult cpu_run(CPU& cpu, Cache& cache, std::uint32_t max_instructions = 0);
