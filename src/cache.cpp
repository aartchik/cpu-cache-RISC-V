#include "cache.hpp"
#include "memory.hpp"

#include <cstring>
#include <stdexcept>

Cache::Cache(Memory& backing_memory, Policy policy)
    : memory_(backing_memory)
    , policy_(policy) {
    reset_stats();
}

void Cache::reset_stats() {
    stats_ = CacheStats{};
    use_counter_ = 0;
}

void Cache::flush() {
    for (std::uint32_t si = 0; si < CacheConfig::SET_COUNT; ++si) {
        Set& set = sets_[si];

        for (std::uint32_t w = 0; w < CacheConfig::WAYS; ++w) {
            Line& line = set.ways[w];

            if (line.valid && line.dirty) {
                write_back_line(line, si);
                line.dirty = false;
            }
        }
    }
}

std::uint32_t Cache::index_of(std::uint32_t addr) {
    return (addr >> CacheConfig::CACHE_OFFSET_LEN) &
        ((1u << CacheConfig::CACHE_INDEX_LEN) - 1u);
}

std::uint32_t Cache::tag_of(std::uint32_t addr) {
    return addr >> (CacheConfig::CACHE_INDEX_LEN + CacheConfig::CACHE_OFFSET_LEN);
}

std::uint32_t Cache::offset_of(std::uint32_t addr) {
    return addr & ((1u << CacheConfig::CACHE_OFFSET_LEN) - 1u);
}

int Cache::find_hit_way(const Set& set, std::uint32_t tag) const {
    for (int w = 0; w < static_cast<int>(CacheConfig::WAYS); ++w) {
        const Line& line = set.ways[w];
        if (line.valid && line.tag == tag) {
            return w;
        }
    }
    return -1;
}

void Cache::write_back_line(const Line& line, std::uint32_t set_index) {
    const std::uint32_t base =
        (line.tag << (CacheConfig::CACHE_INDEX_LEN + CacheConfig::CACHE_OFFSET_LEN)) |
        (set_index << CacheConfig::CACHE_OFFSET_LEN);

    for (std::uint32_t i = 0; i < CacheConfig::LINE_SIZE; ++i) {
        memory_.store8(base + i, line.data[i]);
    }
}

void Cache::fill_line_from_mem(Line& line, std::uint32_t addr, std::uint32_t tag) {
    const std::uint32_t base =
        addr & ~((1u << CacheConfig::CACHE_OFFSET_LEN) - 1u);

    for (std::uint32_t i = 0; i < CacheConfig::LINE_SIZE; ++i) {
        line.data[i] = memory_.load8(base + i);
    }

    line.tag = tag;
    line.valid = true;
    line.dirty = false;
}

void Cache::touch_way_lru(Set& set, int way) {
    ++use_counter_;
    set.ways[way].last_used = use_counter_;
}

int Cache::choose_victim_lru(Set& set) {
    for (int w = 0; w < static_cast<int>(CacheConfig::WAYS); ++w) {
        if (!set.ways[w].valid) {
            return w;
        }
    }

    int victim = 0;
    std::uint64_t best = set.ways[0].last_used;

    for (int w = 1; w < static_cast<int>(CacheConfig::WAYS); ++w) {
        if (set.ways[w].last_used < best) {
            best = set.ways[w].last_used;
            victim = w;
        }
    }
    return victim;
}

int Cache::choose_victim_plru(Set& set, std::uint32_t ) {
    for (int w = 0; w < static_cast<int>(CacheConfig::WAYS); ++w) {
        if (!set.ways[w].valid) {
            return w;
        }
    }

    const bool left_is_lru = ((set.plru_bits & 0x1u) == 0u);
    if (left_is_lru) {
        const bool way0_is_lru = ((set.plru_bits & 0x2u) == 0u);
        return way0_is_lru ? 0 : 1;
    }

    const bool way2_is_lru = ((set.plru_bits & 0x4u) == 0u);
    return way2_is_lru ? 2 : 3;
}

void Cache::touch_way_plru(Set& set, int way) {
    switch (way) {
    case 0:
        set.plru_bits |= 0x1u;   
        set.plru_bits |= 0x2u;  
        break;
    case 1:
        set.plru_bits |= 0x1u;  
        set.plru_bits &= ~0x2u; 
        break;
    case 2:
        set.plru_bits &= ~0x1u; 
        set.plru_bits |= 0x4u;  
        break;
    case 3:
        set.plru_bits &= ~0x1u;
        set.plru_bits &= ~0x4u;  
        break;
    default:
        break;
    }
}

