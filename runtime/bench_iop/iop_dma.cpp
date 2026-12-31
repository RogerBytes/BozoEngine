// SPDX-License-Identifier: MIT
// The bench's IOP DMA controller: see iop_dma.h.
#include "iop_dma.h"
#include <algorithm>

namespace bozo::bench_iop
{
    Dma::Dma(MemoryBus &bus, std::function<void()> raiseIrq) : bus_(bus), raiseIrq_(std::move(raiseIrq)) {}

    int Dma::channelAt(uint32_t a)
    {
        if (a >= 0x1f801080u && a < 0x1f8010f0u)
            return static_cast<int>((a - 0x1f801080u) >> 4);
        if (a >= 0x1f801500u && a < 0x1f801570u)
            return 7 + static_cast<int>((a - 0x1f801500u) >> 4);
        return -1;
    }

    bool Dma::read(uint32_t a, uint32_t &v) const
    {
        switch (a)
        {
        case 0x1f8010f0: v = dpcr_; return true;
        case 0x1f8010f4: v = dicr_; return true;
        case 0x1f801570: v = dpcr2_; return true;
        case 0x1f801574: v = dicr2_; return true;
        default: break;
        }
        const int n = channelAt(a);
        if (n < 0)
            return false;
        const Channel &c = ch_[static_cast<size_t>(n)];
        switch (a & 0xFu)
        {
        case 0x0: v = c.madr; break;
        case 0x4: v = c.bcr; break;
        case 0x8: v = c.chcr; break;
        default: v = c.tadr; break;
        }
        return true;
    }

    bool Dma::read(uint32_t a, uint32_t bytes, uint32_t &v) const
    {
        uint32_t word = 0;
        if (!read(a & ~3u, word))
            return false;
        v = bytes >= 4 ? word : word >> (8u * (a & 3u));
        return true;
    }

    bool Dma::write(uint32_t a, uint32_t bytes, uint32_t v)
    {
        if (bytes >= 4)
            return write(a, v);
        const uint32_t aligned = a & ~3u;
        uint32_t old = 0;
        if (!read(aligned, old))
            return false;
        const uint32_t shift = 8u * (a & 3u);
        const uint32_t mask = (bytes == 2 ? 0xFFFFu : 0xFFu) << shift;
        uint32_t keep = old & ~mask;
        if (aligned == 0x1f8010f4u || aligned == 0x1f801574u)
            keep &= ~0x7F000000u; // flags in the bytes not written: not acknowledged
        return write(aligned, keep | ((v << shift) & mask));
    }

    namespace
    {
        // A DICR write: the low 24 bits are taken as written, a flag (bits 24-30) written as 1 is acknowledged, and
        // the master flag (bit 31) is the force bit (15), or the master enable (23) with an enabled flag set.
        uint32_t dicrWrite(uint32_t old, uint32_t v)
        {
            uint32_t n = (old & 0xFF000000u) | (v & 0x00FFFFFFu);
            n &= ~(v & 0x7F000000u);
            const bool flagged = ((n >> 8) & n & 0x007F0000u) != 0;
            if ((n & 0x8000u) || ((n & 0x00800000u) && flagged))
                n |= 0x80000000u;
            else
                n &= ~0x80000000u;
            return n;
        }
    }

    bool Dma::write(uint32_t a, uint32_t v)
    {
        switch (a)
        {
        case 0x1f8010f0: dpcr_ = v; return true;
        case 0x1f801570: dpcr2_ = v; return true;
        case 0x1f8010f4:
        case 0x1f801574:
        {
            uint32_t &dicr = a == 0x1f8010f4u ? dicr_ : dicr2_;
            dicr = dicrWrite(dicr, v);
            // a set force bit, or an enabled flag still set, keeps the line raised (as PCSX2 does on this write)
            if ((dicr & 0x8000u) || ((dicr >> 8) & dicr & 0x007F0000u) ||
                (a == 0x1f801574u && (dicr & 0x0C000000u)))
                raiseIrq_();
            return true;
        }
        default: break;
        }
        const int n = channelAt(a);
        if (n < 0)
            return false;
        Channel &c = ch_[static_cast<size_t>(n)];
        switch (a & 0xFu)
        {
        case 0x0: c.madr = v & 0x00FFFFFFu; break;
        case 0x4: c.bcr = v; break;
        case 0x8:
            c.chcr = v;
            if (v & kStart)
                start(n);
            break;
        default: c.tadr = v & 0x00FFFFFFu; break;
        }
        return true;
    }

    void Dma::start(int n)
    {
        // the channel's enable in its group's DPCR (bit 3 of its nibble)
        const bool enabled = n < 7 ? (dpcr_ & (8u << (4 * n))) != 0 : (dpcr2_ & (8u << (4 * (n - 7)))) != 0;
        if (!enabled)
        {
            if (log && noted_.insert(100 + n).second)
                std::fprintf(log, "[bench-iop] DMA %d started with its DPCR enable off: left waiting\n", n);
            return;
        }
        switch (n)
        {
        case 9: sif0(); return;
        case 10: sif1(); return;
        default:
            if ((n == 3 || n == 4 || n == 7 || n == 11 || n == 12) && deviceStarted)
            {
                deviceStarted(n);
                return;
            }
            if (log && noted_.insert(n).second)
                std::fprintf(log, "[bench-iop] DMA %d started (chcr 0x%08x madr 0x%06x bcr 0x%08x): not modelled yet\n", n,
                             ch_[static_cast<size_t>(n)].chcr, ch_[static_cast<size_t>(n)].madr, ch_[static_cast<size_t>(n)].bcr);
            return;
        }
    }

