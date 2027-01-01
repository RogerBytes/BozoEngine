// SPDX-License-Identifier: MIT
// bozo-disc-overlay-tests: host folders laid over the disc image (DiscImage::overlayFolder), as the EE library's
// file calls (sceOpen, sceRead, sceGetstat, sceCdSearchFile) and compiled IRX imports (ioman, cdvdman read, search and
// stream) see them, on a generated image and generated folders.
#include "bozo/libs/libraries.h"
#include "bozo/ee/dispatcher.h"
#include "bozo/native/compiled_libraries.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace bozo;
namespace fs = std::filesystem;

namespace
{
    int g_failures = 0;
    void check(const char *what, bool ok)
    {
        if (ok)
            return;
        ++g_failures;
        std::printf("FAIL %s\n", what);
    }

    void put32(std::vector<uint8_t> &d, size_t at, uint32_t v)
    {
        for (int i = 0; i < 4; ++i) d[at + i] = uint8_t(v >> (8 * i));
    }

    size_t record(std::vector<uint8_t> &d, size_t at, uint32_t sector, uint32_t bytes, const std::string &name, bool dir)
    {
        const size_t length = (33 + name.size() + 1) & ~size_t(1);
        d[at] = uint8_t(length);
        put32(d, at + 2, sector);
        put32(d, at + 10, bytes);
        d[at + 25] = dir ? 2 : 0;
        d[at + 32] = uint8_t(name.size());
        std::memcpy(&d[at + 33], name.data(), name.size());
        return at + length;
    }

