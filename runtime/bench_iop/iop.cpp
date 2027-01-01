// SPDX-License-Identifier: MIT
// The bench's IOP: see iop.h. The EE side's behaviour is the PS2's as the public notes describe it: the SIF registers
// (0x1000f200 MSCOM, f210 SMCOM, f220 MSFLG set by the EE, f230 SMFLG cleared by the EE, f240 control), the EE
// kernel's own SIF registers (0x80000000 + n), and the EE's SIF0 channel in destination chain mode (each tag: the
// quadword count, the id, the interrupt bit, then the EE address).
#include "iop.h"

#include <algorithm>
#include <x86intrin.h>
#include <cstdlib>

namespace bozo::bench_iop
{
    namespace
    {
        constexpr uint32_t kIntI = 0x02, kIntO = 0x04, kErt = 0x40; // sceSifSetDma's attributes
    }

    Iop::Iop(const std::vector<uint8_t> &bios, EeSide ee)
        : bus_(std::make_unique<MemoryBus>()), devices_(*bus_), cpu_(*bus_), ee_(std::move(ee))
    {
        devices_.clock = &cpu_.cycle;
        std::copy(bios.begin(), bios.begin() + std::min<size_t>(bios.size(), bus_->rom.size()), bus_->rom.begin());
        devices_.dma.eeReceive = [this](uint32_t lo, uint32_t hi, std::vector<uint32_t> data) {
            receive(lo, hi, std::move(data));
        };
        devices_.dma.eeSif0Ready = [this] { return eeSif0Armed_; };
        // the EE's kernel has brought the SIF up before the IOP's boot reads it (SIF_STAT_SIFINIT)
        devices_.msflg = 0x10000u;
        if (const char *e = std::getenv("PS2X_BENCH_IOP_SIFLOG"))
        {
            sifLog = stderr;
            sifLogData = std::atoi(e) >= 2;
        }
    }

    void Iop::advanceTo(uint64_t eeCycle)
    {
        const uint64_t target = eeCycle / kEeCyclesPerIopCycle;
        // the devices brought along only at their next event (and at each register access: Devices::read/write), as if
        // advanced after every instruction; left at their last event between runs (the EE's side calls catchUp() first)
        if (profile)
        {
            while (cpu_.cycle < target)
            {
                uint64_t t = __rdtsc();
                devices_.sync(cpu_.cycle);
                uint64_t u = __rdtsc();
                ticksIn[0] += u - t;
                const bool skipped = idleSkip && cpu_.skipIdle(std::min(target, devices_.nextDue) - cpu_.cycle);
                t = __rdtsc();
                ticksIn[1] += t - u;
                if (skipped)
                    continue;
                cpu_.step();
                ticksIn[2] += __rdtsc() - t;
            }
            return;
        }
        // (01/01/2027, M2c, B064: this loop 22 % of the port's game thread, the idle loop's check read and decoded the
        // instruction at every step) the idle loop's check tried only where the processor is back at the pc it was at
        // two instructions before (a two-instruction loop: `j .` and its delay slot); the first turn of an idle loop is
        // run as the processor would, the rest counted at once as before
        uint32_t last = ~0u, last2 = ~0u;
        while (cpu_.cycle < target)
        {
            devices_.sync(cpu_.cycle);
            // the idle loop's time up to the next device event or the end of this run, at once
            if (idleSkip && cpu_.pc == last2 && cpu_.skipIdle(std::min(target, devices_.nextDue) - cpu_.cycle))
                continue;
            last2 = last;
            last = cpu_.pc;
            cpu_.step();
        }
    }

    uint32_t Iop::setDma(const Transfer *transfers, uint32_t count)
    {
        catchUp();
        bool eeInterrupt = false;
        for (uint32_t i = 0; i < count; ++i)
        {
            const Transfer &t = transfers[i];
            const uint32_t qwords = (t.bytes + 15u) / 16u;
            std::vector<uint32_t> words(4u + 4u * qwords, 0u);
            // the IOP's tag: its destination, bit 31 (the IOP's interrupt: SIF_DMA_INT_O) and bit 30 (the end of its
            // chain: SIF_DMA_ERT) ending the IOP's channel; the word count; two words the IOP does not read
            words[0] = (t.dest & 0x00FFFFFFu) | ((t.attributes & kIntO) ? 0x80000000u : 0u) |
                       ((t.attributes & kErt) ? 0x40000000u : 0u);
            words[1] = 4u * qwords;
            if (qwords && ee_.read)
                ee_.read(t.source & 0x1FFFFFFFu, words.data() + 4, 16u * qwords);
            if (sifLog && (t.dest & 0x00FFFFFFu) == devices_.smcom && qwords >= 2)
                std::fprintf(sifLog, "[bench-iop] sif EE->IOP cid 0x%08x words %08x %08x %08x %08x %08x (iop cycle %llu)\n",
                             words[6], words[8], words[9], words[10], words[11], words[12],
                             static_cast<unsigned long long>(cpu_.cycle));
            devices_.dma.eeSend(words.data(), words.size());
            eeInterrupt = eeInterrupt || (t.attributes & kIntI);
        }
        // (31/12, A993: DMAC 6 raised 117 times in 30 fields by PCSX2, never here) the EE's SIF1 channel ends its chain
        // once its data is sent: its cause raised then, whatever the tags (the console sets D_STAT's CIS6 at every
        // channel end; the EE User's Manual: a channel's end sets its CIS bit whatever the tag). A masked cause is only pending.
        (void)eeInterrupt;
        if (count && ee_.dmacIrq)
            ee_.dmacIrq(6);
        return ++dmaId_ ? dmaId_ : ++dmaId_;
    }

