// The CD/DVD library as the native runtime answers it (libcdvd: sceCd*, and sceFsReset): sectors read from the disc
// image, the stream (sceCdSt*) delivered from it, the drive's time modelled at the level the game observes (a read
// takes a PS2 drive's time; a stream read waits for the vblank by which its sectors have arrived). Spec:
// docs/specs/libraries.md section 8.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <cstdlib>
#include <map>
#include <utility>
#include <vector>
#include "bozo/bench_env.h"

namespace bozo::libs
{
    constexpr uint32_t kSectorBytes = 2048;
    // EE cycles a sector takes on a PS2 drive (DVD at 4x; the reference's deterministic mode charges the same:
    // reference/tmb/README.md, the Midtown Suburbs freeze).
    constexpr uint64_t kSectorCycles = 114400;
    // (24/12, bench: PS2X_CD_SECTOR_CYCLES=<cycles>) a sector's time set from a measure of PCSX2's drive (A262: about 17
    // to 18 sectors a field at the disc's middle, where 114,400 gives 43): the default kSectorCycles without it
    inline const uint64_t kSectorCyclesNow = [] {
        const char *e = bench::env("PS2X_CD_SECTOR_CYCLES");
        const unsigned long long v = e && *e ? std::strtoull(e, nullptr, 10) : 0ull;
        return v ? static_cast<uint64_t>(v) : kSectorCycles;
    }();
    constexpr uint64_t kSeekCycles = 29491200; // 100 ms
    // A read's seek, when CdState::seekTime is on: a read that starts kLongSeekSectors or more from the drive's position
    // (either way) waits kLongSeekCycles before its sectors come; a nearer one does not. Measured on PCSX2 with Dragon
    // Quarter's loader (its sceCdSync(1) polled once a frame): reads 15,116 sectors and more away took 3 frames more
    // than nearer ones (570,496 away the same), reads up to 14,925 away no frame more, whatever the distance. (PCSX2's
    // own rule, a 100 ms full seek from 14,764 sectors and a 30 ms one from 16, does not show as such in those frames.)
    constexpr uint32_t kLongSeekSectors = 15000;
    constexpr uint64_t kLongSeekCycles = 16220160; // 55 ms
    constexpr uint32_t kReadDoneKey = 0x84000000u; // the kernel deadline a timed read's callback waits on

    // The game's disc: an ISO 9660 image of 2048-byte sectors (the user's own copy of the game).
    class DiscImage
    {
    public:
        DiscImage() = default;
        ~DiscImage();
        DiscImage(const DiscImage &) = delete; // it owns its files
        DiscImage &operator=(const DiscImage &) = delete;
        bool open(const std::string &path, std::string &error);
        bool isOpen() const { return open_; }
        const std::string &path() const { return path_; }
        uint32_t sectors() const { return sectors_; }
        // ISO 9660 directory lookup, including nested paths and optional ;version suffixes, in the layer's volume
        // (1: a dual-layer DVD's second layer, its extents counted from layer1Start()); lbn is the disc's own sector.
        bool findFile(const std::string &path, uint32_t &lbn, uint32_t &bytes, uint32_t layer = 0);
        // The second layer's start on a dual-layer DVD: its volume descriptor sits at the sector right after the
        // first layer's volume, and its sectors count from 16 before it. False on a single-layer image.
        bool layer1Start(uint32_t &start);
        // Reads `count` sectors from `lbn` into `out`; sectors past the end of the image read as zeros. False when
        // the image cannot be read. A drive that went away and came back (a handheld's memory card or a USB drive after
        // the PC slept) leaves the open file dead for good: a read that fails opens the image again, for up to
        // kReopenSeconds the first time, then once a read until one works.
        bool read(uint32_t lbn, uint32_t count, uint8_t *out);
        static constexpr double kReopenSeconds = 10.0;

        // Data a port lays over the disc (a translation's text, a fixed file), read as the disc's own: its sectors
        // follow the image's last one (sectors() is unchanged, so a stream ends at the disc's end). Only after open():
        // addData answers the data's first sector (0 when the image is not open); replaceFile makes findFile answer
        // that ISO 9660 path (any case, ';version' optional) with the new contents and their size instead of the
        // disc's. Nothing of it is in save states: a port lays the same data again when it starts.
        uint32_t addData(const std::vector<uint8_t> &bytes);
        bool replaceFile(const std::string &path, const std::vector<uint8_t> &bytes);
        // Another image's sectors laid over the disc the same way (another region's disc, for its voices), read from
        // that file when they are asked for instead of being kept in memory: answers the first sector (0 when the
        // image is not open or the file cannot be read). The file stays open as long as this image.
        uint32_t addImage(const std::string &path);
        uint32_t overlaySectors() const { return overlaySectors_; }