    void write(const fs::path &file, const std::vector<uint8_t> &bytes)
    {
        fs::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
    std::vector<uint8_t> text(const std::string &s) { return {s.begin(), s.end()}; }
    std::vector<uint8_t> pattern(size_t n, uint8_t seed)
    {
        std::vector<uint8_t> v(n);
        for (size_t i = 0; i < n; ++i) v[i] = uint8_t(i * 7 + i / 2048 * 13 + seed);
        return v;
    }

    // The scene: a 24-sector image (FILE.BIN;1 at 19, "hello"; DIR at 20 with KEEP.TXT;1 at 21, "keep"; 0x5a in
    // 22 and 23) and two folders. a: FILE.BIN (3000 bytes), Sub/Deep/X.BIN (5000), dir/new.txt ("new"); b: file.bin
    // ("later wins"). In path order a lays FILE.BIN at 24-25, X.BIN at 26-28, new.txt at 29; b's file.bin at 30.
    struct Scene
    {
        fs::path root = fs::temp_directory_path() /
                        ("bozo-disc-overlay-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::path iso = root / "disc.iso", a = root / "a", b = root / "b";
        std::vector<uint8_t> fileA = pattern(3000, 1), x = pattern(5000, 2);
        Scene()
        {
            std::vector<uint8_t> d(24 * 2048, 0);
            uint8_t *pvd = &d[16 * 2048];
            pvd[0] = 1;
            std::memcpy(pvd + 1, "CD001", 5);
            record(d, 16 * 2048 + 156, 18, 2048, std::string(1, '\0'), true);
            size_t at = record(d, 18 * 2048, 18, 2048, std::string(1, '\0'), true);
            at = record(d, at, 18, 2048, std::string(1, '\1'), true);
            at = record(d, at, 19, 5, "FILE.BIN;1", false);
            record(d, at, 20, 2048, "DIR", true);
            at = record(d, 20 * 2048, 20, 2048, std::string(1, '\0'), true);
            at = record(d, at, 18, 2048, std::string(1, '\1'), true);
            record(d, at, 21, 4, "KEEP.TXT;1", false);
            std::memcpy(&d[19 * 2048], "hello", 5);
            std::memcpy(&d[21 * 2048], "keep", 4);
            std::memset(&d[22 * 2048], 0x5a, 2 * 2048);
            write(iso, d);
            write(a / "FILE.BIN", fileA);
            write(a / "Sub" / "Deep" / "X.BIN", x);
            write(a / "dir" / "new.txt", text("new"));
            write(b / "file.bin", text("later wins"));
        }
        ~Scene()
        {
            std::error_code ec;
            fs::remove_all(root, ec);
        }
    };

    void discImage(Scene &s)
    {
        libs::DiscImage disc;
        std::string error;
        check("image: a missing folder is refused", !disc.overlayFolder(s.root / "missing", error) && !error.empty());
        check("image: kept before open", disc.overlayFolder(s.a, error) && disc.overlayFolder(s.b, error));
        check("image: nothing laid before open", disc.overlaySectors() == 0);
        check("image: the image opens and lays the folders", disc.open(s.iso.string(), error) && disc.sectors() == 24 &&
                                                                 disc.overlaySectors() == 7);
        uint32_t lbn = 0, bytes = 0;
        check("image: the later folder wins", disc.findFile("cdrom0:\\FILE.BIN;1", lbn, bytes) && lbn == 30 && bytes == 10);
        check("image: nested, any case", disc.findFile("\\SUB\\DEEP\\X.BIN;1", lbn, bytes) && lbn == 26 && bytes == 5000);
        check("image: a file the disc lacks", disc.findFile("DIR/NEW.TXT", lbn, bytes) && lbn == 29 && bytes == 3);
        check("image: the disc's other files stay", disc.findFile("DIR/KEEP.TXT;1", lbn, bytes) && lbn == 21 && bytes == 4);

        std::vector<uint8_t> out(4 * 2048, 0xff);
        check("image: a read across the image's end into a folder's file", disc.read(23, 4, out.data()));
        check("image: the image's last sector", out[0] == 0x5a && out[2047] == 0x5a);
        check("image: the host file's bytes", std::memcmp(&out[2048], s.fileA.data(), 3000) == 0);
        check("image: past the host file's end reads zeros", out[2048 + 3000] == 0 && out[3 * 2048 - 1] == 0);
        check("image: the next file starts on its own sector", std::memcmp(&out[3 * 2048], s.x.data(), 2048) == 0);

        // The bytes stay on the host: a change made after the folder was laid is what the next read sees.
        auto changed = s.x;
        for (auto &v : changed) v ^= 0xff;
        write(s.a / "Sub" / "Deep" / "X.BIN", changed);
        out.assign(3 * 2048, 0);
        check("image: read from the host as needed", disc.read(26, 3, out.data()) && std::memcmp(out.data(), changed.data(), 5000) == 0);
        write(s.a / "Sub" / "Deep" / "X.BIN", s.x);
        fs::remove(s.a / "dir" / "new.txt");
        check("image: a host file gone is a read failure", !disc.read(29, 1, out.data()));
        write(s.a / "dir" / "new.txt", text("new"));

        const fs::path c = s.root / "c";
        write(c / "FILE.BIN", text("third"));
        check("image: a folder after open is laid at once", disc.overlayFolder(c, error) && disc.findFile("FILE.BIN", lbn, bytes) &&
                                                                lbn == 31 && bytes == 5 && disc.overlaySectors() == 8);
        check("image: addData follows the folders", disc.addData({1}) == 32);

        libs::DiscImage again;
        check("image: the same folders, the same sectors", again.overlayFolder(s.a, error) && again.overlayFolder(s.b, error) &&
                                                               again.open(s.iso.string(), error) &&
                                                               again.findFile("SUB/DEEP/X.BIN", lbn, bytes) && lbn == 26);

        libs::DiscImage gone;
        const fs::path d = s.root / "d";
        write(d / "Y.BIN", text("y"));
        check("image: kept folder", gone.overlayFolder(d, error));
        fs::remove_all(d);
        error.clear();
        check("image: open fails when a kept folder is gone", !gone.open(s.iso.string(), error) && !gone.isOpen() && !error.empty());
    }

    // ---- The EE library ------------------------------------------------------------------------------------------

    struct EeHost : ee::Host
    {
        void libraryCall(ee::Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("call"); }
        void threadEnded(ee::Dispatcher &, ee::Thread &) override {}
        void vu0Microprogram(ee::Dispatcher &, R5900Context *, uint32_t) override { throw std::runtime_error("VU"); }
        void ioRead(ee::Dispatcher &, R5900Context *, uint32_t, uint32_t, uint64_t[2]) override { throw std::runtime_error("IO"); }
        void ioWrite(ee::Dispatcher &, R5900Context *, uint32_t, uint32_t, const uint64_t[2]) override { throw std::runtime_error("IO"); }
        void fault(ee::Dispatcher &, R5900Context *, const std::string &s) override { throw std::runtime_error(s); }
    };

    void eeLibrary(Scene &s)
    {
        EeHost host;
        libs::Libraries l;
        ee::Dispatcher d(host);
        l.attach(d);
        d.boot(0x100000, 0x1fff000);
        std::string error;
        l.cd.imagePath = s.iso.string();
        check("ee: folders kept for the image", l.cd.disc.overlayFolder(s.a, error) && l.cd.disc.overlayFolder(s.b, error));
        R5900Context c;
        libs::Guest g(d.runtime(), &c);
        auto call = [&](const char *name, std::initializer_list<uint32_t> args) {
            unsigned i = 4;
            for (auto arg : args) c.r[i++].uw[0] = arg;
            const auto *f = l.find(name);
            if (!f) throw std::runtime_error(name);
            f->handler(l, g);
            return c.r[2].sw[0];
        };
        auto str = [&](uint32_t at, const std::string &v) { g.write(at, v.c_str(), uint32_t(v.size() + 1)); return at; };
        std::vector<uint8_t> buffer(64);

        const int32_t fd = call("sceOpen", {str(0x120000, "cdrom0:\\FILE.BIN;1"), 1});
        check("ee: sceOpen of a laid file", fd >= 0);
        check("ee: sceRead gives the folder's bytes", call("sceRead", {uint32_t(fd), 0x130000, 64}) == 10);
        std::memcpy(buffer.data(), g.in(0x130000, 10), 10);
        check("ee: the later folder's contents", std::memcmp(buffer.data(), "later wins", 10) == 0);
        check("ee: sceClose", call("sceClose", {uint32_t(fd)}) == 0);

        const int32_t x = call("sceOpen", {str(0x120000, "cdrom0:\\SUB\\DEEP\\X.BIN;1"), 1});
        check("ee: a nested laid file", x >= 0 && call("sceLseek", {uint32_t(x), 2040, 0}) == 2040);
        check("ee: a read across the host file's sectors", call("sceRead", {uint32_t(x), 0x130000, 20}) == 20);
        std::memcpy(buffer.data(), g.in(0x130000, 20), 20);
        check("ee: the bytes across the sectors", std::memcmp(buffer.data(), s.x.data() + 2040, 20) == 0);
        call("sceClose", {uint32_t(x)});

        check("ee: sceGetstat answers the laid size", call("sceGetstat", {str(0x120000, "cdrom0:\\SUB\\DEEP\\X.BIN;1"), 0x140000}) == 0);
        uint32_t size = g.read32(0x140008), first = g.read32(0x140028);
        check("ee: sceGetstat's size and sector", size == 5000 && first == 26);

        check("ee: sceCdSearchFile finds a file the disc lacks", call("sceCdSearchFile", {0x150000, str(0x120000, "\\DIR\\NEW.TXT;1")}) == 1);
        first = g.read32(0x150000);
        size = g.read32(0x150004);
        check("ee: its record", first == 29 && size == 3);
    }

    // ---- Compiled IRX imports ------------------------------------------------------------------------------------

    using namespace native::irx;
    constexpr uint32_t entry = 0xd000, searchCall = 0xd800, readCall = 0xd808, errorCall = 0xd810, stInitCall = 0xd818,
                       stStartCall = 0xd820, stReadCall = 0xd828, openCall = 0xd830, fileReadCall = 0xd838,
                       closeCall = 0xd840, mode = 0x30000, buffer = 0x31000, names = 0x38000, recordAt = 0x39000,
                       streamError = 0x39100, ring = 0x3a000;
    void unused(Env &) { throw std::runtime_error("unbound fixture entry"); }
    const Entry entries[] = {{entry, unused}};
    const Registration registration("disc-overlay-native", 1, 0xd000, 0x1000, entries, 1);

    uint32_t callIn(Env &e, uint32_t function, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
    {
        e.cpu.gpr[4] = a; e.cpu.gpr[5] = b; e.cpu.gpr[6] = c; e.cpu.gpr[7] = d; e.cpu.gpr[31] = 0xd004;
        if (!e.call(function, 0xd004)) throw std::runtime_error("unexpected yield");
        return e.cpu.gpr[2];
    }
    uint32_t name(Env &e, const std::string &v)
    {
        for (size_t i = 0; i <= v.size(); ++i) e.w8(uint32_t(names + i), i < v.size() ? uint8_t(v[i]) : 0);
        return names;
    }
    bool same(Env &e, uint32_t at, const uint8_t *want, size_t n)
    {
        for (size_t i = 0; i < n; ++i)
            if (e.r8(uint32_t(at + i)) != want[i]) return false;
        return true;
    }

    void compiledImports(Scene &s)
    {
        libs::Libraries libraries;
        CompiledLibraries host{libraries, 0x40000};
        libraries.cd.imagePath = s.iso.string();
        std::string error;
        check("irx: folders kept for the image", libraries.cd.disc.overlayFolder(s.a, error) &&
                                                     libraries.cd.disc.overlayFolder(s.b, error));
        Image image{"disc-overlay-native", 1, 0xd000, entry, 0x12340, std::vector<uint8_t>(0x1000)};
        image.imports = {{searchCall, "cdvdman", 10}, {readCall, "cdvdman", 6}, {errorCall, "cdvdman", 8},
                         {stInitCall, "cdvdman", 56}, {stStartCall, "cdvdman", 59}, {stReadCall, "cdvdman", 57},
                         {openCall, "ioman", 4}, {fileReadCall, "ioman", 6}, {closeCall, "ioman", 5}};
        host.addImage(std::move(image));
        host.useNativeDiscFiles();
        host.bindNative(entry, [&](Env &e) {
            const auto ret = e.cpu.gpr[31];
            // ioman: open, read and close a laid file by its disc path.
            const uint32_t fd = callIn(e, openCall, name(e, "cdrom0:\\FILE.BIN;1"), 1);
            check("irx: ioman opens a laid file", fd != 0xffffffffu);
            check("irx: ioman reads its bytes", callIn(e, fileReadCall, fd, buffer, 64) == 10 &&
                                                    same(e, buffer, reinterpret_cast<const uint8_t *>("later wins"), 10));
            callIn(e, closeCall, fd);

            // cdvdman: search, then read the laid sectors.
            check("irx: sceCdSearchFile finds a laid file", callIn(e, searchCall, recordAt, name(e, "\\SUB\\DEEP\\X.BIN;1")) == 1 &&
                                                                e.r32(recordAt) == 26 && e.r32(recordAt + 4) == 5000);
            e.w8(mode, 0); e.w8(mode + 1, 1); e.w8(mode + 2, 0);
            check("irx: sceCdRead of laid sectors", callIn(e, readCall, 26, 3, buffer, mode) == 1 && callIn(e, errorCall) == 0 &&
                                                        same(e, buffer, s.x.data(), 5000));
            check("irx: a read from the image past its end still fails", callIn(e, readCall, 23, 2, buffer, mode) == 0 &&
                                                                             callIn(e, errorCall) == 0x30);
            check("irx: a read past the overlay's end fails", callIn(e, readCall, 30, 2, buffer, mode) == 0 &&
                                                                  callIn(e, errorCall) == 0x30);

            // The stream: from a laid file it runs to the overlay's end; from the image, to the image's end.
            check("irx: stream init", callIn(e, stInitCall, 16, 4, ring) == 1);
            check("irx: stream from a laid file", callIn(e, stStartCall, 26, mode) == 1 &&
                                                      callIn(e, stReadCall, 3, buffer, 0, streamError) == 3 &&
                                                      e.r32(streamError) == 0 && same(e, buffer, s.x.data(), 5000));
            check("irx: the stream runs to the overlay's end", callIn(e, stReadCall, 8, buffer, 0, streamError) == 2 &&
                                                                   same(e, buffer, reinterpret_cast<const uint8_t *>("new"), 3) &&
                                                                   callIn(e, stReadCall, 1, buffer, 0, streamError) == 0 &&
                                                                   e.r32(streamError) == 0x30);
            check("irx: a stream from the image ends at the image's end", callIn(e, stStartCall, 22, mode) == 1 &&
                                                                              callIn(e, stReadCall, 4, buffer, 0, streamError) == 2);
            e.cpu.gpr[2] = 1;
            e.cpu.pc = ret;
        });
        check("irx: the fixture ran", host.startImage("disc-overlay-native") == 1);
    }
}

int main()
{
    try
    {
        Scene scene;
        discImage(scene);
        eeLibrary(scene);
        compiledImports(scene);
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL %s\n", e.what());
        return 1;
    }
    if (g_failures)
        return 1;
    std::puts("disc overlay folders: image, EE file calls and compiled IRX imports passed");
    return 0;
}
