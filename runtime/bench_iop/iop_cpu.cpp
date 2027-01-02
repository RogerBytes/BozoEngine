// SPDX-License-Identifier: MIT
// The bench's IOP processor: the R3000A's instruction set and exceptions as the MIPS R3000 manual and the PlayStation
// hardware notes ("psx-spx") document them. Load and branch delay slots are kept (the IOP's code depends on them).
#include "iop_cpu.h"

namespace bozo::bench_iop
{
    void Cpu::reset()
    {
        for (uint32_t &r : gpr)
            r = 0;
        hi = lo = 0;
        for (uint32_t &r : cop0)
            r = 0;
        cop0[kSr] = 0x00400000u;  // BEV: exception vectors in the ROM
        cop0[kPrid] = 0x0000001Fu; // the IOP's processor id (an R3000A)
        pc = 0xBFC00000u;          // the reset vector
        nextPc_ = pc + 4;
        cycle = 0;
        loadReg_ = pendingReg_ = 0;
        inDelaySlot_ = branchTaken_ = false;
    }

    void Cpu::setReg(uint32_t r, uint32_t value)
    {
        if (r)
            gpr[r] = value;
        // an instruction's own write wins over a load still pending on the same register
        if (pendingReg_ == r)
            pendingReg_ = 0;
    }

    uint32_t Cpu::load32(uint32_t address) { return rd32(physical(address)); }

    void Cpu::branchTo(uint32_t target)
    {
        nextPc_ = target;
        branchTaken_ = true;
    }

    void Cpu::raise(Exception code, uint32_t badAddress)
    {
        // Cause: the code, BD when the faulting instruction is a delay slot (EPC then the branch)
        uint32_t cause = cop0[kCause] & ~0x8000007Cu;
        cause |= static_cast<uint32_t>(code) << 2;
        uint32_t epc = currentPc_;
        if (inDelaySlot_)
        {
            cause |= 0x80000000u;
            epc -= 4;
        }
        cop0[kCause] = cause;
        cop0[kEpc] = epc;
        // an exception the IOP's kernel does not expect in normal running (not an interrupt or a system call): the
        // first ones logged with where they happened
        if (code != kInterrupt && code != kSyscall && faultLog && faultsLogged_ < 8)
        {
            ++faultsLogged_;
            std::fprintf(faultLog, "[bench-iop] exception %u at pc 0x%08x (bad address 0x%08x, cycle %llu, ra 0x%08x)\n",
                         static_cast<unsigned>(code), currentPc_, badAddress, static_cast<unsigned long long>(cycle), gpr[31]);
        }
        if (code == kAddressLoad || code == kAddressStore)
            cop0[kBadVaddr] = badAddress;
        // SR: the interrupt-enable/mode stack pushed (KUc/IEc -> KUp/IEp -> KUo/IEo), current kernel, disabled
        const uint32_t sr = cop0[kSr];
        cop0[kSr] = (sr & ~0x3Fu) | ((sr << 2) & 0x3Cu);
        pc = (sr & 0x00400000u) ? 0xBFC00180u : 0x80000080u;
        nextPc_ = pc + 4;
        branchTaken_ = false;
    }

