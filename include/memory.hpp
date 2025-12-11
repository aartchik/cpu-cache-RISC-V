#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

struct CPU;

class Memory {
public:
    std::uint8_t load8(std::uint32_t addr) const;
    std::uint16_t load16(std::uint32_t addr) const;
    std::uint32_t load32(std::uint32_t addr) const;
    void store8(std::uint32_t addr, std::uint8_t value);
    void store16(std::uint32_t addr, std::uint16_t value);
    void store32(std::uint32_t addr, std::uint32_t value);

private:
    std::unordered_map<std::uint32_t, std::uint8_t> mem_;
};

void load_state(const std::string& path, CPU& cpu, Memory& memory);
void save_state(const std::string& path,
    const CPU& cpu,
    const Memory& memory,
    std::uint32_t start_addr,
    std::uint32_t size);
