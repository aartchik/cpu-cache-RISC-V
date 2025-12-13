#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <string>

#include "cpu.hpp"
#include "memory.hpp"
#include "cache.hpp"

struct Args {
    std::string   input_file;
    bool          has_output = false;
    std::string   output_file;
    std::uint32_t out_addr = 0;
    std::uint32_t out_size = 0;
};

static std::uint32_t parse_u32(const char* s) {
    int base = 10;
    if (std::strlen(s) > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
    }
    char* end = nullptr;
    unsigned long v = std::strtoul(s, &end, base);
    if (end == s) {
        std::exit(1);
    }
    return static_cast<std::uint32_t>(v);
}

static Args parse_args(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        std::string s = argv[i];
        if (s == "-i" && i + 1 < argc) {
            a.input_file = argv[++i];
        }
        else if (s == "-o" && i + 3 < argc) {
            a.has_output = true;
            a.output_file = argv[++i];
            a.out_addr = parse_u32(argv[++i]);
            a.out_size = parse_u32(argv[++i]);
        }
        else {
            std::exit(1);
        }
    }
    if (a.input_file.empty()) {
        std::exit(1);
    }
    return a;
}

static double is_zero(std::uint64_t hits, std::uint64_t acc) {
    if (acc == 0) return 0.0;
    return (double)hits * 100.0 / (double)acc;
}

static void print_LRU(const CacheStats& st) {
    bool no_total = (st.total_access == 0);
    bool no_i = (st.instr_access == 0);
    bool no_d = (st.data_access == 0);

    double total_rate = is_zero(st.total_hit, st.total_access);
    double instr_rate = is_zero(st.instr_hit, st.instr_access);
    double data_rate = is_zero(st.data_hit, st.data_access);

    std::printf("| LRU         |");

    if (no_total)
        std::printf("%9s |", "nan%");

    else
        std::printf(" %3.4f%% |", total_rate);

    if (no_i)
        std::printf("%15s |", "nan%");
    else
        std::printf("       %3.4f%% |", instr_rate);

    if (no_d)
        std::printf("%14s |", "nan%");
    else
        std::printf("      %3.4f%% |", data_rate);

    std::printf(" %12d | %12d | %12d | %12d |\n",
        (int)st.instr_access,
        (int)st.instr_hit,
        (int)st.data_access,
        (int)st.data_hit);
}

static void print_bpLRU(const CacheStats& st) {
    bool no_total = (st.total_access == 0);
    bool no_i = (st.instr_access == 0);
    bool no_d = (st.data_access == 0);

    double total_rate = is_zero(st.total_hit, st.total_access);
    double instr_rate = is_zero(st.instr_hit, st.instr_access);
    double data_rate = is_zero(st.data_hit, st.data_access);

    std::printf("| bpLRU       |");

    if (no_total)
        std::printf("%9s |", "nan%");

    else
        std::printf(" %3.4f%% |", total_rate);

    if (no_i)
        std::printf("%15s |", "nan%");
    else
        std::printf("       %3.4f%% |", instr_rate);

    if (no_d)
        std::printf("%14s |", "nan%");
    else
        std::printf("      %3.4f%% |", data_rate);

    std::printf(" %12d | %12d | %12d | %12d | тест: %12d ",
        (int)st.instr_access,
        (int)st.instr_hit,
        (int)st.data_access,
        (int)st.data_hit,
        (int)st.evictions);
}

static void print_table(const CacheStats& lru, const CacheStats& bplru) {
    std::printf("| replacement | hit_rate | instr_hit_rate | data_hit_rate | instr_access |  instr_hit   | data_access  |   data_hit   |\n");
    std::printf("| :---------- | :------: | -------------: | ------------: | -----------: | -----------: | -----------: | -----------: |\n");

    print_LRU(lru);
    print_bpLRU(bplru);
}

int main(int argc, char** argv) {
    try {
        Args args = parse_args(argc, argv);

        CPU    cpu_lru;
        Memory mem_lru;
        load_state(args.input_file, cpu_lru, mem_lru);

        Cache cache_lru(mem_lru, Policy::LRU);
        CpuResult res_lru = cpu_run(cpu_lru, cache_lru);

        CPU    cpu_bplru;
        Memory mem_bplru;
        load_state(args.input_file, cpu_bplru, mem_bplru);

        Cache cache_bplru(mem_bplru, Policy::BPLRU);
        CpuResult res_bplru = cpu_run(cpu_bplru, cache_bplru);

        (void)res_lru;
        (void)res_bplru;


        print_table(cache_lru.stats(), cache_bplru.stats());

        if (args.has_output) {
            cache_lru.flush();
            save_state(args.output_file, cpu_lru, mem_lru,
                args.out_addr, args.out_size);
        }

        return 0;
    }
    catch (...) {
        return 1;
    }
}