    uint32_t Cpu::step()
    {
        ++steps;
        // an interrupt taken between instructions: Cause.IP2 from the interrupt controller, enabled by SR.IEc and IM2
        if (bus_.irqLine())
            cop0[kCause] |= 0x400u;
        else
            cop0[kCause] &= ~0x400u;
        const bool blockEnd = atBlockEnd_;
        atBlockEnd_ = false;
        if ((cop0[kSr] & 1u) && (cop0[kSr] & cop0[kCause] & 0x700u) && (!blockInterrupts_ || blockEnd))
        {
            // the instruction not yet run may be a branch's delay slot: EPC is then the branch (BD set), which the
            // return runs again, or the delay slot would run with the branch's target lost
            currentPc_ = pc;
            inDelaySlot_ = branchTaken_;
            ++interruptsTaken;
            raise(kInterrupt);
            // the load in flight completes
            if (loadReg_)
                gpr[loadReg_] = loadValue_;
            loadReg_ = 0;
            cycle += 1;
            atBlockEnd_ = true; // the handler's code starts a block
            branchInFlight_ = false;
            return 1;
        }
        currentPc_ = pc;
        if (pc & 3u)
        {
            raise(kAddressLoad, pc);
            cycle += 1;
            return 1;
        }
        const uint32_t op = load32(pc);
        pc = nextPc_;
        nextPc_ += 4;
        // the load issued by the instruction before lands now, after this one has read its registers
        pendingReg_ = loadReg_;
        pendingValue_ = loadValue_;
        loadReg_ = 0;
        const bool wasDelaySlot = branchTaken_;
        inDelaySlot_ = wasDelaySlot;
        branchTaken_ = false;
        const uint32_t pcBefore = pc;
        execute(op);
        if (pendingReg_)
            gpr[pendingReg_] = pendingValue_;
        pendingReg_ = 0;
        gpr[0] = 0;
        cycle += 1 + extraCycles_;
        extraCycles_ = 0;
        if (blockInterrupts_ || trackBlocks)
        {
            // a block ends after the delay slot of any branch or jump (taken or not), and at an exception
            const uint32_t major = op >> 26, funct = op & 0x3Fu;
            const bool isBranch = (major >= 1 && major <= 7) || (major == 0 && (funct == 8 || funct == 9)) ||
                                  ((major & 0x3Cu) == 0x10 && ((op >> 21) & 0x1Fu) == 8);
            if (pc != pcBefore) // an exception taken by the instruction (syscall, break, a fault)
            {
                atBlockEnd_ = true;
                branchInFlight_ = false;
            }
            else if (branchInFlight_)
            {
                branchInFlight_ = false;
                atBlockEnd_ = true;
            }
            else if (isBranch)
                branchInFlight_ = true;
        }
        return 1;
    }

    uint64_t Cpu::run(uint64_t cycles)
    {
        const uint64_t start = cycle;
        while (cycle - start < cycles)
            step();
        return cycle - start;
    }

