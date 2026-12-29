// SPDX-License-Identifier: MIT
// The bench's IOP controller port interface: see iop_sio2.h.
#include "iop_sio2.h"

#include <cstring>

namespace bozo::bench_iop
{
    namespace
    {
        constexpr uint32_t kOnePortOpen = 0x100, kTwoPortsOpen = 0x200, kNoneMissing = 0x1000, kPort1Missing = 0x1D000,
                           kPort2Missing = 0x2D000, kDisconnected = 0x1d100, kConnected = 0x1100;
        constexpr uint32_t kCardPage = 512, kCardSpare = 16, kEraseBlock = (kCardPage + kCardSpare) * 16;
        // the pressure-sensitive buttons' input numbers (PCSX2's order) by their bit in the button word
        constexpr int kPressureInput[16] = {11, 13, 10, 12, 4, 5, 6, 7, -1, -1, -1, -1, 0, 1, 2, 3};
        bool pressed(uint32_t buttons, int bit) { return !(buttons & (1u << bit)); }
    }

    Sio2::Sio2(MemoryBus &bus, Dma &dma, std::function<void()> irq) : bus_(bus), dma_(dma), irq_(std::move(irq)) {}

    // ---- the pad (PCSX2's DualShock 2) -------------------------------------------------------------------------------

    uint8_t Sio2::Pad::send(uint8_t byte)
    {
        uint8_t ret = 0;
        const auto pressureOf = [&](int bit) -> uint8_t {
            const int input = kPressureInput[bit];
            return (input >= 0 && pressed(buttons, bit)) ? pressure[static_cast<size_t>(input)] : 0;
        };
        switch (received)
        {
        case 0: ret = 0x00; break;
        case 1:
            command = byte;
            ret = config ? 0xF3 : mode;
            break;
        case 2: ret = 0x5a; break;
        default:
            switch (command)
            {
            case 0x40: ret = received == 5 ? 0x02 : received == 8 ? 0x5a : 0x00; break;
            case 0x41:
                if (mode == 0x79 || mode == 0x73)
                    ret = (received == 3 || received == 4) ? 0xff : received == 5 ? 0x03 : received == 8 ? 0x5a : 0x00;
                else
                    ret = 0x00;
                break;
            case 0x42: // the buttons, the sticks, the pressures
                switch (received)
                {
                case 3:
                    motors[0] = byte;
                    ret = static_cast<uint8_t>(buttons >> 8);
                    break;
                case 4:
                    motors[1] = byte;
                    ret = static_cast<uint8_t>(buttons);
                    break;
                case 5: ret = rx; break;
                case 6: ret = ry; break;
                case 7: ret = lx; break;
                case 8: ret = ly; break;
                case 9: ret = pressureOf(13); break;
                case 10: ret = pressureOf(15); break;
                case 11: ret = pressureOf(12); break;
                case 12: ret = pressureOf(14); break;
                case 13: ret = pressureOf(4); break;
                case 14: ret = pressureOf(5); break;
                case 15: ret = pressureOf(6); break;
                case 16: ret = pressureOf(7); break;
                case 17: ret = pressureOf(2); break;
                case 18: ret = pressureOf(3); break;
                case 19: ret = pressureOf(0); break;
                case 20: ret = pressureOf(1); break;
                default: ret = 0x00; break;
                }
                break;
            case 0x43: // enter or leave the configuration
                if (received == 3)
                    config = byte != 0;
                ret = 0x00;
                break;
            case 0x44: // digital or analog
                if (received == 3)
                {
                    analogLight = byte != 0;
                    mode = analogLight ? 0x73 : 0x41;
                }
                else if (received == 4)
                    analogLocked = byte == 0x03;
                ret = 0x00;
                break;
            case 0x45:
                switch (received)
                {
                case 3: ret = 0x03; break; // a standard pad
                case 4: ret = 0x02; break;
                case 5: ret = analogLight ? 1 : 0; break;
                case 6: ret = 0x02; break;
                case 7: ret = 0x01; break;
                default: ret = 0x00; break;
                }
                break;
            case 0x46:
                switch (received)
                {
                case 3: stage = byte != 0; ret = 0x00; break;
                case 5: ret = 0x01; break;
                case 6: ret = stage ? 0x01 : 0x02; break;
                case 7: ret = stage ? 0x01 : 0x00; break;
                case 8: ret = stage ? 0x14 : 0x0a; break;
                default: ret = 0x00; break;
                }
                break;
            case 0x47: ret = received == 5 ? 0x02 : received == 7 ? 0x01 : 0x00; break;
            case 0x4c:
                if (received == 3)
                {
                    stage = byte != 0;
                    ret = 0x00;
                }
                else
                    ret = received == 6 ? (stage ? 0x07 : 0x04) : 0x00;
                break;
            case 0x4d: // the motors' mapping
                if (received == 3)
                {
                    ret = smallMotor;
                    smallMotor = byte;
                }
                else if (received == 4)
                {
                    ret = largeMotor;
                    largeMotor = byte;
                }
                else
                    ret = 0xff;
                break;
            case 0x4f: // the answer's bytes: digital, analog or with pressures
                switch (received)
                {
                case 3: responseBytes = byte; ret = 0x00; break;
                case 4: responseBytes |= static_cast<uint32_t>(byte) << 8; ret = 0x00; break;
                case 5:
                    responseBytes |= static_cast<uint32_t>(byte) << 16;
                    if (responseBytes == 0x3f)
                    {
                        analogLight = true;
                        mode = 0x73;
                    }
                    else if (responseBytes == 0x3ffff)
                    {
                        analogLight = true;
                        mode = 0x79;
                    }
                    else
                    {
                        analogLight = false;
                        mode = 0x41;
                    }
                    ret = 0x00;
                    break;
                case 8: ret = 0x5a; break;
                default: ret = 0x00; break;
                }
                break;
            default: ret = 0x00; break;
            }
            break;
        }
        ++received;
        return ret;
    }

