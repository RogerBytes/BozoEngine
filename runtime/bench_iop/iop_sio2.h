// SPDX-License-Identifier: MIT
// The bench's IOP controller port interface (bench-only): the SIO2 at 0x1f808200-0x1f808280 (its command queue, its
// port settings, its data bytes in and out, its status, its interrupt on the IOP's line 17) and DMA channels 11 and 12,
// written for the bench; PCSX2's source (pcsx2/SIO) read as documentation for what it puts behind it, no passage of
// it copied:
//   - port 1: a DualShock 2 (digital, then analog and pressure modes as the game asks: commands 0x40-0x4F), its
//     buttons and sticks given by the bench; port 2: nothing connected (as the bench's PCSX2 has it);
//   - memory card slot 1: an 8 MB card image with ECC (PCSX2's .ps2), read and written in place (commands 0x11-0xF7);
//     slot 2: none; no multitap.
// Transfers are immediate, the channel's end after a word a cycle, as PCSX2 times them.
#pragma once
#include "iop_bus.h"
#include "iop_dma.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace bozo::state
{
    class Archive;
}

namespace bozo::bench_iop
{
    class Sio2
    {
      public:
        // (bench) its state, both ways (iop_state.cpp)
        void serialize(state::Archive &a);
        // `irq` raises the IOP's SIO2 line (I_STAT bit 17).
        Sio2(MemoryBus &bus, Dma &dma, std::function<void()> irq);

        bool read(uint32_t address, uint32_t bytes, uint32_t &value);
        bool write(uint32_t address, uint32_t bytes, uint32_t value);
        void advance(uint64_t cycle);
        // the next transfer's end (~0: none)
        uint64_t nextEvent() const
        {
            uint64_t n = ~0ull;
            for (uint64_t d : dmaDue_)
                if (d && d < n)
                    n = d;
            return n;
        }
        void dmaStarted(int channel, uint64_t cycle);

        // The memory card in slot 1: a .ps2 image (8 MB with ECC), read and written in place. False if not opened.
        bool openCard(const std::string &path);
        // The pad in port 1: the buttons (PCSX2's word: bits 8-15 the first data byte, 0-7 the second; 0 = pressed),
        // the sticks (PCSX2 centres them at 0x7f), the pressures by PCSX2's input number (up, right, down, left,
        // triangle, circle, cross, square, select, start, L1, L2, R1, R2)
        void setPad(uint32_t buttons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry, const std::array<uint8_t, 14> &pressure)
        {
            pad_.buttons = 0xFFFF0000u | (buttons & 0xFFFFu);
            pad_.lx = lx;
            pad_.ly = ly;
            pad_.rx = rx;
            pad_.ry = ry;
            for (size_t i = 0; i < pressure.size(); ++i)
                pad_.pressure[i] = pressure[i];
        }

        FILE *log = stderr;

      private:
        struct Pad
        {
            uint32_t buttons = 0xFFFFFFFFu;
            uint8_t lx = 0x7f, ly = 0x7f, rx = 0x7f, ry = 0x7f;
            std::array<uint8_t, 32> pressure{};
            bool config = false, analogLight = false, analogLocked = false, stage = false;
            uint8_t mode = 0x41; // digital
            uint8_t command = 0;
            size_t received = 0;
            uint32_t responseBytes = 0;
            uint8_t smallMotor = 0xFF, largeMotor = 0xFF;
            std::array<uint8_t, 2> motors{};
            uint8_t send(uint8_t byte);
            uint8_t answerAt(size_t at) const;
            void takeEffect(size_t at, uint8_t byte);
        };
        struct Card
        {
            std::FILE *file = nullptr;
            uint32_t size = 0;
            uint32_t sector = 0, transfer = 0;
            uint8_t term = 0x55;
            bool goodSector = false;
            bool present() const { return file != nullptr; }
            void read(uint8_t *out, uint32_t n);
            void save(const uint8_t *in, uint32_t n);
            void erase();
        };
        void interrupt();
        void softReset();
        void writeByte(uint8_t data);
        uint8_t readByte();
        void padCommand();
        void cardCommand();
        void multitapCommand();
        void terminator2b(size_t length);
        uint8_t takeIn();

        MemoryBus &bus_;
        Dma &dma_;
        std::function<void()> irq_;
        std::array<uint32_t, 16> cmdQueue_{};
        std::array<uint32_t, 4> portCtrl0_{}, portCtrl1_{};
        uint32_t ctrl_ = 0x3bc, cmdStat_ = 0x1d100, portStat_ = 0xf, fifoStat_ = 0, fifoTx_ = 0, fifoRx_ = 0, iStat_ = 0;
        uint32_t tx32_ = 0, rx32_ = 0;
        uint8_t port_ = 0;
        bool queueRead_ = false, queueComplete_ = false;
        size_t queuePos_ = 0, commandLength_ = 0, dmaBlockSize_ = 0;
        std::deque<uint8_t> in_, out_;
        Pad pad_;
        Card card_, card2_;
        uint64_t dmaDue_[2] = {0, 0}; // channels 11 and 12: their end
    };
}
