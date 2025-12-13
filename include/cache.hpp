#pragma once

#include <cstdint>
#include <array>

class Memory;

enum class Policy {
    LRU,
    BPLRU
};

struct CacheStats {
    std::uint64_t instr_access;
    std::uint64_t data_access;
    std::uint64_t total_access;

    std::uint64_t instr_hit;
    std::uint64_t data_hit;
    std::uint64_t total_hit;
    std::uint64_t evictions;
};



namespace CacheConfig {
    const std::uint32_t MEMORY_SIZE = 256u * 1024u;
    const std::uint32_t CACHE_WAY = 4u;
    const std::uint32_t CACHE_SET_COUNT = 32u;
    const std::uint32_t CACHE_TAG_LEN = 8u;

    const std::uint32_t ADDRESS_LEN = 18u;
    const std::uint32_t CACHE_INDEX_LEN = 5u;
    const std::uint32_t CACHE_OFFSET_LEN = ADDRESS_LEN - CACHE_TAG_LEN - CACHE_INDEX_LEN;

    const std::uint32_t CACHE_LINE_SIZE = 1u << CACHE_OFFSET_LEN;
    const std::uint32_t CACHE_LINE_COUNT = CACHE_SET_COUNT * CACHE_WAY;
    const std::uint32_t CACHE_SIZE = CACHE_LINE_SIZE * CACHE_LINE_COUNT;

    const std::uint32_t SET_COUNT = CACHE_SET_COUNT;
    const std::uint32_t WAYS = CACHE_WAY;
    const std::uint32_t LINE_SIZE = CACHE_LINE_SIZE;
};

struct Cache final {
    Cache(Memory& backing_memory, Policy policy);
    void reset_stats();
    void flush();

    std::uint8_t  load8(std::uint32_t addr, bool is_instr);
    std::uint16_t load16(std::uint32_t addr, bool is_instr);
    std::uint32_t load32(std::uint32_t addr, bool is_instr);

    void store8(std::uint32_t addr, std::uint8_t  value);
    void store16(std::uint32_t addr, std::uint16_t value);
    void store32(std::uint32_t addr, std::uint32_t value);

    CacheStats stats() { return stats_; }

    struct Line {
        bool valid = false;
        bool dirty = false;
        std::uint32_t tag;
        std::uint8_t  data[CacheConfig::LINE_SIZE]{};
        std::uint64_t last_used;
    };

    struct Set {
        std::array<Line, CacheConfig::WAYS> ways{};
        std::uint8_t plru_bits;
    };

    Memory& memory_;
    Policy policy_;
    CacheStats        stats_{};
    std::array<Set, CacheConfig::SET_COUNT> sets_{};
    std::uint64_t use_counter_;

    static std::uint32_t index_of(std::uint32_t addr);
    static std::uint32_t tag_of(std::uint32_t addr);
    static std::uint32_t offset_of(std::uint32_t addr);

    std::uint32_t load_aligned(std::uint32_t addr, int size, bool is_instr);
    void store_aligned(std::uint32_t addr, std::uint32_t value, int size);

    Line& get_line_for_read(std::uint32_t addr, bool is_instr);
    Line& get_line_for_write(std::uint32_t addr);

    int find_hit_way(const Set& set, std::uint32_t tag) const;
    int choose_victim_way(Set& set, std::uint32_t set_index);

    void write_back_line(const Line& line, std::uint32_t set_index);
    void fill_line_from_mem(Line& line, std::uint32_t addr, std::uint32_t tag);

    void touch_way_lru(Set& set, int way);
    int choose_victim_lru(Set& set);

    void touch_way_plru(Set& set, int way);
    int choose_victim_plru(Set& set, std::uint32_t set_index);
};