    private:
        bool readFile(std::FILE *&file, const std::string &path, uint64_t at, uint32_t sectors, uint8_t *out);
        std::FILE *f_ = nullptr; // null while an open image cannot be opened again (readFile)
        bool open_ = false;
        std::string path_;
        uint32_t sectors_ = 0;
        bool lost_ = false; // the last read failed even after kReopenSeconds
        // What is laid over the disc, in sector order from sectors_: bytes kept here, or another image's file.
        struct Laid { uint32_t first = 0, count = 0; std::vector<uint8_t> bytes; std::FILE *file = nullptr; std::string path; };
        std::vector<Laid> laid_;
        uint32_t overlaySectors_ = 0;
        std::map<std::string, std::pair<uint32_t, uint32_t>> replaced_; // normal path: (first sector, bytes)
    };

    struct CdState
    {
        struct File { uint32_t sector = 0, bytes = 0, position = 0; };
        std::map<int32_t, File> files;
        int32_t nextFile = 3;
        DiscImage disc;
        std::string imagePath; // opened at the first call that needs a sector
        // sceCdReadClock's time: the reference's deterministic clock (2001-06-18 12:00:00) unless the host's.
        bool hostClock = false;
        bool initialized = false;

        // The drive: the last read (sceCdRead) and its error (sceCdGetError).
        int32_t error = 0;
        uint64_t readEnd = 0; // the EE cycle the last read finished
        uint64_t driveStart = 0; // (bench, PS2X_CD_PCSX2_EXACT) the EE cycle the drive started the last read (not saved)
        uint32_t readBytes = 0; // bytes actually copied by the current native read
        // Native SDK completion registration; no private SDK worker/semaphores.
        uint32_t callback = 0, callbackGp = 0, callbackStack = 0;
        bool callbackConfigured = false;
        // Off (the reference's timing): sceCdRead charges the drive's time to its caller and queues the callback as
        // it returns. On: sceCdRead returns at once and the callback runs when the drive's time has passed, as on a
        // PS2; the caller's other threads run meanwhile (JC2's menu clears a pointer the read's callback then sets).
        bool timedCompletion = false;
        // A port's choice. Off: sceCdRead, sceCdReadIOPm and sceCdSeek take no drive time: the PC reads its disc at
        // once. In real time, a load the game makes with them leaps the EE clock by the drive's time within one frame,
        // and sound made on that clock (a port's own compiled sound driver) leaps with it: what the leap made is cut to
        // keep the sound on the host's time, so the music skips ahead. That was Dark Cloud's MIDI music: 0.7 to 0.9 s
        // a load in its attract demo. The stream (sceCdSt*) keeps the drive's pace either way.
        bool driveTime = true;
        // A port's choice. Off: a read takes its sectors' time wherever it starts. On: a read far from where the drive
        // is seeks first (kLongSeekSectors, kLongSeekCycles): the read ends that much later (sceCdSync busy, its
        // callback after it), whether timedCompletion is on or not; its sectors' time is charged as timedCompletion
        // says. A game that asks for a file and goes on (Dragon Quarter's loader polls sceCdSync(1) once a frame)
        // sees it arrive frames later, as on PCSX2.
        bool seekTime = false;
        uint32_t head = 0; // the sector after the drive's last read or seek (seekTime)

        // (25/12, bench: PS2X_CD_PCSX2_EXACT=1) PCSX2's drive (CDVD.cpp: cdvdStartSeek, cdvdSectorReady,
        // cdvdReadInterrupt) followed event by event in IOP cycles (an EE cycle is 1/8 of one): its read-ahead of up to
        // 16 sectors, its seeks, its rotational wait, its sector time by speed and by place on the disc (CAV)
        struct Pcsx2Drive
        {
            bool spinning = true;
            uint32_t current = 0;      // CurrentSector
            uint32_t buffered = 0;     // nextSectorsBuffered
            int64_t sectorReadyAt = -1; // the IOP cycle of the next IopEvt_CdvdSectorReady, -1 none
            uint32_t spindl = 0x83, readTime = 0, rotSpeed = 0;
        } pcsx2;

