#include "memory.hpp"
#include "cpu.hpp"

#include <cstdio>
#include <stdexcept>
#include <vector>


namespace {

    std::uint32_t read_u32_le(std::FILE* f) {
        std::uint8_t b[4];
        if (std::fread(b, 1, 4, f) != 4) {
            throw std::runtime_error("");
        }
        return (std::uint32_t(b[0])) |
            (std::uint32_t(b[1]) << 8) |
            (std::uint32_t(b[2]) << 16) |
            (std::uint32_t(b[3]) << 24);
    }

    void write_u32_le(std::FILE* f, std::uint32_t v) {
        std::uint8_t b[4] = {
            std::uint8_t(v & 0xFFu),
            std::uint8_t((v >> 8) & 0xFFu),
            std::uint8_t((v >> 16) & 0xFFu),
            std::uint8_t((v >> 24) & 0xFFu),
        };
        if (std::fwrite(b, 1, 4, f) != 4) {
            throw std::runtime_error("");
        }
    }

} 


std::uint8_t Memory::load8(std::uint32_t addr) const {
    auto it = mem_.find(addr);
    if (it == mem_.end()) {
        return 0;
    }
    return it->second;
}

std::uint16_t Memory::load16(std::uint32_t addr) const {
    std::uint16_t v = 0;
    v |= std::uint16_t(load8(addr + 0)) << 0;
    v |= std::uint16_t(load8(addr + 1)) << 8;
    return v;
}

std::uint32_t Memory::load32(std::uint32_t addr) const {
    std::uint32_t v = 0;
    v |= std::uint32_t(load8(addr + 0)) << 0;
    v |= std::uint32_t(load8(addr + 1)) << 8;
    v |= std::uint32_t(load8(addr + 2)) << 16;
    v |= std::uint32_t(load8(addr + 3)) << 24;
    return v;
}

void Memory::store8(std::uint32_t addr, std::uint8_t value) {
    mem_[addr] = value;
}

void Memory::store16(std::uint32_t addr, std::uint16_t value) {
    store8(addr + 0, std::uint8_t(value & 0xFFu));
    store8(addr + 1, std::uint8_t((value >> 8) & 0xFFu));
}

void Memory::store32(std::uint32_t addr, std::uint32_t value) {
    store8(addr + 0, std::uint8_t(value & 0xFFu));
    store8(addr + 1, std::uint8_t((value >> 8) & 0xFFu));
    store8(addr + 2, std::uint8_t((value >> 16) & 0xFFu));
    store8(addr + 3, std::uint8_t((value >> 24) & 0xFFu));
}


void load_state(const std::string& path, CPU& cpu, Memory& memory) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        throw std::runtime_error("");
    }

    cpu.pc = read_u32_le(f);   

    cpu.x[0] = 0;              
    for (int i = 1; i < 32; ++i) {
        cpu.x[i] = read_u32_le(f);
    }

    while (true) {
        std::uint8_t peek;
        std::size_t r = std::fread(&peek, 1, 1, f);
        if (r == 0) {
            break; 
        }
        if (std::fseek(f, -1, SEEK_CUR) != 0) {
            std::fclose(f);
            throw std::runtime_error("");
        }

        std::uint32_t addr = read_u32_le(f);
        std::uint32_t size = read_u32_le(f);
        if (size == 0) {
            continue;
        }

        std::vector<std::uint8_t> buf(size);
        if (std::fread(buf.data(), 1, size, f) != size) {
            std::fclose(f);
            throw std::runtime_error("");
        }

        for (std::uint32_t i = 0; i < size; ++i) {
            memory.store8(addr + i, buf[i]);
        }
    }

    std::fclose(f);
}

void save_state(const std::string& path,
    const CPU& cpu,
    const Memory& memory,
    std::uint32_t start_addr,
    std::uint32_t size) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        throw std::runtime_error("");
    }

    write_u32_le(f, cpu.pc);
    for (int i = 1; i < 32; ++i) {
        write_u32_le(f, cpu.x[i]);
    }

    write_u32_le(f, start_addr);
    write_u32_le(f, size);

    for (std::uint32_t i = 0; i < size; ++i) {
        std::uint8_t b = memory.load8(start_addr + i); 
        if (std::fwrite(&b, 1, 1, f) != 1) {
            std::fclose(f);
            throw std::runtime_error("");
        }
    }

    std::fclose(f);
}