    void Cpu::execute(uint32_t op)
    {
        const uint32_t rs = (op >> 21) & 31u, rt = (op >> 16) & 31u, rd = (op >> 11) & 31u, sa = (op >> 6) & 31u;
        const uint32_t imm = op & 0xFFFFu;
        const uint32_t simm = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(imm)));
        const uint32_t s = gpr[rs], t = gpr[rt];
        const auto load = [&](uint32_t r, uint32_t value) {
            // a load into the register another load is still filling cancels that one
            if (pendingReg_ == r)
                pendingReg_ = 0;
            loadReg_ = r;
            loadValue_ = value;
        };
        switch (op >> 26)
        {
        case 0x00: // SPECIAL
            switch (op & 63u)
            {
            case 0x00: setReg(rd, t << sa); break;                                                // SLL
            case 0x02: setReg(rd, t >> sa); break;                                                // SRL
            case 0x03: setReg(rd, static_cast<uint32_t>(static_cast<int32_t>(t) >> sa)); break;   // SRA
            case 0x04: setReg(rd, t << (s & 31u)); break;                                         // SLLV
            case 0x06: setReg(rd, t >> (s & 31u)); break;                                         // SRLV
            case 0x07: setReg(rd, static_cast<uint32_t>(static_cast<int32_t>(t) >> (s & 31u))); break; // SRAV
            case 0x08: branchTo(s); break;                                                        // JR
            case 0x09: setReg(rd, nextPc_); branchTo(s); break;                                   // JALR
            case 0x0C: raise(kSyscall); break;                                                    // SYSCALL
            case 0x0D: raise(kBreak); break;                                                      // BREAK
            case 0x10: setReg(rd, hi); break;                                                     // MFHI
            case 0x11: hi = s; break;                                                             // MTHI
            case 0x12: setReg(rd, lo); break;                                                     // MFLO
            case 0x13: lo = s; break;                                                             // MTLO
            case 0x18:                                                                            // MULT
            {
                if (mulDivCycles_)
                    extraCycles_ = 7;
                const int64_t r = static_cast<int64_t>(static_cast<int32_t>(s)) * static_cast<int32_t>(t);
                lo = static_cast<uint32_t>(r);
                hi = static_cast<uint32_t>(static_cast<uint64_t>(r) >> 32);
                break;
            }
            case 0x19:                                                                            // MULTU
            {
                if (mulDivCycles_)
                    extraCycles_ = 7;
                const uint64_t r = static_cast<uint64_t>(s) * t;
                lo = static_cast<uint32_t>(r);
                hi = static_cast<uint32_t>(r >> 32);
                break;
            }
            case 0x1A:                                                                            // DIV
            {
                if (mulDivCycles_)
                    extraCycles_ = 40;
                const int32_t n = static_cast<int32_t>(s), d = static_cast<int32_t>(t);
                if (d == 0)
                {
                    hi = s;
                    lo = n >= 0 ? 0xFFFFFFFFu : 1u;
                }
                else if (n == INT32_MIN && d == -1)
                {
                    hi = 0;
                    lo = 0x80000000u;
                }
                else
                {
                    lo = static_cast<uint32_t>(n / d);
                    hi = static_cast<uint32_t>(n % d);
                }
                break;
            }
            case 0x1B:                                                                            // DIVU
                if (mulDivCycles_)
                    extraCycles_ = 40;
                if (t == 0)
                {
                    hi = s;
                    lo = 0xFFFFFFFFu;
                }
                else
                {
                    lo = s / t;
                    hi = s % t;
                }
                break;
            case 0x20:                                                                            // ADD
            {
                const uint32_t r = s + t;
                if (((s ^ r) & (t ^ r)) & 0x80000000u)
                    raise(kOverflow);
                else
                    setReg(rd, r);
                break;
            }
            case 0x21: setReg(rd, s + t); break;                                                  // ADDU
            case 0x22:                                                                            // SUB
            {
                const uint32_t r = s - t;
                if (((s ^ t) & (s ^ r)) & 0x80000000u)
                    raise(kOverflow);
                else
                    setReg(rd, r);
                break;
            }
            case 0x23: setReg(rd, s - t); break;                                                  // SUBU
            case 0x24: setReg(rd, s & t); break;                                                  // AND
            case 0x25: setReg(rd, s | t); break;                                                  // OR
            case 0x26: setReg(rd, s ^ t); break;                                                  // XOR
            case 0x27: setReg(rd, ~(s | t)); break;                                               // NOR
            case 0x2A: setReg(rd, static_cast<int32_t>(s) < static_cast<int32_t>(t) ? 1u : 0u); break; // SLT
            case 0x2B: setReg(rd, s < t ? 1u : 0u); break;                                        // SLTU
            default: raise(kReserved); break;
            }
            break;
        case 0x01: // REGIMM: BLTZ, BGEZ, BLTZAL, BGEZAL (bit 16: >= 0; bits 20-17 = 1000: and link)
        {
            const bool ge = (rt & 1u) != 0;
            const bool link = (rt & 0x1Eu) == 0x10u;
            const bool taken = ge ? static_cast<int32_t>(s) >= 0 : static_cast<int32_t>(s) < 0;
            if (link)
                setReg(31, nextPc_);
            if (taken)
                branchTo(pc + (simm << 2));
            break;
        }
        case 0x02: branchTo((pc & 0xF0000000u) | ((op & 0x03FFFFFFu) << 2)); break;                  // J
        case 0x03: setReg(31, nextPc_); branchTo((pc & 0xF0000000u) | ((op & 0x03FFFFFFu) << 2)); break; // JAL
        case 0x04: if (s == t) branchTo(pc + (simm << 2)); break;                                   // BEQ
        case 0x05: if (s != t) branchTo(pc + (simm << 2)); break;                                   // BNE
        case 0x06: if (static_cast<int32_t>(s) <= 0) branchTo(pc + (simm << 2)); break;             // BLEZ
        case 0x07: if (static_cast<int32_t>(s) > 0) branchTo(pc + (simm << 2)); break;              // BGTZ
        case 0x08:                                                                                  // ADDI
        {
            const uint32_t r = s + simm;
            if (((s ^ r) & (simm ^ r)) & 0x80000000u)
                raise(kOverflow);
            else
                setReg(rt, r);
            break;
        }
        case 0x09: setReg(rt, s + simm); break;                                                     // ADDIU
        case 0x0A: setReg(rt, static_cast<int32_t>(s) < static_cast<int32_t>(simm) ? 1u : 0u); break; // SLTI
        case 0x0B: setReg(rt, s < simm ? 1u : 0u); break;                                           // SLTIU
        case 0x0C: setReg(rt, s & imm); break;                                                      // ANDI
        case 0x0D: setReg(rt, s | imm); break;                                                      // ORI
        case 0x0E: setReg(rt, s ^ imm); break;                                                      // XORI
        case 0x0F: setReg(rt, imm << 16); break;                                                    // LUI
        case 0x10: // COP0
            switch (rs)
            {
            case 0x00: load(rt, cop0[rd]); break; // MFC0 (a load delay as the other moves from a coprocessor)
            case 0x04: cop0[rd] = t; break;      // MTC0
            case 0x10:
                if ((op & 63u) == 0x10) // RFE: the mode stack popped
                {
                    const uint32_t sr = cop0[kSr];
                    cop0[kSr] = (sr & ~0xFu) | ((sr >> 2) & 0xFu);
                }
                else
                    raise(kReserved);
                break;
            default: raise(kReserved); break;
            }
            break;
        case 0x11: case 0x13: raise(kCopUnusable); break; // COP1, COP3: none on the IOP
        case 0x12: break;                                 // COP2 (the PlayStation's GTE): unused by the IOP's code
        case 0x20:                                        // LB
        {
            const uint32_t a = s + simm;
            load(rt, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(rd8(physical(a))))));
            break;
        }
        case 0x21:                                        // LH
        {
            const uint32_t a = s + simm;
            if (a & 1u) { raise(kAddressLoad, a); break; }
            load(rt, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(rd16(physical(a))))));
            break;
        }
        case 0x22:                                        // LWL
        {
            const uint32_t a = s + simm;
            const uint32_t word = load32(a & ~3u);
            // the register as the pending load leaves it (LWL/LWR merge with a load in flight on the same register)
            const uint32_t cur = pendingReg_ == rt ? pendingValue_ : t;
            const uint32_t shift = (a & 3u) * 8u;
            const uint32_t keep = shift == 24 ? 0u : (0x00FFFFFFu >> shift);
            load(rt, (cur & keep) | (word << (24u - shift)));
            break;
        }
        case 0x23:                                        // LW
        {
            const uint32_t a = s + simm;
            if (a & 3u) { raise(kAddressLoad, a); break; }
            load(rt, load32(a));
            break;
        }
        case 0x24:                                        // LBU
            load(rt, rd8(physical(s + simm)));
            break;
        case 0x25:                                        // LHU
        {
            const uint32_t a = s + simm;
            if (a & 1u) { raise(kAddressLoad, a); break; }
            load(rt, rd16(physical(a)));
            break;
        }
        case 0x26:                                        // LWR
        {
            const uint32_t a = s + simm;
            const uint32_t word = load32(a & ~3u);
            const uint32_t cur = pendingReg_ == rt ? pendingValue_ : t;
            const uint32_t shift = (a & 3u) * 8u;
            const uint32_t keep = shift == 0 ? 0u : (0xFFFFFFFFu << (32u - shift));
            load(rt, (cur & keep) | (word >> shift));
            break;
        }
        case 0x28:                                        // SB
            if (!isolated())
                wr8(physical(s + simm), static_cast<uint8_t>(t));
            break;
        case 0x29:                                        // SH
        {
            const uint32_t a = s + simm;
            if (a & 1u) { raise(kAddressStore, a); break; }
            if (!isolated())
                wr16(physical(a), static_cast<uint16_t>(t));
            break;
        }
        case 0x2A:                                        // SWL
        {
            const uint32_t a = s + simm;
            if (isolated())
                break;
            const uint32_t word = load32(a & ~3u);
            const uint32_t shift = (a & 3u) * 8u;
            const uint32_t keep = shift == 24 ? 0u : (0xFFFFFF00u << shift);
            wr32(physical(a & ~3u), (word & keep) | (t >> (24u - shift)));
            break;
        }
        case 0x2B:                                        // SW
        {
            const uint32_t a = s + simm;
            if (a & 3u) { raise(kAddressStore, a); break; }
            if (!isolated())
                wr32(physical(a), t);
            break;
        }
        case 0x2E:                                        // SWR
        {
            const uint32_t a = s + simm;
            if (isolated())
                break;
            const uint32_t word = load32(a & ~3u);
            const uint32_t shift = (a & 3u) * 8u;
            const uint32_t keep = shift == 0 ? 0u : (0xFFFFFFFFu >> (32u - shift));
            wr32(physical(a & ~3u), (word & keep) | (t << shift));
            break;
        }
        case 0x30: case 0x31: case 0x33: raise(kCopUnusable); break; // LWC0-3 (none used)
        case 0x32: break;                                             // LWC2 (GTE): unused
        case 0x38: case 0x39: case 0x3B: raise(kCopUnusable); break; // SWC0-3
        case 0x3A: break;                                             // SWC2: unused
        default: raise(kReserved); break;
        }
    }
}