    // ---- the memory card ---------------------------------------------------------------------------------------------

    bool Sio2::openCard(const std::string &path)
    {
        card_.file = std::fopen(path.c_str(), "r+b");
        if (!card_.file)
            return false;
        std::fseek(card_.file, 0, SEEK_END);
        card_.size = static_cast<uint32_t>(std::ftell(card_.file));
        return true;
    }

    void Sio2::Card::read(uint8_t *out, uint32_t n)
    {
        std::memset(out, 0, n);
        if (!file || std::fseek(file, static_cast<long>(transfer), SEEK_SET) != 0)
            return;
        if (std::fread(out, n, 1, file) != 1)
            std::memset(out, 0, n);
    }

    void Sio2::Card::save(const uint8_t *in, uint32_t n)
    {
        if (!file)
            return;
        // flash memory: a write only clears bits (the block is erased to ones first)
        std::vector<uint8_t> current(n, 0);
        if (std::fseek(file, static_cast<long>(transfer), SEEK_SET) == 0 && std::fread(current.data(), n, 1, file) == 1)
            for (uint32_t i = 0; i < n; ++i)
                current[i] &= in[i];
        else
            std::memcpy(current.data(), in, n);
        if (std::fseek(file, static_cast<long>(transfer), SEEK_SET) == 0)
            std::fwrite(current.data(), n, 1, file);
        std::fflush(file);
    }

    void Sio2::Card::erase()
    {
        if (!file || std::fseek(file, static_cast<long>(transfer), SEEK_SET) != 0)
            return;
        std::vector<uint8_t> ones(kEraseBlock, 0xff);
        std::fwrite(ones.data(), ones.size(), 1, file);
        std::fflush(file);
    }

    void Sio2::terminator2b(size_t length)
    {
        while (out_.size() < length - 2)
            out_.push_back(0x00);
        out_.push_back(0x2b);
        out_.push_back((port_ == 0 ? card_ : card2_).term);
    }

    uint8_t Sio2::takeIn()
    {
        if (in_.empty())
            return 0;
        const uint8_t b = in_.front();
        in_.pop_front();
        return b;
    }

