#include "cpu.hpp"
#include "cache.hpp"
#include <cstdint>
#include <limits>

namespace {

    std::int32_t sign_extend(std::int32_t value, unsigned bits) {
        unsigned shift = 32u - bits;
        return (value << shift) >> shift;
    }

    std::int32_t imm_i(std::uint32_t inst) {
        return sign_extend(static_cast<std::int32_t>(inst) >> 20, 12);
    }

    std::int32_t imm_s(std::uint32_t inst) {
        std::uint32_t lo = (inst >> 7) & 0x1Fu;
        std::uint32_t hi = (inst >> 25) & 0x7Fu;
        std::uint32_t raw = (hi << 5) | lo;
        return sign_extend(static_cast<std::int32_t>(raw), 12);
    }

    std::int32_t imm_b(std::uint32_t inst) {
        std::uint32_t bit11 = (inst >> 7) & 0x1u;
        std::uint32_t bits4_1 = (inst >> 8) & 0xFu;
        std::uint32_t bits10_5 = (inst >> 25) & 0x3Fu;
        std::uint32_t bit12 = (inst >> 31) & 0x1u;

        std::uint32_t raw =
            (bit12 << 12) |
            (bit11 << 11) |
            (bits10_5 << 5) |
            (bits4_1 << 1);

        return sign_extend(static_cast<std::int32_t>(raw), 13);
    }

    std::int32_t imm_u(std::uint32_t inst) {
        return static_cast<std::int32_t>(inst & 0xFFFFF000u);
    }

    std::int32_t imm_j(std::uint32_t inst) {
        std::uint32_t bits19_12 = (inst >> 12) & 0xFFu;
        std::uint32_t bit11 = (inst >> 20) & 0x1u;
        std::uint32_t bits10_1 = (inst >> 21) & 0x3FFu;
        std::uint32_t bit20 = (inst >> 31) & 0x1u;

        std::uint32_t raw =
            (bit20 << 20) |
            (bits19_12 << 12) |
            (bit11 << 11) |
            (bits10_1 << 1);

        return sign_extend(static_cast<std::int32_t>(raw), 21);
    }

}