int Cache::choose_victim_way(Set& set, std::uint32_t set_index) {
    if (policy_ == Policy::LRU) {
        return choose_victim_lru(set);
    }
    return choose_victim_plru(set, set_index);
}

Cache::Line& Cache::get_line_for_read(std::uint32_t addr, bool is_instr) {
    const std::uint32_t idx = index_of(addr);
    const std::uint32_t tag = tag_of(addr);
    Set& set = sets_[idx];

    ++stats_.total_access;
    if (is_instr) {
        ++stats_.instr_access;
    }
    else {
        ++stats_.data_access;
    }

    const int hit_way = find_hit_way(set, tag);
    if (hit_way >= 0) {
        ++stats_.total_hit;
        if (is_instr) {
            ++stats_.instr_hit;
        }
        else {
            ++stats_.data_hit;
        }

        if (policy_ == Policy::LRU) {
            touch_way_lru(set, hit_way);
        }
        else {
            touch_way_plru(set, hit_way);
        }

        return set.ways[hit_way];
    }

    const int victim_way = choose_victim_way(set, idx);
    Line& line = set.ways[victim_way];

    if (line.valid && line.dirty) {
        write_back_line(line, idx);
    }
    if (line.valid) {
        ++stats_.evictions;
    }

    fill_line_from_mem(line, addr, tag);

    if (policy_ == Policy::LRU) {
        touch_way_lru(set, victim_way);
    }
    else {
        touch_way_plru(set, victim_way);
    }

    return line;
}

Cache::Line& Cache::get_line_for_write(std::uint32_t addr) {
    const std::uint32_t idx = index_of(addr);
    const std::uint32_t tag = tag_of(addr);
    Set& set = sets_[idx];

    ++stats_.total_access;
    ++stats_.data_access;

    const int hit_way = find_hit_way(set, tag);
    if (hit_way >= 0) {
        ++stats_.total_hit;
        ++stats_.data_hit;

        if (policy_ == Policy::LRU) {
            touch_way_lru(set, hit_way);
        }
        else {
            touch_way_plru(set, hit_way);
        }

        return set.ways[hit_way];
    }

    const int victim_way = choose_victim_way(set, idx);
    Line& line = set.ways[victim_way];

    if (line.valid && line.dirty) {
        write_back_line(line, idx);
    }

    fill_line_from_mem(line, addr, tag);

    if (line.valid) {
        ++stats_.evictions;
    }

    if (policy_ == Policy::LRU) {
        touch_way_lru(set, victim_way);
    }
    else {
        touch_way_plru(set, victim_way);
    }

    return line;
}

std::uint32_t Cache::load_aligned(std::uint32_t addr, int size, bool is_instr) {
    Line& line = get_line_for_read(addr, is_instr);
    const std::uint32_t off = offset_of(addr);

    std::uint32_t value = 0;
    std::memcpy(&value, &line.data[off], static_cast<std::size_t>(size));
    return value;
}

void Cache::store_aligned(std::uint32_t addr, std::uint32_t value, int size) {
    Line& line = get_line_for_write(addr);
    const std::uint32_t off = offset_of(addr);

    std::memcpy(&line.data[off], &value, static_cast<std::size_t>(size));
    line.dirty = true;
}

std::uint8_t Cache::load8(std::uint32_t addr, bool is_instr) {
    return static_cast<std::uint8_t>(load_aligned(addr, 1, is_instr));
}

std::uint16_t Cache::load16(std::uint32_t addr, bool is_instr) {
    return static_cast<std::uint16_t>(load_aligned(addr, 2, is_instr));
}

std::uint32_t Cache::load32(std::uint32_t addr, bool is_instr) {
    return load_aligned(addr, 4, is_instr);
}

void Cache::store8(std::uint32_t addr, std::uint8_t value) {
    store_aligned(addr, static_cast<std::uint32_t>(value), 1);
}

void Cache::store16(std::uint32_t addr, std::uint16_t value) {
    store_aligned(addr, static_cast<std::uint32_t>(value), 2);
}

void Cache::store32(std::uint32_t addr, std::uint32_t value) {
    store_aligned(addr, value, 4);
}