    void Sio2::cardCommand()
    {
        // slot 1 of port 1 holds the card; port 2's slot is empty (its commands answered as PCSX2 does without one)
        Card &card = port_ == 0 ? card_ : card2_;
        const bool present = card.present();
        cmdStat_ = present ? kConnected : kDisconnected;
        const uint8_t command = takeIn();
        const uint8_t answer = present ? 0x00 : 0xff;
        out_.push_back(answer);
        out_.push_back(answer);
        const uint32_t sectors = present ? card.size / (kCardPage + kCardSpare) : 0x4000u;
        switch (command)
        {
        case 0x11: // probe
            if (!present)
                for (int i = 0; i < 4; ++i)
                    out_.push_back(0xff);
            else
                terminator2b(4);
            break;
        case 0x12: terminator2b(4); break;
        case 0x21:
        case 0x22:
        case 0x23: // the sector to erase, write or read
        {
            const uint8_t b0 = takeIn(), b1 = takeIn(), b2 = takeIn(), b3 = takeIn(), sum = takeIn();
            card.goodSector = (b0 ^ b1 ^ b2 ^ b3) == sum;
            card.sector = b0 | (b1 << 8) | (b2 << 16) | (static_cast<uint32_t>(b3) << 24);
            card.transfer = (kCardPage + kCardSpare) * card.sector;
            terminator2b(9);
            break;
        }
        case 0x26: // the card's geometry
        {
            out_.push_back(0x2b);
            out_.push_back(kCardPage & 0xff);
            out_.push_back(kCardPage >> 8);
            out_.push_back(16);
            out_.push_back(0);
            uint8_t x = 18;
            for (int i = 0; i < 4; ++i)
            {
                const uint8_t b = static_cast<uint8_t>(sectors >> (8 * i));
                out_.push_back(b);
                x ^= b;
            }
            out_.push_back(x);
            out_.push_back(card.term);
            break;
        }
        case 0x27:
            card.term = takeIn();
            out_.push_back(0x00);
            out_.push_back(0x2b);
            out_.push_back(card.term);
            break;
        case 0x28:
            out_.push_back(0x2b);
            out_.push_back(card.term);
            out_.push_back(card.term);
            break;
        case 0x42: // write data
        {
            out_.push_back(0x00);
            out_.push_back(0x2b);
            const uint8_t n = takeIn();
            uint8_t sum = 0;
            std::vector<uint8_t> buf;
            for (uint8_t i = 0; i < n; ++i)
            {
                const uint8_t b = takeIn();
                sum ^= b;
                buf.push_back(b);
                out_.push_back(0x00);
            }
            card.save(buf.data(), n);
            out_.push_back(sum);
            out_.push_back(card.term);
            card.transfer += n;
            break;
        }
        case 0x43: // read data
        {
            const uint8_t n = takeIn();
            out_.push_back(0x00);
            out_.push_back(0x2b);
            std::vector<uint8_t> buf(n);
            card.read(buf.data(), n);
            uint8_t sum = 0;
            for (uint8_t b : buf)
            {
                sum ^= b;
                out_.push_back(b);
            }
            out_.push_back(sum);
            out_.push_back(card.term);
            card.transfer += n;
            break;
        }
        case 0x81: terminator2b(4); break; // read/write end
        case 0x82: // erase the block
            card.erase();
            terminator2b(4);
            break;
        case 0xbf: terminator2b(5); break;
        case 0xf0: // authentication: an XOR of 8 bytes, or a fixed answer
        {
            const uint8_t m = takeIn();
            switch (m)
            {
            case 0x01: case 0x02: case 0x04: case 0x0f: case 0x11: case 0x13:
            {
                out_.push_back(0x00);
                out_.push_back(0x2b);
                uint8_t x = 0;
                for (int i = 0; i < 8; ++i)
                {
                    x ^= takeIn();
                    out_.push_back(0x00);
                }
                out_.push_back(x);
                out_.push_back(card.term);
                break;
            }
            case 0x06: case 0x07: case 0x0b: terminator2b(14); break;
            case 0x00: case 0x03: case 0x05: case 0x08: case 0x09: case 0x0a: case 0x0c: case 0x0d: case 0x0e:
            case 0x10: case 0x12: case 0x14: terminator2b(5); break;
            default: break;
            }
            break;
        }
        case 0xf3:
            if (!present)
                for (int i = 0; i < 4; ++i)
                    out_.push_back(0xff);
            else
            {
                card.term = 0x55;
                terminator2b(5);
            }
            break;
        case 0xf7: terminator2b(5); break;
        default:
            if (log)
                std::fprintf(log, "[bench-iop] SIO2 memory card command 0x%02x: not modelled\n", command);
            break;
        }
    }