CpuResult cpu_run(CPU& cpu, Cache& cache, std::uint32_t max_instructions) {
    CpuResult result{};
    std::uint32_t initial_ra = cpu.ra();

    while (true) {
        if (max_instructions != 0 && result.instr_count >= max_instructions) {
            break;
        }

        std::uint32_t pc = cpu.get_pc();
        std::uint32_t inst = cache.load32(pc, true);
        std::uint32_t next_pc = pc + 4;

        std::uint32_t opcode = inst & 0x7Fu;
        std::uint32_t rd = (inst >> 7) & 0x1Fu;
        std::uint32_t funct3 = (inst >> 12) & 0x7u;
        std::uint32_t rs1 = (inst >> 15) & 0x1Fu;
        std::uint32_t rs2 = (inst >> 20) & 0x1Fu;
        std::uint32_t funct7 = (inst >> 25) & 0x7Fu;

        bool branch_taken = false;
        bool stop_now = false;
        bool jumped_to_initial_ra = false;

        switch (opcode) {

        case 0x33: {
            std::uint32_t v1 = cpu.read_reg(rs1);
            std::uint32_t v2 = cpu.read_reg(rs2);
            std::uint32_t res = 0;

            if (funct7 == 0x00 || funct7 == 0x20) {
                switch (funct3) {
                case 0x0:
                    if ((inst >> 30) & 0x1u) {
                        res = static_cast<std::uint32_t>(
                            static_cast<std::int32_t>(v1) - static_cast<std::int32_t>(v2));
                    }
                    else {
                        res = v1 + v2;
                    }
                    break;
                case 0x1:
                    res = v1 << (v2 & 0x1Fu);
                    break;
                case 0x2:
                    res = static_cast<std::int32_t>(v1) < static_cast<std::int32_t>(v2);
                    break;
                case 0x3:
                    res = v1 < v2;
                    break;
                case 0x4:
                    res = v1 ^ v2;
                    break;
                case 0x5:
                    if ((inst >> 30) & 0x1u) {
                        res = static_cast<std::uint32_t>(
                            static_cast<std::int32_t>(v1) >> (v2 & 0x1Fu));
                    }
                    else {
                        res = v1 >> (v2 & 0x1Fu);
                    }
                    break;
                case 0x6:
                    res = v1 | v2;
                    break;
                case 0x7:
                    res = v1 & v2;
                    break;
                default:
                    stop_now = true;
                    break;
                }
            }
            else if (funct7 == 0x01) {
                std::int32_t  s1 = static_cast<std::int32_t>(v1);
                std::int32_t  s2 = static_cast<std::int32_t>(v2);
                std::uint32_t u1 = v1;
                std::uint32_t u2 = v2;

                switch (funct3) {
                case 0x0: {
                    std::int64_t prod =
                        static_cast<std::int64_t>(s1) * static_cast<std::int64_t>(s2);
                    res = static_cast<std::uint32_t>(prod & 0xFFFFFFFFu);
                    break;
                }
                case 0x1: {
                    std::int64_t prod =
                        static_cast<std::int64_t>(s1) * static_cast<std::int64_t>(s2);
                    res =
                        static_cast<std::uint32_t>((prod >> 32) & 0xFFFFFFFFu);
                    break;
                }
                case 0x2: {
                    std::int64_t prod =
                        static_cast<std::int64_t>(s1) *
                        static_cast<std::int64_t>(static_cast<std::uint64_t>(u2));
                    res =
                        static_cast<std::uint32_t>((prod >> 32) & 0xFFFFFFFFu);
                    break;
                }
                case 0x3: {
                    std::uint64_t prod =
                        static_cast<std::uint64_t>(u1) *
                        static_cast<std::uint64_t>(u2);
                    res =
                        static_cast<std::uint32_t>((prod >> 32) & 0xFFFFFFFFu);
                    break;
                }
                case 0x4: {
                    if (s2 == 0) {
                        res = 0xFFFFFFFFu;
                    }
                    else if (s1 == std::numeric_limits<std::int32_t>::min() && s2 == -1) {
                        res = static_cast<std::uint32_t>(
                            std::numeric_limits<std::int32_t>::min());
                    }
                    else {
                        res = static_cast<std::uint32_t>(s1 / s2);
                    }
                    break;
                }
                case 0x5: {
                    if (u2 == 0) {
                        res = 0xFFFFFFFFu;
                    }
                    else {
                        res = u1 / u2;
                    }
                    break;
                }
                case 0x6: {
                    if (s2 == 0) {
                        res = static_cast<std::uint32_t>(s1);
                    }
                    else if (s1 == std::numeric_limits<std::int32_t>::min() && s2 == -1) {
                        res = 0;
                    }
                    else {
                        res = static_cast<std::uint32_t>(s1 % s2);
                    }
                    break;
                }
                case 0x7: {
                    if (u2 == 0) {
                        res = u1;
                    }
                    else {
                        res = u1 % u2;
                    }
                    break;
                }
                default:
                    stop_now = true;
                    break;
                }
            }
            else {
                stop_now = true;
            }

            if (!stop_now) cpu.write_reg(rd, res);
            break;
        }

        case 0x13: {
            std::uint32_t v1 = cpu.read_reg(rs1);
            std::int32_t imm = imm_i(inst);
            std::uint32_t res = 0;

            switch (funct3) {
            case 0x0:
                res = v1 + static_cast<std::uint32_t>(imm);
                break;
            case 0x2:
                res = static_cast<std::int32_t>(v1) < imm;
                break;
            case 0x3:
                res = v1 < static_cast<std::uint32_t>(imm);
                break;
            case 0x4:
                res = v1 ^ static_cast<std::uint32_t>(imm);
                break;
            case 0x6:
                res = v1 | static_cast<std::uint32_t>(imm);
                break;
            case 0x7:
                res = v1 & static_cast<std::uint32_t>(imm);
                break;
            case 0x1: {
                std::uint32_t shamt = (inst >> 20) & 0x1Fu;
                res = v1 << shamt;
                break;
            }
            case 0x5: {
                std::uint32_t shamt = (inst >> 20) & 0x1Fu;
                if ((inst >> 30) & 0x1u) {
                    res = static_cast<std::uint32_t>(
                        static_cast<std::int32_t>(v1) >> shamt);
                }
                else {
                    res = v1 >> shamt;
                }
                break;
            }
            default:
                stop_now = true;
                break;
            }

            if (!stop_now) cpu.write_reg(rd, res);
            break;
        }

        case 0x03: {
            std::uint32_t base = cpu.read_reg(rs1);
            std::int32_t imm = imm_i(inst);
            std::uint32_t addr = base + static_cast<std::uint32_t>(imm);
            std::uint32_t res = 0;

            switch (funct3) {
            case 0x0: {
                std::uint8_t b = cache.load8(addr, false);
                res = static_cast<std::uint32_t>(sign_extend(static_cast<std::int8_t>(b), 8));
                break;
            }
            case 0x1: {
                std::uint16_t h = cache.load16(addr, false);
                res = static_cast<std::uint32_t>(
                    sign_extend(static_cast<std::int16_t>(h), 16));
                break;
            }
            case 0x2:
                res = cache.load32(addr, false);
                break;
            case 0x4: {
                std::uint8_t b = cache.load8(addr, false);
                res = b;
                break;
            }
            case 0x5: {
                std::uint16_t h = cache.load16(addr, false);
                res = h;
                break;
            }
            default:
                stop_now = true;
                break;
            }

            if (!stop_now) cpu.write_reg(rd, res);
            break;
        }

        case 0x23: {
            std::uint32_t base = cpu.read_reg(rs1);
            std::int32_t imm = imm_s(inst);
            std::uint32_t addr = base + static_cast<std::uint32_t>(imm);
            std::uint32_t v2 = cpu.read_reg(rs2);

            switch (funct3) {
            case 0x0:
                cache.store8(addr, static_cast<std::uint8_t>(v2 & 0xFFu));
                break;
            case 0x1:
                cache.store16(
                    addr,
                    static_cast<std::uint16_t>(v2 & 0xFFFFu));
                break;
            case 0x2:
                cache.store32(addr, v2);
                break;
            default:
                stop_now = true;
                break;
            }
            break;
        }

        case 0x63: {
            std::uint32_t v1 = cpu.read_reg(rs1);
            std::uint32_t v2 = cpu.read_reg(rs2);
            std::int32_t off = imm_b(inst);

            switch (funct3) {
            case 0x0:
                branch_taken = (v1 == v2);
                break;
            case 0x1:
                branch_taken = (v1 != v2);
                break;
            case 0x4:
                branch_taken =
                    (static_cast<std::int32_t>(v1) < static_cast<std::int32_t>(v2));
                break;
            case 0x5:
                branch_taken =
                    (static_cast<std::int32_t>(v1) >= static_cast<std::int32_t>(v2));
                break;
            case 0x6:
                branch_taken = (v1 < v2);
                break;
            case 0x7:
                branch_taken = (v1 >= v2);
                break;
            default:
                stop_now = true;
                break;
            }

            if (branch_taken) {
                std::uint32_t target = pc + static_cast<std::uint32_t>(off);
                next_pc = target;
                if (target == initial_ra) jumped_to_initial_ra = true;
            }
            break;
        }

        case 0x37: {
            std::int32_t imm = imm_u(inst);
            cpu.write_reg(rd, static_cast<std::uint32_t>(imm));
            break;
        }

        case 0x17: {
            std::int32_t imm = imm_u(inst);
            cpu.write_reg(rd, pc + static_cast<std::uint32_t>(imm));
            break;
        }

        case 0x6F: {
            std::int32_t off = imm_j(inst);
            std::uint32_t ret = pc + 4;
            std::uint32_t target = pc + static_cast<std::uint32_t>(off);
            cpu.write_reg(rd, ret);
            next_pc = target;
            if (target == initial_ra) jumped_to_initial_ra = true;
            break;
        }

        case 0x67: {
            std::int32_t off = imm_i(inst);
            std::uint32_t base = cpu.read_reg(rs1);
            std::uint32_t target =
                (base + static_cast<std::uint32_t>(off)) & ~1u;
            std::uint32_t ret = pc + 4;
            cpu.write_reg(rd, ret);
            next_pc = target;
            if (target == initial_ra) jumped_to_initial_ra = true;
            break;
        }

        case 0x0F:
            break;

        case 0x73:
            stop_now = true;
            break;

        default:
            stop_now = true;
            break;
        }

        cpu.x[0] = 0;

        if (stop_now) {
            result.instr_count++;
            break;
        }

        cpu.set_pc(next_pc);
        result.instr_count++;

        if (jumped_to_initial_ra) {
            break;
        }
    }

    return result;
}
