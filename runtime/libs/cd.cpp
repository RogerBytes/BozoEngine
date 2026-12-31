// libcdvd (libraries.md section 8): the disc image's sectors, the stream, the drive's time. What TMB calls: sceCdInit,
// sceCdMmode, sceCdDiskReady, sceFsReset, sceCdReadClock, sceCdRead, sceCdSync, sceCdGetError, sceCdStInit,
// sceCdStStart, sceCdStRead, sceCdStStop, sceCdStPause, sceCdStResume.
#include "bozo/libs/libraries.h"

#include "bozo/app/frame_waits.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/ops_mem.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <cstring>
#include <ctime>
#include <vector>
#include <cctype>
#include "bozo/bench_env.h"

namespace bozo::libs
{
    uint64_t sofdecGridIop(); // (29/12) the ADX driver's block grid (IOP cycles), 0 before its output starts
    struct IopTiming { uint64_t work = 0, adx = 0, call = 0; bool ok = false; };
    const IopTiming &iopTiming(); // (29/12) the IOP's timing the bench measured (below)
    uint64_t cdDriveStartEe(Libraries &l, uint64_t nowEe, uint32_t lbn); // (29/12) PS2X_CD_IOP_MOMENT's drive start, 0 when off

    // ---- DiscImage -----------------------------------------------------------------------------------------------

    namespace
    {
        bool seek(std::FILE *f, uint64_t at)
        {
#ifdef _WIN32
            return _fseeki64(f, static_cast<long long>(at), SEEK_SET) == 0;
#else
            return fseeko(f, static_cast<off_t>(at), SEEK_SET) == 0;
#endif
        }

        // An ISO 9660 path's parts, upper case, without a device ("cdrom0:"), "." parts or ';version' suffixes.
        std::vector<std::string> pathParts(const std::string &path)
        {
            std::string clean = path;
            for (char &c : clean) if (c == '\\') c = '/';
            if (const auto colon = clean.find(':'); colon != std::string::npos) clean.erase(0, colon + 1);
            std::vector<std::string> parts;
            for (size_t at = 0; at < clean.size();) {
                const size_t end = clean.find('/', at);
                auto part = clean.substr(at, end == std::string::npos ? end : end - at);
                if (const size_t version = part.find(';'); version != std::string::npos) part.resize(version);
                for (char &c : part) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (!part.empty() && part != ".") parts.push_back(part);
                if (end == std::string::npos) break;
                at = end + 1;
            }
            return parts;
        }

        std::string joined(const std::vector<std::string> &parts)
        {
            std::string path;
            for (const auto &part : parts) path += "/" + part;
            return path;
        }
    }

    static uint64_t fileBytes(std::FILE *file)
    {
#ifdef _WIN32
        _fseeki64(file, 0, SEEK_END);
        return static_cast<uint64_t>(_ftelli64(file));
#else
        fseeko(file, 0, SEEK_END);
        return static_cast<uint64_t>(ftello(file));
#endif
    }

    DiscImage::~DiscImage()
    {
        if (f_)
            std::fclose(f_);
        for (const Laid &laid : laid_)
            if (laid.file)
                std::fclose(laid.file);
    }

    bool DiscImage::open(const std::string &path, std::string &error)
    {
        if (f_)
            std::fclose(f_);
        f_ = std::fopen(path.c_str(), "rb");
        open_ = f_ != nullptr;
        if (!f_)
        {
            error = "cannot open the disc image " + path;
            return false;
        }
        path_ = path;
        lost_ = false;
        sectors_ = static_cast<uint32_t>(fileBytes(f_) / kSectorBytes);
        // An ISO 9660 image has its primary volume descriptor at sector 16 ("\1CD001").
        uint8_t pvd[kSectorBytes];
        if (!read(16, 1, pvd) || pvd[0] != 1 || std::string(reinterpret_cast<char *>(pvd + 1), 5) != "CD001")
        {
            error = path + " is not an ISO 9660 image (no primary volume descriptor at sector 16)";
            if (f_)
                std::fclose(f_);
            f_ = nullptr;
            open_ = false;
            return false;
        }
        return true;
    }