    // ---- the port interface ------------------------------------------------------------------------------------------

    void Sio2::interrupt()
    {
        if (!iStat_)
            irq_();
        iStat_ |= 1;
    }

    void Sio2::softReset()
    {
        queueRead_ = false;
        queuePos_ = 0;
        commandLength_ = 0;
        dmaBlockSize_ = 0;
        queueComplete_ = false;
        in_.clear();
        cmdStat_ = 0;
    }

    void Sio2::padCommand()
    {
        if (cmdStat_ & kOnePortOpen)
        {
            cmdStat_ &= ~kOnePortOpen;
            cmdStat_ |= kTwoPortsOpen;
        }
        else
            cmdStat_ |= kOnePortOpen;
        cmdStat_ |= kNoneMissing;
        const bool connected = port_ == 0; // a DualShock 2 in port 1, nothing in port 2
        if (!connected)
            cmdStat_ |= port_ ? kPort2Missing : kPort1Missing;
        out_.push_back(0xff);
        pad_.received = 1;
        while (!in_.empty())
        {
            const uint8_t b = takeIn();
            out_.push_back(connected ? pad_.send(b) : 0xff);
        }
    }

    void Sio2::multitapCommand()
    {
        if (cmdStat_ & kOnePortOpen)
        {
            cmdStat_ &= ~kOnePortOpen;
            cmdStat_ |= kTwoPortsOpen;
        }
        else
            cmdStat_ |= kOnePortOpen;
        cmdStat_ |= kNoneMissing;
        cmdStat_ |= kPort1Missing; // no multitap
        const uint8_t command = takeIn();
        const size_t n = (command == 0x21 || command == 0x22) ? 7 : (command == 0x12 || command == 0x13) ? 6 : 0;
        if (command == 0x21 || command == 0x22)
            takeIn();
        for (size_t i = 0; i < n; ++i)
            out_.push_back(0xff);
    }

    void Sio2::writeByte(uint8_t data)
    {
        if (!queueRead_)
        {
            if (queuePos_ > cmdQueue_.size())
                return;
            const uint32_t cmd = queuePos_ < cmdQueue_.size() ? cmdQueue_[queuePos_] : 0;
            port_ = static_cast<uint8_t>(cmd & 1u);
            commandLength_ = (cmd >> 8) & 0x3ffu;
            queueRead_ = true;
            if (commandLength_ == 0)
                queueComplete_ = true;
            in_.clear();
        }
        if (queueComplete_)
            return;
        in_.push_back(data);
        if ((in_.size() == commandLength_ && dmaBlockSize_ == 0) || in_.size() == dmaBlockSize_)
        {
            queueRead_ = false;
            ++queuePos_;
            const uint8_t mode = takeIn();
            switch (mode)
            {
            case 0x01: padCommand(); break;
            case 0x21: multitapCommand(); break;
            case 0x61: // infrared: nothing there
                cmdStat_ = kDisconnected;
                takeIn();
                while (out_.size() < commandLength_)
                    out_.push_back(0xff);
                break;
            case 0x81: cardCommand(); break;
            default:
                out_.push_back(0xff);
                cmdStat_ = kDisconnected;
                break;
            }
            if (dmaBlockSize_ > 0)
            {
                const size_t extra = out_.size() % dmaBlockSize_;
                if (extra)
                    for (size_t i = 0; i < dmaBlockSize_ - extra; ++i)
                        out_.push_back(0x00);
            }
        }
    }