    void Dma::raiseIf(uint32_t &dicr, int bit, bool always)
    {
        if (!always && !(dicr & (1u << (16 + bit))))
            return;
        dicr |= 1u << (24 + bit);
        if (dicr & 0x00800000u)
            dicr |= 0x80000000u;
        raiseIrq_();
    }

    void Dma::finish(int n)
    {
        ch_[static_cast<size_t>(n)].chcr &= ~kStart;
        ++finished[static_cast<size_t>(n)];
        if (n < 7)
            raiseIf(dicr_, n, false);
        else // SIF0 and SIF1 (bits 2 and 3 of the second group) cannot be masked: their tag interrupt is always on
            raiseIf(dicr2_, n - 7, n == 9 || n == 10);
    }

    void Dma::sif0()
    {
        // not re-entered: the EE's side, called back from inside a transfer, may arm its channel again (the loop
        // below then goes on by itself)
        if (sif0Running_ || due_[9])
            return; // (31/12) a timed end still to come: the chain already sent
        struct Running
        {
            bool &flag;
            explicit Running(bool &f) : flag(f) { flag = true; }
            ~Running() { flag = false; }
        } running(sif0Running_);
        Channel &c = ch_[9];
        for (;;)
        {
            if (eeSif0Ready && !eeSif0Ready())
                return; // the EE's channel is not armed: the chain waits where it is
            const uint32_t data = bus_.read32(c.tadr), words = bus_.read32(c.tadr + 4u);
            const uint32_t eeLo = bus_.read32(c.tadr + 8u), eeHi = bus_.read32(c.tadr + 12u);
            c.tadr = (c.tadr + 16u) & 0x00FFFFFFu;
            c.madr = data & 0x00FFFFFFu;
            const uint32_t count = words & 0x000FFFFFu;
            std::vector<uint32_t> out(count);
            for (uint32_t i = 0; i < count; ++i)
                out[i] = bus_.read32((c.madr + 4u * i) & 0x00FFFFFFu);
            c.madr = (c.madr + 4u * count) & 0x00FFFFFFu;
            sifWords_[0] += count;
            if (eeReceive)
                eeReceive(eeLo, eeHi, std::move(out));
            else if (log && noted_.insert(200).second)
                std::fprintf(log, "[bench-iop] SIF0 sent with no EE side attached\n");
            if (data & 0xC0000000u) // the last transfer (bit 31) or its interrupt (bit 30) ends the chain
                break;
        }
        // (31/12) a word a cycle; a long chain (over 1000 words) two a cycle
        const uint64_t words = sifWords_[0];
        sifWords_[0] = 0;
        finishLater(9, words > 1000 ? words / 2 : words);
    }

    void Dma::finishLater(int n, uint64_t cycles)
    {
        if (!timed || !clock)
        {
            finish(n);
            return;
        }
        due_[static_cast<size_t>(n)] = *clock + std::max<uint64_t>(cycles, 1);
        if (scheduled)
            scheduled();
    }

    void Dma::advance(uint64_t cycle)
    {
        for (size_t n = 0; n < due_.size(); ++n)
            if (due_[n] && cycle >= due_[n])
            {
                due_[n] = 0;
                finish(static_cast<int>(n));
            }
    }

    uint64_t Dma::nextEvent() const
    {
        uint64_t next = ~0ull;
        for (uint64_t d : due_)
            if (d && d < next)
                next = d;
        return next;
    }

    void Dma::eeSend(const uint32_t *words, size_t count)
    {
        sif1Fifo_.insert(sif1Fifo_.end(), words, words + count);
        if (busy(10))
            sif1();
    }

    void Dma::sif1()
    {
        if (sif1Running_ || due_[10])
            return; // (31/12) a timed end still to come: the next data waits in the FIFO
        struct Running
        {
            bool &flag;
            explicit Running(bool &f) : flag(f) { flag = true; }
            ~Running() { flag = false; }
        } running(sif1Running_);
        Channel &c = ch_[10];
        ++sif1Calls;
        while (busy(10))
        {
            ++sif1Loops;
            if (!sif1InTransfer_)
            {
                if (sif1Fifo_.size() < 4)
                    return; // waits for the EE
                const uint32_t data = sif1Fifo_[0], words = sif1Fifo_[1];
                sif1Fifo_.erase(sif1Fifo_.begin(), sif1Fifo_.begin() + 4);
                c.madr = data & 0x00FFFFFFu;
                sif1Left_ = words & 0x000FFFFCu;
                sif1Last_ = (data & 0xC0000000u) != 0;
                sif1InTransfer_ = true;
            }
            while (sif1Left_ && !sif1Fifo_.empty())
            {
                ++sif1Words;
                ++sifWords_[1];
                bus_.write32(c.madr, sif1Fifo_.front());
                sif1Fifo_.pop_front();
                c.madr = (c.madr + 4u) & 0x00FFFFFFu;
                --sif1Left_;
            }
            if (sif1Left_)
                return; // the rest of the data is still to come
            sif1InTransfer_ = false;
            if (sif1Last_)
            {
                // (31/12) four words a cycle
                const uint64_t words = sifWords_[1];
                sifWords_[1] = 0;
                finishLater(10, words / 4);
                if (timed && clock)
                    return; // busy until its end: nothing more taken from the FIFO before
            }
        }
    }
}
