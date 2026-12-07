// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target's libcd (docs/ps1-target.md section 1): the game's CD calls answered from the player's .cue/.bin,
// with no CD controller emulated. The calls' semantics were identified from the first game's own calls; command
// numbers and result layouts are from psx-spx "CDROM Controller Command Summary". Reads complete at once. CD-DA play
// is tracked (which track, where, the reports a playing drive sends) but not yet mixed: the target is mute for now.
#include "bozo/ps1/ps1.h"
#include "disc.h"
#include "internal.h"

#include <cstring>
#include <cstdio>
#include <vector>

namespace
{
    uint32_t g_pos = 0;        // the head: absolute LBA (MSF - 150)
    uint8_t g_mode = 0;        // Setmode: bit 0 CD-DA, bit 1 AutoPause, bit 2 Report
    bool g_playing = false;
    uint64_t g_playSample = 0; // CD-DA: the next stereo sample played (588 a sector), from Play's position
    uint32_t g_playSub = 0;    // play position fraction: 75 sectors a second, 60 VSyncs a second
    uint64_t g_sectorsRead = 0, g_reads = 0;
    // a drive report waiting for CdReady (psx-spx "CDROM Controller": Play with Report mode sends INT1 every
    // 10 sectors: stat, track, index, mm, ss(+80h for relative), sect, peak lo, peak hi)
    bool g_reportPending = false;
    uint8_t g_report[8] = {};
    bool g_dataEnd = false;    // AutoPause stopped at a track's end (INT4)
    uint32_t g_readyCallback = 0; // CdReadyCallback's function (0: none)

    // The drive's interrupt as libcd's handler passes it on: the ready callback with the interrupt's kind (CdlDataReady
    // 1, CdlDataEnd 4). Its result argument is 0 (no result buffer of libcd's is kept here).
    void ready(Ctx *c, uint32_t kind)
    {
        if (!g_readyCallback || !c) return;
        uint32_t regs[32];
        std::memcpy(regs, c->r, sizeof regs);
        const uint32_t hi = c->hi, lo = c->lo;
        c->r[4] = kind;
        c->r[5] = 0;
        rt_call(c, g_readyCallback);
        std::memcpy(c->r, regs, sizeof regs);
        c->hi = hi;
        c->lo = lo;
    }
    int g_logGetloc = 0;