    uint8_t Sio2::readByte()
    {
        if (out_.empty())
            return 0xff;
        const uint8_t b = out_.front();
        out_.pop_front();
        return b;
    }

    bool Sio2::read(uint32_t a, uint32_t bytes, uint32_t &v)
    {
        if (a < 0x1f808200u || a > 0x1f808283u)
            return false;
        const uint32_t m = a & 0xfffu;
        if (bytes == 1)
        {
            v = m == 0x264 ? readByte() : 0;
            return true;
        }
        if (m < 0x240)
            v = cmdQueue_[(m - 0x200) / 4];
        else if (m < 0x260)
            v = (m & 4) ? portCtrl1_[(m - 0x240) / 8] : portCtrl0_[(m - 0x240) / 8];
        else
            switch (m)
            {
            case 0x260: v = tx32_; break;
            case 0x264: v = rx32_; break;
            case 0x268: v = ctrl_; break;
            case 0x26c: v = cmdStat_; break;
            case 0x270: v = portStat_; break;
            case 0x274: v = fifoStat_; break;
            case 0x278: v = fifoTx_; break;
            case 0x27c: v = fifoRx_; break;
            case 0x280: v = iStat_; break;
            default: v = 0; break;
            }
        return true;
    }

    bool Sio2::write(uint32_t a, uint32_t bytes, uint32_t v)
    {
        if (a < 0x1f808200u || a > 0x1f808283u)
            return false;
        const uint32_t m = a & 0xfffu;
        if (bytes == 1)
        {
            if (m == 0x260)
                writeByte(static_cast<uint8_t>(v));
            return true;
        }
        if (m < 0x240)
        {
            cmdQueue_[(m - 0x200) / 4] = v;
            if (m == 0x200)
                softReset();
        }
        else if (m < 0x260)
            ((m & 4) ? portCtrl1_ : portCtrl0_)[(m - 0x240) / 8] = v;
        else
            switch (m)
            {
            case 0x260: tx32_ = v; break;
            case 0x264: rx32_ = v; break;
            case 0x268:
                ctrl_ = v;
                if (v & 1u) // start the transfer
                    interrupt();
                break;
            case 0x26c: cmdStat_ = v; break;
            case 0x270: portStat_ = v; break;
            case 0x274: fifoStat_ = v; break;
            case 0x278: fifoTx_ = v; break;
            case 0x27c: fifoRx_ = v; break;
            case 0x280: iStat_ &= ~v; break;
            default: break;
            }
        return true;
    }

    void Sio2::dmaStarted(int channel, uint64_t cycle)
    {
        auto &c = dma_.channel(channel);
        if (channel == 11)
        {
            // the bytes to the port interface, a block at a time (the block's size, not the queue's lengths)
            dmaBlockSize_ = (c.bcr & 0xFFFFu) * 4u;
            if (c.chcr != 0x01000201u)
                return;
            const uint32_t blocks = c.bcr >> 16, words = c.bcr & 0xFFFFu;
            for (uint32_t i = 0; i < blocks * words * 4u; ++i)
                writeByte(bus_.read8((c.madr + i) & 0x1FFFFFu));
            c.madr = (c.madr + blocks * words * 4u) & 0x00FFFFFFu;
            dmaDue_[0] = cycle + ((blocks * words) >> 2);
        }
        else
        {
            const uint32_t size = (c.bcr >> 16) * (c.bcr & 0xFFFFu) * 4u;
            if (c.chcr != 0x41000200u)
                return;
            for (uint32_t i = 0; i < size; ++i)
                bus_.write8((c.madr + i) & 0x1FFFFFu, readByte());
            c.madr = (c.madr + size) & 0x00FFFFFFu;
            dmaDue_[1] = cycle + (size >> 2);
        }
    }

    void Sio2::advance(uint64_t cycle)
    {
        for (int i = 0; i < 2; ++i)
            if (dmaDue_[i] && dmaDue_[i] <= cycle)
            {
                dmaDue_[i] = 0;
                const int channel = i ? 12 : 11;
                if (dma_.busy(channel))
                    dma_.complete(channel);
            }
    }
}