    int32_t Iop::dmaStat(uint32_t) const
    {
        // the EE's SIF1 DMA is done once the IOP has taken everything from the FIFO
        return devices_.dma.sif1Queued() ? 0 : -1;
    }

    void Iop::setDChain()
    {
        catchUp();
        eeSif0Armed_ = true;
        devices_.dma.eeSif0Resume();
    }

    uint32_t Iop::getReg(uint32_t reg) const
    {
        if (reg & 0x80000000u)
            return softRegs_[reg & 31u];
        switch (reg)
        {
        case 1: return devices_.mscom;
        case 2: return devices_.smcom;
        case 3: return devices_.msflg;
        case 4: return devices_.smflg;
        case 5: return devices_.sifCtrl | 0xF0000102u;
        default: return 0;
        }
    }

    void Iop::setReg(uint32_t reg, uint32_t value)
    {
        catchUp();
        if (reg & 0x80000000u)
        {
            softRegs_[reg & 31u] = value;
            return;
        }
        switch (reg)
        {
        case 1: devices_.mscom = value; break;
        case 3: devices_.msflg |= value; break;  // the EE sets its flags for the IOP
        case 4: devices_.smflg &= ~value; break; // and clears the IOP's it has seen
        case 5:
            if (value & (1u << 18))
                devices_.raise(Devices::kSbus);
            devices_.sifCtrl = (devices_.sifCtrl & ~0x100u) | (value & 0x100u);
            break;
        default:
            if (log)
                std::fprintf(log, "[bench-iop] sceSifSetReg(%u, 0x%x): register not modelled\n", reg, value);
            break;
        }
    }

    void Iop::receive(uint32_t tagLo, uint32_t tagHi, std::vector<uint32_t> data)
    {
        const uint32_t qwords = tagLo & 0xFFFFu, id = (tagLo >> 28) & 7u;
        data.resize(4u * qwords, 0u);
        // (bench) the commands' packets (their id's bit 31 set: the SIF's system commands, RPC calls and answers);
        // the plain data packets too with PS2X_BENCH_IOP_SIFLOG=2 (nine lines in ten, read by no comparison)
        if (sifLog && data.size() >= 4 && (sifLogData || (data[2] & 0x80000000u)))
        {
            // one write a line (the log may be a pipe, each write a system call)
            char line[256];
            int n = std::snprintf(line, sizeof line, "[bench-iop] sif IOP->EE cid 0x%08x to 0x%08x words", data[2], tagHi);
            for (size_t i = 4; i < data.size() && i < 10; ++i)
                n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %08x", data[i]);
            std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " (iop cycle %llu)\n", static_cast<unsigned long long>(cpu_.cycle));
            std::fputs(line, sifLog);
        }
        // (bench, 30/12: the IOP's answers compared word by word) every packet into EE RAM, its first words
        if (sifLog && qwords)
        {
            char line[160];
            int n = std::snprintf(line, sizeof line, "[bench-iop] sif0 to 0x%08x size %u words", tagHi & 0x1FFFFFFu, 16u * qwords);
            for (size_t i = 0; i < 4 && i < data.size(); ++i)
                n += std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " %08x", data[i]);
            std::snprintf(line + n, sizeof line - static_cast<size_t>(n), " (iop cycle %llu)\n",
                          static_cast<unsigned long long>(cpu_.cycle));
            std::fputs(line, sifLog);
        }
        if (qwords && ee_.write)
            ee_.write(tagHi & 0x1FFFFFFFu, data.data(), 16u * qwords);
        // the tag's interrupt bit (the EE's kernel arms the channel with TIE) or an end tag ends the EE's channel
        if ((tagLo & 0x80000000u) || id == 7u)
        {
            eeSif0Armed_ = false;
            if (ee_.dmacIrq)
                ee_.dmacIrq(5);
        }
    }
}