    uint8_t bcd(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
    uint32_t unbcd(uint8_t b) { return (b >> 4) * 10 + (b & 15); }
    uint8_t stat() { return 0x02 | (g_playing ? 0x80 : 0); }

    // the track table, read once (disc_track_start opens the track files)
    std::vector<uint32_t> &starts()
    {
        static std::vector<uint32_t> s;
        if (s.empty())
            for (size_t k = 1; k <= disc_track_count() + 1; ++k) s.push_back(disc_track_start(k)); // [k-1]: INDEX 01
        return s;
    }
    uint32_t index1(int t) { return starts()[(size_t)t - 1]; }
    // a track owns its pregap (the 150 sectors before its INDEX 01: index 0)
    int trackOf(uint32_t lba)
    {
        int t = 1;
        for (size_t k = 2; k <= disc_track_count(); ++k)
            if (lba + 150 >= index1((int)k)) t = (int)k;
        return t;
    }
    uint32_t msfParam(uint32_t param)
    {
        return (unbcd((uint8_t)rd8(param)) * 60 + unbcd((uint8_t)rd8(param + 1))) * 75 + unbcd((uint8_t)rd8(param + 2)) - 150;
    }
    // where the head is, as GetlocP and reports give it: track, index, position relative to INDEX 01 (counting
    // down in the pregap), absolute position
    void locate(uint8_t out[8])
    {
        const int t = trackOf(g_pos);
        const bool pregap = t >= 2 && g_pos < index1(t);
        const uint32_t rel = pregap ? index1(t) - g_pos : g_pos - index1(t), abs = g_pos + 150;
        out[0] = bcd((uint32_t)t); out[1] = pregap ? 0 : 1;
        out[2] = bcd(rel / 75 / 60); out[3] = bcd(rel / 75 % 60); out[4] = bcd(rel % 75);
        out[5] = bcd(abs / 75 / 60); out[6] = bcd(abs / 75 % 60); out[7] = bcd(abs % 75);
    }

    void command(Ctx *c, uint32_t com, uint32_t param, uint32_t result)
    {
        auto res = [&](int i, uint8_t v) { if (result) wr8(result + i, v); };
        switch (com)
        {
        case 0x01: break; // Getstat
        case 0x02:        // Setloc
            if (param) g_pos = msfParam(param);
            break;
        case 0x03: // Play (libcd sends Setloc first when given a position)
            if (param) g_pos = msfParam(param);
            g_playing = true;
            g_playSub = 0;
            g_playSample = (uint64_t)g_pos * 588u;
            g_dataEnd = false;
            rt_log("CD-DA: Play at LBA %u = track %d (mode %02x)", g_pos, trackOf(g_pos), g_mode);
            break;
        case 0x09: case 0x08: g_playing = false; break; // Pause, Stop
        case 0x0E: if (param) g_mode = (uint8_t)rd8(param); break; // Setmode
        case 0x13: res(1, 1); res(2, bcd((uint32_t)disc_track_count())); break; // GetTN
        case 0x14: { // GetTD: track start (INDEX 01) as minutes, seconds; 0 = the disc's end
            const uint32_t t = param ? unbcd((uint8_t)rd8(param)) : 0;
            const uint32_t msf = (t == 0 ? index1((int)disc_track_count() + 1) : index1((int)t)) + 150;
            res(1, bcd(msf / 75 / 60)); res(2, bcd(msf / 75 % 60));
            break;
        }
        case 0x11: { // GetlocP: track, index, relative MSF, absolute MSF
            uint8_t l[8];
            locate(l);
            for (int i = 0; i < 8; ++i) res(i, l[i]);
            if (g_logGetloc++ < 12)
                rt_log("CD-DA: GetlocP at LBA %u: track %02x index %02x rel %02x:%02x:%02x (fn %08x)", g_pos, l[0], l[1],
                       l[2], l[3], l[4], c->fn);
            return; // no status byte first
        }
        case 0x15: case 0x16: // SeekL, SeekP: the head moves there and stops
            if (param) g_pos = msfParam(param);
            g_playing = false;
            break;
        case 0x0A: case 0x0B: case 0x0C: case 0x0D: break; // Init, Mute, Demute, Setfilter
        case 0x06: case 0x1B: // ReadN/ReadS: CdRead does the transfer
            if (param) g_pos = msfParam(param);
            break;
        default:
            rt_log("CdControl: command %02x not answered (param %08x) from fn %08x", com, param, c->fn);
        }
        res(0, stat());
    }

}

namespace bozo::ps1::native
{
    // CdReadyCallback(func): the function the drive's interrupts are passed to; answers the previous one.
    void CdReadyCallback(Ctx *c)
    {
        const uint32_t previous = g_readyCallback;
        g_readyCallback = c->r[4];
        c->r[2] = previous;
    }

