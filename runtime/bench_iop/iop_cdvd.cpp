// SPDX-License-Identifier: MIT
// The bench's IOP disc drive: see iop_cdvd.h. The timing figures are PCSX2's values (CDVD_internal.h, read as
// documentation): a CD's 75 sectors a second
// at x1 and a DVD's 675, the maximum rotations a minute at x1 (CD 497, DVD 1515), the full seek (100 ms) and the fast
// one (30 ms), the fast-seek and contiguous-read distances, the sectors of a full CD and DVD side, 333 ms of spin-up,
// 166 ms to stop, 12 IOP cycles a word to hand a sector over.
#include "iop_cdvd.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace bozo::bench_iop
{
    namespace
    {
        bool cdLogOn()
        {
            static const bool on = std::getenv("PS2X_BENCH_IOP_CDLOG") != nullptr;
            return on;
        }
    }

    namespace
    {
        constexpr uint32_t kIopHz = 36864000;
        constexpr uint32_t kCdSectorsPerSecond = 75, kDvdSectorsPerSecond = 675;
        constexpr uint32_t kCdMaxRotation = 497, kDvdMaxRotation = 1515;
        constexpr uint32_t kFullSeek = kIopHz / 1000u * 100u, kFastSeek = kIopHz / 1000u * 30u;
        constexpr uint32_t kFastSeekDelta[2] = {4371, 14764}; // CD, DVD
        constexpr uint32_t kContiguousDelta[2] = {8, 16};
        constexpr uint32_t kCdSide = 360000, kDvdSide = 2298496;
        // The parameter bytes an N command takes (-1: any number): seek 4, the three reads and the disc key's read
        // 11, the table of contents and the spindle 1, the key's set-up 7, its layer 2
        int nParameters(uint32_t command)
        {
            switch (command)
            {
            case 0x05: return 4;
            case 0x06: case 0x07: case 0x08: case 0x0E: return 11;
            case 0x09: case 0x0F: return 1;
            case 0x0C: return 7;
            case 0x0D: return 2;
            case 0x0A: case 0x0B: return -1;
            default: return 0;
            }
        }

        // Ready (0x05) bits, status (0x0A) values
        constexpr uint8_t kError = 0x01, kReady = 0x40, kBusy = 0x80;
        constexpr uint8_t kStatusStop = 0x00, kTrayOpen = 0x01, kSpin = 0x02, kStatusRead = 0x06, kPause = 0x0A,
                          kStatusSeek = 0x12;
        constexpr uint8_t kSpindleSpeed = 0x07, kSpindleCav = 0x80;

        uint8_t bcd(uint32_t n) { return static_cast<uint8_t>((n / 10u) * 16u + n % 10u); }
        uint32_t u32At(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
    }

    Cdvd::Cdvd(MemoryBus &bus, Dma &dma, std::function<void()> irq) : bus_(bus), dma_(dma), irq_(std::move(irq))
    {
        setReady(kReady);
        setStatus(kTrayOpen);
        readTime_ = blockReadTime(true);
        rotation_ = rotationTime(true);
    }

    void Cdvd::insert(Disc disc)
    {
        disc_ = std::move(disc);
        if (disc_.bootEnd)
        {
            current_ = disc_.bootEnd;
            spinning_ = true;
        }
        engaged_ = true;
        spinning_ = true;
        setReady(kReady);
        setStatus(kPause);
    }

    void Cdvd::note(const char *what, unsigned value)
    {
        if (log && noted_.insert((static_cast<unsigned>(what[0]) << 16) ^ value).second)
            std::fprintf(log, "[bench-iop] CDVD %s 0x%02x: not modelled\n", what, value);
    }

    void Cdvd::setIrq(uint8_t reason)
    {
        // a reason already pending raises nothing more (PCSX2's "double issue")
        if (!(intrStat_ & reason))
            irq_();
        intrStat_ |= reason;
        abort_ = false;
    }

    // ---- the drive's time ----------------------------------------------------------------------------------------

    // How far the head is across the layer it reads (0 at the centre, 1 at the edge)
    float Cdvd::radialPosition() const
    {
        uint32_t layerSectors = kCdSide, layerStart = 0;
        if (isDvd())
        {
            layerSectors = kDvdSide;
            if (disc_.dualType && seekTo_ >= disc_.layer1Start)
                layerStart = disc_.layer1Start;
        }
        return static_cast<float>(seekTo_ - layerStart) / static_cast<float>(layerSectors);
    }

    namespace
    {
        // IOP cycles for one turn of a disc turning at the given rate (turns a minute), in single precision
        uint32_t cyclesPerTurn(float turnsPerMinute)
        {
            const float turnsPerSecond = turnsPerMinute / 60.0f;
            const float turnMilliseconds = 1000.0f / turnsPerSecond;
            return static_cast<uint32_t>((static_cast<float>(kIopHz) / 1000.0f) * turnMilliseconds);
        }

        // The highest speed multiple a constant-linear-velocity read reaches
        float clvSpeedCap(uint32_t speed, bool dvdMode) { return std::min(static_cast<float>(speed), dvdMode ? 1.6f : 10.3f); }

        // The share of the full rate at a radial position: 40% at the centre, rising linearly to 100% at the edge
        float rateAt(float radial) { return radial * 0.60f + 0.40f; }
    }

    uint32_t Cdvd::rotationTime(bool dvdMode) const
    {
        const float fullRate = static_cast<float>(dvdMode ? kDvdMaxRotation : kCdMaxRotation);
        if (spindle_ & kSpindleCav)
            return cyclesPerTurn(fullRate * static_cast<float>(speed_));
        // CLV: the disc turns faster near its centre (the speed falls to 40% at the outer edge)
        const float slowing = (1.0f - radialPosition() * 0.60f) + 0.40f;
        return cyclesPerTurn(fullRate * clvSpeedCap(speed_, dvdMode) * slowing);
    }

    uint32_t Cdvd::blockReadTime(bool dvdMode) const
    {
        const uint32_t sectorsPerSecond = dvdMode ? kDvdSectorsPerSecond : kCdSectorsPerSecond;
        float sectorRate = 0;
        if (spindle_ & kSpindleCav) // CAV: 40% of the rate at the centre, all of it at the edge
            sectorRate = static_cast<float>(sectorsPerSecond * speed_) * rateAt(radialPosition());
        else
            sectorRate = static_cast<float>(sectorsPerSecond) * clvSpeedCap(speed_, dvdMode);
        return static_cast<uint32_t>(static_cast<int>(static_cast<float>(kIopHz) / sectorRate));
    }

    // The cycles until a read's first step (or a seek's end) from the head where it is.
    uint32_t Cdvd::startSeek(uint32_t sector, bool dvdMode, bool toClv)
    {
        seekTo_ = sector;
        uint32_t delta = static_cast<uint32_t>(std::abs(static_cast<int32_t>(seekTo_ - current_)));
        uint32_t seekTime = 0;
        bool seeking = false;
        setReady(kBusy);
        reading_ = true;
        seekDone_ = false;
        const uint32_t oldRotation = rotation_;
        rotation_ = rotationTime(dvdMode);
        readTime_ = blockReadTime(dvdMode);
        uint32_t speedChange = 0;
        if (spinning_ && toClv)
        {
            // the spindle's change of speed: about 333 ms for a full spin-up
            const float hz = static_cast<float>(kIopHz);
            const auto turnsPerMinute = [hz](uint32_t cyclesPerTurn) { return (hz / static_cast<float>(cyclesPerTurn)) * 60.0f; };
            const float msPerRpm = 0.054950495049505f; // the spindle's acceleration: milliseconds for each turn a minute gained
            const float changeMs = msPerRpm * std::abs(turnsPerMinute(rotation_) - turnsPerMinute(oldRotation));
            speedChange = static_cast<uint32_t>(static_cast<int>((hz / 1000.0f) * changeMs));
            cancelReadAhead();
        }
        setStatus(kStatusSeek);
        const unsigned mode = dvdMode ? 1u : 0u;
        const auto sectorReadyAfter = [this](uint64_t cycles) {
            if (!due_[kSectorReady])
                schedule(kSectorReady, cycles);
        };
        const uint32_t handOver = (blockSize_ / 4u) * 12u;
        if (!spinning_)
        {
            seekTime = kIopHz / 3u; // spin-up
            spinning_ = true;
            buffered_ = 0;
            sectorReadyAfter(seekTime + readTime_);
        }
        else if (kContiguousDelta[mode] == 0 || delta >= kContiguousDelta[mode])
        {
            cancelReadAhead();
            seekTime = delta >= kFastSeekDelta[mode] ? kFullSeek : kFastSeek;
            seeking = true;
        }
        else if (!speedChange)
        {
            // close enough to read on rather than seek
            if (action_ != kSeek)
            {
                if (delta == 0)
                {
                    setStatus(kStatusRead);
                    seekDone_ = true;
                    reading_ = true;
                    if (!buffered_)
                    {
                        if (due_[kSectorReady])
                            seekTime = static_cast<uint32_t>(sectorWait()) + handOver;
                        else
                            delta = 1; // nothing buffered nor buffering: a rotation's wait below
                    }
                    else
                    {
                        if (log && cdLogOn())
                            std::fprintf(log, "[bench-iop] cdseek lsn %u from %u delta %u seeking 0 spinning %d buffered %u readtime %u "
                                              "rot %u action %d iop %llu served\n", seekTo_, current_, delta, spinning_ ? 1 : 0,
                                         buffered_, readTime_, rotation_, static_cast<int>(action_),
                                         static_cast<unsigned long long>(now_));
                        return handOver; // served from the read-ahead
                    }
                }
                else if (delta >= buffered_)
                    cancelReadAhead();
                else
                    buffered_ -= delta;
            }
        }
        seekTime += speedChange;
        // (31/12, bench: PS2X_BENCH_IOP_CDLOG) each seek's figures, beside PCSX2's "cdseek" lines: which case each read
        // took on each side (a seek, a read on, the read-ahead) and from where
        if (log && cdLogOn())
            std::fprintf(log, "[bench-iop] cdseek lsn %u from %u delta %u seeking %d spinning %d buffered %u readtime %u rot %u "
                              "action %d iop %llu\n", seekTo_, current_, delta, seeking ? 1 : 0, spinning_ ? 1 : 0, buffered_,
                         readTime_, rotation_, static_cast<int>(action_), static_cast<unsigned long long>(now_));
        if ((delta || action_ == kSeek) && !seeking && !buffered_)
        {
            const uint32_t latency = rotationTime(isDvd()) / 2u; // half a turn on average
            if (action_ == kSeek)
            {
                seekTime += latency;
                cancelReadAhead();
            }
            else
            {
                seekTime += latency + readTime_;
                sectorReadyAfter(seekTime);
                seekTime += handOver;
            }
        }
        else if (!seeking)
        {
            if (!due_[kSectorReady])
            {
                seekTime += readTime_;
                sectorReadyAfter(seekTime);
            }
            seekTime += handOver;
        }
        else
            sectorReadyAfter(seekTime);
        return seekTime;
    }

    // ---- events ----------------------------------------------------------------------------------------------------

    bool Cdvd::eventsAtBlocks()
    {
        static const bool on = [] { const char *e = std::getenv("PS2X_CD_EVENTS_AT_BLOCKS"); return e && *e == '1'; }();
        return on;
    }

    void Cdvd::advance(uint64_t cycle, bool blockEnd)
    {
        const bool late = eventsAtBlocks();
        if (late && !blockEnd)
        {
            now_ = cycle;
            return;
        }
        for (;;)
        {
            // (31/12, PS2X_CD_WAIT_PCSX2, A966) two events due at the same cycle: the sector read ahead first, then the
            // read's step (PCSX2's order: the first sector of a read handed over at the very cycle the seek ends)
            static const bool readyFirst = [] { const char *e = std::getenv("PS2X_CD_WAIT_PCSX2"); return e && *e == '1'; }();
            int next = -1;
            for (int e = 0; e < kEvents; ++e)
                if (due_[e] && due_[e] <= cycle &&
                    (next < 0 || due_[e] < due_[next] || (readyFirst && due_[e] == due_[next] && e == kSectorReady)))
                    next = e;
            if (next < 0)
                break;
            now_ = late ? cycle : due_[next];
            due_[next] = 0;
            switch (next)
            {
            case kAction: actionEvent(); break;
            case kRead: readEvent(); break;
            default: sectorReadyEvent(); break;
            }
        }
        now_ = cycle;
    }

    void Cdvd::actionEvent()
    {
        uint8_t ready = kReady;
        if (abort_)
        {
            error_ = 0x01;
            ready |= kError;
            setReady(ready);
            setStatus(kPause);
            waitingDma_ = false;
            cancelReadAhead();
            cancel(kAction);
        }
        switch (action_)
        {
        case kSeek:
        case kStandby:
            spinning_ = true;
            setReady(ready);
            current_ = seekTo_;
            setStatus(kPause);
            if (action_ == kStandby)
                buffered_ = 0;
            if (!due_[kSectorReady])
                schedule(kSectorReady, readTime_);
            break;
        case kStop:
            spinning_ = false;
            setReady(ready);
            current_ = 0;
            setStatus(kStatusStop);
            break;
        default:
            setReady(kReady | kError);
            setStatus(kPause);
            break;
        }
        action_ = kNone;
        setIrq();
    }

    void Cdvd::sectorReadyEvent()
    {
        if (buffered_ < 16)
            ++buffered_;
        if (log && cdLogOn()) // (31/12) beside PCSX2's "cdready"
            std::fprintf(log, "[bench-iop] cdready iop %llu buffered %u\n", static_cast<unsigned long long>(now_), buffered_);
        if (buffered_ < 16)
            schedule(kSectorReady, readTime_);
        else if (!reading_)
            setStatus(kPause);
    }

    bool Cdvd::handSector()
    {
        auto &c = dma_.channel(3);
        const uint32_t blockWords = c.bcr & 0xFFFFu, blocks = c.bcr >> 16;
        if (blocks * blockWords * 4u < blockSize_ || !(c.chcr & Dma::kStart))
        {
            if (c.chcr & Dma::kStart)
                dma_.complete(3);
            return false;
        }
        std::vector<uint8_t> out(blockSize_, 0);
        if (blockSize_ == 2064)
        {
            // a DVD sector as the drive gives it: its ID (layer, sector number + 0x30000), then the data
            uint32_t lsn = current_, layer = 0;
            if (disc_.dualType == 1 && lsn >= disc_.layer1Start)
            {
                layer = 1;
                lsn = lsn - disc_.layer1Start + 0x30000u;
            }
            else if (disc_.dualType == 2 && lsn >= disc_.layer1Start)
            {
                layer = 1;
                lsn = ~(disc_.layer1Start + 0x30000u - 1u);
            }
            else
                lsn += 0x30000u;
            out[0] = static_cast<uint8_t>(0x20u | layer);
            out[1] = static_cast<uint8_t>(lsn >> 16);
            out[2] = static_cast<uint8_t>(lsn >> 8);
            out[3] = static_cast<uint8_t>(lsn);
            std::memcpy(&out[12], sector_.data(), 2048);
        }
        else
            std::memcpy(out.data(), sector_.data(), std::min<size_t>(blockSize_, 2048));
        if (decSet_)
            note("decryption (DEC_SET)", decSet_);
        for (uint32_t i = 0; i < blockSize_; i += 4)
            bus_.write32((c.madr + i) & 0x1FFFFFu, out[i] | (out[i + 1] << 8) | (out[i + 2] << 16) | (static_cast<uint32_t>(out[i + 3]) << 24));
        c.bcr = (c.bcr & 0xFFFFu) | (((c.bcr >> 16) - blockSize_ / (blockWords * 4u)) << 16);
        c.madr = (c.madr + blockSize_) & 0x00FFFFFFu;
        if (!(c.bcr >> 16) && (c.chcr & Dma::kStart))
            dma_.complete(3);
        return true;
    }

    void Cdvd::readEvent()
    {
        setReady(kBusy);
        setStatus(kStatusRead);
        waitingDma_ = false;
        if (!seekDone_)
        {
            spinning_ = true;
            reading_ = true;
            seekDone_ = true;
            current_ = seekTo_;
        }
        if (abort_)
        {
            error_ = 0x01;
            setReady(kReady | kError);
            setStatus(kPause);
            cancelReadAhead();
            setIrq();
            return;
        }
        if (current_ >= disc_.sectors)
        {
            error_ = 0x32; // the outermost track reached
            setReady(kReady | kError);
            setStatus(kPause);
            setIrq();
            return;
        }
        const uint32_t handOver = (blockSize_ / 4u) * 12u;
        if (reading_)
            reading_ = false; // the sector read when the command was taken (or below) is in sector_
        if (sectorCount_ > 0 && buffered_)
        {
            if (!handSector())
            {
                setStatus(kPause);
                waitingDma_ = true; // DMA channel 3 not ready: dmaStarted() goes on
                if (log && cdLogOn()) // (31/12) beside PCSX2's "cdwaitdma"
                    std::fprintf(log, "[bench-iop] cdwaitdma lsn %u iop %llu buffered %u\n", seekTo_,
                                 static_cast<unsigned long long>(now_), buffered_);
                return;
            }
            --buffered_;
            // (31/12, bench: PS2X_CD_SECTOR_RESTART, A959: the read-ahead 2-3 sectors ahead in PCSX2, 1 here) the
            // drive's next sector timed again from each sector handed over (as PCSX2 does), not kept when one is due
            static const bool restart = [] { const char *e = std::getenv("PS2X_CD_SECTOR_RESTART"); return e && *e == '1'; }();
            if (restart || !due_[kSectorReady])
                schedule(kSectorReady, readTime_);
            if (log && cdLogOn()) // (31/12) each sector handed over, beside PCSX2's "cdsector" lines
                std::fprintf(log, "[bench-iop] cdsector lsn %u iop %llu buffered %u next %llu\n", seekTo_,
                             static_cast<unsigned long long>(now_), buffered_,
                             static_cast<unsigned long long>(remaining(kSectorReady)));
            ++current_;
            ++seekTo_;
            if (--sectorCount_ == 0)
            {
                setIrq();
                setReady(kReady);
                reading_ = false;
                setStatus(buffered_ < 16 ? kStatusRead : kPause);
                return;
            }
        }
        else
        {
            if (sectorCount_ == 0)
            {
                setIrq();
                setReady(kReady);
                setStatus(kPause);
                return;
            }
            schedule(kRead, buffered_ ? handOver : sectorWait() + handOver);
            return;
        }
        reading_ = true;
        sectorRead_ = disc_.read && disc_.read(current_, sector_.data());
        schedule(kRead, buffered_ ? handOver : sectorWait() + handOver);
    }

    void Cdvd::dmaStarted()
    {
        auto &c = dma_.channel(3);
        if (!(c.bcr >> 16))
            return;
        if (log && cdLogOn()) // (31/12) beside PCSX2's "cddmastart"
            std::fprintf(log, "[bench-iop] cddmastart iop %llu waiting %d blocks %u\n", static_cast<unsigned long long>(now_),
                         waitingDma_ ? 1 : 0, c.bcr >> 16);
        if (waitingDma_)
            schedule(kRead, (blockSize_ / 4u) * 12u); // the sector is buffered: its hand-over's time
    }

    void Cdvd::vblank(double fieldsPerSecond)
    {
        clockFields_ += 1.0;
        if (clockFields_ < fieldsPerSecond)
            return;
        clockFields_ -= fieldsPerSecond;
        if (++clock.second < 60) return;
        clock.second = 0;
        if (++clock.minute < 60) return;
        clock.minute = 0;
        if (++clock.hour < 24) return;
        clock.hour = 0;
        // the month's length: 30 or 31 alternating (July and August both 31), February 28 or 29 (every fourth year)
        const unsigned m = clock.month >= 1 && clock.month <= 12 ? clock.month : 1u;
        const uint8_t days = m == 2 ? (clock.year % 4 == 0 ? 29 : 28) : static_cast<uint8_t>(30 + ((m + (m >> 3)) & 1));
        if (++clock.day <= days) return;
        clock.day = 1;
        if (++clock.month <= 12) return;
        clock.month = 1;
        if (++clock.year < 100) return;
        clock.year = 0;
    }

    // ---- N commands ------------------------------------------------------------------------------------------------

    bool Cdvd::startRead(uint8_t command)
    {
        const bool cdda = command == 0x07 || command == 0x0E, dvdRead = command == 0x08;
        if ((cdda && isDvd()) || (dvdRead && !isDvd()))
        {
            error_ = 0x14; // invalid for this disc
            setReady(kReady | kError);
            setIrq();
            return false;
        }
        seekTo_ = u32At(&nParams_[0]);
        sectorCount_ = u32At(&nParams_[4]);
        const uint32_t oldSpindle = spindle_;
        const uint8_t defaultSpeed = dvdRead ? 3 : cdda ? 5 : (isDvd() ? 3 : 5);
        spindle_ = (nParams_[9] & 0x3F) ? nParams_[9] : ((nParams_[9] & 0x80) | defaultSpeed);
        if (nParams_[9] & 0x40)
            note("read with the nominal (CLV) switch", nParams_[9]);
        bool bad = false;
        switch (spindle_ & kSpindleSpeed)
        {
        case 1: speed_ = 1; break;
        case 2: speed_ = 2; break;
        case 3: speed_ = 4; break;
        case 4: if (dvdRead || isDvd()) bad = true; else speed_ = 12; break;
        case 5: if (dvdRead || isDvd()) bad = true; else speed_ = 24; break;
        default: bad = true; break;
        }
        const uint8_t mode = nParams_[10];
        if (dvdRead)
        {
            bad = bad || mode != 0;
            blockSize_ = 2064;
        }
        else if (cdda)
        {
            if (mode == 0) blockSize_ = 2352;
            else if (mode == 1) blockSize_ = 2368;
            else bad = true;
        }
        else if (isDvd() && mode != 0)
            bad = true;
        else if (mode == 0) blockSize_ = 2048;
        else if (mode == 1) blockSize_ = 2328;
        else if (mode == 2) blockSize_ = 2340;
        else bad = true;
        if (bad)
        {
            spindle_ = oldSpindle;
            error_ = 0x22; // invalid parameter
            action_ = kError;
            setStatus(kStatusSeek);
            setReady(kBusy);
            schedule(kAction, blockSize_ * 12u);
            return false;
        }
        if (!cdda && (sectorCount_ == 0 || seekTo_ >= disc_.sectors))
        {
            error_ = sectorCount_ == 0 ? 0x21 : 0x30;
            action_ = kError;
            setStatus(kStatusSeek);
            setReady(kBusy);
            schedule(kAction, rotationTime(isDvd()));
            return false;
        }
        const bool dvdMode = cdda ? false : (dvdRead || isDvd());
        schedule(kRead, startSeek(seekTo_, dvdMode, !(spindle_ & kSpindleCav) && (oldSpindle & kSpindleCav)));
        sectorRead_ = disc_.read && disc_.read(seekTo_, sector_.data());
        reading_ = true;
        if (log && cdLogOn())
            std::fprintf(log, "[bench-iop] cdread lsn %u sectors %u iop %llu\n", seekTo_, sectorCount_,
                         static_cast<unsigned long long>(now_));
        return true;
    }

    void Cdvd::nCommand(uint8_t command)
    {
        const auto done = [this] {
            nParamCount_ = 0;
        };
        if (!(ready_ & kReady))
        {
            error_ = 0x13; // not ready
            ready_ |= kError;
            setIrq();
            return done();
        }
        nCommand_ = command;
        abort_ = false;
        if (command > 0x00 && ((status_ & kTrayOpen) || !engaged_))
        {
            error_ = engaged_ ? 0x11 : 0x12;
            ready_ |= kError;
            setIrq();
            return done();
        }
        if (command > 0x0F)
        {
            error_ = 0x10;
            ready_ |= kError;
            setIrq();
            return done();
        }
        if (nParameters(command) >= 0 && nParamCount_ != static_cast<uint32_t>(nParameters(command)))
        {
            error_ = 0x22;
            ready_ |= kError;
            setIrq();
            return done();
        }
        switch (command)
        {
        case 0x00: // nop
            setReady(kReady);
            setIrq();
            break;
        case 0x01: // reset
            setReady(kReady);
            sParamCount_ = 0;
            setStatus(kStatusStop);
            spinning_ = false;
            sResult_.fill(0);
            setIrq();
            break;
        case 0x02: // standby: to sector 0
        {
            const uint32_t t = startSeek(0, isDvd(), false);
            schedule(kAction, t);
            setStatus(kStatusSeek);
            action_ = kStandby;
            break;
        }
        case 0x03: // stop
            setReady(kBusy);
            cancelReadAhead();
            setStatus(kSpin);
            schedule(kAction, kIopHz / 6u);
            action_ = kStop;
            break;
        case 0x04: // pause
            cancel(kAction);
            setReady(kReady);
            setIrq();
            setStatus(kPause);
            buffered_ = 0;
            if (!due_[kSectorReady])
                schedule(kSectorReady, readTime_);
            break;
        case 0x05: // seek
            action_ = kSeek;
            schedule(kAction, startSeek(u32At(&nParams_[0]), isDvd(), false));
            setStatus(kStatusSeek);
            break;
        case 0x06:
        case 0x07:
        case 0x08:
        case 0x0E:
            startRead(command);
            break;
        case 0x09: // the table of contents, to DMA channel 3's address
        {
            auto &c = dma_.channel(3);
            std::array<uint8_t, 2048> toc{};
            if (isDvd())
            {
                const bool dual = disc_.dualType != 0;
                const uint8_t head[6] = {static_cast<uint8_t>(dual ? 0x24 : 0x04), 0x02, 0xF2, 0x00,
                                         static_cast<uint8_t>(dual ? 0x41 : 0x86), static_cast<uint8_t>(dual ? 0x95 : 0x72)};
                std::memcpy(toc.data(), head, 6);
                toc[12] = 0x01;
                toc[13] = 0x02;
                toc[14] = dual ? 0x21 : 0x01;
                toc[15] = dual ? 0x10 : 0x00;
                toc[17] = 0x03;
                const uint32_t last = (dual ? disc_.layer1Start : disc_.sectors) + 0x30000u - 1u;
                toc[20] = static_cast<uint8_t>(last >> 24);
                toc[21] = static_cast<uint8_t>(last >> 16);
                toc[22] = static_cast<uint8_t>(last >> 8);
                toc[23] = static_cast<uint8_t>(last);
            }
            else
                note("the table of contents of a CD", 0x09);
            for (uint32_t i = 0; i < toc.size(); i += 4)
                bus_.write32((c.madr + i) & 0x1FFFFFu, toc[i] | (toc[i + 1] << 8) | (toc[i + 2] << 16) | (static_cast<uint32_t>(toc[i + 3]) << 24));
            setIrq();
            dma_.complete(3);
            setReady(kReady);
            setStatus(kPause);
            buffered_ = 0;
            if (!due_[kSectorReady])
                schedule(kSectorReady, readTime_);
            break;
        }
        case 0x0C: // the disc's key
            note("N command (the disc key: answered with zeros)", command);
            key_.fill(0);
            keyXor_ = 0;
            setIrq();
            setStatus(kPause);
            setReady(kReady);
            buffered_ = 0;
            if (!due_[kSectorReady])
                schedule(kSectorReady, readTime_);
            break;
        default: // 0x0F, the spindle; the others, refused above
            setIrq();
            break;
        }
        done();
    }

    // ---- S commands ------------------------------------------------------------------------------------------------

    void Cdvd::sCommand(uint8_t command)
    {
        sCommand_ = command;
        sResult_.fill(0);
        const auto result = [this](unsigned n) {
            sResultCount_ = n;
            sResultPos_ = 0;
            sReady_ &= ~0x40u;
        };
        const auto nvmRead = [this](uint8_t *out, unsigned offset, unsigned n) {
            for (unsigned i = 0; i < n; ++i)
                out[i] = offset + i < nvm.size() ? nvm[offset + i] : 0;
        };
        const auto nvmWrite = [this](const uint8_t *in, unsigned offset, unsigned n) {
            for (unsigned i = 0; i < n; ++i)
                if (offset + i < nvm.size())
                    nvm[offset + i] = in[i];
        };
        // the NVM's layout for BIOS v1.70 and later (the bench's BIOS is v2.00): the configuration blocks, the
        // console and i.LINK ids, the model, the region parameters, the MAC
        constexpr unsigned kConfig0 = 0x270, kConfig1 = 0x2B0, kConfig2 = 0x200, kConsoleId = 0x1F0, kILinkId = 0x1E0,
                           kModel = 0x1B0, kRegion = 0x180, kMac = 0x198;
        switch (command)
        {
        case 0x03: // the mechanism's own commands
            switch (sParams_[0])
            {
            case 0x00: result(4); std::memcpy(sResult_.data(), &mechaVersion, 4); break;
            case 0x30: result(2); sResult_[0] = status_; sResult_[1] = (status_ & kTrayOpen) ? 8 : 0; break;
            case 0x44: result(1); nvmWrite(&sParams_[1], kConsoleId, 8); break;
            case 0x45: result(9); nvmRead(&sResult_[1], kConsoleId, 8); break;
            case 0xFD: result(6); sResult_ = {0, 0x04, 0x12, 0x10, 0x01, 0x30}; break;
            case 0xEF: result(3); sResult_[1] = 0x0F; sResult_[2] = 0x05; break;
            default: result(1); sResult_[0] = 0x81; note("S 0x03 sub-command", sParams_[0]); break;
            }
            break;
        case 0x05: result(1); sticky_ = status_ & kTrayOpen; break; // the tray's change detection reset
        case 0x06: result(1); sResult_[0] = 0x80; note("S command (the tray: answered as unchanged)", command); break;
        case 0x08: // the clock
            result(8);
            sResult_[1] = bcd(clock.second);
            sResult_[2] = bcd(clock.minute);
            sResult_[3] = bcd(clock.hour);
            sResult_[5] = bcd(clock.day);
            sResult_[6] = bcd(clock.month);
            sResult_[7] = bcd(clock.year);
            break;
        case 0x09: result(1); note("S command (the clock written: ignored)", command); break;
        case 0x0A: // the NVM, a 16-bit word, its bytes swapped
        {
            const unsigned word = (sParams_[0] << 8) | sParams_[1];
            if (word < 512)
            {
                result(3);
                nvmRead(&sResult_[1], word * 2u, 2);
                std::swap(sResult_[1], sResult_[2]);
            }
            else
            {
                result(1);
                sResult_[0] = 0xff;
            }
            break;
        }
        case 0x0B:
        {
            result(1);
            const unsigned word = (sParams_[0] << 8) | sParams_[1];
            if (word < 512)
            {
                const uint8_t in[2] = {sParams_[3], sParams_[2]};
                nvmWrite(in, word * 2u, 2);
            }
            else
                sResult_[0] = 0xff;
            break;
        }
        case 0x12: result(9); nvmRead(&sResult_[1], kILinkId, 8); break;
        case 0x13: result(1); nvmWrite(&sParams_[0], kILinkId, 8); break;
        case 0x14: result(1); break;
        case 0x15: result(1); sResult_[0] = 5; break;
        case 0x16: result(1); break;
        case 0x17: result(9); nvmRead(&sResult_[1], kModel + sParams_[0], 8); break;
        case 0x18: result(1); nvmWrite(&sParams_[1], kModel + sParams_[0], 8); break;
        case 0x1A: result(1); sResult_[0] = 1; break; // the boot certified
        case 0x1B: case 0x1C: case 0x24: case 0x29: case 0x31: result(1); break;
        case 0x1E: result(5); sResult_[1] = 0x14; break;
        case 0x20: result(3); sResult_[1] = 0x01; break;
        case 0x22: result(10); break;
        case 0x32: result(2); break;
        case 0x36: // the region parameters
        {
            result(15);
            std::memcpy(&sResult_[1], &mechaVersion, 4);
            nvmRead(&sResult_[3], kRegion, 8);
            sResult_[1] = static_cast<uint8_t>(1u << sResult_[1]);
            sResult_[2] = 0;
            sResult_[11] = sResult_[12] = sResult_[13] = sResult_[14] = 0;
            break;
        }
        case 0x37: result(9); nvmRead(&sResult_[1], kMac, 8); break;
        case 0x38: result(1); nvmWrite(&sParams_[0], kMac, 8); break;
        case 0x3E: result(1); nvmWrite(&sParams_[2], kRegion, 8); break;
        case 0x40: // the configuration opened: read or write, which block area, how many blocks
            result(1);
            configMode_ = sParams_[0];
            configArea_ = sParams_[1];
            configBlocks_ = sParams_[2];
            configIndex_ = 0;
            break;
        case 0x41:
        case 0x42:
        {
            const bool writing = command == 0x42;
            result(writing ? 1 : 16);
            const unsigned limit = configArea_ == 0 ? 4u : configArea_ == 1 ? 2u : 7u;
            const unsigned base = configArea_ == 0 ? kConfig0 : configArea_ == 2 ? kConfig2 : kConfig1;
            if (!writing && configMode_ != 0)
            {
                sResult_[0] = 0x80;
                break;
            }
            if ((writing && configMode_ != 1) || configIndex_ >= configBlocks_)
            {
                if (writing)
                    sResult_[0] = 1;
                break;
            }
            if (configIndex_ >= limit)
                break;
            if (writing)
                nvmWrite(sParams_.data(), base + configIndex_ * 16u, 16);
            else
            {
                nvmRead(sResult_.data(), base + configIndex_ * 16u, 16);
                if (configArea_ == 1 && configIndex_ == 1 && fastBooted)
                    sResult_[2] |= 0x80;
            }
            ++configIndex_;
            break;
        }
        case 0x43: result(1); configMode_ = configArea_ = configBlocks_ = configIndex_ = 0; break;
        default:
            if (command >= 0x80 && command <= 0x94)
            {
                result(1); // the authentication steps (secrman): answered as done
                note("S command (authentication: answered as done)", command);
            }
            else
            {
                result(1);
                sResult_[0] = 0x81;
                note("S command", command);
            }
            break;
        }
        sParamCount_ = 0;
    }

    // ---- registers -------------------------------------------------------------------------------------------------

    bool Cdvd::read(uint32_t address, uint32_t &value)
    {
        if (address < 0x1f402004u || address >= 0x1f402040u)
            return false;
        const unsigned key = address - 0x1f402000u;
        // the disc key's 16 bytes: three groups of five (0x20-0x24, 0x28-0x2C, 0x30-0x34), then 0x38
        for (unsigned group = 0; group < 3; ++group)
        {
            const unsigned first = 0x20u + 8u * group;
            if (key >= first && key < first + 5u)
            {
                value = key_[5u * group + (key - first)];
                return true;
            }
        }
        switch (key)
        {
        case 0x04: value = nCommand_; break;
        case 0x05: value = ready_; break;
        case 0x06: value = error_; error_ = 0; break;
        case 0x07: value = 0; break;
        case 0x08: value = intrStat_; break;
        case 0x0A: value = status_; break;
        case 0x0B: value = sticky_; break;
        case 0x0C: value = bcd(current_ / (60u * 75u)); break;
        case 0x0D: value = bcd((current_ / 75u) % 60u + 2u); break;
        case 0x0E: value = bcd(current_ % 75u); break;
        case 0x0F: value = engaged_ ? (isDvd() ? 0x14u : 0x12u) : 0u; break;
        case 0x13:
        {
            uint32_t s = spindle_ & 0x3Fu;
            if (!s)
                s = isDvd() ? 3 : 5;
            s = isDvd() ? s + 0xFu : s - 1u;
            value = (engaged_ && spinning_) ? s : 0u;
            break;
        }
        case 0x15: value = 0; break;
        case 0x16: value = sCommand_; break;
        case 0x17: value = sReady_; break;
        case 0x18:
            value = 0;
            if (!(sReady_ & 0x40u) && sResultPos_ < sResultCount_)
            {
                value = sResult_[sResultPos_++];
                if (sResultPos_ >= sResultCount_)
                    sReady_ |= 0x40u;
            }
            break;
        case 0x38: value = key_[15]; break;
        case 0x39: value = keyXor_; break;
        case 0x3A: value = decSet_; break;
        default:
            value = 0xFF;
            note("register read", key);
            break;
        }
        return true;
    }

    bool Cdvd::write(uint32_t address, uint32_t v)
    {
        if (address < 0x1f402004u || address >= 0x1f402040u)
            return false;
        const unsigned key = address - 0x1f402000u;
        const uint8_t b = static_cast<uint8_t>(v);
        switch (key)
        {
        case 0x04: nCommand(b); break;
        case 0x05:
            if (nParamCount_ >= 16)
                nParamCount_ = 0;
            nParams_[nParamCount_++] = b;
            break;
        case 0x06: howTo_ = b; break;
        case 0x07: // break: a busy command ends with an abort
            if ((ready_ & kBusy) && !abort_)
                abort_ = true;
            break;
        case 0x08: intrStat_ &= static_cast<uint8_t>(~b); break;
        case 0x09:
            if (b)
                note("where-select (0x09) set", b);
            break;
        case 0x0A: case 0x0F: case 0x14: case 0x18: break;
        case 0x16: sCommand(b); break;
        case 0x17:
            if (sParamCount_ >= 16)
                sParamCount_ = 0;
            sParams_[sParamCount_++] = b;
            break;
        case 0x3A: decSet_ = b; break;
        default: note("register write", key); break;
        }
        return true;
    }
}