        // The stream (sceCdStInit / sceCdStStart / sceCdStRead / sceCdStStop).
        uint32_t ringSectors = 0, banks = 0, iopBuffer = 0;
        bool streaming = false;
        uint32_t streamLbn = 0;      // the stream's first sector
        uint32_t delivered = 0;      // sectors handed to the game so far
        // Free mode: sectors read into the ring so far, as of `producedAt` (the drive reads at its pace from
        // sceCdStStart and pauses while the ring is full).
        uint64_t produced = 0, producedAt = 0;
        bool paused = false;
        // A blocked sceCdStRead, finished as its thread resumes.
        uint32_t pendingSectors = 0, pendingBuffer = 0, pendingError = 0;
        // A port's choice: a sceCdStRead that does not wait (mode 0) brings all the sectors asked for or none, as a
        // console's drive fills the stream's ring a bank at a time (the ring here fills a sector at a time). Amplitude's
        // movie player resumes its demux at `buffer + 0x4000 - bytes left`, taking a short read for a whole one: it
        // skipped a sector, with a sound packet in it.
        bool wholeStreamReads = false;

        // Brings the drive's reading up to `cycle`.
        void advance(uint64_t cycle)
        {
            if (cycle <= producedAt)
                return;
            if (paused)
            {
                producedAt = cycle;
                return;
            }
            const uint64_t room = delivered + ringSectors > produced ? delivered + ringSectors - produced : 0;
            const uint64_t n = (cycle - producedAt) / kSectorCyclesNow;
            if (n >= room)
            {
                produced += room;
                producedAt = cycle; // full: the drive waits for the game
            }
            else
            {
                produced += n;
                producedAt += n * kSectorCyclesNow;
            }
        }
        // The cycle by which the ring holds `sectors` past those delivered (the drive keeps reading meanwhile).
        uint64_t readyAt(uint32_t sectors) const
        {
            const uint64_t want = delivered + sectors;
            return want <= produced ? producedAt : producedAt + (want - produced) * kSectorCyclesNow;
        }
    };

    struct CdState;
    // (27/12, bench) a read through PCSX2's drive model (PS2X_CD_PCSX2_EXACT) for a library the port answers itself: the
    // EE cycle it ends, started at `startEe` (cd.cpp).
    uint64_t pcsx2DriveRead(CdState &cd, uint64_t startEe, uint32_t lbn, uint32_t n, uint32_t spin = 0);
    // (29/12, bench: PS2X_CD_MODULE_TIMED) the IOP loader's read of a module from the disc: its end (EE cycles), nowEe when off
    class Libraries;
    uint64_t cdModuleReadEnd(Libraries &l, uint64_t nowEe, const std::string &path);
    class Libraries;
    // (27/12, bench) Sofdec's preparation of a film as PCSX2 shows it (cd.cpp): whether it is on (PS2X_SOFDEC_PREP=1), and
    // the EE cycle a film started now at `lbn` is ready (its input buffer read through PCSX2's drive, then its decoder).
    bool sofdecPreparation();
    double sofdecClockDelayFields();
    double sofdecEndMarginSamples();
    // (28/12, bench) the IOP sound driver's output blocks (CRI's ADX driver, its PSM on core 1's AutoDMA): their grid set
    // from the game's request that starts it, and the field a film's sound is seen ended (cd.cpp)
    void sofdecNoteSoundStart(uint64_t eeCycle);
    // (30/12, the bench IOP) the ADX driver's block grid from the IOP itself: a block's start (an AutoDMA transfer of
    // the SPU2's core 1 once its output runs), in IOP cycles (EE cycles / 8)
    void sofdecSetGrid(uint64_t iopCycle);
    // (30/12, bench IOP, A839) the drive Sofdec's preparation reads through (sofdecReadyAt): the bench IOP's own, its
    // state copied in before the read (the native drive's state is not moved when the game reads through the IOP)
    using SofdecDriveSource = void (*)(CdState::Pcsx2Drive &drive);
    void setSofdecDriveSource(SofdecDriveSource source);
    uint64_t sofdecEndTicks(uint64_t playVblankEe, uint64_t fieldEe, uint64_t samples);
    uint64_t sofdecReadyAt(Libraries &l, uint32_t lbn, uint32_t bufferSectors = 512);
}