    // CdInit(): the drive is ready at once; libcd's reset also sets up the CD's sound input in the sound processor
    // (libspu.cpp)
    void CdInit(Ctx *c)
    {
        spu_cd_reset();
        c->r[2] = 1;
    }
    void CdControl(Ctx *c) { command(c, c->r[4] & 0xFF, c->r[5], c->r[6]); c->r[2] = 1; }
    void CdControlF(Ctx *c) { command(c, c->r[4] & 0xFF, c->r[5], 0); c->r[2] = 1; }
    void CdSync(Ctx *c) { if (c->r[5]) wr8(c->r[5], stat()); c->r[2] = 2; }  // CdlComplete
    // CdReady(mode, result): CdlDataReady (1) with the pending report, CdlDataEnd (4) after AutoPause, else
    // CdlNoIntr (0). Mode 0 would block until one comes; while playing with reports one comes within 10 sectors,
    // so it is answered at once (the runtime's clock does not run inside a native call).
    void CdReady(Ctx *c)
    {
        const uint32_t result = c->r[5];
        if (g_reportPending)
        {
            g_reportPending = false;
            if (result)
                for (int i = 0; i < 8; ++i) wr8(result + i, g_report[i]);
            c->r[2] = 1;
            return;
        }
        if (result) wr8(result, stat());
        if (g_dataEnd) { g_dataEnd = false; c->r[2] = 4; return; }
        c->r[2] = 0;
    }
    // CdRead(sectors, buf, mode): 2048 bytes a sector (mode bit 0x20 would ask for 2340: not used by this game)
    void CdRead(Ctx *c)
    {
        const uint32_t n = c->r[4], buf = c->r[5], mode = c->r[6];
        if (mode & 0x20)
            rt_log("CdRead: 2340-byte sectors asked (mode %02x): not answered", mode);
        uint8_t sec[2048];
        for (uint32_t i = 0; i < n; ++i)
        {
            if (!disc_read_user(g_pos + i, sec))
            {
                rt_log("CdRead: LBA %u out of the disc", g_pos + i);
                break;
            }
            for (uint32_t k = 0; k < 2048; k += 4)
                wr32(buf + i * 2048 + k, sec[k] | (sec[k + 1] << 8) | (sec[k + 2] << 16) | ((uint32_t)sec[k + 3] << 24));
        }
        ++g_reads;
        g_sectorsRead += n;
        if (g_reads <= 64)
            rt_log("CdRead: %u sectors at LBA %u to %08x", n, g_pos, buf);
        g_pos += n;
        g_playing = false;
        c->r[2] = 1;
    }
    void CdReadSync(Ctx *c) { if (c->r[5]) wr8(c->r[5], stat()); c->r[2] = 0; } // nothing left to read
}

// CD-DA for this VBlank: the playing track's samples from the play position (the .bin's raw sectors: 588 stereo 16-bit
// samples each, little-endian, left first), as many as the VBlank plays (735 at 75 sectors a second). The sample
// position follows Play's; libcd_vblank moves the drive's own position at the same rate.
size_t libcd_audio(int16_t *out, size_t frames)
{
    if (!g_playing) return 0;
    static uint32_t cachedLba = 0xFFFFFFFFu;
    static uint8_t sector[2352];
    for (size_t i = 0; i < frames; ++i, ++g_playSample)
    {
        const uint32_t lba = (uint32_t)(g_playSample / 588u), at = (uint32_t)(g_playSample % 588u) * 4u;
        if (lba != cachedLba)
        {
            if (!disc_read_raw(lba, sector)) std::memset(sector, 0, sizeof sector);
            cachedLba = lba;
        }
        out[2 * i] = (int16_t)(sector[at] | (sector[at + 1] << 8));
        out[2 * i + 1] = (int16_t)(sector[at + 2] | (sector[at + 3] << 8));
    }
    return frames;
}

// Each VSync: a playing drive moves 75 sectors a second (NTSC: 1.25 a VSync), reports every 10 sectors in Report
// mode, and with AutoPause stops where the next track starts (CdlDataEnd). Reports and the end go to the ready
// callback.
void libcd_vblank(Ctx *c)
{
    if (!g_playing) return;
    g_playSub += 75;
    while (g_playSub >= 60)
    {
        g_playSub -= 60;
        const int before = trackOf(g_pos);
        ++g_pos;
        if (g_pos >= index1((int)disc_track_count() + 1))
        {
            g_playing = false;
            g_dataEnd = true;
            ready(c, 4);
            return;
        }
        if ((g_mode & 2) && trackOf(g_pos) != before)
        {
            g_playing = false;
            g_dataEnd = true;
            ready(c, 4);
            return;
        }
        if ((g_mode & 4) && g_pos % 10 == 0)
        {
            uint8_t l[8];
            locate(l);
            const bool relative = (g_pos / 10) % 2 == 1; // reports alternate absolute and relative positions
            g_report[0] = stat();
            g_report[1] = l[0];
            g_report[2] = l[1];
            g_report[3] = relative ? l[2] : l[5];
            g_report[4] = relative ? (uint8_t)(l[3] | 0x80) : l[6];
            g_report[5] = relative ? l[4] : l[7];
            g_report[6] = g_report[7] = 0; // peak level: no audio yet
            g_reportPending = true;
            ready(c, 1);
        }
    }
}