    bool DiscImage::readFile(std::FILE *&file, const std::string &path, uint64_t at, uint32_t sectors, uint8_t *out)
    {
        const auto once = [&] { return file && seek(file, at) && std::fread(out, kSectorBytes, sectors, file) == sectors; };
        if (once())
        {
            lost_ = false;
            return true;
        }
        const auto from = std::chrono::steady_clock::now();
        if (!lost_)
            std::fprintf(stderr, "[disc] cannot read %s: opening it again\n", path.c_str());
        for (;;)
        {
            if (file)
                std::fclose(file);
            file = std::fopen(path.c_str(), "rb");
            const double waited = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
            if (once())
            {
                std::fprintf(stderr, "[disc] read again after %.1f s\n", waited);
                lost_ = false;
                return true;
            }
            // An image that opens but ends before these sectors is cut short: waiting does not help.
            const bool cut = file && fileBytes(file) < at + static_cast<uint64_t>(sectors) * kSectorBytes && fileBytes(file) != 0u;
            if (lost_ || cut || waited >= kReopenSeconds)
            {
                if (!lost_)
                    std::fprintf(stderr, "[disc] still unreadable after %.1f s\n", waited);
                lost_ = true;
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }

    bool DiscImage::read(uint32_t lbn, uint32_t count, uint8_t *out)
    {
        if (!isOpen())
            return false;
        const app::FrameWait wait(app::FrameWait::Files);
        std::memset(out, 0, static_cast<size_t>(count) * kSectorBytes);
        if (lbn < sectors_)
        {
            const uint32_t n = std::min(count, sectors_ - lbn);
            if (!readFile(f_, path_, static_cast<uint64_t>(lbn) * kSectorBytes, n, out))
                return false;
        }
        // What is laid over the disc (addData, addImage), after the image's sectors.
        const uint64_t end = uint64_t(lbn) + count;
        if (end <= sectors_)
            return true;
        auto laid = std::upper_bound(laid_.begin(), laid_.end(), lbn,
                                     [](uint32_t sector, const Laid &l) { return sector < l.first; });
        if (laid != laid_.begin())
            --laid;
        for (; laid != laid_.end() && laid->first < end; ++laid)
        {
            const uint64_t first = std::max<uint64_t>(lbn, laid->first);
            const uint64_t last = std::min<uint64_t>(end, uint64_t(laid->first) + laid->count);
            if (first >= last)
                continue;
            uint8_t *to = out + (first - lbn) * kSectorBytes;
            const uint64_t from = (first - laid->first) * kSectorBytes;
            const size_t n = static_cast<size_t>(last - first);
            if (laid->path.empty())
                std::memcpy(to, laid->bytes.data() + from, n * kSectorBytes);
            else if (!readFile(laid->file, laid->path, from, static_cast<uint32_t>(n), to))
                return false;
        }
        return true;
    }

    uint32_t DiscImage::addData(const std::vector<uint8_t> &bytes)
    {
        if (!open_)
            return 0;
        const uint32_t sector = sectors_ + overlaySectors();
        Laid laid;
        laid.first = sector;
        // Whole sectors, and a sector of its own even for no bytes.
        laid.count = static_cast<uint32_t>(std::max<size_t>(1, (bytes.size() + kSectorBytes - 1) / kSectorBytes));
        laid.bytes.reserve(static_cast<size_t>(laid.count) * kSectorBytes);
        laid.bytes = bytes;
        laid.bytes.resize(static_cast<size_t>(laid.count) * kSectorBytes, 0);
        overlaySectors_ += laid.count;
        laid_.push_back(std::move(laid));
        return sector;
    }

    uint32_t DiscImage::addImage(const std::string &path)
    {
        if (!open_)
            return 0;
        std::FILE *file = std::fopen(path.c_str(), "rb");
        if (!file)
            return 0;
        const uint64_t count = fileBytes(file) / kSectorBytes;
        if (count == 0 || uint64_t(sectors_) + overlaySectors_ + count > UINT32_MAX)
        {
            std::fclose(file);
            return 0;
        }
        Laid laid;
        laid.first = sectors_ + overlaySectors_;
        laid.count = static_cast<uint32_t>(count);
        laid.file = file;
        laid.path = path;
        overlaySectors_ += laid.count;
        laid_.push_back(std::move(laid));
        return laid_.back().first;
    }

    bool DiscImage::replaceFile(const std::string &path, const std::vector<uint8_t> &bytes)
    {
        const auto parts = pathParts(path);
        if (!open_ || parts.empty())
            return false;
        replaced_[joined(parts)] = {addData(bytes), static_cast<uint32_t>(bytes.size())};
        return true;
    }

    bool DiscImage::layer1Start(uint32_t &start)
    {
        uint8_t pvd[kSectorBytes];
        if (!read(16, 1, pvd))
            return false;
        const uint32_t layer0 = uint32_t(pvd[80]) | uint32_t(pvd[81]) << 8 | uint32_t(pvd[82]) << 16 | uint32_t(pvd[83]) << 24;
        if (layer0 <= 16 || layer0 >= sectors_ || !read(layer0, 1, pvd) || pvd[0] != 1 ||
            std::string(reinterpret_cast<char *>(pvd + 1), 5) != "CD001")
            return false;
        start = layer0 - 16;
        return true;
    }

    bool DiscImage::findFile(const std::string &path, uint32_t &lbn, uint32_t &bytes, uint32_t layer)
    {
        const auto word = [](const uint8_t *p) {
            return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
        };
        const auto normal = [](std::string value) {
            const size_t version = value.find(';');
            if (version != std::string::npos) value.resize(version);
            for (char &c : value) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            return value;
        };
        const std::vector<std::string> parts = pathParts(path);
        if (parts.empty()) return false;
        if (layer == 0)
            if (const auto replaced = replaced_.find(joined(parts)); replaced != replaced_.end()) {
                lbn = replaced->second.first; bytes = replaced->second.second;
                return true;
            }
        uint32_t base = 0;
        if (layer > 1 || (layer == 1 && !layer1Start(base))) return false;
        uint8_t pvd[kSectorBytes];
        if (!read(base + 16, 1, pvd) || pvd[156] < 34) return false;
        uint32_t sector = base + word(pvd + 158), size = word(pvd + 166);
        for (size_t part = 0; part < parts.size(); ++part) {
            if (!size || size > 8u * 1024 * 1024) return false;
            const uint32_t count = (size + kSectorBytes - 1) / kSectorBytes;
            if (sector >= sectors_ || count > sectors_ - sector) return false;
            std::vector<uint8_t> directory(size_t(count) * kSectorBytes);
            if (!read(sector, count, directory.data())) return false;
            bool found = false;
            for (size_t at = 0; at < size;) {
                const uint32_t length = directory[at];
                if (!length) { at = (at / kSectorBytes + 1) * kSectorBytes; continue; }
                if (length < 34 || at + length > size) return false;
                const uint8_t *record = directory.data() + at;
                if (33u + record[32] > length) return false;
                const std::string name(reinterpret_cast<const char *>(record + 33), record[32]);
                if (normal(name) == parts[part]) {
                    if (part + 1 < parts.size() && !(record[25] & 2)) return false;
                    sector = base + word(record + 2); size = word(record + 10); found = true; break;
                }
                at += length;
            }
            if (!found) return false;
        }
        lbn = sector; bytes = size;
        return true;
    }

    bool discRead(Libraries &l, uint32_t lbn, uint32_t count, uint8_t *out)
    {
        CdState &cd = l.cd;
        if (!cd.disc.isOpen())
        {
            std::string err;
            if (cd.imagePath.empty() || !cd.disc.open(cd.imagePath, err))
                return false;
        }
        return cd.disc.read(lbn, count, out);
    }

    // ---- The library ---------------------------------------------------------------------------------------------

    namespace
    {
        // Copies `count` sectors from `lbn` to guest memory at `to`. False when the disc cannot be read.
        bool sectors(Libraries &l, uint32_t lbn, uint32_t count, std::vector<uint8_t> &data)
        {
            CdState &cd = l.cd;
            if (!cd.disc.isOpen())
            {
                std::string err;
                if (cd.imagePath.empty() || !cd.disc.open(cd.imagePath, err))
                    return false;
            }
            data.resize(static_cast<size_t>(count) * kSectorBytes);
            return cd.disc.read(lbn, count, data.data());
        }

        bool sectorsTo(Libraries &l, Guest &g, uint32_t lbn, uint32_t count, uint32_t to)
        {
            std::vector<uint8_t> data;
            if (!sectors(l, lbn, count, data))
                return false;
            g.write(to, data.data(), static_cast<uint32_t>(data.size()));
            return true;
        }

        uint8_t bcd(int v) { return static_cast<uint8_t>((v / 10) * 16 + v % 10); }

        // sceCdInit(mode), sceCdMmode(media): 1. sceCdDiskReady(mode): 2 (ready). sceFsReset(): 0.
        void init(Libraries &l, Guest &g) { l.cd.initialized=g.arg(0)!=2;l.cd.error=0;g.ret(1); }
        void status(Libraries &l, Guest &g)
        {
            // Public SDK status values from libcdvd-common.h. These describe
            // the native file job, not an addressable console device bank.
            const auto &cd=l.cd;
            g.ret(!cd.initialized?0:cd.error?0x20:(cd.streaming || l.now(g)<cd.readEnd)?6:0x0a);
        }
        void readPosition(Libraries &l, Guest &g)
        {
            // The SDK reports a byte offset only while the read command is
            // active. Our native read copies the complete job before returning;
            // completion clears its observable position, not the last sector.
            g.retU(l.now(g)<l.cd.readEnd?l.cd.readBytes:0);
        }
        void mmode(Libraries &, Guest &g) { g.ret(1); }
        void diskReady(Libraries &, Guest &g) { g.ret(2); }
        void fsReset(Libraries &, Guest &g) { g.ret(0); }

        // (25/12, bench: PS2X_CD_RPC_S / PS2X_CD_RPC_N = <EE cycles>) the caller waits that long, the other threads
        // running: on the PS2 these calls are RPCs to the IOP's CD servers, S commands (0x2064B2C0: sceCdGetError,
        // sceCdMmode, sceCdGetDiskType, sceCdBreak, sceCdReadClock) and N commands (0x2064B280: sceCdNcmdDiskReady),
        // the game's thread blocked from WaitSema to the reply. PCSX2 (A385, A400): S median 410,000-426,000 cycles
        // (calls just after a vsync, replies 0.08 field later), N median 45,600 (12,000 to 910,000: hypothesis, the
        // IOP's own scheduling). Answered at once natively, the game's thread never lost that time (doc 14).
        uint64_t rpcCycles(char kind)
        {
            static const uint64_t s = [] { const char *e = bench::env("PS2X_CD_RPC_S"); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; }();
            static const uint64_t n = [] { const char *e = bench::env("PS2X_CD_RPC_N"); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; }();
            return kind == 'S' ? s : n;
        }
        // (28/12, bench: PS2X_CD_RPC_S_IOP=1, A696 beside A684) an S command's reply as PCSX2 gives it: the IOP's CD
        // server answers about 6,500 IOP cycles after the request, but not before the IOP's own work after each vblank
        // start is done, about 60,000 IOP cycles into the field (requests at +4,400 answered at +55,800 and +64,600,
        // one at +58,500 at +65,000; a constant 426,000 EE cycles answered the late one 0.45 field late, and the boot's
        // file loads came a field early, 4 fields over the boot)
        uint64_t rpcSWait(Libraries &l, Guest &g)
        {
            static const bool iop = [] { const char *e = bench::env("PS2X_CD_RPC_S_IOP"); return e && *e == '1'; }();
            if (!iop || !l.dispatcher())
                return rpcCycles('S');
            const ee::Kernel &k = l.dispatcher()->kernel();
            const uint64_t now = l.now(g), field = k.field();
            uint64_t vblank = k.nextVblankStart();
            while (field && vblank > now)
                vblank -= field; // the last vblank start at or before now
            const uint64_t busyEnd = vblank + 60000u * 8u, soonest = now + 6500u * 8u;
            return (busyEnd > soonest ? busyEnd : soonest) - now;
        }
        template <void (*F)(Libraries &, Guest &), char K> void withRpc(Libraries &l, Guest &g)
        {
            F(l, g);
            blockForCycles(l, g, K == 'S' ? rpcSWait(l, g) : rpcCycles(K));
        }

        void ncmdDiskReady(Libraries &l, Guest &g) { g.ret(l.now(g) < l.cd.readEnd ? 6 : 2); }
        void syncS(Libraries &, Guest &g) { g.ret(0); }
        void diskType(Libraries &l, Guest &g) { g.ret(l.cd.disc.isOpen() || !l.cd.imagePath.empty() ? 0x14 : 0); }

        void breakCommand(Libraries &l, Guest &g)
        {
            const uint64_t now = l.now(g);
            if (now < l.cd.readEnd)
            {
                l.cd.readEnd = now;
                l.cd.error = 1;
            }
            g.ret(1);
        }

        void seek(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            cd.error = 0;
            g.cycles = l.callCycles(cd.driveTime ? kSeekCycles : 0);
            cd.readEnd = l.now(g) + g.cycles;
            cd.head = g.arg(0);
            if (cd.callback)
            {
                ee::QueuedHandler h;
                h.kind = ee::kInvokeLibraryCall;
                h.pc = cd.callback;
                h.gp = cd.callbackGp;
                h.sp = cd.callbackStack;
                h.a[0] = 4;
                l.queueHandler(h, Resume{});
            }
            g.ret(1);
        }

        void callback(Libraries &l, Guest &g)
        {
            // The SDK refuses replacement while a read is in progress.
            if(l.now(g)<l.cd.readEnd) { g.ret(0); return; }
            const auto old=l.cd.callback;
            l.cd.callback=g.arg(0);l.cd.callbackGp=g.context()->r[28].uw[0];
            g.ret(static_cast<int32_t>(old));
        }

        void initCallback(Libraries &l, Guest &g)
        {
            if(l.cd.callbackConfigured) { g.ret(0); return; }
            // sceCdInitEeCB(priority, stack, stack_bytes): native completion uses
            // the handler queue. Keep its caller-supplied stack, without an EE
            // SDK worker waiting on private semaphore globals.
            const uint32_t stack=g.arg(1),bytes=g.arg(2);
            if(g.arg(0)>=ee::kPriorities || !bytes || stack>0xffffffffu-bytes ||
               !g.runtime().memory.hostPointer(stack,bytes)) { g.ret(-1); return; }
            l.cd.callbackStack=stack+bytes;l.cd.callbackConfigured=true;g.ret(1);
        }

        // sceCdReadClock(sceCdCLOCK *): stat, second, minute, hour, pad, day, month, year (BCD); 1.
        void readClock(Libraries &l, Guest &g)
        {
            int sec = 0, min = 0, hour = 12, day = 18, month = 6, year = 1; // the reference's deterministic clock
            if (l.cd.hostClock)
            {
                const std::time_t t = std::time(nullptr);
                if (const std::tm *tm = std::localtime(&t))
                {
                    sec = tm->tm_sec;
                    min = tm->tm_min;
                    hour = tm->tm_hour;
                    day = tm->tm_mday;
                    month = tm->tm_mon + 1;
                    year = tm->tm_year % 100;
                }
            }
            static const bool eventLog = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
            if (eventLog) // the bench (20/12, E13): the console's clock as the game reads it, set beside PCSX2's
                std::fprintf(stderr, "[bench] event clock %02d-%02d-%02d %02d:%02d:%02d frame %llu\n", year, month, day, hour, min,
                             sec, static_cast<unsigned long long>(bozo::g_benchFrame));
            const uint8_t c[8] = {0, bcd(sec), bcd(min), bcd(hour), 0, bcd(day), bcd(month), bcd(year)};
            g.write(g.arg(0), c, 8);
            g.ret(1);
        }

        // The seek before a read at `lbn` (CdState::seekTime; 0 when off, or near where the drive is).
        uint64_t seekCycles(const CdState &cd, uint32_t lbn)
        {
            const uint32_t distance = lbn > cd.head ? lbn - cd.head : cd.head - lbn;
            // (24/12, bench: PS2X_CD_PCSX2_SEEK=1) PCSX2's seeks for a DVD: 100 ms from 14,764 sectors away, 30 ms from 16
            static const bool pcsx2Seek = [] { const char *e = bench::env("PS2X_CD_PCSX2_SEEK"); return e && *e == '1'; }();
            if (pcsx2Seek && cd.driveTime)
                return distance >= 14764u ? 29491200u : distance >= 16u ? 8847360u : 0u;
            return cd.seekTime && distance >= kLongSeekSectors ? kLongSeekCycles : 0;
        }

        // PCSX2's figures (CDVD_internal.h): a DVD's sectors a second at x1, its rotations a minute, its seeks.
        constexpr float kPsxClk = 36864000.0f;
        constexpr uint32_t kDvdSectorsPerSecond = 675, kDvdMaxRotationX1 = 1515, kDvdSectors = 2298496;
        constexpr uint32_t kFullSeekIop = 3686400, kFastSeekIop = 1105920, kFastSeekDelta = 14764, kContiguousDelta = 16;
        constexpr uint32_t kSectorDmaIop = (2064 / 4) * 12; // (BlockSize / 4) * 12, a DVD's 2064-byte block
        constexpr int64_t kPieceGapIop = 12964;
        // (A323/A330) PCSX2's sector-ready events run late by its IOP's event checks: 98.5 IOP cycles a sector on average
        // (14,565 sectors of partie5's reads), each next one counted from the late one
        constexpr int64_t kSectorLateIop = 98; // (A323) between two pieces of one read, the driver's own time

        uint32_t pcsx2Speed(uint32_t spindl)
        {
            switch (spindl & 7) { case 1: return 1; case 2: return 2; default: return 4; }
        }

        // cdvdBlockReadTime(MODE_DVDROM) for a read at `lsn`
        uint32_t pcsx2ReadTime(uint32_t spindl, uint32_t lsn)
        {
            const float speed = static_cast<float>(pcsx2Speed(spindl));
            if (spindl & 0x80)
            {
                const float sectorSpeed = ((static_cast<float>(lsn) / static_cast<float>(kDvdSectors)) * 0.60f) + 0.40f;
                return static_cast<uint32_t>(static_cast<int>(kPsxClk / (static_cast<float>(kDvdSectorsPerSecond) * speed * sectorSpeed)));
            }
            return static_cast<uint32_t>(kPsxClk / static_cast<float>(kDvdSectorsPerSecond * std::min(speed, 1.6f)));
        }

        // cdvdRotationTime(MODE_DVDROM)
        uint32_t pcsx2Rotation(uint32_t spindl, uint32_t lsn)
        {
            const float speed = static_cast<float>(pcsx2Speed(spindl));
            if (spindl & 0x80)
            {
                const float rps = static_cast<float>(kDvdMaxRotationX1) * speed / 60.0f;
                return static_cast<uint32_t>((kPsxClk / 1000.0f) * (1000.0f / rps));
            }
            const float sectorSpeed = (1.0f - ((static_cast<float>(lsn) / static_cast<float>(kDvdSectors)) * 0.60f)) + 0.40f;
            const float rps = static_cast<float>(static_cast<float>(kDvdMaxRotationX1) * std::min(speed, 1.6f) * sectorSpeed) / 60.0f;
            return static_cast<uint32_t>((kPsxClk / 1000.0f) * (1000.0f / rps));
        }

        // The game's sceCdRMode.spindlctrl as the drive gets it (cdvdman's byte 9; PCSX2's SpindlCtrl). (25/12)
        // measured on partie5 (A312, A317): the game's 0 gives 0x02 (CLV x2), its 1 gives 0x83 (CAV x4); read in the
        // events (PS2X_EVENT_LOG: "spin" beside PCSX2's "spindl").
        uint32_t pcsx2Spindl(uint32_t spin)
        {
            if (const char *e = bench::env("PS2X_CD_SPINDL_MAP")) // "game=drive,..." in hex, e.g. "0=83,1=2"
            {
                for (const char *c = e; *c;)
                {
                    char *end = nullptr;
                    const unsigned long from = std::strtoul(c, &end, 16);
                    if (!end || *end != '=') break;
                    const unsigned long to = std::strtoul(end + 1, &end, 16);
                    if (from == spin) return static_cast<uint32_t>(to);
                    if (!end || *end != ',') break;
                    c = end + 1;
                }
            }
            // (A317 beside A312) the game's spindlctrl 0 reaches PCSX2's drive as 0x02 (CLV x2), its 1 (its first read
            // only) as 0x83 (CAV x4)
            if (spin == 0)
                return 0x02;
            if (spin == 1)
                return 0x83;
            return (spin & 0x3F) ? spin : ((spin & 0x80) | 3);
        }

        // The IOP cycles from `now` (IOP) to the end of a read of n sectors at lsn by PCSX2's drive (its state moved on).
        uint64_t pcsx2Read(CdState::Pcsx2Drive &d, int64_t now, uint32_t lsn, uint32_t n, uint32_t spindl)
        {
            auto advanceTo = [&](int64_t t) {
                while (d.sectorReadyAt >= 0 && d.sectorReadyAt <= t)
                {
                    const int64_t at = d.sectorReadyAt;
                    if (d.buffered < 16)
                        ++d.buffered;
                    d.sectorReadyAt = d.buffered < 16 ? at + d.readTime + kSectorLateIop : -1;
                }
            };
            // CDVDSECTORREADY_INT: never moves a sector-ready event already waiting (A317: read as moved, 39.5 fields
            // a 512-sector read against PCSX2's 34)
            auto sectorReadyIn = [&](int64_t at) {
                if (d.sectorReadyAt < 0)
                    d.sectorReadyAt = at;
            };
            advanceTo(now);
            const uint32_t oldSpindl = d.spindl, oldRot = d.rotSpeed ? d.rotSpeed : pcsx2Rotation(oldSpindl, d.current);
            d.spindl = spindl;
            uint32_t delta = lsn > d.current ? lsn - d.current : d.current - lsn;
            int64_t seek = 0;
            bool seeking = false;
            d.rotSpeed = pcsx2Rotation(spindl, lsn);
            d.readTime = pcsx2ReadTime(spindl, lsn);
            int64_t speedChange = 0;
            const bool toClv = !(spindl & 0x80) && (oldSpindl & 0x80);
            if (d.spinning && toClv)
            {
                const float oldRpm = (kPsxClk / static_cast<float>(oldRot)) * 60.0f;
                const float newRpm = (kPsxClk / static_cast<float>(d.rotSpeed)) * 60.0f;
                speedChange = static_cast<int>((kPsxClk / 1000.0f) * (0.054950495049505f * std::abs(newRpm - oldRpm)));
                d.buffered = 0;
                d.sectorReadyAt = -1;
            }
            bool done = false;
            if (!d.spinning)
            {
                seek = static_cast<int64_t>(kPsxClk) / 3;
                d.spinning = true;
                d.buffered = 0;
                sectorReadyIn(now + seek + d.readTime);
            }
            else if (delta >= kContiguousDelta)
            {
                d.buffered = 0;
                d.sectorReadyAt = -1;
                seek = delta >= kFastSeekDelta ? kFullSeekIop : kFastSeekIop;
                seeking = true;
            }
            else if (!speedChange)
            {
                if (delta == 0)
                {
                    if (!d.buffered)
                    {
                        if (d.sectorReadyAt >= 0)
                            seek = (d.sectorReadyAt - now) + kSectorDmaIop;
                        else
                            delta = 1;
                    }
                    else
                    {
                        seek = kSectorDmaIop;
                        done = true;
                    }
                }
                else if (delta >= d.buffered)
                {
                    d.buffered = 0;
                    d.sectorReadyAt = -1;
                }
                else
                    d.buffered -= delta;
            }
            if (!done)
            {
                seek += speedChange;
                if (delta && !seeking && !d.buffered)
                {
                    seek += d.rotSpeed / 2 + d.readTime;
                    sectorReadyIn(now + seek);
                    seek += kSectorDmaIop;
                }
                else if (!seeking)
                {
                    if (d.sectorReadyAt < 0)
                    {
                        seek += d.readTime;
                        sectorReadyIn(now + seek);
                    }
                    seek += kSectorDmaIop;
                }
                else
                    sectorReadyIn(now + seek);
            }
            // cdvdReadInterrupt, read by read: a buffered sector handed over (its DMA's time), else the next one waited for
            {
                // (29/12, the bench's steps: a read's time apart from PCSX2's, its seek's figures beside PCSX2's
                // "cdseek" line) the same figures, at the same point of the same logic
                static const bool ev = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
                if (ev)
                    std::fprintf(stderr, "[bench] event cdseek lsn %u from %u delta %u seeking %d spinning %d buffered %u readtime %u rot %u seek %lld iop %lld\n",
                                 lsn, d.current, delta, seeking ? 1 : 0, d.spinning ? 1 : 0, d.buffered, d.readTime, d.rotSpeed,
                                 static_cast<long long>(seek), static_cast<long long>(now));
            }
            int64_t readAt = now + seek;
            d.current = lsn;
            uint32_t left = n;
            while (left)
            {
                advanceTo(readAt);
                const int64_t t = readAt;
                if (d.buffered)
                {
                    --d.buffered;
                    sectorReadyIn(t + d.readTime);
                    ++d.current;
                    if (--left == 0)
                        return static_cast<uint64_t>(t - now);
                    readAt = d.buffered ? t + kSectorDmaIop : d.sectorReadyAt + kSectorDmaIop;
                }
                else
                    readAt = (d.sectorReadyAt >= 0 ? d.sectorReadyAt : t) + kSectorDmaIop;
            }
            return static_cast<uint64_t>(seek);
        }

        // (A323) a read through the game's driver on PCSX2's drive: more than 64 sectors handed over in pieces (the first
        // up to the next multiple of 16, then 64 at a time, the next asked kPieceGapIop after the one before ends); the IOP
        // cycles from `start` to the last sector's end (the drive's state moved on).
        uint64_t pcsx2Pieces(CdState &cd, int64_t start, uint32_t lbn, uint32_t n, uint32_t spin)
        {
            int64_t at = start;
            uint32_t from = lbn, left = n;
            const uint32_t spindl = pcsx2Spindl(spin);
            bool first = true;
            while (left)
            {
                uint32_t piece = left;
                if (n > 64)
                {
                    const uint32_t align = (16 - from % 16) % 16;
                    piece = first && align ? std::min(left, align) : std::min(left, 64u);
                }
                if (!first)
                    at += kPieceGapIop;
                at += static_cast<int64_t>(pcsx2Read(cd.pcsx2, at, from, piece, spindl));
                from += piece;
                left -= piece;
                first = false;
            }
            return static_cast<uint64_t>(at - start);
        }

        void readEnds(Libraries &l, Guest &g, bool ok, uint32_t lbn, uint32_t n, uint32_t spin = 0)
        {
            CdState &cd = l.cd;
            cd.error = ok ? 0 : -1;
            cd.readBytes=ok?n*kSectorBytes:0;
            // The sectors' time is charged to the caller (timedCompletion: it runs after the call); a seek before them
            // is the drive's own wait either way: the read ends that much later (sceCdSync busy, the callback after it).
            uint64_t seek = cd.driveTime ? seekCycles(cd, lbn) : 0;
            uint64_t transfer = cd.driveTime ? static_cast<uint64_t>(n) * kSectorCyclesNow : 0;
            {
                // (24/12, bench: PS2X_CD_PCSX2_MODEL=1) PCSX2's drive as measured on its reads (A278, partie4: 709 reads
                // of its IOP in 64-sector blocks): 3.3 fields a contiguous 64-sector block (253,900 cycles a sector),
                // a read of 16 sectors or fewer right after the one before served from its read-ahead (0.2 field),
                // and its seeks (PS2X_CD_PCSX2_SEEK: 6 fields far, 1.7 near, as measured)
                static const bool model = [] { const char *e = bench::env("PS2X_CD_PCSX2_MODEL"); return e && *e == '1'; }();
                if (model && cd.driveTime)
                    transfer = (lbn == cd.head && n <= 16u) ? 984000u : static_cast<uint64_t>(n) * 253900u;
            }
            {
                // (25/12, bench: PS2X_CD_PCSX2_EXACT=1) PCSX2's drive followed event by event (CdState::Pcsx2Drive)
                static const bool exact = [] { const char *e = bench::env("PS2X_CD_PCSX2_EXACT"); return e && *e == '1'; }();
                if (exact && cd.driveTime)
                {
                    const uint64_t nowEe = l.now(g);
                    // (25/12, A366: each vsync's IOP cycle and the SIF packets in PCSX2's events) the drive starts a read
                    // about 54,000 IOP cycles after the game's call (its RPC to the IOP: the game calls just after a vsync,
                    // PCSX2's drive starts 0.078 field into it) and the game has the end at once (the IOP's reply lands
                    // right after the drive's last sector): no latency at the end. The boot's first read (busy-polled)
                    // falls on PCSX2's with it. After a read the game polls once a field, PCSX2's game calls the next
                    // read a field later than the port's (seen +3 fields against +2): the game's own work after the
                    // read, not the drive (doc 14). PS2X_CD_START_OFFSET (EE cycles); PS2X_CD_START_AT_VSYNC=1: the
                    // drive starts at the first vsync after the call + the offset (it hid that field, A370-A371).
                    static const uint64_t startOffset = [] {
                        const char *e = bench::env("PS2X_CD_START_OFFSET");
                        return e && *e ? std::strtoull(e, nullptr, 10) : 54000ull * 8;
                    }();
                    static const bool atVsync = [] { const char *e = bench::env("PS2X_CD_START_AT_VSYNC"); return e && *e == '1'; }();
                    uint64_t startEe = nowEe + startOffset;
                    if (atVsync && l.dispatcher())
                    {
                        const ee::Kernel &k = l.dispatcher()->kernel();
                        uint64_t v = k.nextVblankStart();
                        while (v <= nowEe && k.field())
                            v += k.field();
                        if (v > nowEe)
                            startEe = v + startOffset;
                    }
                    // (A323) the game's driver hands a read of more than 64 sectors to the drive in pieces: the first up
                    // to the next multiple of 16, then 64 at a time; the next piece asked for about 12,964 IOP cycles
                    // after the one before ends (its most common gap over 517 pieces)
                    // (29/12, A702-A703: PCSX2's IOP sampled by module between each vblank and its drive's start)
                    // PS2X_CD_IOP_MOMENT=1: the IOP serves the read when its vblank work is done (padman, sio2man,
                    // NU_SOUND, the SIF: the drive at 57,600 IOP cycles after the vblank start, 57.3k-58.7k seen), or
                    // 11,800 later when one of the ADX driver's blocks (every 393,216 IOP cycles on its grid) lands in
                    // that work (vsync 186 and 218: a block at +4.6k, the driver's thread run at +18k and again at
                    // +58k before the drive: +69.6k and +69.1k); a read called after that work starts at once
                    if (const uint64_t at = cdDriveStartEe(l, nowEe, lbn))
                        startEe = at;
                    const int64_t start = static_cast<int64_t>(startEe / 8);
                    const uint64_t iop = pcsx2Pieces(cd, start, lbn, n, spin);
                    // (25/12, A323 beside A330) the game's next read starts 1.15 frames later in PCSX2 than in the port
                    // after the drive's end, read after read (its IOP's driver, the SIF and the EE's poll of the end):
                    // the end the game sees that much after the drive's (PS2X_CD_DONE_LATENCY, EE cycles)
                    // (25/12, A362-A364) 1.15 frames left one frame too few after the seek reads that end just before
                    // the game's poll (741524, 778744...: +1.16), 1.25 still one on 1593460; 1.40 frames (6,900,000)
                    // gives every start-to-start interval of partie5's boot to 0.02 frame, but the first read
                    static const uint64_t doneLatency = [] {
                        const char *e = bench::env("PS2X_CD_DONE_LATENCY");
                        return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; // (A366) 0: the start's wait above
                    }();
                    transfer = (startEe - nowEe) + iop * 8 + doneLatency;
                    cd.driveStart = startEe;
                    seek = 0;
                }
            }
            cd.head = lbn + n;
            g.cycles = l.callCycles(cd.timedCompletion ? 0 : transfer);
            cd.readEnd = l.now(g) + g.cycles + seek + (cd.timedCompletion ? transfer : 0);
            {
                // (24/12, bench: PS2X_EVENT_LOG=1) the read's end in fields from now, beside PCSX2's "cdreaddone"
                static const bool eventLog = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
                if (eventLog && l.dispatcher())
                {
                    const uint64_t field = l.dispatcher()->kernel().field();
                    const uint64_t ahead = cd.readEnd > l.now(g) ? cd.readEnd - l.now(g) : 0;
                    // (29/12) the drive's start in IOP cycles after the vblank start before it, beside PCSX2's
                    // ("cdread ... iop C" less its "vsync iop V"): the moment's cause the bench reads by itself
                    const uint64_t drive = cd.driveStart ? cd.driveStart : l.now(g);
                    uint64_t vb = l.dispatcher()->kernel().nextVblankStart();
                    // (A783: PS2X_BOOT_VBLANK_PHASE puts the first vblank before a field's length: no vblank before it,
                    // cycle 0 taken as one, never wrapped below 0)
                    while (field && vb > drive)
                        vb = vb >= field ? vb - field : 0;
                    while (field && vb + field <= drive)
                        vb += field;
                    std::fprintf(stderr, "[bench] event cdreadat lsn %u after-vblank %llu iop\n", lbn,
                                 static_cast<unsigned long long>(drive >= vb ? (drive - vb) / 8 : 0));
                    std::fprintf(stderr, "[bench] event cdreadend lsn %u sectors %u frame %llu fields %.2f ee %llu end %llu drive %llu\n", lbn, n,
                                 static_cast<unsigned long long>(bozo::g_benchFrame),
                                 field ? static_cast<double>(ahead) / static_cast<double>(field) : 0.0,
                                 static_cast<unsigned long long>(l.now(g)), static_cast<unsigned long long>(cd.readEnd),
                                 static_cast<unsigned long long>(cd.driveStart ? cd.driveStart : l.now(g)));
                }
            }
            if(ok && cd.callback)
            {
                if(!l.dispatcher()) throw std::runtime_error("CD callback requires native dispatcher");
                ee::QueuedHandler h;h.kind=ee::kInvokeLibraryCall;h.pc=cd.callback;
                h.gp=cd.callbackGp;h.sp=cd.callbackStack;h.a[0]=1; // SCECdFuncRead
                if(cd.timedCompletion || seek)
                    l.dispatcher()->kernel().scheduleDeadline(kReadDoneKey, cd.readEnd, h);
                else
                    // The read returns after charging its full duration; this callback cannot execute inside that
                    // call.
                    l.queueHandler(h, Resume{});
            }
            g.ret(ok ? 1 : 0);
        }

        // sceCdRead(lbn, sectors, buffer, mode): the sectors are in the buffer when it returns, after a drive's time;
        // 1 (0 when the disc cannot be read).
        // PS2X_EVENT_LOG=1 (the bench, 20/12; =cd, 28/12: the disc's and the IOP requests' events alone): each disc read logged with its frame, set beside PCSX2's
        // (its fork's event log) to tell which load came a frame apart
        void benchCdEvent(uint32_t lbn, uint32_t n, uint32_t spin)
        {
            static const bool on = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
            if (on)
                std::fprintf(stderr, "[bench] event cdread lsn %u sectors %u frame %llu spin %u\n", lbn, n,
                             static_cast<unsigned long long>(bozo::g_benchFrame), spin);
        }

        // sceCdRMode's spindlctrl (its second byte) at the read's 4th argument; 0 without one
        uint32_t modeSpin(Guest &g)
        {
            const uint32_t mode = g.arg(3);
            return mode ? g.read8(mode + 1) : 0;
        }

        void read(Libraries &l, Guest &g)
        {
            const uint32_t lbn = g.arg(0), n = g.arg(1), to = g.arg(2), spin = modeSpin(g);
            benchCdEvent(lbn, n, spin);
            readEnds(l, g, sectorsTo(l, g, lbn, n, to), lbn, n, spin);
        }

        // sceCdReadIOPm(lbn, sectors, IOP buffer, mode): as sceCdRead, into the memory of the port's compiled modules
        // (SifState::transfer); 0 without such memory.
        void readIop(Libraries &l, Guest &g)
        {
            const uint32_t lbn = g.arg(0), n = g.arg(1), to = g.arg(2), spin = modeSpin(g);
            benchCdEvent(lbn, n, spin);
            std::vector<uint8_t> data;
            const bool ok = l.sif.transfer && sectors(l, lbn, n, data);
            if (ok)
                l.sif.transfer(to, data.data(), static_cast<uint32_t>(data.size()));
            readEnds(l, g, ok, lbn, n, spin);
        }

        // sceCdSync(mode): mode 0 waits for the read to finish (a vblank wait, its v0 0), then 0; mode 1: 1 while a
        // read is in progress, else 0.
        void sync(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            const uint64_t now = l.now(g);
            const bool busy = now < cd.readEnd;
            {
                // (25/12, bench: PS2X_EVENT_LOG=1) each sceCdSync: its mode, the drive busy or not, when
                static const bool eventLog = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
                // only when its answer changes (25/12: a busy poll answered 88,000 times within one frame)
                static int lastBusy = -1;
                static uint32_t lastMode = ~0u;
                const bool change = (busy ? 1 : 0) != lastBusy || g.arg(0) != lastMode;
                lastBusy = busy ? 1 : 0;
                lastMode = g.arg(0);
                if (eventLog && change)
                    std::fprintf(stderr, "[bench] event cdsync mode %u busy %d frame %llu ee %llu end %llu\n", g.arg(0),
                                 busy ? 1 : 0, static_cast<unsigned long long>(bozo::g_benchFrame),
                                 static_cast<unsigned long long>(now), static_cast<unsigned long long>(cd.readEnd));
            }
            if (g.arg(0) != 0)
            {
                g.ret(busy ? 1 : 0);
                return;
            }
            uint64_t token = 0;
            g.cycles = l.callCycles(0);
            if (l.waitPoint(busy, l.vblankTokenFor(cd.readEnd), token))
            {
                l.waitVblank(token, 0);
                return;
            }
            g.ret(0);
        }

        // sceCdGetError(): the last read's error (0: none).
        void getError(Libraries &l, Guest &g) { g.ret(l.cd.error); }

        // sceCdStInit(ring sectors, banks, IOP buffer): 1.
        void stInit(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            cd.ringSectors = g.arg(0);
            cd.banks = g.arg(1);
            cd.iopBuffer = g.arg(2);
            g.ret(1);
        }

        // sceCdStStart(lbn, mode *): the stream starts at lbn; 1.
        void stStart(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            cd.streaming = true;
            cd.paused = false;
            cd.streamLbn = g.arg(0);
            cd.delivered = 0;
            cd.produced = 0;
            cd.producedAt = l.now(g);
            g.ret(1);
        }

        // sceCdStStop(): 1.
        void stStop(Libraries &l, Guest &g)
        {
            l.cd.streaming = false;
            l.cd.paused = false;
            g.ret(1);
        }

        void stPause(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            cd.advance(l.now(g));
            cd.paused = true;
            g.ret(1);
        }

        void stResume(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            cd.advance(l.now(g));
            cd.paused = false;
            g.ret(1);
        }

        // The sectors of a stream read go to the game: the next `n` of the stream.
        void deliver(Libraries &l, Guest &g, uint32_t n, uint32_t to, uint32_t errorAt)
        {
            CdState &cd = l.cd;
            const bool ok = sectorsTo(l, g, cd.streamLbn + cd.delivered, n, to);
            cd.delivered += n;
            if (errorAt)
                g.write32(errorAt, ok ? 0 : 1);
            g.ret(static_cast<int32_t>(n));
        }

        // sceCdStRead(sectors, buffer, mode, error *): the next sectors of the stream. Those that have arrived are
        // copied at once; mode 1 (TMB's) waits for the rest: a vblank wait (its result the vblank's parity) finished
        // as the thread resumes, by their copy and v0 = sectors. Returns the sectors copied (mode 0: those there).
        void stRead(Libraries &l, Guest &g)
        {
            CdState &cd = l.cd;
            const uint32_t n = g.arg(0), to = g.arg(1), mode = g.arg(2), errorAt = g.arg(3);
            cd.advance(l.now(g));
            uint64_t available = std::min<uint64_t>(n, cd.produced - cd.delivered);
            if (l.pin.active)
            {
                // The ring's state when the reference made the call: what it copied at once.
                const int64_t base = GuestMemory::flatOffset(to, 1);
                available = 0;
                if (base >= 0 && l.pin.writtenEnd > base)
                    available = std::min<uint64_t>(n, (l.pin.writtenEnd - static_cast<uint64_t>(base) + kSectorBytes - 1) / kSectorBytes);
            }
            g.cycles = l.callCycles(0);
            uint64_t token = 0;
            if (l.waitPoint(mode == 1 && available < n, l.vblankTokenFor(cd.readyAt(n)), token))
            {
                const uint32_t now = static_cast<uint32_t>(available);
                if (now)
                    sectorsTo(l, g, cd.streamLbn + cd.delivered, now, to);
                cd.delivered += now;
                cd.pendingSectors = n - now;
                cd.pendingBuffer = to + now * kSectorBytes;
                cd.pendingError = errorAt;
                l.waitVblank(token, -1, Resume{kResumeCdStreamRead, {n}});
                return;
            }
            if (mode == 0 && cd.wholeStreamReads && available < n)
                available = 0;
            deliver(l, g, mode == 1 ? n : static_cast<uint32_t>(available), to, errorAt);
        }
    }

    namespace {
        // (29/12, bench: PS2X_CD_SEARCH_TIMED=1, with PS2X_CD_PCSX2_EXACT) the IOP's cdvdman answers sceCdSearchFile by
        // reading the file's directory from the disc: PCSX2 (partie12, vsync 150-156) reads the root's sector 259 for
        // the game's search before its first read (299615), a seek from 1768005 of 3,686,400 IOP cycles, 5 fields that
        // the port's instant search skipped (its boot 4 fields ahead of PCSX2's, the THX film's end a field early). The
        // caller blocked until the sector is read: the directory's sector holding the name, through PCSX2's drive (its
        // position moved there), started as the drive starts a read (PS2X_CD_IOP_MOMENT).
        // the IOP's directory read for `name` (cdvdman's search): its end in EE cycles from nowEe through PCSX2's drive,
        // nowEe when its sectors are kept (cdvdman's cache) or the name is not on the disc
        uint64_t directoryReadEnd(Libraries &l, uint64_t now, const std::string &name)
        {
            CdState &cd = l.cd;
            const auto slash = name.find_last_of("/\\");
            const std::string leaf = slash == std::string::npos ? name : name.substr(slash + 1);
            const std::string parent = slash == std::string::npos ? std::string() : name.substr(0, slash);
            uint32_t dir = 0, size = 0;
            const auto upper = [](std::string v) {
                const size_t ver = v.find(';');
                if (ver != std::string::npos) v.resize(ver);
                for (char &c : v) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                return v;
            };
            if (parent.empty() || parent.find_first_not_of("\\/") == std::string::npos)
            {
                uint8_t pvd[kSectorBytes];
                if (!discRead(l, 16, 1, pvd))
                    return now;
                dir = uint32_t(pvd[158]) | uint32_t(pvd[159]) << 8 | uint32_t(pvd[160]) << 16 | uint32_t(pvd[161]) << 24;
                size = uint32_t(pvd[166]) | uint32_t(pvd[167]) << 8 | uint32_t(pvd[168]) << 16 | uint32_t(pvd[169]) << 24;
            }
            else if (!cd.disc.findFile(parent, dir, size, 0))
                return now;
            const uint32_t count = std::min<uint32_t>((size + kSectorBytes - 1) / kSectorBytes, 64u);
            uint32_t at = dir;
            const std::string want = upper(leaf);
            for (uint32_t i = 0; i < count; ++i)
            {
                uint8_t sec[kSectorBytes];
                if (!discRead(l, dir + i, 1, sec))
                    return now;
                bool hit = false;
                for (uint32_t o = 0; o + 33 < kSectorBytes && sec[o];)
                {
                    const uint32_t len = sec[o];
                    if (len < 34 || o + len > kSectorBytes)
                        break;
                    if (upper(std::string(reinterpret_cast<const char *>(sec + o + 33), sec[o + 32])) == want)
                    {
                        hit = true;
                        break;
                    }
                    o += len;
                }
                if (hit)
                {
                    at = dir + i;
                    break;
                }
            }
            // cdvdman keeps the directory sectors it read (its cache, cleared by an IOP reboot, which the port never
            // makes): a search reads from the directory's first sector not kept to the one holding the name, and a
            // search answered from kept sectors costs no drive time
            static std::vector<uint32_t> kept;
            uint32_t first = dir;
            while (first <= at && std::find(kept.begin(), kept.end(), first) != kept.end())
                ++first;
            if (first > at)
                return now;
            for (uint32_t k = first; k <= at; ++k)
                kept.push_back(k);
            // (A713: PCSX2's cdvdman reads at spindle 0x83, as the game's reads: spin 1)
            const uint64_t moment = cdDriveStartEe(l, now, first);
            const uint64_t end = pcsx2DriveRead(cd, moment ? moment : now + 54000ull * 8, first, at - first + 1, 1);
            static const bool ev = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
            if (ev) // (29/12, the bench's steps) the directory's read, as PCSX2's "cdread" lines, in EE cycles
                std::fprintf(stderr, "[bench] event cdpiece lsn %u sectors %u ee %llu end %llu dir\n", first, at - first + 1,
                             static_cast<unsigned long long>(moment ? moment : now + 54000ull * 8),
                             static_cast<unsigned long long>(end));
            if (ev)
                std::fprintf(stderr, "[bench] event cdsearch %s directory sectors %u-%u frame %llu fields %.2f\n", name.c_str(), first, at,
                             static_cast<unsigned long long>(bozo::g_benchFrame),
                             l.dispatcher() && l.dispatcher()->kernel().field()
                                 ? static_cast<double>(end - now) / static_cast<double>(l.dispatcher()->kernel().field()) : 0.0);
            return end;
        }
        void searchDriveTime(Libraries &l, Guest &g, const std::string &name, const std::string &, uint32_t layer)
        {
            static const bool on = [] { const char *e = bench::env("PS2X_CD_SEARCH_TIMED"); return e && *e == '1'; }();
            if (!on || !l.cd.driveTime || layer)
                return;
            const uint64_t now = l.now(g);
            uint64_t end = directoryReadEnd(l, now, name);
            // (A716: PCSX2's sector 259 in at 644 IOP cycles before vsync 156, the game's next request sent at +52,308,
            // its drive at +55,654) cdvdman's answer waits for the IOP's vblank work (padman, sio2man, NU_SOUND, the
            // SIF) when the sector comes in during it: the answer at 50,000 IOP cycles after the vblank start then
            if (end > now && iopTiming().ok && l.dispatcher() && l.dispatcher()->kernel().field())
            {
                // (A719: sector 259 in 644 IOP cycles before the vblank: cdvdman still parsing it when the vblank's
                // work starts) an answer due within a call's time (the IOP's own handling, measured) before a vblank
                // start or during its work comes when the work ends, less that handling (the request it answers
                // reaching the drive a call's time later: PCSX2's next read at the work's end)
                const IopTiming &t = iopTiming();
                const uint64_t field = l.dispatcher()->kernel().field();
                uint64_t vb = l.dispatcher()->kernel().nextVblankStart() + field;
                const uint64_t lead = t.call * 8;
                while (vb > end + lead)
                    vb = vb >= field ? vb - field : 0; // (A783) never below cycle 0
                vb += (end + lead - vb) / field * field; // (A722) forward too: the kernel's vblank stale at boot
                const uint64_t ready = vb + (t.work > t.call ? t.work - t.call : 0) * 8;
                if (end + lead >= vb && end < ready)
                    end = ready;
            }
            if (end > now)
                blockForCycles(l, g, end - now, 1); // the search's own answer (found) when the thread resumes
        }
        void searchLayer(Libraries &l, Guest &g, uint32_t layer)
        {
            // sceCdlFILE: sector, byte length, name[16], date[8].
            uint8_t sector[kSectorBytes];
            if (!discRead(l, 16, 1, sector)) { g.ret(0); return; }
            const std::string name = g.string(g.arg(1));
            uint32_t lbn = 0, bytes = 0;
            if (!l.cd.disc.findFile(name, lbn, bytes, layer)) { g.ret(0); return; }
            uint8_t result[32] = {};
            std::memcpy(result, &lbn, 4); std::memcpy(result + 4, &bytes, 4);
            const auto slash = name.find_last_of("/\\");
            const auto leaf = name.substr(slash == std::string::npos ? 0 : slash + 1);
            std::memcpy(result + 8, leaf.data(), std::min<size_t>(16, leaf.size()));
            g.write(g.arg(0), result, sizeof(result)); g.ret(1);
            searchDriveTime(l, g, name, leaf, layer);
        }
        void searchFile(Libraries &l, Guest &g) { searchLayer(l, g, 0); }
        // sceCdLayerSearchFile(file, name, layer).
        void layerSearchFile(Libraries &l, Guest &g) { searchLayer(l, g, g.arg(2)); }
        // sceCdReadDvdDualInfo(int *onDual, u_int *layer1Start).
        void readDvdDualInfo(Libraries &l, Guest &g)
        {
            uint8_t sector[kSectorBytes];
            uint32_t start = 0;
            const int32_t dual = discRead(l, 16, 1, sector) && l.cd.disc.layer1Start(start) ? 1 : 0;
            if (!dual)
                start = 0;
            g.write(g.arg(0), &dual, sizeof(dual));
            g.write(g.arg(1), &start, sizeof(start));
            g.ret(1);
        }
    }

    namespace {
        // (28/12, bench: PS2X_CD_FS_TIMED=1) the file calls (sceOpen, sceRead, sceLseek, sceClose) are RPCs to the IOP's
        // file server on the PS2: the caller waits for the reply, sceRead the drive's reading too. Answered at once
        // natively, a game reading its files by them (SC3's boot, through its newlib) went one field faster per file
        // than PCSX2 (A638-A640: open to close 2 fields here, 3 in PCSX2, each file of the boot). Timed as the CD
        // server's S commands (rpcCycles), sceRead's sectors through PCSX2's drive (pcsx2DriveRead, its head moved).
        bool fsTimed()
        {
            static const bool on = [] { const char *e = bench::env("PS2X_CD_FS_TIMED"); return e && *e == '1'; }();
            return on;
        }
        void fsWait(Libraries &l, Guest &g, uint64_t extra = 0)
        {
            if (fsTimed())
                blockForCycles(l, g, rpcCycles('S') + extra);
        }
        void fsInit(Libraries &, Guest &g) { g.ret(0); }
        void fsOpen(Libraries &l, Guest &g) {
            uint8_t sector[kSectorBytes];
            if ((g.arg(1) & 3u) != 1u || !discRead(l, 16, 1, sector)) { g.ret(-1); return; }
            uint32_t lbn=0, bytes=0;
            if (!l.cd.disc.findFile(g.string(g.arg(0)),lbn,bytes)) { g.ret(-1); return; }
            const int32_t id=l.cd.nextFile++; l.cd.files.emplace(id,CdState::File{lbn,bytes,0}); g.ret(id);
            fsWait(l, g);
        }
        void fsClose(Libraries &l, Guest &g) { g.ret(l.cd.files.erase(g.sarg(0)) ? 0 : -1); fsWait(l, g); }
        // sceIoctl(fd, request, arg): request 1 is the status a file opened with O_NOWAIT (0x8001) is polled with: 1
        // while an operation runs. The native sceOpen / sceRead have finished as they return: *arg = 0, done (Amplitude
        // polls it after each, 0x1af6a0 and 0x28f528). Any other request: -1.
        void fsIoctl(Libraries &, Guest &g) {
            const uint32_t request = g.arg(1), arg = g.arg(2);
            if (request == 1u && arg) {
                g.write32(arg, 0);
                g.ret(0);
                return;
            }
            g.ret(-1);
        }
        // sceGetstat(name, struct sce_stat *): a disc file's size, as a read-only regular file (iomanX's sce_stat:
        // mode +0, attr +4, size +8, ctime/atime/mtime +12..+35, hisize +36, private +40..+63); -1 when it is not on
        // the disc. The image is opened first, as sceOpen does. Shinobido checks its files with it before reading
        // them (0x2464e0).
        void fsGetstat(Libraries &l, Guest &g) {
            uint32_t lbn=0, bytes=0;
            uint8_t sector[kSectorBytes];
            if (!discRead(l, 16, 1, sector) || !l.cd.disc.findFile(g.string(g.arg(0)),lbn,bytes)) { g.ret(-1); return; }
            if (const uint32_t stat=g.arg(1)) {
                for (uint32_t i=0; i<64; i+=4) g.write32(stat+i, 0);
                g.write32(stat+0x00, 0x2000u | 0x0124u); // FIO_S_IFREG, read permission
                g.write32(stat+0x08, bytes);
                g.write32(stat+0x28, lbn);               // private[0]: the file's first sector, as cdvdman fills it
            }
            g.ret(0);
        }
        void fsSeek(Libraries &l, Guest &g) {
            auto it=l.cd.files.find(g.sarg(0));
            if (it==l.cd.files.end() || g.arg(2)>2) { g.ret(-1); return; }
            auto &f=it->second;
            const int64_t base=g.arg(2)==0 ? 0 : g.arg(2)==1 ? f.position : f.bytes;
            const int64_t pos=base+g.sarg(1);
            if (pos<0 || pos>INT32_MAX) { g.ret(-1); return; }
            f.position=static_cast<uint32_t>(pos); g.ret(static_cast<int32_t>(pos));
            fsWait(l, g);
        }
        void fsRead(Libraries &l, Guest &g) {
            auto it=l.cd.files.find(g.sarg(0));
            if (it==l.cd.files.end() || g.sarg(2)<0) { g.ret(-1); return; }
            auto &f=it->second;
            const uint32_t bytes=std::min(g.arg(2),f.position<f.bytes ? f.bytes-f.position : 0);
            if (!bytes) { g.ret(0); return; }
            const uint32_t skip=f.position%kSectorBytes;
            const uint32_t count=(skip+bytes+kSectorBytes-1)/kSectorBytes;
            std::vector<uint8_t> data(size_t(count)*kSectorBytes);
            if (!discRead(l,f.sector+f.position/kSectorBytes,count,data.data())) { g.ret(-1); return; }
            g.write(g.arg(1),data.data()+skip,bytes); f.position+=bytes; g.ret(static_cast<int32_t>(bytes));
            if (fsTimed())
            {
                const uint64_t now = l.now(g);
                const uint64_t end = pcsx2DriveRead(l.cd, now, f.sector + (f.position - bytes) / kSectorBytes, count);
                fsWait(l, g, end > now ? end - now : 0);
            }

        }
        void fsWrite(Libraries &, Guest &g) {
            if (g.arg(0)!=1 && g.arg(0)!=2) { g.ret(-1); return; }
            const auto *data=g.in(g.arg(1),g.arg(2));
            g.ret(static_cast<int32_t>(std::fwrite(data,1,g.arg(2),g.arg(0)==1 ? stdout : stderr)));
        }
    }

    // A blocking stream read's end, as its thread resumes: the rest of the sectors, then the count asked for.
    void cdResume(Libraries &l, Guest &g, const Resume &r)
    {
        CdState &c = l.cd;
        c.advance(l.now(g));
        deliver(l, g, c.pendingSectors, c.pendingBuffer, c.pendingError);
        c.pendingSectors = 0;
        g.ret(static_cast<int32_t>(r.a[0]));
    }

    void addCd(std::vector<Function> &out)
    {
        out.push_back({"sceFsInit", kCd, fsInit});
        out.push_back({"sceOpen", kCd, fsOpen});
        out.push_back({"sceClose", kCd, fsClose});
        out.push_back({"sceRead", kCd, fsRead});
        out.push_back({"sceWrite", kCd, fsWrite});
        out.push_back({"sceLseek", kCd, fsSeek});
        out.push_back({"sceGetstat", kCd, fsGetstat});
        out.push_back({"sceIoctl", kCd, fsIoctl});
        out.push_back({"sceCdSearchFile", kCd, searchFile});
        out.push_back({"sceCdLayerSearchFile", kCd, layerSearchFile});
        out.push_back({"sceCdReadDvdDualInfo", kCd, readDvdDualInfo});
        out.push_back({"sceCdInit", kCd, init});
        out.push_back({"sceCdStatus", kCd, status});
        out.push_back({"sceCdGetReadPos", kCd, readPosition});
        out.push_back({"sceCdCallback", kCd, callback});
        out.push_back({"sceCdInitEeCB", kCd, initCallback});
        out.push_back({"sceCdMmode", kCd, withRpc<mmode, 'S'>});
        out.push_back({"sceCdDiskReady", kCd, diskReady});
        out.push_back({"sceCdNcmdDiskReady", kCd, withRpc<ncmdDiskReady, 'N'>});
        out.push_back({"sceCdSyncS", kCd, syncS});
        out.push_back({"sceCdGetDiskType", kCd, withRpc<diskType, 'S'>});
        out.push_back({"sceCdBreak", kCd, withRpc<breakCommand, 'S'>});
        out.push_back({"sceCdSeek", kCd, seek, false, true});
        out.push_back({"sceFsReset", kCd, fsReset});
        out.push_back({"sceCdReadClock", kCd, withRpc<readClock, 'S'>});
        out.push_back({"sceCdRead", kCd, read, false, true});
        out.push_back({"sceCdReadIOPm", kCd, readIop, false, true});
        out.push_back({"sceCdSync", kCd, sync, false, true});
        out.push_back({"sceCdGetError", kCd, withRpc<getError, 'S'>});
        out.push_back({"sceCdStInit", kCd, stInit});
        out.push_back({"sceCdStStart", kCd, stStart});
        out.push_back({"sceCdStRead", kCd, stRead, false, true});
        out.push_back({"sceCdStStop", kCd, stStop});
        out.push_back({"sceCdStPause", kCd, stPause});
        out.push_back({"sceCdStResume", kCd, stResume});
    }

    // (27/12, bench) a read made by a library the port answers itself (the movie player's stream: Sofdec's reads, A579/A580)
    // through PCSX2's drive as the game's own reads go (PS2X_CD_PCSX2_EXACT): its end, in EE cycles, for a read the drive
    // starts at `startEe`; the drive's state (its position, its read-ahead) moved on as the read moved it.
    uint64_t pcsx2DriveRead(CdState &cd, uint64_t startEe, uint32_t lbn, uint32_t n, uint32_t spin)
    {
        const int64_t start = static_cast<int64_t>(startEe / 8);
        const uint64_t iop = pcsx2Pieces(cd, start, lbn, n, spin);
        cd.head = lbn + n;
        return startEe + iop * 8;
    }

    // (27/12, bench: PS2X_SOFDEC_PREP=1) Sofdec (CRI's film player)'s preparation of a film, as PCSX2 shows it (SC3,
    // A577-A580, both films alike): the player in its state 1 (preparing) from its start; its file server asks the drive
    // for its input buffer (bufferSectors from the film's first sector) in the field kSofdecStartFields after the start's,
    // as the game's own reads start in theirs; the decoder ready (state 2, playing) kSofdecReadyFields after the read's
    // last sector. A port that answers Sofdec itself (no IPU, its own decoder) takes the film's ready cycle from here and
    // holds the film's clock until it; the read goes through PCSX2's drive (its position and read-ahead moved on).
    bool sofdecPreparation()
    {
        static const bool on = [] {
            const char *e = bench::env("PS2X_SOFDEC_PREP");
            const char *old = std::getenv("SC3_SOFDEC_PREP"); // (27/12) the first name, kept for the recordings made with it
            return (e && *e == '1') || (old && *old == '1');
        }();
        return on;
    }

    // (28/12, bench, A602-A603) Sofdec's clock is its sound's: the samples the IOP has played (48 000 a second, 800.8 a
    // field), read at 0x3c9a18 in SC3. It stays at 0 for the first fields of the playing state (PCSX2: playing at the vsync
    // 1242, 0 at 1243 and 1244, 512 at 1245, then +800.8 a field: started 2.36 fields after the playing state), and the
    // film ends (decoder 6, player 3) at the first field its clock has passed the sound's length (THX: 1683783 at 3347,
    // ended at 3348). A port that plays the film itself runs its film's clock that much after the playing state, and ends
    // the film when that clock passes its sound's length (not when its own mixer has taken the last sample).
    double sofdecClockDelayFields()
    {
        return sofdecPreparation() ? 2.36 : 0.0;
    }

    // (28/12, bench, A613/A623/A625) the film's end: its clock past the sound's length (its ADX header's sample count) by
    // more than this. In PCSX2, THX (1 683 209 samples): still playing at the 2105th field of its playing state, ended at
    // the 2106th; intro (11 696 412): ended at the 14609th. With the clock (fields - 2.36) x 800.8, the THX's 2105th field
    // is 585.11 samples past its length, the intro's 14609th 585.31: only a margin between them keeps both films on their
    // field (594, A625: the intro a field late). A margin this narrow says the rule is not the real one: Sofdec's end comes
    // from the IOP's play-out of the sound (its last buffer, its position read once a field), to read in the IOP's code.
    double sofdecEndMarginSamples()
    {
        return sofdecPreparation() ? 585.2 : 0.0;
    }

    // (28/12, bench, A684-A690) Sofdec's end, read on PCSX2 and CRI's ADX IOP driver (CRI_ADXI.IRX 9.44: its PSM sends
    // the sound to SPU2 core 1 by AutoDMA, sceSdBlockTrans, in blocks of 512 stereo samples, 393 216 IOP cycles each at
    // 48 kHz): the blocks' grid starts 198 039 IOP cycles after the game's request that starts the driver's output (its
    // RPC 0x40c, SC3 at PCSX2's 805 324 588: the first block 31 850 later, the second 166 189 after it, then every
    // 393 216, at 199 987 mod 393 216 for the rest of the run). A film's sound is heard from 1 461 700 IOP cycles after
    // its playing state's vblank (Sofdec's clock, (vsync - that) / 768, A685-A690: 1 461 231 for the THX, 1 462 128
    // for the intro); the driver fills each block one block ahead of what is heard, and the end is the first block
    // whose fill finds the sound's last sample already given (heard + 512 >= the length); Sofdec sees it at the next
    // vblank start and the film ends at the field after (THX: 2106 fields after its playing state, intro: 14609, as
    // PCSX2: no margin fitted).
    namespace
    {
        uint64_t g_sofdecGridIop = 0; // a block's start (IOP cycles); 0 until the driver's output starts
    }

    // (29/12, bench: PS2X_CD_MODULE_TIMED=1, with PS2X_CD_SEARCH_TIMED) a module the game loads from the disc
    // (sceSifLoadModule "cdrom0:\\..."): the IOP's loader finds it (cdvdman's directory read) and reads it in 8-sector
    // pieces, the next asked 15,625 IOP cycles after the one before ends (PCSX2, partie12 vsync 146-147: CRI_ADXI's
    // 1767976-1768005 in 8, 8, 8, 8, 5); the port starts its modules natively, so its drive never moved there and its
    // next read seeked from elsewhere (A713: the search of FLISTD.TXT a short seek in the port, 5 fields in PCSX2).
    // The loader's end in EE cycles, nowEe when off or not a disc file
    uint64_t cdModuleReadEnd(Libraries &l, uint64_t nowEe, const std::string &path)
    {
        static const bool on = [] { const char *e = bench::env("PS2X_CD_MODULE_TIMED"); return e && *e == '1'; }();
        // (29/12, no value set by hand) the loader's piece and the gap between pieces, measured by the bench on PCSX2's
        // reads (replay.py measure_iop): PS2X_CD_MODULE_PIECE (sectors), PS2X_CD_MODULE_GAP (IOP cycles)
        static const uint64_t pieceSectors = [] { const char *e = bench::env("PS2X_CD_MODULE_PIECE"); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; }();
        static const uint64_t pieceGap = [] { const char *e = bench::env("PS2X_CD_MODULE_GAP"); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; }();
        if (!on || !l.cd.driveTime || !pieceSectors)
            return nowEe;
        std::string lower = path.substr(0, std::min<size_t>(7, path.size()));
        for (char &c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower != "cdrom0:")
            return nowEe;
        const std::string name = path.substr(7);
        uint32_t lbn = 0, bytes = 0;
        uint8_t pvd[kSectorBytes];
        if (!discRead(l, 16, 1, pvd) || !l.cd.disc.findFile(name, lbn, bytes, 0))
            return nowEe;
        uint64_t at = directoryReadEnd(l, nowEe, name);
        const uint32_t sectors = (bytes + kSectorBytes - 1) / kSectorBytes;
        static const bool pieceEv = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
        for (uint32_t done = 0; done < sectors;)
        {
            const uint32_t piece = std::min<uint32_t>(static_cast<uint32_t>(pieceSectors), sectors - done);
            if (done)
                at += pieceGap * 8;
            // (29/12, the bench's steps: each piece's drive command, as PCSX2's "cdread" lines, in EE cycles)
            const uint64_t cmd = at;
            at = pcsx2DriveRead(l.cd, at, lbn + done, piece, 1);
            if (pieceEv)
                std::fprintf(stderr, "[bench] event cdpiece lsn %u sectors %u ee %llu end %llu\n", lbn + done, piece,
                             static_cast<unsigned long long>(cmd), static_cast<unsigned long long>(at));
            done += piece;
        }
        // (29/12, A771: the boot's modules 13.6 M EE cycles quicker in the port, the time between two modules) the
        // IOP's start of the module (its start routine, run in PCSX2, natively at once in the port), measured by the
        // bench on PCSX2's events by the module's first sector: PS2X_CD_MODULE_START "sector:EE cycles,..."
        static const std::vector<std::pair<uint32_t, uint64_t>> starts = [] {
            std::vector<std::pair<uint32_t, uint64_t>> v;
            const char *e = bench::env("PS2X_CD_MODULE_START");
            for (const char *c = e; c && *c;)
            {
                char *end = nullptr;
                const unsigned long sector = std::strtoul(c, &end, 10);
                if (!end || *end != ':')
                    break;
                const unsigned long long cycles = std::strtoull(end + 1, &end, 10);
                v.emplace_back(static_cast<uint32_t>(sector), static_cast<uint64_t>(cycles));
                c = end && *end == ',' ? end + 1 : nullptr;
            }
            return v;
        }();
        for (const auto &[sector, cycles] : starts)
            if (sector == lbn)
                at += cycles;
        static const bool ev = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
        if (ev)
            std::fprintf(stderr, "[bench] event cdmodule %s sectors %u-%u frame %llu ee %llu end %llu\n", path.c_str(), lbn, lbn + sectors - 1,
                         static_cast<unsigned long long>(bozo::g_benchFrame), static_cast<unsigned long long>(nowEe),
                         static_cast<unsigned long long>(at));
        return at;
    }

    // (29/12, the bench's rule: no value set by hand) the IOP's timing as the bench measured it on PCSX2's events
    // (replay.py measure_iop: each read's drive start against its vblank, its call and the ADX driver's blocks), in IOP
    // cycles: PS2X_CD_IOP_WORK (the vblank's work before cdvdman serves a read), PS2X_CD_IOP_ADX (the more when an
    // ADX block lands in it), PS2X_CD_IOP_CALL (a call to the drive's start when the IOP is free). Missing: 0, and
    // PS2X_CD_IOP_MOMENT's rules stay off (told once)
    const IopTiming &iopTiming()
    {
        static const IopTiming t = [] {
            IopTiming v;
            const auto num = [](const char *name) { const char *e = std::getenv(name); return e && *e ? std::strtoull(e, nullptr, 10) : 0ull; };
            v.work = num("PS2X_CD_IOP_WORK");
            v.adx = num("PS2X_CD_IOP_ADX");
            v.call = num("PS2X_CD_IOP_CALL");
            v.ok = v.work && v.call;
            if (!v.ok)
                std::fprintf(stderr, "[bench] the IOP's timing not measured (PS2X_CD_IOP_WORK, PS2X_CD_IOP_CALL): its rules off\n");
            else
                std::fprintf(stderr, "[bench] the IOP's timing as measured: work %llu, ADX block %llu, call %llu IOP cycles\n",
                             static_cast<unsigned long long>(v.work), static_cast<unsigned long long>(v.adx),
                             static_cast<unsigned long long>(v.call));
            return v;
        }();
        return t;
    }

    uint64_t sofdecGridIop() { return g_sofdecGridIop; }

    uint64_t cdDriveStartEe(Libraries &l, uint64_t nowEe, uint32_t lbn)
    {
        uint64_t startEe = 0;
        static const bool iopMoment = [] { const char *e = bench::env("PS2X_CD_IOP_MOMENT"); return e && *e == '1'; }();
        if (iopMoment && iopTiming().ok && l.dispatcher() && l.dispatcher()->kernel().field())
        {
            const IopTiming &t = iopTiming();
            const ee::Kernel &k = l.dispatcher()->kernel();
            const uint64_t field = k.field();
            // (A722) the vblank start at or before now, both ways: during the boot the kernel's next vblank stays where
            // it was (its vblanks not yet running), while the drive's are the console's
            uint64_t vb = k.nextVblankStart();
            while (vb > nowEe)
                vb = vb >= field ? vb - field : 0; // (A783) never below cycle 0
            vb += (nowEe - vb) / field * field;
            const uint64_t vbIop = vb / 8;
            uint64_t work = t.work;
            const uint64_t grid = sofdecGridIop();
            if (grid)
            {
                // an ADX block landing within the vblank's work (before the drive would have started) delays it
                uint64_t b = grid;
                if (vbIop > grid)
                    b = grid + ((vbIop - grid + 393215u) / 393216u) * 393216u;
                if (b < vbIop + t.work)
                    work += t.adx;
            }
            const uint64_t served = (vbIop + work) * 8;
            startEe = served > nowEe + t.call * 8 ? served : nowEe + t.call * 8;
            static const bool ev = [] { const char *v = bench::env("PS2X_EVENT_LOG"); return v && (*v == '1' || *v == 'c'); }();
            if (ev)
                std::fprintf(stderr, "[bench] event cdmoment lsn %u call %llu iop after the vblank, the IOP's work %llu%s\n", lbn,
                             static_cast<unsigned long long>(nowEe / 8 - vbIop), static_cast<unsigned long long>(work),
                             grid ? "" : " (the ADX grid not known yet)");
        }
        return startEe;
    }


    namespace
    {
        SofdecDriveSource g_sofdecDriveSource = nullptr;
    }
    void setSofdecDriveSource(SofdecDriveSource source) { g_sofdecDriveSource = source; }

    void sofdecSetGrid(uint64_t iopCycle)
    {
        if (!g_sofdecGridIop)
        {
            g_sofdecGridIop = iopCycle;
            std::fprintf(stderr, "[bench] sofdec: the ADX driver's blocks on the bench IOP, one at IOP cycle %llu\n",
                         static_cast<unsigned long long>(iopCycle));
        }
    }

    void sofdecNoteSoundStart(uint64_t eeCycle)
    {
        if (!g_sofdecGridIop)
        {
            g_sofdecGridIop = eeCycle / 8 + 198039u;
            std::fprintf(stderr, "[bench] sofdec: the ADX driver's output started at EE cycle %llu (frame %llu)\n",
                         static_cast<unsigned long long>(eeCycle), static_cast<unsigned long long>(bozo::g_benchFrame));
        }
    }

    uint64_t sofdecEndTicks(uint64_t playVblankEe, uint64_t fieldEe, uint64_t samples)
    {
        constexpr uint64_t kBlock = 393216u, kSample = 768u, kLead = 512u, kHeardAfter = 1461700u;
        if (!g_sofdecGridIop || !fieldEe || samples <= kLead)
            return 0;
        const uint64_t play = playVblankEe / 8, field = fieldEe / 8;
        const uint64_t last = play + kHeardAfter + kSample * (samples - kLead); // heard + 512 = the length
        uint64_t block = g_sofdecGridIop;
        if (last > block)
            block += (last - block + kBlock - 1) / kBlock * kBlock;
        const uint64_t seen = (block - play + field - 1) / field; // the first vblank at or after that block
        // (28/12) beside PCSX2's (A684-A690: the THX's playing vblank 704 591 451 IOP cycles after the grid's origin,
        // its last block 582 743 into its field before the one that sees it; the intro's 415 880)
        std::fprintf(stderr, "[bench] sofdec end: playing vblank %llu IOP cycles after the grid's origin, last block %llu "
                             "into its field, seen %llu fields after\n",
                     static_cast<unsigned long long>(play - g_sofdecGridIop),
                     static_cast<unsigned long long>(block - (play + (seen - 1) * field)),
                     static_cast<unsigned long long>(seen));
        return seen + 1;
    }

    uint64_t sofdecReadyAt(Libraries &l, uint32_t lbn, uint32_t bufferSectors)
    {
        constexpr uint64_t kSofdecStartFields = 3u; // the start's field to its first piece's (THX 1199 -> 1202, intro 3632 -> 3635)
        constexpr uint64_t kSofdecReadyFields = 6u; // the read's end to the decoder's readiness (its first pictures decoded)
        constexpr uint64_t kStartOffset = 54000u * 8u; // in that field, where the game's own reads start (readEnds)
        ee::Dispatcher *d = l.dispatcher();
        if (!d)
            return 0;
        const ee::Kernel &k = d->kernel();
        const uint64_t now = d->now(), field = k.field();
        uint64_t vsync = k.nextVblankStart();
        while (vsync <= now && field)
            vsync += field;
        const uint64_t start = vsync + (kSofdecStartFields - 1u) * field + kStartOffset;
        if (g_sofdecDriveSource)
        {
            g_sofdecDriveSource(l.cd.pcsx2);
            std::fprintf(stderr, "[bench] sofdec: the drive from the bench IOP: sector %u, %s, spindle 0x%x, %u buffered\n",
                         l.cd.pcsx2.current, l.cd.pcsx2.spinning ? "spinning" : "stopped", l.cd.pcsx2.spindl,
                         l.cd.pcsx2.buffered);
        }
        const uint64_t end = pcsx2DriveRead(l.cd, start, lbn, bufferSectors);
        return end + kSofdecReadyFields * field;
    }
}
