// SPDX-License-Identifier: MIT
// Sony's system libraries of SDK 2.1.x (libkernel's helpers, libgraph, libcdvd, sifcmd/sifrpc, libsdr's client, the
// file I/O client): shared decomp routines (docs/specs/shared-decomp.md), written from DC's hand-written copies
// (DC_Recomp's decomp/src/syslib.cpp), every address of DC's turned into a reference (call.ref, hi, lo, callee,
// tailCallRef, at). Each routine names the DC function it was written from and the TMB and VP2S functions whose
// signature it matches (docs/shared-decomp-matches.md).
//
// DC's notes:
//   The Sony system libraries the game links (libkernel's helpers, libgraph, libcdvd, libsif's RPC client, libsdr's
//   remote client, the file I/O client): the routines the engine's own handlers do not take, as the original runs them.
//   The kernel itself (its syscalls) and the IOP stay the engine's: a syscall here calls it as the original does.
//   Hardware registers (INTC_STAT) are reached through the engine's memory map, as the generated code reaches them.

#include "bozo/decomp/shared.h"
#include "bozo/decomp/ps2float.h"
#include "bozo/recomp.h"
#include <cstdint>
#include <initializer_list>

namespace bozo::decomp::lib
{
    namespace
    {
        // A hardware register (INTC_STAT, 0x1000F000), as the original's lw / sw reach it: through the engine's memory
        // map, as the generated code does (no view holds one).
        uint32_t ioWord(const Call &call, uint32_t a) { return bozo::load<uint32_t>(call.ram, call.ctx, call.rt, a); }
        void setIoWord(const Call &call, uint32_t a, uint32_t v)
        {
            bozo::store<uint32_t>(call.ram, call.ctx, call.rt, a, v);
        }
        uint64_t sx(uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
        int64_t sd(uint64_t v) { return static_cast<int64_t>(v); }
        uint32_t &word(const Call &call, uint32_t a) { return *Ptr<uint32_t>{call.ram, a}; }
        uint16_t &half(const Call &call, uint32_t a) { return *Ptr<uint16_t>{call.ram, a}; }
        uint8_t &byte(const Call &call, uint32_t a) { return *Ptr<uint8_t>{call.ram, a}; }
        uint64_t &dword(const Call &call, uint32_t a) { return *Ptr<uint64_t>{call.ram, a}; }
    }

    // sceGsSetHalfOffset(): a leaf (no calls).
    // From DC 0x113e48 sceGsSetHalfOffset. Matches TMB 0x204ac8 sceGsSetHalfOffset, 0x204d30 sceGsSetHalfOffset2; VP2S 0x122db8 fn_122db8, 0x123020 fn_123020.
    SHARED_ROUTINE(sceGsSetHalfOffset, SHARED_SIG(0x5491bf3ad0b993ecull, 0x88), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = dword(call, r[4].uw[0] + 0x30);
        r[5].ud[0] = sx(r[5].uw[0] << 16);
        r[6].ud[0] = sx(r[6].uw[0] << 16);
        r[5].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[5].uw[0]) >> 16));
        r[3].ud[0] = r[2].ud[0] >> 16;
        r[6].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[6].uw[0]) >> 16));
        r[2].ud[0] = r[2].ud[0] >> 48;
        r[3].ud[0] = r[3].ud[0] & 0x7ff;
        r[2].ud[0] = r[2].ud[0] & 0x7ff;
        r[3].ud[0] = r[3].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(sd(r[3].ud[0]) >> 32);
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 32);
        r[6].ud[0] = r[6].ud[0] << 48;
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
        r[5].ud[0] = r[5].ud[0] << 48;
        r[3].ud[0] = sx(r[3].uw[0] + 0x1);
        r[2].ud[0] = r[2].ud[0] >> 1;
        r[6].ud[0] = static_cast<uint64_t>(sd(r[6].ud[0]) >> 48);
        r[5].ud[0] = static_cast<uint64_t>(sd(r[5].ud[0]) >> 48);
        r[3].ud[0] = r[3].ud[0] >> 1;
        r[6].ud[0] = r[6].ud[0] - r[2].ud[0];
        r[5].ud[0] = r[5].ud[0] - r[3].ud[0];
        r[2].ud[0] = r[6].ud[0] << 4;
        r[7].ud[0] = sx(r[7].uw[0] << 16);
        {
            const bool c = r[7].ud[0] == 0;
            r[5].ud[0] = r[5].ud[0] << 4;
            if (c)
                goto L_0078;
        }
        r[2].ud[0] = r[2].ud[0] + 0x8;
        r[2].ud[0] = r[2].ud[0] << 32;
        goto L_007c;
    L_0078:
        r[2].ud[0] = r[6].ud[0] << 36;
    L_007c:
        r[2].ud[0] = r[5].ud[0] | r[2].ud[0];
        dword(call, r[4].uw[0] + 0x20) = r[2].ud[0];
        return;
    }

    // CB_DelayTh(): a leaf (no calls).
    // From DC 0x109598 CB_DelayTh. Matches TMB 0x2107b8 CB_DelayTh.
    SHARED_ROUTINE(CB_DelayTh, SHARED_SIG(0xb7761d26854fad08ull, 0x8), leaf, v0, "t")
    {
        auto &r = call.ctx->r;
        r[4].ud[0] = r[6].ud[0] + 0; call.tailCallRef(0); return;
    }

    // cd_callback(): it calls iSignalSema.
    // From DC 0x109648 cd_callback. Matches TMB 0x210868 cd_callback.
    SHARED_ROUTINE(cd_callback, SHARED_SIG(0xf6ab4083647095c5ull, 0xb0), calls, v0, "ggggghgggcgggcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x64: goto L_0064;
        case 0x8c: goto L_008c;
        default: break;
        }
        call.open(0x20, saves);
        r[5].ud[0] = sx(call.ref(5));
        dword(call, call.sp()) = r[16].ud[0];
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[16].ud[0] = sx(call.ref(5));
        r[3].ud[0] = sx(word(call, r[4].uw[0]));
        r[4].ud[0] = sx(call.ref(5));
        word(call, call.ref(0)) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, call.ref(1)));
        word(call, call.ref(2)) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, call.ref(3)));
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(5));
            if (c)
                goto L_0058;
        }
        r[3].ud[0] = sx(word(call, call.ref(4)));
        r[2].ud[0] = 0xb;
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(call.ref(5));
            if (c)
                goto L_0058;
        }
        word(call, call.ref(6)) = 0;
        r[2].ud[0] = sx(call.ref(5));
        word(call, call.ref(7)) = 0;
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_00a4;
    L_0058:
        r[4].ud[0] = sx(word(call, r[2].uw[0] + call.lo(8)));
        if (call.callGuest(8, call.callee(9), call.at(0x64))) // iSignalSema
            return;
    L_0064:
        r[3].ud[0] = sx(call.ref(5));
        r[2].ud[0] = sx(word(call, call.ref(10)));
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(5));
            if (c)
                goto L_0094;
        }
        r[3].ud[0] = sx(word(call, call.ref(11)));
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(5));
            if (c)
                goto L_0094;
        }
        r[4].ud[0] = sx(word(call, call.ref(12)));
        if (call.callGuest(8, call.callee(13), call.at(0x8c))) // iSignalSema
            return;
    L_008c:
        goto L_009c;
    L_0094:
        r[2].ud[0] = sx(call.ref(5));
        word(call, call.ref(14)) = 0;
    L_009c:
        word(call, r[16].uw[0] + call.lo(15)) = 0;
        r[31].ud[0] = dword(call, call.sp() + 0x10);
    L_00a4:
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(cd_callback, 0x64, 0x8c);

    // _Cdvd_cbLoop(): it calls WaitSema, ExitDeleteThread, printf, PowerOffCB.
    // From DC 0x1096f8 _Cdvd_cbLoop. Matches TMB 0x210918 _Cdvd_cbLoop.
    SHARED_ROUTINE(_Cdvd_cbLoop, SHARED_SIG(0x40f96ac02182a096ull, 0xc8), calls, v0, "cgggggcggggcgggggcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x70: goto L_0070;
        case 0x88: goto L_0088;
        case 0xa8: goto L_00a8;
        case 0xc0: goto L_00c0;
        case 0x48: goto L_0048;
        default: break;
        }
        call.open(0x90, saves);
        dword(call, call.sp() + 0x70) = r[23].ud[0];
        dword(call, call.sp() + 0x60) = r[22].ud[0];
        r[23].ud[0] = sx(call.hi(1));
        dword(call, call.sp() + 0x50) = r[21].ud[0];
        r[22].ud[0] = sx(call.hi(2));
        dword(call, call.sp() + 0x40) = r[20].ud[0];
        r[21].ud[0] = sx(call.hi(3));
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        r[20].ud[0] = sx(call.hi(9));
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[19].ud[0] = sx(call.hi(4));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = sx(call.hi(5));
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = sx(call.hi(7));
        dword(call, call.sp() + 0x80) = r[31].ud[0];
        r[16].ud[0] = sx(call.hi(8));
    L_0048:
        r[4].ud[0] = sx(word(call, r[23].uw[0] + call.lo(1)));
        if (call.callGuest(8, call.callee(0), call.at(0x50))) // WaitSema
            return;
    L_0050:
        r[3].ud[0] = sx(word(call, r[19].uw[0] + call.lo(2)));
        r[2].ud[0] = sx(0xffffffff);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(3)));
            if (c)
                goto L_0074;
        }
        word(call, r[18].uw[0] + call.lo(4)) = 0;
        word(call, r[22].uw[0] + call.lo(5)) = 0;
        word(call, r[19].uw[0] + call.lo(7)) = 0;
        if (call.callGuest(8, call.callee(6), call.at(0x70))) // ExitDeleteThread
            return;
    L_0070:
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(8)));
    L_0074:
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[4].ud[0] = sx(r[20].uw[0] + call.lo(9));
            if (c)
                goto L_0088;
        }
        r[5].ud[0] = sx(word(call, r[17].uw[0] + call.lo(10)));
        r[6].ud[0] = sx(word(call, r[16].uw[0] + call.lo(12)));
        if (call.callGuest(8, call.callee(11), call.at(0x88))) // printf
            return;
    L_0088:
        r[3].ud[0] = sx(word(call, r[17].uw[0] + call.lo(13)));
        if (r[3].ud[0] == 0)
            goto L_00a8;
        r[2].ud[0] = sx(word(call, r[16].uw[0] + call.lo(14)));
        if (r[2].ud[0] == 0)
            goto L_00a8;
        r[4].ud[0] = sx(word(call, r[16].uw[0] + call.lo(15)));
        if (call.callGuest(8, r[3].uw[0], call.at(0xa8)))
            return;
    L_00a8:
        r[3].ud[0] = sx(word(call, r[16].uw[0] + call.lo(16)));
        r[2].ud[0] = 0xb;
        if (r[3].ud[0] != r[2].ud[0])
            goto L_00c0;
        if (call.callGuest(8, call.callee(17), call.at(0xc0))) // PowerOffCB
            return;
    L_00c0:
        word(call, r[18].uw[0] + call.lo(18)) = 0;
        if (call.checkpoint(32, call.at(0x48)))
            return;
        goto L_0048;
    }
    SHARED_RESUMES(_Cdvd_cbLoop, 0x50, 0x70, 0x88, 0xa8, 0xc0, 0x48);

    // cd_read_intr(): a leaf (no calls).
    // From DC 0x109898 cd_read_intr. Matches TMB 0x210ab8 cd_read_intr.
    SHARED_ROUTINE(cd_read_intr, SHARED_SIG(0xb0785df641118ba3ull, 0xa0), leaf, v0, "hhtg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x78: goto L_0078;
        default: break;
        }
        r[2].ud[0] = sx(call.ref(0));
        r[6].ud[0] = r[4].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(word(call, r[6].uw[0]));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[9].ud[0] = sx(call.ref(1));
            if (c)
                goto L_0058;
        }
        r[8].ud[0] = sx(word(call, r[6].uw[0] + 0x8));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0058;
        }
        r[7].ud[0] = sx(r[6].uw[0] + 0x10);
        r[9].ud[0] = sx(call.ref(1));
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
    L_0030:
        r[4].ud[0] = sx(r[8].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[4].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[6].uw[0]));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
        goto L_005c;
    L_0058:
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
    L_005c:
        if (sd(r[2].ud[0]) <= 0)
            goto L_0098;
        r[8].ud[0] = sx(word(call, r[6].uw[0] + 0xc));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0098;
        }
        r[7].ud[0] = sx(r[6].uw[0] + 0x50);
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
    L_0078:
        r[4].ud[0] = sx(r[8].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[4].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x78)))
                    return;
                goto L_0078;
            }
        }
    L_0098:
        r[4].ud[0] = sx(r[9].uw[0] + call.lo(3));
        call.tailCallRef(2); // cd_callback, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(cd_read_intr, 0x30, 0x78);

    // cmd_sem_init(): it calls CreateSema.
    // From DC 0x109938 cmd_sem_init. Matches TMB 0x210b58 cmd_sem_init.
    SHARED_ROUTINE(cmd_sem_init, SHARED_SIG(0x3189430a7774f77aull, 0x94), calls, v0, "gghccggcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0x70: goto L_0070;
        default: break;
        }
        call.open(0x50, saves);
        r[3].ud[0] = sx(0xffffffff);
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        r[17].ud[0] = sx(call.ref(2));
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[2].ud[0] = sx(word(call, call.ref(0)));
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            dword(call, call.sp() + 0x20) = r[16].ud[0];
            if (c)
                goto L_0038;
        }
        r[16].ud[0] = sx(call.ref(2));
        r[2].ud[0] = sx(word(call, call.ref(1)));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            r[31].ud[0] = dword(call, call.sp() + 0x40);
            if (c)
                goto L_0084;
        }
        r[2].ud[0] = 1;
        goto L_0040;
    L_0038:
        r[16].ud[0] = sx(call.ref(2));
        r[2].ud[0] = 1;
    L_0040:
        word(call, call.sp() + 0x14) = 0;
        word(call, call.sp() + 0x4) = r[2].uw[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        word(call, call.sp() + 0x8) = r[2].uw[0];
        if (call.callGuest(8, call.callee(3), call.at(0x54))) // CreateSema
            return;
    L_0054:
        r[4].ud[0] = r[29].ud[0] + 0;
        word(call, r[17].uw[0] + call.lo(5)) = r[2].uw[0];
        if (call.callGuest(8, call.callee(4), call.at(0x60))) // CreateSema
            return;
    L_0060:
        word(call, r[16].uw[0] + call.lo(6)) = r[2].uw[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        word(call, call.sp() + 0x8) = 0;
        if (call.callGuest(8, call.callee(7), call.at(0x70))) // CreateSema
            return;
    L_0070:
        r[3].ud[0] = sx(call.ref(2));
        word(call, call.ref(8)) = r[2].uw[0];
        r[2].ud[0] = sx(call.ref(2));
        word(call, call.ref(9)) = 0;
        r[31].ud[0] = dword(call, call.sp() + 0x40);
    L_0084:
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(cmd_sem_init, 0x54, 0x60, 0x70);

    // cdvd_exit(): it calls SignalSema, DeleteSema.
    // From DC 0x1099d0 cdvd_exit. Matches TMB 0x210bf0 cdvd_exit.
    SHARED_ROUTINE(cdvd_exit, SHARED_SIG(0xa0b2a8f24cc0b651ull, 0x68), calls, v0, "ggcghhcgcggt")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x48: goto L_0048;
        case 0x54: goto L_0054;
        default: break;
        }
        r[2].ud[0] = sx(call.ref(4));
        r[29].ud[0] = sx(call.sp() + 0xffffffe0);
        r[3].ud[0] = sx(word(call, call.ref(0)));
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        {
            const bool c = r[3].ud[0] == 0;
            dword(call, call.sp()) = r[16].ud[0];
            if (c)
                goto L_0038;
        }
        r[3].ud[0] = sx(call.ref(5));
        r[2].ud[0] = sx(0xffffffff);
        word(call, call.ref(1)) = r[2].uw[0];
        r[16].ud[0] = sx(call.ref(4));
        r[4].ud[0] = sx(word(call, call.ref(3)));
        if (call.callGuest(8, call.callee(2), call.at(0x30))) // SignalSema
            return;
    L_0030:
        r[2].ud[0] = sx(call.ref(4));
        goto L_0040;
    L_0038:
        r[16].ud[0] = sx(call.ref(4));
        r[2].ud[0] = sx(call.ref(4));
    L_0040:
        r[4].ud[0] = sx(word(call, r[2].uw[0] + call.lo(7)));
        if (call.callGuest(8, call.callee(6), call.at(0x48))) // DeleteSema
            return;
    L_0048:
        r[3].ud[0] = sx(call.ref(4));
        r[4].ud[0] = sx(word(call, call.ref(9)));
        if (call.callGuest(8, call.callee(8), call.at(0x54))) // DeleteSema
            return;
    L_0054:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + call.lo(10)));
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x20); call.tailCallRef(11); return;
    }
    SHARED_RESUMES(cdvd_exit, 0x30, 0x48, 0x54);

    // PowerOffCB(): it calls sceSifInitRpc, sceSifBindRpc, printf, sceSifCallRpc.
    // From DC 0x109b60 PowerOffCB. Matches TMB 0x210d80 PowerOffCB.
    SHARED_ROUTINE(PowerOffCB, SHARED_SIG(0x9767f1c3bb309415ull, 0x148), calls, v0, "cgggcghcghghgggggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x40: goto L_0040;
        case 0x8c: goto L_008c;
        case 0xb0: goto L_00b0;
        case 0xb8: goto L_00b8;
        case 0x78: goto L_0078;
        case 0x38: goto L_0038;
        case 0x124: goto L_0124;
        default: break;
        }
        call.open(0x60, saves);
        r[4].ud[0] = 0 + 0;
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x50) = r[31].ud[0];
        r[18].ud[0] = sx(call.hi(1));
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // sceSifInitRpc
            return;
    L_0024:
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(1)));
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[19].ud[0] = sx(call.hi(2));
            if (c)
                goto L_00e8;
        }
        r[17].ud[0] = 0 + 0;
        goto L_0074;
    L_0038:
        r[4].ud[0] = sx(r[17].uw[0] + 0x1);
        r[3].ud[0] = sx(0xffffffff);
    L_0040:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x40)))
                return;
            goto L_0040;
        }
        r[2].ud[0] = r[17].ud[0] + 0;
        r[2].ud[0] = sd(r[2].ud[0]) < 17 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[17].ud[0] = r[4].ud[0] + 0;
            if (c)
                goto L_0074;
        }
        r[2].ud[0] = 0 + 0;
        goto L_012c;
    L_0074:
        r[16].ud[0] = sx(r[19].uw[0] + call.lo(2));
    L_0078:
        r[5].ud[0] = sx(call.hi(3));
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[5].ud[0] | call.lo(3);
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x8c))) // sceSifBindRpc
            return;
    L_008c:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x24));
            goto L_00dc;
        }
        r[2].ud[0] = sx(call.hi(5));
        r[3].ud[0] = sx(word(call, call.ref(5)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[2].ud[0] = sx(call.ref(6));
            if (c)
                goto L_00b4;
        }
        r[4].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(call.ref(8));
        if (call.callGuest(8, call.callee(7), call.at(0xb0))) // printf
            return;
    L_00b0:
        r[2].ud[0] = sx(call.ref(9));
    L_00b4:
        r[3].ud[0] = sx(0xffffffff);
    L_00b8:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0xb8)))
                return;
            goto L_00b8;
        }
        r[16].ud[0] = sx(r[19].uw[0] + call.lo(10));
        if (call.checkpoint(32, call.at(0x78)))
            return;
        goto L_0078;
    L_00dc:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(11));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x38)))
                    return;
                goto L_0038;
            }
        }
        word(call, r[18].uw[0] + call.lo(12)) = 0;
    L_00e8:
        r[2].ud[0] = sx(call.hi(10));
        r[3].ud[0] = 0xb;
        r[5].ud[0] = sx(call.ref(13));
        r[11].ud[0] = sx(call.hi(16));
        word(call, call.sp()) = r[5].uw[0];
        r[4].ud[0] = sx(r[19].uw[0] + call.lo(14));
        word(call, call.ref(15)) = r[3].uw[0];
        r[11].ud[0] = sx(call.ref(16));
        r[5].ud[0] = 1;
        r[6].ud[0] = 1;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = 0 + 0;
        r[10].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(17), call.at(0x124))) // sceSifCallRpc
            return;
    L_0124:
        r[3].ud[0] = sx(0xffffffff);
        r[2].ud[0] = sd(r[3].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
    L_012c:
        r[31].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x60, saves);
    }
    SHARED_RESUMES(PowerOffCB, 0x24, 0x40, 0x8c, 0xb0, 0xb8, 0x78, 0x38, 0x124);

    // ncmd_prechk(): it calls cmd_sem_init, PollSema, printf, ReferThreadStatus, sceCdSync, SignalSema, sceSifInitRpc,
    // sceSifBindRpc.
    // From DC 0x109f98 ncmd_prechk. Matches TMB 0x2111b8 ncmd_prechk, 0x212060 scmd_prechk.
    SHARED_ROUTINE(ncmd_prechk, SHARED_SIG(0x5c79cc3bd0b0cd90ull, 0x170), calls, v0, "cgcggggcggcgcgccghggcghcghgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x2c: goto L_002c;
        case 0x58: goto L_0058;
        case 0x7c: goto L_007c;
        case 0x84: goto L_0084;
        case 0x98: goto L_0098;
        case 0xa8: goto L_00a8;
        case 0xc8: goto L_00c8;
        case 0xfc: goto L_00fc;
        case 0x120: goto L_0120;
        case 0x128: goto L_0128;
        case 0xe8: goto L_00e8;
        case 0xc0: goto L_00c0;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[16].ud[0] = sx(call.hi(1));
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // cmd_sem_init
            return;
    L_0020:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + call.lo(1)));
        if (call.callGuest(8, call.callee(2), call.at(0x2c))) // PollSema
            return;
    L_002c:
        r[3].ud[0] = sx(word(call, r[16].uw[0] + call.lo(3)));
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(call.hi(3));
            if (c)
                goto L_0060;
        }
        r[3].ud[0] = sx(word(call, call.ref(4)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[2].ud[0] = sx(call.hi(4));
            if (c)
                goto L_0098;
        }
        r[4].ud[0] = sx(call.hi(6));
        r[6].ud[0] = sx(word(call, call.ref(5)));
        r[4].ud[0] = sx(call.ref(6));
        r[5].ud[0] = r[17].ud[0] + 0;
        if (call.callGuest(8, call.callee(7), call.at(0x58))) // printf
            return;
    L_0058:
        r[2].ud[0] = 0 + 0;
        goto L_0158;
    L_0060:
        r[2].ud[0] = sx(call.hi(8));
        r[3].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(word(call, call.ref(8)));
        r[5].ud[0] = sx(call.hi(11));
        word(call, call.ref(9)) = r[17].uw[0];
        r[5].ud[0] = sx(call.ref(11));
        if (call.callGuest(8, call.callee(10), call.at(0x7c))) // ReferThreadStatus
            return;
    L_007c:
        r[4].ud[0] = 1;
        if (call.callGuest(8, call.callee(12), call.at(0x84))) // sceCdSync
            return;
    L_0084:
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = 0 + 0;
            if (c)
                goto L_00a0;
        }
        r[4].ud[0] = sx(word(call, r[16].uw[0] + call.lo(13)));
        if (call.callGuest(8, call.callee(14), call.at(0x98))) // SignalSema
            return;
    L_0098:
        r[2].ud[0] = 0 + 0;
        goto L_0158;
    L_00a0:
        r[18].ud[0] = sx(call.hi(9));
        if (call.callGuest(8, call.callee(15), call.at(0xa8))) // sceSifInitRpc
            return;
    L_00a8:
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(16)));
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = 1;
            if (c)
                goto L_0158;
        }
        r[17].ud[0] = sx(call.hi(18));
        goto L_00e4;
    L_00c0:
        r[2].ud[0] = sx(call.ref(17));
        r[3].ud[0] = sx(0xffffffff);
    L_00c8:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0xc8)))
                return;
            goto L_00c8;
        }
    L_00e4:
        r[16].ud[0] = sx(r[17].uw[0] + call.lo(18));
    L_00e8:
        r[5].ud[0] = sx(call.hi(19));
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[5].ud[0] | call.lo(19);
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(20), call.at(0xfc))) // sceSifBindRpc
            return;
    L_00fc:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x24));
            goto L_014c;
        }
        r[2].ud[0] = sx(call.hi(13));
        r[3].ud[0] = sx(word(call, call.ref(21)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[2].ud[0] = sx(call.ref(22));
            if (c)
                goto L_0124;
        }
        r[4].ud[0] = sx(call.hi(24));
        r[4].ud[0] = sx(call.ref(24));
        if (call.callGuest(8, call.callee(23), call.at(0x120))) // printf
            return;
    L_0120:
        r[2].ud[0] = sx(call.ref(25));
    L_0124:
        r[3].ud[0] = sx(0xffffffff);
    L_0128:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x128)))
                return;
            goto L_0128;
        }
        r[16].ud[0] = sx(r[17].uw[0] + call.lo(26));
        if (call.checkpoint(32, call.at(0xe8)))
            return;
        goto L_00e8;
    L_014c:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 1;
            if (c)
            {
                if (call.checkpoint(32, call.at(0xc0)))
                    return;
                goto L_00c0;
            }
        }
        word(call, r[18].uw[0] + call.lo(27)) = 0;
    L_0158:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(ncmd_prechk, 0x20, 0x2c, 0x58, 0x7c, 0x84, 0x98, 0xa8, 0xc8, 0xfc, 0x120, 0x128, 0xe8, 0xc0);

    // scmd_prechk (DC 0x10aea0): the same code as ncmd_prechk (one shared routine binds both).


    // VSync(): a leaf (no calls).
    // From DC 0x1147a0 VSync. Matches TMB 0x223a20 VSync.
    SHARED_ROUTINE(VSync, SHARED_SIG(0x69a48fc829702b7full, 0x40), leaf, v0, "ggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = 4;
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        setIoWord(call, r[2].uw[0], r[3].uw[0]); // INTC_STAT (0x1000F000): the vblank-start bit cleared
    L_0010:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(ioWord(call, call.ref(1))) /* INTC_STAT */;
        r[2].ud[0] = r[2].ud[0] & 0x4;
        if (r[2].ud[0] == 0)
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
        r[2].ud[0] = 4;
        r[1].ud[0] = sx(call.hi(2));
        setIoWord(call, call.ref(2), r[2].uw[0]); // INTC_STAT: the vblank-start bit cleared
        return;
    }
    SHARED_RESUMES(VSync, 0x10);

    // VSync2(): it calls SetVSyncFlag.
    // From DC 0x1147e0 VSync2.
    SHARED_ROUTINE(VSync2, SHARED_SIG(0x61675c64f98fc005ull, 0x60), calls, v0, "cggg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        default: break;
        }
        call.open(0x20, saves);
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        r[5].ud[0] = r[29].ud[0] | 0x8;
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // SetVSyncFlag
            return;
    L_0014:
        r[3].ud[0] = sx(call.hi(1));
        word(call, call.sp()) = 0;
        r[3].ud[0] = r[3].ud[0] | call.lo(1);
        r[2].ud[0] = 4;
        setIoWord(call, r[3].uw[0], r[2].uw[0]); // INTC_STAT (0x1000F000): the vblank-start bit cleared
    L_0028:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = sx(ioWord(call, call.ref(2))) /* INTC_STAT */;
        r[2].ud[0] = r[2].ud[0] & 0x4;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = 4;
            if (c)
                goto L_0048;
        }
        r[2].ud[0] = sx(word(call, call.sp()));
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 4;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
    L_0048:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        r[1].ud[0] = sx(call.hi(3));
        setIoWord(call, call.ref(3), r[2].uw[0]); // INTC_STAT: the vblank-start bit cleared
        r[2].ud[0] = dword(call, call.sp() + 0x8);
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(VSync2, 0x14, 0x28);

    // ioctl(): a leaf (no calls).
    // From DC 0x114968 ioctl. Matches TMB 0x223be0 close, 0x223be8 ioctl, 0x223bf0 lseek; VP2S 0x1378c8 fn_1378c8, 0x1378d8 fn_1378d8, 0x142a24 fn_142a24.
    SHARED_ROUTINE(ioctl, SHARED_SIG(0x4eb890e7542110ccull, 0x8), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(0xffffffff);
        return;
    }

    // sbrk(): it calls EndOfHeap, __errno.
    // From DC 0x114978 sbrk.
    SHARED_ROUTINE(sbrk, SHARED_SIG(0xe5632774700c7a3eull, 0xa8), calls, v0, "hhggcgcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x58: goto L_0058;
        case 0x6c: goto L_006c;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = sx((call.ctx->pc = call.at(0x14), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = sx(call.ref(0));
        r[17].ud[0] = r[17].ud[0] & r[2].ud[0];
        {
            const bool c = r[17].ud[0] == 0;
            r[18].ud[0] = sx(call.hi(2));
            if (c)
                goto L_004c;
        }
    L_0028:
        call.ctx->pc = call.at(0x28); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x30), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[3].ud[0] = sx(call.ref(1));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x28)))
                return;
            goto L_0028;
        }
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(2)));
        goto L_0050;
    L_004c:
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(3)));
    L_0050:
        r[16].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0x58))) // EndOfHeap
            return;
    L_0058:
        r[2].ud[0] = r[2].ud[0] < r[16].ud[0] ? 1 : 0;
        if (r[2].ud[0] == 0)
        {
            r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(5)));
            goto L_0084;
        }
        if (call.callGuest(8, call.callee(6), call.at(0x6c))) // __errno
            return;
    L_006c:
        r[3].ud[0] = 0xc;
        word(call, r[2].uw[0]) = r[3].uw[0];
        call.ctx->pc = call.at(0x74); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | call.lo(7);
        goto L_0090;
    L_0084:
        {
            const bool c = r[17].ud[0] == 0;
            word(call, r[18].uw[0] + call.lo(8)) = r[16].uw[0];
            if (c)
                goto L_0090;
        }
        call.ctx->pc = call.at(0x8c); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
    L_0090:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sbrk, 0x28, 0x58, 0x6c);

    // isatty(): a leaf (no calls).
    // From DC 0x114a20 isatty. Matches TMB 0x2089a0 sceMpegDelete, 0x223ca8 isatty, 0x223cc8 getpid; VP2S 0x126dd8 fn_126dd8, 0x1279e0 fn_1279e0, 0x137990 fn_137990.
    SHARED_ROUTINE(isatty, SHARED_SIG(0xbb33ad28ddc0b1a3ull, 0x8), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = 1;
        return;
    }

    // kill(): it calls Exit.
    // From DC 0x114a48 kill. Matches TMB 0x223cd0 kill; VP2S 0x1379b8 fn_1379b8.
    SHARED_ROUTINE(kill, SHARED_SIG(0xedb26fef80bf3d4bull, 0x28), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        call.open(0x10, saves);
        r[2].ud[0] = 1;
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            dword(call, call.sp()) = r[31].ud[0];
            if (c)
                goto L_0018;
        }
        r[4].ud[0] = r[5].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // Exit
            return;
    L_0018:
        r[31].ud[0] = dword(call, call.sp());
        r[2].ud[0] = 0 + 0;
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(kill, 0x18);

    // unlink(): it calls __errno.
    // From DC 0x114a98 unlink. Matches TMB 0x223bb8 open, 0x223cf8 stat, 0x223d20 unlink; VP2S 0x1378a0 fn_1378a0, 0x1379e0 fn_1379e0, 0x137a08 fn_137a08.
    SHARED_ROUTINE(unlink, SHARED_SIG(0x2eb29013dac24cf0ull, 0x28), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        call.open(0x10, saves);
        dword(call, call.sp()) = r[31].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __errno
            return;
    L_0010:
        r[3].ud[0] = 5;
        r[31].ud[0] = dword(call, call.sp());
        word(call, r[2].uw[0]) = r[3].uw[0];
        r[2].ud[0] = sx(0xffffffff);
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(unlink, 0x10);

    // putnum(): it calls print.
    // From DC 0x114ac0 putnum. Matches TMB 0x223d48 putnum.
    SHARED_ROUTINE(putnum, SHARED_SIG(0x45ff4f59cbe946d9ull, 0x54), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x48: goto L_0048;
        default: break;
        }
        call.open(0x20, saves);
        r[6].ud[0] = 7;
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[5].ud[0] = r[29].ud[0] + 0;
    L_0010:
        r[2].ud[0] = sx(r[6].uw[0] << 2);
        r[2].ud[0] = sx(r[4].uw[0] >> (r[2].uw[0] & 31));
        r[2].ud[0] = r[2].ud[0] & 0xf;
        r[3].ud[0] = sd(r[2].ud[0]) < 10 ? 1 : 0;
        if (r[3].ud[0] == 0)
        {
            r[2].ud[0] = sx(r[2].uw[0] + 0x57);
            goto L_002c;
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x30);
    L_002c:
        byte(call, r[5].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] - 0x1);
        {
            const bool c = sd(r[6].ud[0]) >= 0;
            r[5].ud[0] = sx(r[5].uw[0] + 0x1);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
        byte(call, r[5].uw[0]) = static_cast<uint8_t>(0);
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x48))) // print
            return;
    L_0048:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(putnum, 0x10, 0x48);

    // get_mem_info(): a leaf (no calls).
    // From DC 0x114b18 get_mem_info. Matches TMB 0x223da0 get_mem_info.
    SHARED_ROUTINE(get_mem_info, SHARED_SIG(0x1713ae2d75e7c8ecull, 0x14), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.ref(0));
        word(call, r[4].uw[0] + 0x8) = 0;
        word(call, r[4].uw[0]) = r[2].uw[0];
        word(call, r[4].uw[0] + 0x4) = 0;
        return;
    }

    // SyncDCache(): it calls _sceSDC.
    // From DC 0x114bd8 SyncDCache. Matches TMB 0x223e60 SyncDCache, 0x223f98 InvalidDCache.
    SHARED_ROUTINE(SyncDCache, SHARED_SIG(0xfac6f0e14f89481dull, 0x74), calls, v0, "hhgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x58: goto L_0058;
        default: break;
        }
        call.open(0x20, saves);
        r[6].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[16].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = sx(call.ref(0));
        r[16].ud[0] = r[16].ud[0] & r[2].ud[0];
        {
            const bool c = r[16].ud[0] == 0;
            r[3].ud[0] = sx(call.ref(1));
            if (c)
                goto L_0044;
        }
    L_0028:
        call.ctx->pc = call.at(0x28); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x30), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x28)))
                return;
            goto L_0028;
        }
    L_0044:
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = r[4].ud[0] | call.lo(2);
        r[5].ud[0] = r[5].ud[0] & r[4].ud[0];
        r[4].ud[0] = r[6].ud[0] & r[4].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x58))) // _sceSDC
            return;
    L_0058:
        {
            const bool c = r[16].ud[0] == 0;
            r[31].ud[0] = dword(call, call.sp() + 0x10);
            if (c)
                goto L_0068;
        }
        call.ctx->pc = call.at(0x60); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[31].ud[0] = dword(call, call.sp() + 0x10);
    L_0068:
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(SyncDCache, 0x28, 0x58);
    // DC_REPLACED in DC:  the engine answers it by name

    // iSyncDCache(): a leaf (no calls).
    // From DC 0x114c50 iSyncDCache. Matches TMB 0x223ed8 iSyncDCache, 0x224010 iInvalidDCache.
    SHARED_ROUTINE(iSyncDCache, SHARED_SIG(0x3bc8bda337b6a0d9ull, 0x14), leaf, v0, "gt")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        r[5].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[4].ud[0] = r[4].ud[0] & r[2].ud[0];
        call.tailCallRef(1); // _sceSDC, a tail call (it returns to the caller)
        return;
    }
    // DC_REPLACED in DC:

    // InvalidDCache (DC 0x114d10): the same code as SyncDCache (one shared routine binds both).


    // iInvalidDCache (DC 0x114d88): the same code as iSyncDCache (one shared routine binds both).


    // topThread(): it calls WaitSema, WakeupThread, RotateThreadReadyQueue, SuspendThread, kprintf.
    // From DC 0x1150d8 topThread.
    SHARED_ROUTINE(topThread, SHARED_SIG(0xec88d6904d863b8full, 0xac), calls, v0, "cggcccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x74: goto L_0074;
        case 0x30: goto L_0030;
        case 0x84: goto L_0084;
        case 0x94: goto L_0094;
        case 0xa4: goto L_00a4;
        default: break;
        }
        call.open(0x60, saves);
        dword(call, call.sp() + 0x40) = r[20].ud[0];
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        r[20].ud[0] = sx(call.hi(1));
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[19].ud[0] = sx(call.hi(2));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = 1;
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = 2;
        dword(call, call.sp() + 0x50) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
    L_0030:
        r[4].ud[0] = sx(word(call, r[20].uw[0] + call.lo(1)));
        if (call.callGuest(8, call.callee(0), call.at(0x38))) // WaitSema
            return;
    L_0038:
        r[2].ud[0] = sx(word(call, r[16].uw[0]));
        {
            const bool c = r[2].ud[0] == r[18].ud[0];
            r[3].ud[0] = sd(r[2].ud[0]) < 2 ? 1 : 0;
            if (c)
                goto L_007c;
        }
        {
            const bool c = r[3].ud[0] == 0;
            r[4].ud[0] = sx(r[19].uw[0] + call.lo(2));
            if (c)
                goto L_005c;
        }
        if (r[2].ud[0] == 0)
            goto L_006c;
        goto L_009c;
    L_005c:
        if (r[2].ud[0] == r[17].ud[0])
            goto L_008c;
        goto L_009c;
    L_006c:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x4));
        if (call.callGuest(8, call.callee(3), call.at(0x74))) // WakeupThread
            return;
    L_0074:
        if (call.checkpoint(32, call.at(0x30)))
            return;
        goto L_0030;
    L_007c:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x4));
        if (call.callGuest(8, call.callee(4), call.at(0x84))) // RotateThreadReadyQueue
            return;
    L_0084:
        if (call.checkpoint(32, call.at(0x30)))
            return;
        goto L_0030;
    L_008c:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x4));
        if (call.callGuest(8, call.callee(5), call.at(0x94))) // SuspendThread
            return;
    L_0094:
        if (call.checkpoint(32, call.at(0x30)))
            return;
        goto L_0030;
    L_009c:
        if (call.callGuest(8, call.callee(6), call.at(0xa4))) // kprintf
            return;
    L_00a4:
        if (call.checkpoint(32, call.at(0x30)))
            return;
        goto L_0030;
    }
    SHARED_RESUMES(topThread, 0x38, 0x74, 0x30, 0x84, 0x94, 0xa4);

    // iSuspendThread(): it calls _iSuspendThread, iSignalSema.
    // From DC 0x115328 iSuspendThread.
    SHARED_ROUTINE(iSuspendThread, SHARED_SIG(0x0ef2324b773586f2ull, 0x7c), calls, v0, "cgggcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x68: goto L_0068;
        default: break;
        }
        call.open(0x20, saves);
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[3].ud[0] = sx(0xffffffd1);
        call.ctx->pc = call.at(0x10); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        r[16].ud[0] = r[2].ud[0] + 0;
        {
            const bool c = r[16].ud[0] == r[4].ud[0];
            r[2].ud[0] = r[16].ud[0] < 0x100 ? 1 : 0;
            if (c)
                goto L_0030;
        }
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // _iSuspendThread
            return;
    L_0028:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_0070;
    L_0030:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_0044;
        }
        r[3].ud[0] = sx(word(call, call.ref(1)));
        {
            const bool c = r[3].ud[0] != 0;
            r[5].ud[0] = sx(call.hi(2));
            if (c)
                goto L_004c;
        }
    L_0044:
        r[2].ud[0] = sx(0xffffffff);
        goto L_006c;
    L_004c:
        r[2].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(word(call, call.ref(2)));
        r[3].ud[0] = sx(r[5].uw[0] + call.lo(3));
        r[2].ud[0] = 2;
        word(call, r[3].uw[0] + 0x4) = r[16].uw[0];
        word(call, r[5].uw[0] + call.lo(5)) = r[2].uw[0];
        if (call.callGuest(8, call.callee(4), call.at(0x68))) // iSignalSema
            return;
    L_0068:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_006c:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
    L_0070:
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(iSuspendThread, 0x28, 0x68);
    // DC_REPLACED in DC:  the engine answers it by name

    // kputs(): it calls Deci2Call.
    // From DC 0x115560 kputs. Matches TMB 0x228948 kputs; VP2S 0x1386d0 fn_1386d0.
    SHARED_ROUTINE(kputs, SHARED_SIG(0x36e063e07e6d06f8ull, 0x24), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        call.open(0x20, saves);
        word(call, call.sp()) = r[4].uw[0];
        r[5].ud[0] = r[29].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[4].ud[0] = 0x10;
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // Deci2Call
            return;
    L_0018:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(kputs, 0x18);

    // QueueInit(): a leaf (no calls).
    // From DC 0x115588 QueueInit. Matches TMB 0x2246c0 QueueInit; VP2S 0x1386f8 fn_1386f8.
    SHARED_ROUTINE(QueueInit, SHARED_SIG(0x87c044f9864b8ff0ull, 0x24), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.ref(0));
        word(call, call.ref(1)) = r[4].uw[0];
        r[4].ud[0] = (call.ref(0) + 0x10);
        r[2].ud[0] = r[3].ud[0] + 0;
        word(call, (call.ref(0) + 0x8)) = r[4].uw[0];
        word(call, (call.ref(0) + 0x4)) = 0;
        word(call, (call.ref(0) + 0xc)) = r[4].uw[0];
        return;
    }

    // QueuePeekWriteDone(): a leaf (no calls).
    // From DC 0x1155b0 QueuePeekWriteDone. Matches TMB 0x2246e8 QueuePeekWriteDone; VP2S 0x138720 fn_138720.
    SHARED_ROUTINE(QueuePeekWriteDone, SHARED_SIG(0x50eaae8b1ff3abc9ull, 0x3c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = r[4].ud[0] + 0;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x4));
        r[4].ud[0] = sx(word(call, r[5].uw[0] + 0xc));
        r[3].ud[0] = sx(word(call, r[5].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        word(call, r[5].uw[0] + 0x4) = r[2].uw[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x10);
        r[3].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            word(call, r[5].uw[0] + 0xc) = r[4].uw[0];
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0x10);
        word(call, r[5].uw[0] + 0xc) = r[2].uw[0];
    L_0034:
        return;
    }

    // QueuePeekReadDone(): a leaf (no calls).
    // From DC 0x1155f0 QueuePeekReadDone. Matches TMB 0x224728 QueuePeekReadDone; VP2S 0x138760 fn_138760.
    SHARED_ROUTINE(QueuePeekReadDone, SHARED_SIG(0x6c7076c898405296ull, 0x3c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = r[4].ud[0] + 0;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x4));
        r[4].ud[0] = sx(word(call, r[5].uw[0] + 0x8));
        r[3].ud[0] = sx(word(call, r[5].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        word(call, r[5].uw[0] + 0x4) = r[2].uw[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x10);
        r[3].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            word(call, r[5].uw[0] + 0x8) = r[4].uw[0];
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0x10);
        word(call, r[5].uw[0] + 0x8) = r[2].uw[0];
    L_0034:
        return;
    }

    // kputchar(): a leaf (no calls).
    // From DC 0x115aa8 kputchar. Matches TMB 0x224be0 kputchar; VP2S 0x138c40 fn_138c40.
    SHARED_ROUTINE(kputchar, SHARED_SIG(0x31889ed9a24f655aull, 0x38), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        default: break;
        }
        r[3].ud[0] = sx(call.hi(0));
        r[3].ud[0] = r[3].ud[0] | call.lo(0);
    L_0008:
        r[2].ud[0] = sx(word(call, r[3].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x8000;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[4].ud[0] + 0;
        r[3].ud[0] = r[3].ud[0] | call.lo(1);
        byte(call, r[3].uw[0]) = static_cast<uint8_t>(r[4].uw[0]);
        return;
    }
    SHARED_RESUMES(kputchar, 0x8);

    // deci2Putchar(): it calls kputs.
    // From DC 0x115ae0 deci2Putchar. Matches TMB 0x224c18 deci2Putchar; VP2S 0x138c78 fn_138c78.
    SHARED_ROUTINE(deci2Putchar, SHARED_SIG(0x0477e650db4cf0faull, 0xb0), calls, v0, "gggcghgggtg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[17].ud[0] = sx(call.hi(0));
        dword(call, call.sp()) = r[16].ud[0];
        r[5].ud[0] = sx(word(call, call.ref(0)));
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[2].ud[0] = sd(r[5].ud[0]) < 126 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            dword(call, call.sp() + 0x20) = r[18].ud[0];
            if (c)
                goto L_0048;
        }
        r[18].ud[0] = sx(call.ref(5));
        word(call, call.ref(1)) = 0;
        r[2].ud[0] = sx(call.ref(2));
        r[4].ud[0] = r[2].ud[0] + 0;
        byte(call, (call.ref(2) + 0x7f)) = static_cast<uint8_t>(0);
        if (call.callGuest(8, call.callee(3), call.at(0x40))) // kputs
            return;
    L_0040:
        r[5].ud[0] = sx(word(call, r[17].uw[0] + call.lo(4)));
        goto L_004c;
    L_0048:
        r[18].ud[0] = sx(call.ref(5));
    L_004c:
        r[2].ud[0] = 0xa;
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[18].uw[0] + call.lo(6));
            if (c)
                goto L_0088;
        }
        r[4].ud[0] = sx(r[18].uw[0] + call.lo(7));
        word(call, r[17].uw[0] + call.lo(8)) = 0;
        r[2].ud[0] = sx(r[5].uw[0] + r[4].uw[0]);
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        byte(call, r[2].uw[0]) = static_cast<uint8_t>(r[16].uw[0]);
        r[3].ud[0] = r[2].ud[0] + 0;
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        byte(call, r[3].uw[0] + 0x1) = static_cast<uint8_t>(0);
        r[29].ud[0] = sx(call.sp() + 0x40);
        call.tailCallRef(9); // kputs, a tail call (it returns to the caller)
        return;
    L_0088:
        r[3].ud[0] = sx(r[5].uw[0] + 0x1);
        word(call, r[17].uw[0] + call.lo(10)) = r[3].uw[0];
        r[2].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        byte(call, r[2].uw[0]) = static_cast<uint8_t>(r[16].uw[0]);
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(deci2Putchar, 0x40);

    // serialPutchar(): it calls kputchar.
    // From DC 0x115b90 serialPutchar. Matches TMB 0x224cc8 serialPutchar; VP2S 0x138d28 fn_138d28.
    SHARED_ROUTINE(serialPutchar, SHARED_SIG(0x73e011d003c704c8ull, 0x34), calls, v0, "ctt")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        call.open(0x10, saves);
        r[2].ud[0] = 0xa;
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            dword(call, call.sp()) = r[31].ud[0];
            if (c)
                goto L_0028;
        }
        r[4].ud[0] = 0xd;
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // kputchar
            return;
    L_0018:
        r[31].ud[0] = dword(call, call.sp());
        r[4].ud[0] = 0xa;
        r[29].ud[0] = sx(call.sp() + 0x10);
        call.tailCallRef(1); // kputchar, a tail call (it returns to the caller)
        return;
    L_0028:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        call.tailCallRef(2); // kputchar, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(serialPutchar, 0x18);

    // ftoi(): a leaf (no calls).
    // From DC 0x115bc8 ftoi. Matches TMB 0x224d00 ftoi; VP2S 0x138d60 fn_138d60.
    SHARED_ROUTINE(ftoi, SHARED_SIG(0x9e0380c3d370faebull, 0x90), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = r[4].ud[0] + 0;
        r[2].ud[0] = r[5].ud[0] << 1;
        r[6].ud[0] = r[2].ud[0] >> 53;
        r[6].ud[0] = r[6].ud[0] + 0xfffffffffffffbcdull;
        r[2].ud[0] = sd(r[6].ud[0]) < -53 ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sd(r[6].ud[0]) < 13 ? 1 : 0;
            if (c)
                goto L_0024;
        }
        r[2].ud[0] = 0 + 0;
        return;
    L_0024:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = r[5].ud[0] << 12;
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = 0x270f;
        return;
    L_0034:
        r[3].ud[0] = 0x8000;
        r[3].ud[0] = r[3].ud[0] << 37;
        r[5].ud[0] = r[2].ud[0] >> 12;
        {
            const bool c = sd(r[6].ud[0]) >= 0;
            r[5].ud[0] = r[5].ud[0] | r[3].ud[0];
            if (c)
                goto L_0078;
        }
        r[6].ud[0] = 0 - r[6].ud[0];
        r[2].ud[0] = 3;
        r[3].ud[0] = r[6].ud[0] + 0xfffffffffffffffeull;
        r[3].ud[0] = r[3].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(sd(r[3].ud[0]) >> 32);
        r[5].ud[0] = r[5].ud[0] >> (r[3].uw[0] & 63);
        r[4].ud[0] = r[5].ud[0] & 0x3;
        if (r[4].ud[0] != r[2].ud[0])
        {
            r[5].ud[0] = r[5].ud[0] >> 2;
            goto L_0084;
        }
        r[2].ud[0] = r[5].ud[0] >> 2;
        r[5].ud[0] = r[2].ud[0] + 0x1;
        goto L_0084;
    L_0078:
        r[2].ud[0] = r[6].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 32);
        r[5].ud[0] = r[5].ud[0] << (r[2].uw[0] & 63);
    L_0084:
        r[2].ud[0] = r[5].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 32);
        return;
    }

    // itof(): it calls __floatdidf, dpadd.
    // From DC 0x115c58 itof. Matches TMB 0x224d90 itof.
    SHARED_ROUTINE(itof, SHARED_SIG(0x4d5e52ef32ace835ull, 0xc8), calls, v0, "ccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x9c: goto L_009c;
        case 0xb0: goto L_00b0;
        case 0xbc: goto L_00bc;
        default: break;
        }
        call.open(0x10, saves);
        r[5].ud[0] = 0 + 0;
        dword(call, call.sp()) = r[31].ud[0];
        {
            const bool c = r[4].ud[0] != 0;
            r[6].ud[0] = 0 + 0;
            if (c)
                goto L_001c;
        }
        r[2].ud[0] = 0 + 0;
        goto L_00bc;
    L_001c:
        {
            const bool c = sd(r[4].ud[0]) >= 0;
            r[3].ud[0] = r[4].ud[0] + 0;
            if (c)
                goto L_0030;
        }
        r[3].ud[0] = 0 - r[4].ud[0];
        r[6].ud[0] = 0x8000;
        r[6].ud[0] = r[6].ud[0] << 48;
    L_0030:
        r[2].ud[0] = 1;
        if (r[3].ud[0] == r[2].ud[0])
        {
            r[2].ud[0] = sd(r[5].ud[0]) < 53 ? 1 : 0;
            goto L_0060;
        }
    L_0040:
        r[5].ud[0] = r[5].ud[0] + 0x1;
        r[3].ud[0] = static_cast<uint64_t>(sd(r[3].ud[0]) >> 1);
        if (r[3].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x40)))
                return;
            goto L_0040;
        }
        r[2].ud[0] = sd(r[5].ud[0]) < 53 ? 1 : 0;
    L_0060:
        {
            const bool c = r[2].ud[0] == 0;
            r[3].ud[0] = r[5].ud[0] + 0x3ff;
            if (c)
                goto L_0080;
        }
        r[2].ud[0] = 0x40;
        r[2].ud[0] = r[2].ud[0] - r[5].ud[0];
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 32);
        r[4].ud[0] = r[4].ud[0] << (r[2].uw[0] & 63);
        r[4].ud[0] = static_cast<uint64_t>(sd(r[4].ud[0]) >> 12);
    L_0080:
        r[2].ud[0] = r[3].ud[0] << 52;
        r[2].ud[0] = r[6].ud[0] | r[2].ud[0];
        r[4].ud[0] = r[2].ud[0] | r[4].ud[0];
        {
            const bool c = sd(r[4].ud[0]) < 0;
            r[2].ud[0] = r[4].ud[0] >> 1;
            if (c)
                goto L_00a4;
        }
        if (call.callGuest(8, call.callee(0), call.at(0x9c))) // __floatdidf
            return;
    L_009c:
        r[31].ud[0] = dword(call, call.sp());
        goto L_00c0;
    L_00a4:
        r[4].ud[0] = r[4].ud[0] & 0x1;
        r[4].ud[0] = r[4].ud[0] | r[2].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0xb0))) // __floatdidf
            return;
    L_00b0:
        r[4].ud[0] = r[2].ud[0] + 0;
        r[5].ud[0] = r[4].ud[0] + 0;
        if (call.callGuest(8, call.callee(2), call.at(0xbc))) // dpadd
            return;
    L_00bc:
        r[31].ud[0] = dword(call, call.sp());
    L_00c0:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(itof, 0x40, 0x9c, 0xb0, 0xbc);

    // printfloat(): it calls dpcmp, dpsub, dpmul, dpdiv, __fixunsdfdi, ftoi, kprintf.
    // From DC 0x115d20 printfloat. Matches TMB 0x224e58 printfloat.
    SHARED_ROUTINE(printfloat, SHARED_SIG(0x4ce6aa78e4d908c8ull, 0x168), calls, v0, "ccggccgcchccgcccgcgtgt")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x38: goto L_0038;
        case 0x4c: goto L_004c;
        case 0x5c: goto L_005c;
        case 0x80: goto L_0080;
        case 0x94: goto L_0094;
        case 0x70: goto L_0070;
        case 0xb4: goto L_00b4;
        case 0xd8: goto L_00d8;
        case 0xec: goto L_00ec;
        case 0xc8: goto L_00c8;
        case 0x104: goto L_0104;
        case 0x10c: goto L_010c;
        case 0x114: goto L_0114;
        case 0x120: goto L_0120;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[18].ud[0] = 0 + 0;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[17].ud[0] = 0 + 0;
        r[5].ud[0] = r[18].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // dpcmp
            return;
    L_0028:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[5].ud[0] = r[16].ud[0] + 0;
            if (c)
                goto L_004c;
        }
        r[4].ud[0] = r[18].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // dpsub
            return;
    L_0038:
        r[3].ud[0] = sx(call.hi(2));
        r[16].ud[0] = r[2].ud[0] + 0;
        r[2].ud[0] = sx(word(call, call.ref(2)));
        r[4].ud[0] = 0x2d;
        if (call.callGuest(8, r[2].uw[0], call.at(0x4c)))
            return;
    L_004c:
        r[1].ud[0] = sx(call.ref(9));
        r[5].ud[0] = dword(call, call.ref(3));
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x5c))) // dpcmp
            return;
    L_005c:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[18].ud[0] = sx(call.ref(9));
            if (c)
                goto L_00a4;
        }
        goto L_0084;
    L_0070:
        r[5].ud[0] = 0x8048;
        r[5].ud[0] = r[5].ud[0] << 47;
        r[17].ud[0] = sx(r[17].uw[0] - 0x1);
        if (call.callGuest(8, call.callee(5), call.at(0x80))) // dpmul
            return;
    L_0080:
        r[16].ud[0] = r[2].ud[0] + 0;
    L_0084:
        r[1].ud[0] = sx(call.ref(9));
        r[5].ud[0] = dword(call, call.ref(6));
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(7), call.at(0x94))) // dpcmp
            return;
    L_0094:
        {
            const bool c = sd(r[2].ud[0]) < 0;
            r[4].ud[0] = r[16].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
        goto L_00f4;
    L_00a4:
        r[5].ud[0] = 0xffc0;
        r[5].ud[0] = r[5].ud[0] << 46;
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(8), call.at(0xb4))) // dpcmp
            return;
    L_00b4:
        {
            const bool c = sd(r[2].ud[0]) < 0;
            r[18].ud[0] = sx(call.ref(9));
            if (c)
                goto L_00f4;
        }
        goto L_00dc;
    L_00c8:
        r[5].ud[0] = 0x8048;
        r[5].ud[0] = r[5].ud[0] << 47;
        r[17].ud[0] = sx(r[17].uw[0] + 0x1);
        if (call.callGuest(8, call.callee(10), call.at(0xd8))) // dpdiv
            return;
    L_00d8:
        r[16].ud[0] = r[2].ud[0] + 0;
    L_00dc:
        r[5].ud[0] = 0xffc0;
        r[5].ud[0] = r[5].ud[0] << 46;
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(11), call.at(0xec))) // dpcmp
            return;
    L_00ec:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[4].ud[0] = r[16].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0xc8)))
                    return;
                goto L_00c8;
            }
        }
    L_00f4:
        r[1].ud[0] = sx(call.ref(9));
        r[5].ud[0] = dword(call, call.ref(12));
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(13), call.at(0x104))) // dpmul
            return;
    L_0104:
        r[4].ud[0] = r[2].ud[0] + 0;
        if (call.callGuest(8, call.callee(14), call.at(0x10c))) // __fixunsdfdi
            return;
    L_010c:
        r[4].ud[0] = r[2].ud[0] + 0;
        if (call.callGuest(8, call.callee(15), call.at(0x114))) // ftoi
            return;
    L_0114:
        r[4].ud[0] = sx(r[18].uw[0] + call.lo(16));
        r[5].ud[0] = r[2].ud[0] + 0;
        if (call.callGuest(8, call.callee(17), call.at(0x120))) // kprintf
            return;
    L_0120:
        {
            const bool c = sd(r[17].ud[0]) < 0;
            r[5].ud[0] = r[17].ud[0] + 0;
            if (c)
                goto L_0148;
        }
        r[4].ud[0] = sx(call.ref(9));
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[4].ud[0] = sx(call.ref(18));
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x40);
        call.tailCallRef(19); // kprintf, a tail call (it returns to the caller)
        return;
    L_0148:
        r[4].ud[0] = sx(call.ref(9));
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[4].ud[0] = sx(call.ref(20));
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x40);
        call.tailCallRef(21); // kprintf, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(printfloat, 0x28, 0x38, 0x4c, 0x5c, 0x80, 0x94, 0x70, 0xb4, 0xd8, 0xec, 0xc8, 0x104, 0x10c, 0x114,
                   0x120);

    // kprintf(): it calls _printf.
    // From DC 0x116450 kprintf. Matches TMB 0x225588 kprintf.
    SHARED_ROUTINE(kprintf, SHARED_SIG(0xaa56924ca1f79b6cull, 0x38), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        call.open(0x90, saves);
        dword(call, call.sp() + 0x58) = r[5].ud[0];
        dword(call, call.sp()) = r[31].ud[0];
        r[5].ud[0] = sx(call.sp() + 0x58);
        dword(call, call.sp() + 0x60) = r[6].ud[0];
        dword(call, call.sp() + 0x68) = r[7].ud[0];
        dword(call, call.sp() + 0x70) = r[8].ud[0];
        dword(call, call.sp() + 0x78) = r[9].ud[0];
        dword(call, call.sp() + 0x80) = r[10].ud[0];
        dword(call, call.sp() + 0x88) = r[11].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // _printf
            return;
    L_002c:
        r[31].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x90, saves);
    }
    SHARED_RESUMES(kprintf, 0x2c);

    // _set_sreg(): a leaf (no calls).
    // From DC 0x1164e8 _set_sreg. Matches TMB 0x225620 _set_sreg.
    SHARED_ROUTINE(_set_sreg, SHARED_SIG(0xb20caa57b4055815ull, 0x1c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x10));
        r[6].ud[0] = sx(word(call, r[5].uw[0] + 0x1c));
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        word(call, r[2].uw[0]) = r[3].uw[0];
        return;
    }

    // _change_addr(): a leaf (no calls).
    // From DC 0x116508 _change_addr. Matches TMB 0x225640 _change_addr.
    SHARED_ROUTINE(_change_addr, SHARED_SIG(0xa8b393b7fa8b692cull, 0xc), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x10));
        word(call, r[5].uw[0] + 0x8) = r[2].uw[0];
        return;
    }

    // isceSifSendCmd(): it calls _sceSifSendCmd.
    // From DC 0x116a38 isceSifSendCmd. Matches TMB 0x225b70 isceSifSendCmd; VP2S 0x13a568 fn_13a568.
    SHARED_ROUTINE(isceSifSendCmd, SHARED_SIG(0x27e386f2ce702be6ull, 0x3c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        default: break;
        }
        r[2].ud[0] = r[6].ud[0] + 0;
        r[3].ud[0] = r[7].ud[0] + 0;
        r[11].ud[0] = r[8].ud[0] + 0;
        r[29].ud[0] = sx(call.sp() + 0xfffffff0);
        r[10].ud[0] = r[9].ud[0] + 0;
        r[6].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp()) = r[31].ud[0];
        r[7].ud[0] = r[2].ud[0] + 0;
        r[8].ud[0] = r[3].ud[0] + 0;
        r[9].ud[0] = r[11].ud[0] + 0;
        r[5].ud[0] = 1;
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // _sceSifSendCmd
            return;
    L_0030:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        return;
    }
    SHARED_RESUMES(isceSifSendCmd, 0x30);

    // _request_end(): it calls iSignalSema, _sceRpcFreePacket.
    // From DC 0x116f68 _request_end. Matches TMB 0x2260a0 _request_end.
    SHARED_ROUTINE(_request_end, SHARED_SIG(0x47ce96c50454fc68ull, 0xb4), calls, v0, "ggcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x60: goto L_0060;
        case 0x94: goto L_0094;
        case 0x9c: goto L_009c;
        default: break;
        }
        call.open(0x30, saves);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp()) = r[16].ud[0];
        r[3].ud[0] = sx(word(call, r[17].uw[0] + 0x20));
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1 : 0;
            if (c)
                goto L_0048;
        }
        if (r[2].ud[0] != 0)
        {
            r[16].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
            goto L_0080;
        }
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | call.lo(1);
        if (r[3].ud[0] == r[2].ud[0])
        {
            r[2].ud[0] = sx(word(call, r[17].uw[0] + 0x24));
            goto L_0068;
        }
        r[16].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        goto L_0080;
    L_0048:
        r[16].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x1c));
        if (r[2].ud[0] == 0)
        {
            r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x8));
            goto L_0084;
        }
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x20));
        if (call.callGuest(8, r[2].uw[0], call.at(0x60)))
            return;
    L_0060:
        r[16].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        goto L_0080;
    L_0068:
        r[16].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        word(call, r[16].uw[0] + 0x24) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, r[17].uw[0] + 0x28));
        word(call, r[16].uw[0] + 0x14) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, r[17].uw[0] + 0x2c));
        word(call, r[16].uw[0] + 0x18) = r[2].uw[0];
    L_0080:
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x8));
    L_0084:
        if (sd(r[4].ud[0]) < 0)
            goto L_0094;
        if (call.callGuest(8, call.callee(2), call.at(0x94))) // iSignalSema
            return;
    L_0094:
        r[4].ud[0] = sx(word(call, r[16].uw[0]));
        if (call.callGuest(8, call.callee(3), call.at(0x9c))) // _sceRpcFreePacket
            return;
    L_009c:
        word(call, r[16].uw[0]) = 0;
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(_request_end, 0x60, 0x94, 0x9c);

    // _request_rdata(): it calls _sceRpcGetFPacket.
    // From DC 0x117020 _request_rdata. Matches TMB 0x226158 _request_rdata.
    SHARED_ROUTINE(_request_rdata, SHARED_SIG(0x090dca853fdb04dcull, 0x60), calls, v0, "cggt")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        call.open(0x20, saves);
        dword(call, call.sp()) = r[16].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[4].ud[0] = r[5].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // _sceRpcGetFPacket
            return;
    L_0018:
        r[5].ud[0] = sx(word(call, r[16].uw[0] + 0x14));
        r[3].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x1c));
        r[3].ud[0] = r[3].ud[0] | call.lo(1);
        word(call, r[2].uw[0] + 0x14) = r[5].uw[0];
        r[6].ud[0] = 0x40;
        word(call, r[2].uw[0] + 0x1c) = r[4].uw[0];
        r[5].ud[0] = r[2].ud[0] + 0;
        word(call, r[2].uw[0] + 0x20) = r[3].uw[0];
        r[4].ud[0] = sx(call.hi(2));
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        r[4].ud[0] = r[4].ud[0] | call.lo(2);
        r[9].ud[0] = sx(word(call, r[16].uw[0] + 0x28));
        r[7].ud[0] = sx(word(call, r[16].uw[0] + 0x20));
        r[8].ud[0] = sx(word(call, r[16].uw[0] + 0x24));
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x20);
        call.tailCallRef(3); // isceSifSendCmd, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(_request_rdata, 0x18);

    // _search_svdata(): a leaf (no calls).
    // From DC 0x1171d8 _search_svdata. Matches TMB 0x226310 _search_svdata; VP2S 0x13ade8 fn_13ade8.
    SHARED_ROUTINE(_search_svdata, SHARED_SIG(0x2361a0cecd0f9346ull, 0x4c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x10: goto L_0010;
        default: break;
        }
        r[5].ud[0] = sx(word(call, r[5].uw[0] + 0x28));
        if (r[5].ud[0] == 0)
            goto L_0044;
        r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x8));
    L_0010:
        if (r[3].ud[0] == 0)
        {
            r[5].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
            goto L_003c;
        }
        r[2].ud[0] = sx(word(call, r[3].uw[0]));
    L_0020:
        if (r[2].ud[0] != r[4].ud[0])
        {
            r[3].ud[0] = sx(word(call, r[3].uw[0] + 0x38));
            goto L_0030;
        }
        r[2].ud[0] = r[3].ud[0] + 0;
        return;
    L_0030:
        if (r[3].ud[0] != 0)
        {
            r[2].ud[0] = sx(word(call, r[3].uw[0]));
            if (call.checkpoint(32, call.at(0x20)))
                return;
            goto L_0020;
        }
        r[5].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
    L_003c:
        if (r[5].ud[0] != 0)
        {
            r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x8));
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
    L_0044:
        r[2].ud[0] = 0 + 0;
        return;
    }
    SHARED_RESUMES(_search_svdata, 0x20, 0x10);

    // _request_bind(): it calls _sceRpcGetFPacket, _search_svdata.
    // From DC 0x117228 _request_bind. Matches TMB 0x226360 _request_bind.
    SHARED_ROUTINE(_request_bind, SHARED_SIG(0xcad315be17eec40dull, 0xb0), calls, v0, "cgcgt")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x50: goto L_0050;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = r[5].ud[0] + 0;
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[4].ud[0] = r[17].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // _sceRpcGetFPacket
            return;
    L_0024:
        r[18].ud[0] = r[2].ud[0] + 0;
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x1c));
        r[3].ud[0] = sx(word(call, r[16].uw[0] + 0x14));
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | call.lo(1);
        word(call, r[18].uw[0] + 0x1c) = r[4].uw[0];
        word(call, r[18].uw[0] + 0x14) = r[3].uw[0];
        r[5].ud[0] = r[17].ud[0] + 0;
        word(call, r[18].uw[0] + 0x20) = r[2].uw[0];
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x20));
        if (call.callGuest(8, call.callee(2), call.at(0x50))) // _search_svdata
            return;
    L_0050:
        r[3].ud[0] = r[2].ud[0] + 0;
        if (r[3].ud[0] != 0)
        {
            word(call, r[18].uw[0] + 0x24) = r[3].uw[0];
            goto L_006c;
        }
        word(call, r[18].uw[0] + 0x24) = 0;
        word(call, r[18].uw[0] + 0x28) = 0;
        word(call, r[18].uw[0] + 0x2c) = 0;
        goto L_007c;
    L_006c:
        r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x8));
        word(call, r[18].uw[0] + 0x28) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, r[3].uw[0] + 0x14));
        word(call, r[18].uw[0] + 0x2c) = r[3].uw[0];
    L_007c:
        r[5].ud[0] = r[18].ud[0] + 0;
        r[4].ud[0] = sx(call.hi(3));
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[4].ud[0] = r[4].ud[0] | call.lo(3);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[6].ud[0] = 0x40;
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[7].ud[0] = 0 + 0;
        r[16].ud[0] = dword(call, call.sp());
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = 0 + 0;
        r[29].ud[0] = sx(call.sp() + 0x40);
        call.tailCallRef(4); // isceSifSendCmd, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(_request_bind, 0x24, 0x50);

    // _request_call(): a leaf (no calls).
    // From DC 0x117418 _request_call. Matches TMB 0x226550 _request_call.
    SHARED_ROUTINE(_request_call, SHARED_SIG(0xa9499401fcec030cull, 0x8c), leaf, v0, "t")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0x34));
        r[6].ud[0] = sx(word(call, r[5].uw[0] + 0x40));
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0xc));
        if (r[2].ud[0] != 0)
        {
            r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x10));
            goto L_001c;
        }
        word(call, r[6].uw[0] + 0xc) = r[5].uw[0];
        goto L_0020;
    L_001c:
        word(call, r[2].uw[0] + 0x3c) = r[5].uw[0];
    L_0020:
        word(call, r[6].uw[0] + 0x10) = r[5].uw[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x1c));
        word(call, r[5].uw[0] + 0x20) = r[2].uw[0];
        word(call, r[5].uw[0] + 0x1c) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x20));
        word(call, r[5].uw[0] + 0x24) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x24));
        word(call, r[5].uw[0] + 0xc) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x28));
        word(call, r[5].uw[0] + 0x28) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x2c));
        word(call, r[5].uw[0] + 0x2c) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x30));
        word(call, r[5].uw[0] + 0x30) = r[2].uw[0];
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x10));
        word(call, r[5].uw[0] + 0x34) = r[3].uw[0];
        r[4].ud[0] = sx(word(call, r[6].uw[0]));
        if (sd(r[4].ud[0]) < 0)
            goto L_0084;
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
        if (r[2].ud[0] != 0)
            goto L_0084;
        call.tailCallRef(0); return;
    L_0084:
        return;
    }

    // new_iob(): a leaf (no calls).
    // From DC 0x117b70 new_iob. Matches TMB 0x226ca8 new_iob.
    SHARED_ROUTINE(new_iob, SHARED_SIG(0x866a7291f99f48f3ull, 0x70), leaf, v0, "hgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x40: goto L_0040;
        default: break;
        }
        r[4].ud[0] = sx(call.hi(1));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[3].ud[0] = sx(call.ref(0));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        r[3].ud[0] = sx(r[4].uw[0] + call.lo(1));
        r[4].ud[0] = sx(r[3].uw[0] + 0x100);
        r[2].ud[0] = r[3].ud[0] < r[4].ud[0] ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[5].ud[0] = sx(call.ref(2));
            if (c)
                goto L_0064;
        }
        r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x4));
    L_0040:
        if (r[2].ud[0] != 0)
        {
            r[3].ud[0] = sx(r[3].uw[0] + 0x10);
            goto L_0058;
        }
        word(call, r[3].uw[0] + 0x4) = r[5].uw[0];
        call.ctx->pc = call.at(0x4c); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = r[3].ud[0] + 0;
        return;
    L_0058:
        r[2].ud[0] = r[3].ud[0] < r[4].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x4));
            if (call.checkpoint(32, call.at(0x40)))
                return;
            goto L_0040;
        }
    L_0064:
        call.ctx->pc = call.at(0x64); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = 0 + 0;
        return;
    }
    SHARED_RESUMES(new_iob, 0x8, 0x40);

    // get_iob(): a leaf (no calls).
    // From DC 0x117be0 get_iob. Matches TMB 0x226d18 get_iob.
    SHARED_ROUTINE(get_iob, SHARED_SIG(0x4617ba815a46a0e5ull, 0x24), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = r[4].ud[0] < 0x10 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(0));
            if (c)
                goto L_0014;
        }
        r[2].ud[0] = 0 + 0;
        return;
    L_0014:
        r[3].ud[0] = sx(r[4].uw[0] << 4);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        r[2].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        return;
    }

    // _fs_version(): it calls memcmp.
    // From DC 0x117d78 _fs_version. Matches TMB 0x226eb0 _fs_version, 0x227d20 _lf_version.
    SHARED_ROUTINE(_fs_version, SHARED_SIG(0xca9afa8fe7ed510cull, 0x64), calls, v0, "ggcgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x48: goto L_0048;
        default: break;
        }
        call.open(0x30, saves);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[5].ud[0] = sx(call.hi(1));
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = sx(call.ref(0));
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[5].ud[0] = sx(call.ref(1));
        r[16].ud[0] = 0 + 0;
        r[4].ud[0] = r[17].ud[0] + 0;
        r[6].ud[0] = 4;
        if (call.callGuest(8, call.callee(2), call.at(0x30))) // memcmp
            return;
    L_0030:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.hi(3));
            if (c)
                goto L_004c;
        }
        r[4].ud[0] = r[17].ud[0] + 0;
        r[5].ud[0] = sx(word(call, call.ref(3)));
        r[6].ud[0] = 4;
        if (call.callGuest(8, call.callee(4), call.at(0x48))) // memcmp
            return;
    L_0048:
        r[16].ud[0] = 0 < r[2].ud[0] ? 1 : 0;
    L_004c:
        r[2].ud[0] = r[16].ud[0] + 0;
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(_fs_version, 0x30, 0x48);

    // fs_read_intr(): a leaf (no calls).
    // From DC 0x118220 fs_read_intr. Matches TMB 0x227358 fs_read_intr.
    SHARED_ROUTINE(fs_read_intr, SHARED_SIG(0x577804c4b22ca315ull, 0x98), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x70: goto L_0070;
        default: break;
        }
        r[3].ud[0] = sx(word(call, r[4].uw[0]));
        r[2].ud[0] = sx(call.ref(0));
        r[6].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(word(call, r[6].uw[0]));
        if (sd(r[2].ud[0]) <= 0)
        {
            r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
            goto L_0054;
        }
        r[8].ud[0] = sx(word(call, r[6].uw[0] + 0x8));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0050;
        }
        r[7].ud[0] = sx(r[6].uw[0] + 0x10);
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
    L_0030:
        r[4].ud[0] = sx(r[8].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[4].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[6].uw[0]));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
    L_0050:
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
    L_0054:
        if (sd(r[2].ud[0]) <= 0)
            goto L_0090;
        r[8].ud[0] = sx(word(call, r[6].uw[0] + 0xc));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0090;
        }
        r[7].ud[0] = sx(r[6].uw[0] + 0x50);
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
    L_0070:
        r[4].ud[0] = sx(r[8].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[4].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x4));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
    L_0090:
        return;
    }
    SHARED_RESUMES(fs_read_intr, 0x30, 0x70);

    // _lf_bind(): it calls sceSifBindRpc, sceSifCallRpc.
    // From DC 0x118ae8 _lf_bind. Matches TMB 0x227c20 _lf_bind; VP2S 0x13f9e0 fn_13f9e0.
    SHARED_ROUTINE(_lf_bind, SHARED_SIG(0xc4bf29f8fe838c76ull, 0x100), calls, v0, "gggcggcggghg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x80: goto L_0080;
        case 0xc0: goto L_00c0;
        case 0x28: goto L_0028;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[18].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[2].ud[0] = sx(word(call, call.ref(0)));
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            dword(call, call.sp() + 0x10) = r[16].ud[0];
            if (c)
                goto L_00e4;
        }
        r[17].ud[0] = sx(call.hi(1));
        r[16].ud[0] = sx(call.ref(1));
    L_0028:
        r[5].ud[0] = sx(call.hi(2));
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[5].ud[0] | call.lo(2);
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x3c))) // sceSifBindRpc
            return;
    L_003c:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x24));
            goto L_004c;
        }
        r[2].ud[0] = sx(0xffffffff);
        goto L_00e8;
    L_004c:
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = r[16].ud[0] + 0;
            if (c)
                goto L_00b4;
        }
        r[17].ud[0] = sx(call.hi(5));
        word(call, r[18].uw[0] + call.lo(4)) = 0;
        word(call, call.sp()) = 0;
        r[5].ud[0] = 0xff;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = sx(call.ref(5));
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(6), call.at(0x80))) // sceSifCallRpc
            return;
    L_0080:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[3].ud[0] = sx(call.hi(8));
            if (c)
                goto L_0094;
        }
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | call.lo(7);
        goto L_00e8;
    L_0094:
        r[7].ud[0] = sx(r[17].uw[0] + call.lo(8));
        r[6].ud[0] = sx(r[3].uw[0] + call.lo(9));
        r[4].ud[0] = bozo::lwl(call.ram, call.ctx, call.rt, (r[7].uw[0] + 0x3), r[4].ud[0]);
        r[4].ud[0] = bozo::lwr(call.ram, call.ctx, call.rt, r[7].uw[0], r[4].ud[0]);
        bozo::swl(call.ram, call.ctx, call.rt, (r[6].uw[0] + 0x3), r[4].ud[0]);
        bozo::swr(call.ram, call.ctx, call.rt, r[6].uw[0], r[4].ud[0]);
        r[2].ud[0] = 0 + 0;
        goto L_00e8;
    L_00b4:
        r[2].ud[0] = sx(call.ref(10));
        r[3].ud[0] = sx(0xffffffff);
    L_00c0:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0xc0)))
                return;
            goto L_00c0;
        }
        r[16].ud[0] = sx(r[17].uw[0] + call.lo(11));
        if (call.checkpoint(32, call.at(0x28)))
            return;
        goto L_0028;
    L_00e4:
        r[2].ud[0] = 0 + 0;
    L_00e8:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(_lf_bind, 0x3c, 0x80, 0xc0, 0x28);

    // _lf_version (DC 0x118be8): the same code as _fs_version (one shared routine binds both).


    // _lmcGetClientPtr(): a leaf (no calls).
    // From DC 0x11e0d8 _lmcGetClientPtr. Matches TMB 0x206850 _lmcGetClientPtr.
    SHARED_ROUTINE(_lmcGetClientPtr, SHARED_SIG(0x6b3b8d554ae26cd5ull, 0x24), leaf, v0, "ggg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(call.ref(0));
        r[3].ud[0] = sx(call.ref(1));
        word(call, r[4].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(call.hi(2));
        word(call, r[5].uw[0]) = r[3].uw[0];
        r[2].ud[0] = sx(call.ref(2));
        return;
    }

    // sceMSIn_Init(): a leaf (no calls).
    // From DC 0x11f168 sceMSIn_Init.
    SHARED_ROUTINE(sceMSIn_Init, SHARED_SIG(0xa66e614b5c56dac3ull, 0x80), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        default: break;
        }
        if (r[4].ud[0] == 0)
            goto L_0078;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[2].ud[0] = sd(r[2].ud[0]) < 2 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
            if (c)
                goto L_0078;
        }
        if (r[4].ud[0] == 0)
            goto L_0078;
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(word(call, r[4].uw[0] + 0xc));
            if (c)
                goto L_0078;
        }
        if (r[2].ud[0] == 0)
            goto L_0078;
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0068;
        }
        r[4].ud[0] = sx(r[2].uw[0] + 0x4);
    L_0040:
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        if (r[2].ud[0] == 0)
            goto L_0070;
        r[2].ud[0] = sx(word(call, r[2].uw[0]));
        r[2].ud[0] = r[2].ud[0] < 0x8 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[5].ud[0] = sx(r[5].uw[0] + 0x1);
            if (c)
                goto L_0070;
        }
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[3].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = sx(r[4].uw[0] + 0x8);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x40)))
                    return;
                goto L_0040;
            }
        }
    L_0068:
        r[2].ud[0] = 0 + 0;
        return;
    L_0070:
        r[2].ud[0] = sx(0xffffffff);
        return;
    L_0078:
        r[2].ud[0] = sx(0xffffffff);
        return;
    }
    SHARED_RESUMES(sceMSIn_Init, 0x40);

    // sceMSIn_ATick(): a leaf (no calls).
    // From DC 0x11f1e8 sceMSIn_ATick. Matches TMB 0x1040d8 aiGoingTooFast__7Vehicle, 0x1040e0 aiLockingOnHuntCs__7Vehicle, 0x114d30 GetClosestVehicleInFov__6Camerai; VP2S 0x123240 fn_123240, 0x124588 fn_124588, 0x132be0 fn_132be0.
    SHARED_ROUTINE(sceMSIn_ATick, SHARED_SIG(0x7b0a8ca747ebb571ull, 0x8), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = 0 + 0;
        return;
    }

    // sceMSIn_Load (DC 0x11f1f0): the same code as sceMSIn_ATick (one shared routine binds both).


    // put_message(): a leaf (no calls).
    // From DC 0x11f1f8 put_message.
    SHARED_ROUTINE(put_message, SHARED_SIG(0x3d56f0c7ba65c2cbull, 0x94), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x70: goto L_0070;
        default: break;
        }
        if (r[4].ud[0] != 0)
        {
            r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
            goto L_0010;
        }
    L_0008:
        r[2].ud[0] = sx(call.ref(0));
        return;
    L_0010:
        r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x8));
        r[2].ud[0] = r[5].ud[0] < r[2].ud[0] ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = sx(r[3].uw[0] + 0x8);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x8)))
                    return;
                goto L_0008;
            }
        }
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        r[2].ud[0] = sx(r[5].uw[0] << 3);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[5].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        r[4].ud[0] = sx(word(call, r[5].uw[0] + 0x4));
        r[2].ud[0] = sx(word(call, r[5].uw[0]));
        r[8].ud[0] = sx(r[4].uw[0] + r[7].uw[0]);
        r[3].ud[0] = sx(r[8].uw[0] + 0x8);
        r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[3].ud[0] = sx(r[4].uw[0] + 0x8);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x8)))
                    return;
                goto L_0008;
            }
        }
        r[2].ud[0] = sx(call.hi(0));
        word(call, r[5].uw[0] + 0x4) = r[8].uw[0];
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        {
            const bool c = r[7].ud[0] == r[2].ud[0];
            r[3].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
            if (c)
                goto L_008c;
        }
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = r[4].ud[0] | call.lo(1);
    L_0070:
        r[2].ud[0] = byte(call, r[6].uw[0]);
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[6].ud[0] = sx(r[6].uw[0] + 0x1);
        byte(call, r[3].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1);
        if (r[7].ud[0] != r[4].ud[0])
        {
            if (call.checkpoint(32, call.at(0x70)))
                return;
            goto L_0070;
        }
    L_008c:
        r[2].ud[0] = 0 + 0;
        return;
    }
    SHARED_RESUMES(put_message, 0x8, 0x70);

    // sceMSIn_PutMsg(): it calls put_message.
    // From DC 0x11f290 sceMSIn_PutMsg.
    SHARED_ROUTINE(sceMSIn_PutMsg, SHARED_SIG(0x851e80980ddb01a2ull, 0xb0), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0xa4: goto L_00a4;
        default: break;
        }
        call.open(0x20, saves);
        r[3].ud[0] = r[6].ud[0] & 0xf0;
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[2].ud[0] = 0xb0;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            word(call, call.sp()) = r[6].uw[0];
            if (c)
                goto L_0098;
        }
        r[2].ud[0] = r[3].ud[0] < 0xb1 ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 0x90;
            if (c)
                goto L_0058;
        }
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[3].ud[0] < 0x91 ? 1 : 0;
            if (c)
                goto L_0098;
        }
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 0x80;
            if (c)
                goto L_0044;
        }
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0090;
        }
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_00a8;
    L_0044:
        r[2].ud[0] = 0xa0;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0098;
        }
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_00a8;
    L_0058:
        r[2].ud[0] = 0xd0;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[3].ud[0] < 0xd1 ? 1 : 0;
            if (c)
                goto L_0090;
        }
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 0xc0;
            if (c)
                goto L_007c;
        }
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0090;
        }
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_00a8;
    L_007c:
        r[2].ud[0] = 0xe0;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0098;
        }
        r[31].ud[0] = dword(call, call.sp() + 0x10);
        goto L_00a8;
    L_0090:
        r[7].ud[0] = 2;
        goto L_009c;
    L_0098:
        r[7].ud[0] = 3;
    L_009c:
        r[6].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0xa4))) // put_message
            return;
    L_00a4:
        r[31].ud[0] = dword(call, call.sp() + 0x10);
    L_00a8:
        goto out;
    out:
        call.close(0x20, saves);
    }
    SHARED_RESUMES(sceMSIn_PutMsg, 0xa4);

    // sceMSIn_PutExcMsg(): it calls put_message.
    // From DC 0x11f340 sceMSIn_PutExcMsg.
    SHARED_ROUTINE(sceMSIn_PutExcMsg, SHARED_SIG(0xb3c94bf3e1bc8279ull, 0x78), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x28: goto L_0028;
        case 0x50: goto L_0050;
        default: break;
        }
        call.open(0x10, saves);
        r[8].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp()) = r[31].ud[0];
        r[9].ud[0] = r[7].ud[0] + 0;
        r[2].ud[0] = 0xf0;
        r[3].ud[0] = byte(call, r[8].uw[0]);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[8].ud[0] = sx(r[8].uw[0] + 0x1);
            if (c)
                goto L_0038;
        }
        r[2].ud[0] = sx(0xffffffff);
        goto L_006c;
    L_0028:
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // put_message
            return;
    L_0030:
        r[31].ud[0] = dword(call, call.sp());
        goto L_0070;
    L_0038:
        r[2].ud[0] = r[9].ud[0] < 0x2 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[7].ud[0] = 2;
            if (c)
                goto L_0068;
        }
        r[3].ud[0] = 0xf7;
        r[2].ud[0] = byte(call, r[8].uw[0]);
    L_0050:
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[8].ud[0] = sx(r[8].uw[0] + 0x1);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[7].ud[0] = sx(r[7].uw[0] + 0x1);
        r[2].ud[0] = r[9].ud[0] < r[7].ud[0] ? 1 : 0;
        if (r[2].ud[0] == 0)
        {
            r[2].ud[0] = byte(call, r[8].uw[0]);
            if (call.checkpoint(32, call.at(0x50)))
                return;
            goto L_0050;
        }
    L_0068:
        r[2].ud[0] = sx(0xffffffff);
    L_006c:
        r[31].ud[0] = dword(call, call.sp());
    L_0070:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceMSIn_PutExcMsg, 0x30, 0x28, 0x50);

    // sceMSIn_PutHsMsg(): it calls put_message.
    // From DC 0x11f3b8 sceMSIn_PutHsMsg.
    SHARED_ROUTINE(sceMSIn_PutHsMsg, SHARED_SIG(0x50b0853f32ab72c0ull, 0x48), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        default: break;
        }
        call.open(0x10, saves);
        r[3].ud[0] = byte(call, r[6].uw[0]);
        r[2].ud[0] = 0xf9;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            dword(call, call.sp()) = r[31].ud[0];
            if (c)
                goto L_0028;
        }
        r[2].ud[0] = 0xfd;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0030;
        }
        r[31].ud[0] = dword(call, call.sp());
        goto L_0040;
    L_0028:
        r[7].ud[0] = 5;
        goto L_0034;
    L_0030:
        r[7].ud[0] = 7;
    L_0034:
        if (call.callGuest(8, call.callee(0), call.at(0x3c))) // put_message
            return;
    L_003c:
        r[31].ud[0] = dword(call, call.sp());
    L_0040:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceMSIn_PutHsMsg, 0x3c);

    // _send_to_iop(): it calls sceSifDmaStat, printf, SyncDCache, sceSifSetDma.
    // From DC 0x11f400 _send_to_iop.
    SHARED_ROUTINE(_send_to_iop, SHARED_SIG(0xa59b881193361ac6ull, 0x130), calls, v0, "gcgcgccgcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x74: goto L_0074;
        case 0xa8: goto L_00a8;
        case 0xc8: goto L_00c8;
        case 0xec: goto L_00ec;
        default: break;
        }
        call.open(0x170, saves);
        r[3].ud[0] = 0x1c;
        dword(call, call.sp() + 0x140) = r[20].ud[0];
        r[2].ud[0] = 0x70;
        dword(call, call.sp() + 0x130) = r[19].ud[0];
        r[20].ud[0] = r[4].ud[0] + 0;
        r[19].ud[0] = r[5].ud[0] + 0;
        r[2].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[20].uw[0], r[2].uw[0]);
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[19].uw[0], r[3].uw[0]);
        dword(call, call.sp() + 0x150) = r[21].ud[0];
        dword(call, call.sp() + 0x120) = r[18].ud[0];
        r[21].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x100) = r[16].ud[0];
        r[18].ud[0] = sx(call.ref(0));
        dword(call, call.sp() + 0x160) = r[31].ud[0];
        dword(call, call.sp() + 0x110) = r[17].ud[0];
        r[16].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[5].ud[0] = sx(r[18].uw[0] + r[16].uw[0]);
        r[2].ud[0] = r[5].ud[0] + 0;
        r[4].ud[0] = sx(word(call, r[5].uw[0] + 0xc));
        r[17].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        if (call.callGuest(8, call.callee(1), call.at(0x58))) // sceSifDmaStat
            return;
    L_0058:
        {
            const bool c = sd(r[2].ud[0]) < 0;
            r[2].ud[0] = sx(call.hi(2));
            if (c)
                goto L_007c;
        }
        r[3].ud[0] = sx(word(call, call.ref(2)));
        {
            const bool c = r[3].ud[0] == 0;
            r[4].ud[0] = sx(call.hi(4));
            if (c)
                goto L_010c;
        }
        r[4].ud[0] = sx(call.ref(4));
        if (call.callGuest(8, call.callee(3), call.at(0x74))) // printf
            return;
    L_0074:
        r[31].ud[0] = dword(call, call.sp() + 0x160);
        goto L_0110;
    L_007c:
        r[3].ud[0] = sx(word(call, r[17].uw[0]));
        r[2].ud[0] = sx(r[18].uw[0] + r[16].uw[0]);
        r[16].ud[0] = sx(word(call, r[2].uw[0] + 0x8));
        r[4].ud[0] = r[17].ud[0] + 0;
        r[3].ud[0] = sx(r[3].uw[0] + 0x1);
        r[5].ud[0] = sx(r[17].uw[0] + 0x10);
        r[2].ud[0] = r[3].ud[0] & 0x1;
        word(call, r[17].uw[0]) = r[3].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] << 4);
        r[16].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        if (call.callGuest(8, call.callee(5), call.at(0xa8))) // SyncDCache
            return;
    L_00a8:
        r[2].ud[0] = 0x10;
        word(call, call.sp() + 0x4) = r[16].uw[0];
        word(call, call.sp()) = r[17].uw[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        word(call, call.sp() + 0x8) = r[2].uw[0];
        r[5].ud[0] = 1;
        word(call, call.sp() + 0xc) = 0;
        if (call.callGuest(8, call.callee(6), call.at(0xc8))) // sceSifSetDma
            return;
    L_00c8:
        r[16].ud[0] = r[2].ud[0] + 0;
        {
            const bool c = r[16].ud[0] != 0;
            r[3].ud[0] = 0x1c;
            if (c)
                goto L_00f0;
        }
        r[2].ud[0] = sx(call.hi(7));
        r[3].ud[0] = sx(word(call, call.ref(7)));
        {
            const bool c = r[3].ud[0] == 0;
            r[4].ud[0] = sx(call.hi(9));
            if (c)
                goto L_00ec;
        }
        r[4].ud[0] = sx(call.ref(9));
        if (call.callGuest(8, call.callee(8), call.at(0xec))) // printf
            return;
    L_00ec:
        r[3].ud[0] = 0x1c;
    L_00f0:
        r[4].ud[0] = 0x70;
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[19].uw[0], r[3].uw[0]);
        r[4].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[20].uw[0], r[4].uw[0]);
        r[2].ud[0] = sx(r[21].uw[0] + call.lo(10));
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        word(call, r[2].uw[0] + 0xc) = r[16].uw[0];
    L_010c:
        r[31].ud[0] = dword(call, call.sp() + 0x160);
    L_0110:
        r[21].ud[0] = dword(call, call.sp() + 0x150);
        r[20].ud[0] = dword(call, call.sp() + 0x140);
        r[19].ud[0] = dword(call, call.sp() + 0x130);
        r[18].ud[0] = dword(call, call.sp() + 0x120);
        r[17].ud[0] = dword(call, call.sp() + 0x110);
        r[16].ud[0] = dword(call, call.sp() + 0x100);
        goto out;
    out:
        call.close(0x170, saves);
    }
    SHARED_RESUMES(_send_to_iop, 0x58, 0x74, 0xa8, 0xc8, 0xec);

    // sceVif1PkRef(): it calls sceVif1PkTerminate.
    // From DC 0x120cd8 sceVif1PkRef.
    SHARED_ROUTINE(sceVif1PkRef, SHARED_SIG(0xae301b9c2111e5e6ull, 0x98), calls, v0, "chg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        default: break;
        }
        call.open(0x70, saves);
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        r[19].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[21].ud[0];
        dword(call, call.sp() + 0x40) = r[20].ud[0];
        r[21].ud[0] = r[8].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[20].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x60) = r[31].ud[0];
        r[16].ud[0] = r[9].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x3c))) // sceVif1PkTerminate
            return;
    L_003c:
        r[4].ud[0] = sx(call.ref(1));
        r[2].ud[0] = sx(word(call, r[19].uw[0]));
        r[17].ud[0] = r[17].ud[0] | r[4].ud[0];
        r[3].ud[0] = sx(call.hi(2));
        r[16].ud[0] = r[16].ud[0] | r[17].ud[0];
        r[3].ud[0] = r[3].ud[0] | call.lo(2);
        word(call, r[2].uw[0]) = r[16].uw[0];
        r[18].ud[0] = r[18].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + 0x4);
        r[31].ud[0] = dword(call, call.sp() + 0x60);
        r[3].ud[0] = sx(r[2].uw[0] + 0xc);
        word(call, r[2].uw[0]) = r[18].uw[0];
        word(call, r[19].uw[0]) = r[3].uw[0];
        word(call, r[2].uw[0] + 0x4) = r[20].uw[0];
        word(call, r[2].uw[0] + 0x8) = r[21].uw[0];
        r[21].ud[0] = dword(call, call.sp() + 0x50);
        r[20].ud[0] = dword(call, call.sp() + 0x40);
        r[19].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x70, saves);
    }
    SHARED_RESUMES(sceVif1PkRef, 0x3c);
    // DC_REPLACED in DC:

    // sceVif1PkAddCode(): a leaf (no calls).
    // From DC 0x121010 sceVif1PkAddCode.
    SHARED_ROUTINE(sceVif1PkAddCode, SHARED_SIG(0x139a3fcb0ffb342bull, 0x14), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        word(call, r[2].uw[0]) = r[5].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + 0x4);
        word(call, r[4].uw[0]) = r[2].uw[0];
        return;
    }
    // DC_REPLACED in DC:

    // sceVif1PkRefLoadImage(): it calls sceVif1PkCnt, sceVif1PkOpenDirectCode, sceVif1PkOpenGifTag, sceVif1PkAddGsAD,
    // sceVif1PkCloseGifTag, sceVif1PkCloseDirectCode, sceVif1PkAlign, sceVif1PkAddCode and others.
    // From DC 0x121058 sceVif1PkRefLoadImage.
    SHARED_ROUTINE(sceVif1PkRefLoadImage, SHARED_SIG(0x8bd4cca89a56772eull, 0x1e8), calls, v0, "ggccccccccchhcccgcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x74: goto L_0074;
        case 0x80: goto L_0080;
        case 0x8c: goto L_008c;
        case 0xac: goto L_00ac;
        case 0xc4: goto L_00c4;
        case 0xe8: goto L_00e8;
        case 0xf8: goto L_00f8;
        case 0x100: goto L_0100;
        case 0x108: goto L_0108;
        case 0x140: goto L_0140;
        case 0x150: goto L_0150;
        case 0x160: goto L_0160;
        case 0x16c: goto L_016c;
        case 0x1ac: goto L_01ac;
        case 0x128: goto L_0128;
        default: break;
        }
        call.open(0xc0, saves);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x90) = r[23].ud[0];
        r[3].ud[0] = sx(call.ref(0));
        r[23].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0xa0) = r[30].ud[0];
        dword(call, call.sp() + 0x80) = r[22].ud[0];
        r[30].ud[0] = r[9].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[21].ud[0];
        r[22].ud[0] = r[10].ud[0] + 0;
        dword(call, call.sp() + 0x60) = r[20].ud[0];
        r[21].ud[0] = r[11].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[19].ud[0];
        r[20].ud[0] = r[8].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[18].ud[0];
        r[19].ud[0] = r[6].ud[0] & 0xff;
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[17].ud[0] = r[7].ud[0] & 0xffff;
        dword(call, call.sp() + 0xb0) = r[31].ud[0];
        r[16].ud[0] = r[5].ud[0] & 0xffff;
        r[4].ud[0] = dword(call, call.ref(1));
        r[5].ud[0] = 0 + 0;
        r[12].ud[0] = dword(call, (call.ref(0) + 0x8));
        dword(call, call.sp()) = r[4].ud[0];
        r[18].ud[0] = sx(word(call, call.sp() + 0xc0));
        r[4].ud[0] = r[23].ud[0] + 0;
        dword(call, call.sp() + 0x8) = r[12].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0x74))) // sceVif1PkCnt
            return;
    L_0074:
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x80))) // sceVif1PkOpenDirectCode
            return;
    L_0080:
        lq(call.ram, call.sp(), &r[5]);
        r[4].ud[0] = r[23].ud[0] + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x8c))) // sceVif1PkOpenGifTag
            return;
    L_008c:
        r[16].ud[0] = r[16].ud[0] << 32;
        r[17].ud[0] = r[17].ud[0] << 48;
        r[16].ud[0] = r[16].ud[0] | r[17].ud[0];
        r[19].ud[0] = r[19].ud[0] << 56;
        r[6].ud[0] = r[16].ud[0] | r[19].ud[0];
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 0x50;
        if (call.callGuest(8, call.callee(5), call.at(0xac))) // sceVif1PkAddGsAD
            return;
    L_00ac:
        r[22].ud[0] = r[22].ud[0] << 32;
        r[21].ud[0] = r[21].ud[0] << 48;
        r[6].ud[0] = r[22].ud[0] | r[21].ud[0];
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 0x51;
        if (call.callGuest(8, call.callee(6), call.at(0xc4))) // sceVif1PkAddGsAD
            return;
    L_00c4:
        r[2].ud[0] = sx(word(call, call.sp() + 0xc8));
        r[18].ud[0] = r[18].ud[0] << 32;
        r[18].ud[0] = r[18].ud[0] >> 32;
        r[4].ud[0] = r[23].ud[0] + 0;
        r[2].ud[0] = r[2].ud[0] << 32;
        r[5].ud[0] = 0x52;
        dword(call, call.sp() + 0x10) = r[2].ud[0];
        r[6].ud[0] = r[18].ud[0] | r[2].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0xe8))) // sceVif1PkAddGsAD
            return;
    L_00e8:
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 0x53;
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(8), call.at(0xf8))) // sceVif1PkAddGsAD
            return;
    L_00f8:
        r[4].ud[0] = r[23].ud[0] + 0;
        if (call.callGuest(8, call.callee(9), call.at(0x100))) // sceVif1PkCloseGifTag
            return;
    L_0100:
        r[4].ud[0] = r[23].ud[0] + 0;
        if (call.callGuest(8, call.callee(10), call.at(0x108))) // sceVif1PkCloseDirectCode
            return;
    L_0108:
        {
            const bool c = r[30].ud[0] == 0;
            r[17].ud[0] = 0x7fff;
            if (c)
                goto L_01b8;
        }
        r[21].ud[0] = sx(call.ref(11));
        r[21].ud[0] = r[21].ud[0] << 32;
        r[21].ud[0] = r[21].ud[0] | 0x8000;
        r[19].ud[0] = 0x8000;
        r[19].ud[0] = r[19].ud[0] << 44;
        r[18].ud[0] = sx(call.ref(12));
    L_0128:
        r[2].ud[0] = r[17].ud[0] < r[30].ud[0] ? 1 : 0;
        r[16].ud[0] = r[17].ud[0] + 0;
        if (r[2].ud[0] == 0) r[16].ud[0] = r[30].ud[0];
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(13), call.at(0x140))) // sceVif1PkCnt
            return;
    L_0140:
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 2;
        r[6].ud[0] = 3;
        if (call.callGuest(8, call.callee(14), call.at(0x150))) // sceVif1PkAlign
            return;
    L_0150:
        r[5].ud[0] = sx(call.hi(16));
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = r[5].ud[0] | call.lo(16);
        if (call.callGuest(8, call.callee(15), call.at(0x160))) // sceVif1PkAddCode
            return;
    L_0160:
        r[4].ud[0] = r[23].ud[0] + 0;
        r[5].ud[0] = 4;
        if (call.callGuest(8, call.callee(17), call.at(0x16c))) // sceVif1PkReserve
            return;
    L_016c:
        r[3].ud[0] = r[16].ud[0] << 32;
        r[5].ud[0] = r[16].ud[0] ^ r[30].ud[0];
        r[3].ud[0] = r[3].ud[0] >> 32;
        r[6].ud[0] = r[16].ud[0] + 0;
        r[4].ud[0] = r[3].ud[0] | r[21].ud[0];
        r[8].ud[0] = r[16].ud[0] | r[18].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[19].ud[0];
        dword(call, r[2].uw[0] + 0x8) = 0;
        if (r[5].ud[0] == 0) r[3].ud[0] = r[4].ud[0];
        r[7].ud[0] = 0 + 0;
        r[5].ud[0] = r[20].ud[0] + 0;
        dword(call, r[2].uw[0]) = r[3].ud[0];
        r[4].ud[0] = r[23].ud[0] + 0;
        r[9].ud[0] = 0 + 0;
        r[30].ud[0] = sx(r[30].uw[0] - r[16].uw[0]);
        if (call.callGuest(8, call.callee(18), call.at(0x1ac))) // sceVif1PkRef
            return;
    L_01ac:
        r[16].ud[0] = sx(r[16].uw[0] << 4);
        {
            const bool c = r[30].ud[0] != 0;
            r[20].ud[0] = sx(r[20].uw[0] + r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x128)))
                    return;
                goto L_0128;
            }
        }
    L_01b8:
        r[31].ud[0] = dword(call, call.sp() + 0xb0);
        r[30].ud[0] = dword(call, call.sp() + 0xa0);
        r[23].ud[0] = dword(call, call.sp() + 0x90);
        r[22].ud[0] = dword(call, call.sp() + 0x80);
        r[21].ud[0] = dword(call, call.sp() + 0x70);
        r[20].ud[0] = dword(call, call.sp() + 0x60);
        r[19].ud[0] = dword(call, call.sp() + 0x50);
        r[18].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0xc0, saves);
    }
    SHARED_RESUMES(sceVif1PkRefLoadImage, 0x74, 0x80, 0x8c, 0xac, 0xc4, 0xe8, 0xf8, 0x100, 0x108, 0x140, 0x150, 0x160,
                   0x16c, 0x1ac, 0x128);
    // DC_REPLACED in DC:

    // sceSdRemoteInit(): it calls printf, FlushCache.
    // From DC 0x121240 sceSdRemoteInit.
    SHARED_ROUTINE(sceSdRemoteInit, SHARED_SIG(0x059a34b0709baf59ull, 0xbc), calls, v0, "gcggccgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x50: goto L_0050;
        case 0x70: goto L_0070;
        case 0x28: goto L_0028;
        case 0xa0: goto L_00a0;
        case 0x3c: goto L_003c;
        default: break;
        }
        call.open(0x40, saves);
        r[4].ud[0] = 0 + 0;
        dword(call, call.sp()) = r[16].ud[0];
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[16].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = sx(call.ref(0));
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        // the port's native site (its call of sceSifInitRpc, dc_native.patches); a port that does not patch it runs
        // the original's call
        if (!call.native(0x24))
        {
            r[17].ud[0] = sx(call.hi(6));
            if (call.callGuest(8, call.callee(1), call.at(0x28)))
                return;
        }
    L_0028:
        r[5].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(r[16].uw[0] + call.lo(2));
        r[5].ud[0] = r[5].ud[0] | call.lo(3);
        // the port's native site (its call of sceSifBindRpc, dc_native.patches), as above
        if (!call.native(0x38))
        {
            r[6].ud[0] = 0 + 0;
            if (call.callGuest(8, call.callee(4), call.at(0x3c)))
                return;
        }
    L_003c:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = 0x2710;
            if (c)
                goto L_006c;
        }
        r[4].ud[0] = sx(r[17].uw[0] + call.lo(6));
        if (call.callGuest(8, call.callee(5), call.at(0x4c))) // printf
            return;
    L_004c:
    L_0050:
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_006c:
        r[3].ud[0] = sx(0xffffffff);
    L_0070:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x70)))
                return;
            goto L_0070;
        }
        r[2].ud[0] = sx(word(call, r[18].uw[0] + 0x24));
        if (r[2].ud[0] == 0)
        {
            if (call.checkpoint(32, call.at(0x28)))
                return;
            goto L_0028;
        }
        r[4].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0xa0))) // FlushCache
            return;
    L_00a0:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[2].ud[0] = 1;
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceSdRemoteInit, 0x4c, 0x50, 0x70, 0x28, 0x3c, 0xa0);
    SHARED_NATIVE(sceSdRemoteInit, 0x24, 0x38);

    // sceSdTransToIOP(): a leaf (no calls).
    // From DC 0x121300 sceSdTransToIOP.
    SHARED_ROUTINE(sceSdTransToIOP, SHARED_SIG(0x3383e4edf3cfc6a0ull, 0x70), calls, v0, "ggcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x38: goto L_0038;
        case 0x50: goto L_0050;
        default: break;
        }
        call.open(0x30, saves);
        r[3].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[2].ud[0] = sx(call.ref(0));
        dword(call, call.sp()) = r[16].ud[0];
        word(call, call.ref(1)) = r[4].uw[0];
        r[16].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[4].ud[0] = r[2].ud[0] + 0;
        word(call, (call.ref(0) + 0x4)) = r[5].uw[0];
        word(call, (call.ref(0) + 0x8)) = r[6].uw[0];
        r[5].ud[0] = 1;
        // the port's native site (its call of sceSifSetDma, dc_native.patches); a port that does not patch it runs
        // the original's call
        if (!call.native(0x34))
        {
            word(call, (call.ref(0) + 0xc)) = 0;
            if (call.callGuest(8, call.callee(2), call.at(0x38)))
                return;
        }
    L_0038:
        r[17].ud[0] = r[2].ud[0] + 0;
        r[2].ud[0] = 1;
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(0xffffffff);
            if (c)
                goto L_0058;
        }
    L_0048:
        // the port's native site (its call of sceSifDmaStat, dc_native.patches), as above
        if (!call.native(0x4c))
        {
            r[4].ud[0] = r[17].ud[0] + 0;
            if (call.callGuest(8, call.callee(3), call.at(0x50)))
                return;
        }
    L_0050:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = sx(0xffffffff);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
    L_0058:
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        if (r[17].ud[0] != 0) r[2].ud[0] = 0;
        r[16].ud[0] = dword(call, call.sp());
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(sceSdTransToIOP, 0x38, 0x48, 0x50);
    SHARED_NATIVE(sceSdTransToIOP, 0x34, 0x4c);

    // sceSdCallBack(): a leaf (no calls).
    // From DC 0x121370 sceSdCallBack.
    SHARED_ROUTINE(sceSdCallBack, SHARED_SIG(0xf3e4ea78d9444a3aull, 0xc), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        word(call, call.ref(0)) = r[4].uw[0];
        return;
    }

    // sceSdRemote(): a leaf (no calls).
    // From DC 0x121380 sceSdRemote.
    SHARED_ROUTINE(sceSdRemote, SHARED_SIG(0xb8967c408ab76a61ull, 0x204), calls, v0, "ggggggggggggggggggggggcgcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x1b4: goto L_01b4;
        case 0x1e8: goto L_01e8;
        default: break;
        }
        call.open(0xd0, saves);
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[3].ud[0] = sx(call.sp() + 0xa0);
        r[16].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x98) = r[5].ud[0];
        r[2].ud[0] = sx(call.ref(0));
        dword(call, call.sp() + 0xa0) = r[6].ud[0];
        dword(call, call.sp() + 0xc0) = r[10].ud[0];
        r[6].ud[0] = (call.ref(0) + 0x4);
        dword(call, call.sp() + 0xc8) = r[11].ud[0];
        r[10].ud[0] = 0 + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[11].ud[0] = sx(call.hi(2));
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        r[5].ud[0] = 5;
        dword(call, call.sp() + 0xa8) = r[7].ud[0];
        dword(call, call.sp() + 0xb0) = r[8].ud[0];
        dword(call, call.sp() + 0xb8) = r[9].ud[0];
        word(call, call.ref(1)) = r[2].uw[0];
        r[8].ud[0] = sx(word(call, r[3].uw[0] - 0x8));
    L_0050:
        r[3].ud[0] = sx(r[3].uw[0] + 0x8);
        r[5].ud[0] = sx(r[5].uw[0] - 0x1);
        r[2].ud[0] = sx(word(call, r[3].uw[0] - 0x8));
        word(call, r[6].uw[0]) = r[2].uw[0];
        r[6].ud[0] = sx(r[6].uw[0] + 0x4);
        if (sd(r[5].ud[0]) >= 0)
        {
            if (call.checkpoint(32, call.at(0x50)))
                return;
            goto L_0050;
        }
        {
            const bool c = r[4].ud[0] != 0;
            r[9].ud[0] = 0 + 0;
            if (c)
                goto L_0080;
        }
        r[2].ud[0] = sx(call.hi(4));
        r[9].ud[0] = 1;
        r[10].ud[0] = sx(word(call, call.ref(2)));
    L_0080:
        r[2].ud[0] = 0x8110;
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x8120;
            if (c)
                goto L_00b4;
        }
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(3));
        r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x4));
        {
            const bool c = r[2].ud[0] != 0;
            r[3].ud[0] = sx(word(call, r[3].uw[0] + 0x8));
            if (c)
                goto L_00a8;
        }
        r[2].ud[0] = sx(call.hi(5));
        word(call, call.ref(4)) = r[3].uw[0];
        goto L_013c;
    L_00a8:
        r[2].ud[0] = sx(call.hi(7));
        word(call, call.ref(5)) = r[3].uw[0];
        goto L_013c;
    L_00b4:
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x8160;
            if (c)
                goto L_00d0;
        }
        r[2].ud[0] = sx(r[16].uw[0] + call.lo(6));
        r[4].ud[0] = sx(call.hi(9));
        r[3].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        word(call, call.ref(7)) = r[3].uw[0];
        goto L_013c;
    L_00d0:
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x8170;
            if (c)
                goto L_0118;
        }
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(8));
        r[2].ud[0] = sx(word(call, r[3].uw[0] + 0x4));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = sx(word(call, r[3].uw[0] + 0xc));
            if (c)
                goto L_0100;
        }
        r[5].ud[0] = sx(call.hi(10));
        r[3].ud[0] = sx(word(call, r[3].uw[0] + 0x8));
        r[2].ud[0] = sx(call.hi(11));
        word(call, call.ref(9)) = r[4].uw[0];
        word(call, call.ref(10)) = r[3].uw[0];
        goto L_013c;
    L_0100:
        r[5].ud[0] = sx(call.hi(12));
        r[3].ud[0] = sx(word(call, r[3].uw[0] + 0x8));
        r[2].ud[0] = sx(call.hi(14));
        word(call, call.ref(11)) = r[4].uw[0];
        word(call, call.ref(12)) = r[3].uw[0];
        goto L_013c;
    L_0118:
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x8130;
            if (c)
                goto L_0140;
        }
        r[4].ud[0] = sx(r[16].uw[0] + call.lo(13));
        r[6].ud[0] = sx(call.hi(15));
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
        r[2].ud[0] = sx(call.hi(18));
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        word(call, call.ref(14)) = r[5].uw[0];
        word(call, call.ref(15)) = r[3].uw[0];
    L_013c:
        r[2].ud[0] = 0x8130;
    L_0140:
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x8140;
            if (c)
                goto L_017c;
        }
        r[2].ud[0] = sx(r[16].uw[0] + call.lo(16));
        r[3].ud[0] = sx(word(call, r[16].uw[0] + call.lo(17)));
        r[5].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        r[4].ud[0] = sx(r[11].uw[0] + call.lo(18));
        r[7].ud[0] = sx(word(call, r[2].uw[0] + 0x8));
        r[6].ud[0] = r[9].ud[0] + 0;
        r[11].ud[0] = r[10].ud[0] + 0;
        word(call, call.sp()) = r[3].uw[0];
        r[5].ud[0] = r[5].ud[0] | 0x8130;
        r[8].ud[0] = 0x40;
        r[9].ud[0] = 0 + 0;
        r[10].ud[0] = 0 + 0;
        goto L_01e0;
    L_017c:
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[16].uw[0] + call.lo(19));
            if (c)
                goto L_01bc;
        }
        r[7].ud[0] = sx(r[16].uw[0] + call.lo(20));
        r[4].ud[0] = sx(r[11].uw[0] + call.lo(21));
        r[2].ud[0] = sx(word(call, r[7].uw[0] + 0x8));
        r[6].ud[0] = r[9].ud[0] + 0;
        r[5].ud[0] = sx(word(call, r[7].uw[0] + 0x4));
        r[11].ud[0] = r[10].ud[0] + 0;
        r[9].ud[0] = r[2].ud[0] + 0;
        word(call, call.sp()) = r[2].uw[0];
        r[5].ud[0] = r[5].ud[0] | 0x8140;
        r[8].ud[0] = 0x40;
        // the port's native site (its call of sceSifCallRpc, dc_native.patches); a port that does not patch it runs
        // the original's call
        if (!call.native(0x1b0))
        {
            r[10].ud[0] = sx(0x40);
            if (call.callGuest(8, call.callee(22), call.at(0x1b4)))
                return;
        }
    L_01b4:
        r[2].ud[0] = r[17].ud[0] + 0;
        goto L_01f0;
    L_01bc:
        r[4].ud[0] = sx(r[11].uw[0] + call.lo(23));
        r[7].ud[0] = r[2].ud[0] + 0;
        r[5].ud[0] = r[8].ud[0] + 0;
        r[6].ud[0] = r[9].ud[0] + 0;
        r[11].ud[0] = r[10].ud[0] + 0;
        word(call, call.sp()) = r[2].uw[0];
        r[8].ud[0] = 0x40;
        r[9].ud[0] = r[7].ud[0] + 0;
        r[10].ud[0] = 0x10;
    L_01e0:
        // the port's native site (its call of sceSifCallRpc, dc_native.patches)
        if (!call.native(0x1e4) && call.callGuest(8, call.callee(24), call.at(0x1e8))) // as above
            return;
    L_01e8:
        r[17].ud[0] = sx(word(call, r[16].uw[0] + call.lo(25)));
        r[2].ud[0] = r[17].ud[0] + 0;
    L_01f0:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0xd0, saves);
    }
    SHARED_RESUMES(sceSdRemote, 0x50, 0x1b4, 0x1e8);
    SHARED_NATIVE(sceSdRemote, 0x1b0, 0x1e4);

    // RFU000_FullReset(): a leaf (no calls).
    // From DC 0x113f00 RFU000_FullReset. Matches TMB 0x223180 RFU000_FullReset.
    SHARED_ROUTINE(RFU000_FullReset, SHARED_SIG(0x89da920f8005d16bull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU003(): a leaf (no calls).
    // From DC 0x113f30 RFU003. Matches TMB 0x2231b0 RFU003.
    SHARED_ROUTINE(RFU003, SHARED_SIG(0x783dbee04721e20cull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 3;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // Exit(): a leaf (no calls).
    // From DC 0x113f40 Exit. Matches TMB 0x2231c0 Exit; VP2S 0x136e00 _Exit.
    SHARED_ROUTINE(Exit, SHARED_SIG(0xbfec52c137ac5407ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 4;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU005(): a leaf (no calls).
    // From DC 0x113f50 RFU005. Matches TMB 0x2231d0 RFU005.
    SHARED_ROUTINE(RFU005, SHARED_SIG(0xe0e827f117f47ee6ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 5;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // LoadExecPS2(): a leaf (no calls).
    // From DC 0x113f60 LoadExecPS2. Matches TMB 0x2231e0 LoadExecPS2; VP2S 0x136e20 _LoadExecPS2.
    SHARED_ROUTINE(LoadExecPS2, SHARED_SIG(0xacb81993d6437629ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 6;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // ExecPS2(): a leaf (no calls).
    // From DC 0x113f70 ExecPS2. Matches TMB 0x2231f0 ExecPS2.
    SHARED_ROUTINE(ExecPS2, SHARED_SIG(0xd5117b9c4cf743f8ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 7;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU008(): a leaf (no calls).
    // From DC 0x113f80 RFU008. Matches TMB 0x223200 RFU008.
    SHARED_ROUTINE(RFU008, SHARED_SIG(0xc41ccfcbe17d0953ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 8;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU009(): a leaf (no calls).
    // From DC 0x113f90 RFU009. Matches TMB 0x223210 RFU009.
    SHARED_ROUTINE(RFU009, SHARED_SIG(0x64b59fea2bed8762ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 9;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // AddSbusIntcHandler(): a leaf (no calls).
    // From DC 0x113fa0 AddSbusIntcHandler. Matches TMB 0x223220 AddSbusIntcHandler.
    SHARED_ROUTINE(AddSbusIntcHandler, SHARED_SIG(0x59cdd26dbe4510e5ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xa;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RemoveSbusIntcHandler(): a leaf (no calls).
    // From DC 0x113fb0 RemoveSbusIntcHandler. Matches TMB 0x223230 RemoveSbusIntcHandler.
    SHARED_ROUTINE(RemoveSbusIntcHandler, SHARED_SIG(0xa320fa9c0134de74ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xb;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // Interrupt2Iop(): a leaf (no calls).
    // From DC 0x113fc0 Interrupt2Iop. Matches TMB 0x223240 Interrupt2Iop.
    SHARED_ROUTINE(Interrupt2Iop, SHARED_SIG(0xf98411885fdb1e0full, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xc;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetVTLBRefillHandler(): a leaf (no calls).
    // From DC 0x113fd0 SetVTLBRefillHandler. Matches TMB 0x223250 SetVTLBRefillHandler; VP2S 0x136e90 SetVTLBRefillHandler.
    SHARED_ROUTINE(SetVTLBRefillHandler, SHARED_SIG(0x0c75e2a20b4fe92eull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xd;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetVCommonHandler(): a leaf (no calls).
    // From DC 0x113fe0 SetVCommonHandler. Matches TMB 0x223260 SetVCommonHandler.
    SHARED_ROUTINE(SetVCommonHandler, SHARED_SIG(0xc82d538046a9cbd1ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xe;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetVInterruptHandler(): a leaf (no calls).
    // From DC 0x113ff0 SetVInterruptHandler. Matches TMB 0x223270 SetVInterruptHandler.
    SHARED_ROUTINE(SetVInterruptHandler, SHARED_SIG(0x19e1fb8b67b85aa0ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0xf;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iTerminateThread(): a leaf (no calls).
    // From DC 0x114180 iTerminateThread. Matches TMB 0x223400 iTerminateThread; VP2S 0x137040 iTerminateThread.
    SHARED_ROUTINE(iTerminateThread, SHARED_SIG(0xe06890da10b854ecull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffda);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }
    // DC_REPLACED in DC:  the engine answers it by name

    // DisableDispatchThread(): a leaf (no calls).
    // From DC 0x114190 DisableDispatchThread. Matches TMB 0x223410 DisableDispatchThread.
    SHARED_ROUTINE(DisableDispatchThread, SHARED_SIG(0xfaa2c761dc368cd8ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x27;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // EnableDispatchThread(): a leaf (no calls).
    // From DC 0x1141a0 EnableDispatchThread. Matches TMB 0x223420 EnableDispatchThread.
    SHARED_ROUTINE(EnableDispatchThread, SHARED_SIG(0x9f6c148ad077c033ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x28;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // _iSuspendThread(): a leaf (no calls).
    // From DC 0x1142a0 _iSuspendThread. Matches TMB 0x223520 _iSuspendThread; VP2S 0x137160 _iSuspendThread.
    SHARED_ROUTINE(_iSuspendThread, SHARED_SIG(0xb0d340e5cff9c57eull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffc8);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }
    // DC_REPLACED in DC:  the engine answers it by name

    // iResumeThread(): a leaf (no calls).
    // From DC 0x1142c0 iResumeThread. Matches TMB 0x223540 iResumeThread.
    SHARED_ROUTINE(iResumeThread, SHARED_SIG(0x53fd90b68911ef78ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffc6);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }
    // DC_REPLACED in DC:  the engine answers it by name

    // JoinThread(): a leaf (no calls).
    // From DC 0x1142d0 JoinThread. Matches TMB 0x223550 JoinThread.
    SHARED_ROUTINE(JoinThread, SHARED_SIG(0xdbdeb7eb66e37644ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x3b;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU060(): a leaf (no calls).
    // From DC 0x1142e0 RFU060. Matches TMB 0x223560 RFU060.
    SHARED_ROUTINE(RFU060, SHARED_SIG(0x9d6a96e25bb818dfull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x3c;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU061(): a leaf (no calls).
    // From DC 0x1142f0 RFU061. Matches TMB 0x223570 RFU061.
    SHARED_ROUTINE(RFU061, SHARED_SIG(0x3b7d222a204ee3feull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x3d;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU063(): a leaf (no calls).
    // From DC 0x114310 RFU063. Matches TMB 0x223590 RFU063.
    SHARED_ROUTINE(RFU063, SHARED_SIG(0x72317bf450bfe7b0ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x3f;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU073(): a leaf (no calls).
    // From DC 0x1143b0 RFU073. Matches TMB 0x223630 RFU073.
    SHARED_ROUTINE(RFU073, SHARED_SIG(0x9d5416b291ba9722ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x49;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // GetGsHParam(): a leaf (no calls).
    // From DC 0x1143e0 GetGsHParam. Matches TMB 0x223660 GetGsHParam.
    SHARED_ROUTINE(GetGsHParam, SHARED_SIG(0x32228850c5a82dcfull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x4c;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // GetGsVParam(): a leaf (no calls).
    // From DC 0x1143f0 GetGsVParam. Matches TMB 0x223670 GetGsVParam.
    SHARED_ROUTINE(GetGsVParam, SHARED_SIG(0x4514596a711cf8eeull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x4d;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetGsHParam(): a leaf (no calls).
    // From DC 0x114400 SetGsHParam. Matches TMB 0x223680 SetGsHParam.
    SHARED_ROUTINE(SetGsHParam, SHARED_SIG(0x00cbca48ac76db91ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x4e;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetGsVParam(): a leaf (no calls).
    // From DC 0x114410 SetGsVParam. Matches TMB 0x223690 SetGsVParam.
    SHARED_ROUTINE(SetGsVParam, SHARED_SIG(0x52807253cd856a60ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x4f;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU080_CreateEventFlag(): a leaf (no calls).
    // From DC 0x114420 RFU080_CreateEventFlag. Matches TMB 0x2236a0 RFU080_CreateEventFlag.
    SHARED_ROUTINE(RFU080_CreateEventFlag, SHARED_SIG(0x1fe781685c86c21bull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x50;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU081_DeleteEventFlag(): a leaf (no calls).
    // From DC 0x114430 RFU081_DeleteEventFlag. Matches TMB 0x2236b0 RFU081_DeleteEventFlag.
    SHARED_ROUTINE(RFU081_DeleteEventFlag, SHARED_SIG(0x0034165a8df1f36aull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x51;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU082_SetEventFlag(): a leaf (no calls).
    // From DC 0x114440 RFU082_SetEventFlag. Matches TMB 0x2236c0 RFU082_SetEventFlag.
    SHARED_ROUTINE(RFU082_SetEventFlag, SHARED_SIG(0x05830f4a3047fa2dull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x52;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU083_iSetEventFlag(): a leaf (no calls).
    // From DC 0x114450 RFU083_iSetEventFlag. Matches TMB 0x2236d0 RFU083_iSetEventFlag.
    SHARED_ROUTINE(RFU083_iSetEventFlag, SHARED_SIG(0x337aefa6f1de1d83ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffad);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU084_ClearEventFlag(): a leaf (no calls).
    // From DC 0x114460 RFU084_ClearEventFlag. Matches TMB 0x2236e0 RFU084_ClearEventFlag.
    SHARED_ROUTINE(RFU084_ClearEventFlag, SHARED_SIG(0x97d9c943d6531577ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x54;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU085_iClearEventFlag(): a leaf (no calls).
    // From DC 0x114470 RFU085_iClearEventFlag. Matches TMB 0x2236f0 RFU085_iClearEventFlag.
    SHARED_ROUTINE(RFU085_iClearEventFlag, SHARED_SIG(0xc67ec9154485b3adull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffab);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU086_WaitEvnetFlag(): a leaf (no calls).
    // From DC 0x114480 RFU086_WaitEvnetFlag. Matches TMB 0x223700 RFU086_WaitEvnetFlag; VP2S 0x140c58 RFU086_WaitEvnetFlag.
    SHARED_ROUTINE(RFU086_WaitEvnetFlag, SHARED_SIG(0xa58c511a6ad40899ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x56;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU087_PollEvnetFlag(): a leaf (no calls).
    // From DC 0x114490 RFU087_PollEvnetFlag. Matches TMB 0x223710 RFU087_PollEvnetFlag.
    SHARED_ROUTINE(RFU087_PollEvnetFlag, SHARED_SIG(0xeedf7948adc3d628ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x57;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU088_iPollEvnetFlag(): a leaf (no calls).
    // From DC 0x1144a0 RFU088_iPollEvnetFlag. Matches TMB 0x223720 RFU088_iPollEvnetFlag.
    SHARED_ROUTINE(RFU088_iPollEvnetFlag, SHARED_SIG(0x1b4b48b610dddc5eull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa8);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU089_ReferEventFlagStatus(): a leaf (no calls).
    // From DC 0x1144b0 RFU089_ReferEventFlagStatus. Matches TMB 0x223730 RFU089_ReferEventFlagStatus.
    SHARED_ROUTINE(RFU089_ReferEventFlagStatus, SHARED_SIG(0x649659632c0bff52ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x59;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU090_iReferEventFlagStatus(): a leaf (no calls).
    // From DC 0x1144c0 RFU090_iReferEventFlagStatus. Matches TMB 0x223740 RFU090_iReferEventFlagStatus.
    SHARED_ROUTINE(RFU090_iReferEventFlagStatus, SHARED_SIG(0xf7f49fd3adfd15d8ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa6);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU091(): a leaf (no calls).
    // From DC 0x1144d0 RFU091. Matches TMB 0x223750 RFU091; VP2S 0x140b50 RFU091, 0x141608 RFU091, 0x141a28 RFU091.
    SHARED_ROUTINE(RFU091, SHARED_SIG(0x72acf141c1bcdea4ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x5b;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // EnableIntcHandler(): a leaf (no calls).
    // From DC 0x1144e0 EnableIntcHandler. Matches TMB 0x223760 EnableIntcHandler.
    SHARED_ROUTINE(EnableIntcHandler, SHARED_SIG(0xfab9c8ebd28a71bfull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x5c;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iEnableIntcHandler(): a leaf (no calls).
    // From DC 0x1144f0 iEnableIntcHandler. Matches TMB 0x223770 iEnableIntcHandler.
    SHARED_ROUTINE(iEnableIntcHandler, SHARED_SIG(0x6d799f6eb602b11aull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa4);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // DisableIntcHandler(): a leaf (no calls).
    // From DC 0x114500 DisableIntcHandler. Matches TMB 0x223780 DisableIntcHandler.
    SHARED_ROUTINE(DisableIntcHandler, SHARED_SIG(0xe30e5b3a3765cedeull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x5d;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iDisableIntcHandler(): a leaf (no calls).
    // From DC 0x114510 iDisableIntcHandler. Matches TMB 0x223790 iDisableIntcHandler.
    SHARED_ROUTINE(iDisableIntcHandler, SHARED_SIG(0x8fbb16b3f7a31695ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa3);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // EnableDmacHandler(): a leaf (no calls).
    // From DC 0x114520 EnableDmacHandler. Matches TMB 0x2237a0 EnableDmacHandler.
    SHARED_ROUTINE(EnableDmacHandler, SHARED_SIG(0xd06f8cd624e70501ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x5e;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iEnableDmacHandler(): a leaf (no calls).
    // From DC 0x114530 iEnableDmacHandler. Matches TMB 0x2237b0 iEnableDmacHandler.
    SHARED_ROUTINE(iEnableDmacHandler, SHARED_SIG(0x61cd0b3175589024ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa2);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // DisableDmacHandler(): a leaf (no calls).
    // From DC 0x114540 DisableDmacHandler. Matches TMB 0x2237c0 DisableDmacHandler.
    SHARED_ROUTINE(DisableDmacHandler, SHARED_SIG(0x19c2b50467d6d290ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x5f;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iDisableDmacHandler(): a leaf (no calls).
    // From DC 0x114550 iDisableDmacHandler. Matches TMB 0x2237d0 iDisableDmacHandler.
    SHARED_ROUTINE(iDisableDmacHandler, SHARED_SIG(0xe7cd34f44f2c3067ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffffa1);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // KSeg0(): a leaf (no calls).
    // From DC 0x114560 KSeg0. Matches TMB 0x2237e0 KSeg0.
    SHARED_ROUTINE(KSeg0, SHARED_SIG(0x64494649f0c6888bull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x60;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // GetCop0(): a leaf (no calls).
    // From DC 0x114590 GetCop0. Matches TMB 0x223810 GetCop0.
    SHARED_ROUTINE(GetCop0, SHARED_SIG(0x9cee7a2158272b2cull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x63;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // CpuConfig(): a leaf (no calls).
    // From DC 0x1145b0 CpuConfig. Matches TMB 0x223830 CpuConfig.
    SHARED_ROUTINE(CpuConfig, SHARED_SIG(0xc0a5d51b2b0b3cc9ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x66;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iGetCop0(): a leaf (no calls).
    // From DC 0x1145c0 iGetCop0. Matches TMB 0x223840 iGetCop0.
    SHARED_ROUTINE(iGetCop0, SHARED_SIG(0x3b7487f35d42642full, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffff99);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // iCpuConfig(): a leaf (no calls).
    // From DC 0x1145e0 iCpuConfig. Matches TMB 0x223860 iCpuConfig.
    SHARED_ROUTINE(iCpuConfig, SHARED_SIG(0x5107344c288c7308ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffff96);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetCPUTimerHandler(): a leaf (no calls).
    // From DC 0x114600 SetCPUTimerHandler. Matches TMB 0x223880 SetCPUTimerHandler.
    SHARED_ROUTINE(SetCPUTimerHandler, SHARED_SIG(0x0d71cd0fb4a2e4afull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x6c;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetCPUTimer(): a leaf (no calls).
    // From DC 0x114610 SetCPUTimer. Matches TMB 0x223890 SetCPUTimer.
    SHARED_ROUTINE(SetCPUTimer, SHARED_SIG(0x20639e296017afceull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x6d;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // SetPgifHandler(): a leaf (no calls).
    // From DC 0x114680 SetPgifHandler. Matches TMB 0x223900 SetPgifHandler.
    SHARED_ROUTINE(SetPgifHandler, SHARED_SIG(0xa7534cbc3b3ba18dull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x72;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // RFU116(): a leaf (no calls).
    // From DC 0x1146a0 RFU116. Matches TMB 0x223920 RFU116; VP2S 0x140b60 RFU116_SetSyscall, 0x141548 RFU116_SetSyscall, 0x1415b0 RFU116_SetSyscall.
    SHARED_ROUTINE(RFU116, SHARED_SIG(0x39aa06b5e146bcd7ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x74;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // print(): a leaf (no calls).
    // From DC 0x1146b0 print. Matches TMB 0x223930 print.
    SHARED_ROUTINE(print, SHARED_SIG(0x82991edc23069e36ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x75;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // isceSifDmaStat(): a leaf (no calls).
    // From DC 0x1146d0 isceSifDmaStat. Matches TMB 0x223950 isceSifDmaStat.
    SHARED_ROUTINE(isceSifDmaStat, SHARED_SIG(0x24977d6a96365b9cull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffff8a);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // ExecOSD(): a leaf (no calls).
    // From DC 0x114740 ExecOSD. Matches TMB 0x2239c0 ExecOSD; VP2S 0x137600 _ExecOSD.
    SHARED_ROUTINE(ExecOSD, SHARED_SIG(0x5ebf35ba6cf51804ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x7b;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // PSMode(): a leaf (no calls).
    // From DC 0x114760 PSMode. Matches TMB 0x2239e0 PSMode.
    SHARED_ROUTINE(PSMode, SHARED_SIG(0xbe5d9ff9266085beull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x7d;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // MachineType(): a leaf (no calls).
    // From DC 0x114770 MachineType. Matches TMB 0x2239f0 MachineType.
    SHARED_ROUTINE(MachineType, SHARED_SIG(0xabbed19513e1bbe1ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x7e;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // sceCdDelayThread(): it calls CreateSema, SetAlarm, WaitSema, DeleteSema.
    // From DC 0x1095a0 sceCdDelayThread. Matches TMB 0x2107c0 sceCdDelayThread.
    SHARED_ROUTINE(sceCdDelayThread, SHARED_SIG(0x9e458043f7c87a57ull, 0x68), calls, v0, "ccgcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x44: goto L_0044;
        case 0x4c: goto L_004c;
        case 0x54: goto L_0054;
        default: break;
        }
        call.open(0x50, saves);
        r[2].ud[0] = 1;
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] & 0xffff;
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        word(call, call.sp() + 0x4) = r[2].uw[0];
        word(call, call.sp() + 0x8) = 0;
        word(call, call.sp() + 0x14) = 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // CreateSema
            return;
    L_002c:
        r[16].ud[0] = r[2].ud[0] + 0;
        r[5].ud[0] = sx(call.hi(2));
        r[6].ud[0] = r[16].ud[0] + 0;
        r[4].ud[0] = r[17].ud[0] + 0;
        r[5].ud[0] = sx(call.ref(2));
        if (call.callGuest(8, call.callee(1), call.at(0x44))) // SetAlarm
            return;
    L_0044:
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x4c))) // WaitSema
            return;
    L_004c:
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x54))) // DeleteSema
            return;
    L_0054:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(sceCdDelayThread, 0x2c, 0x44, 0x4c, 0x54);

    // sceCdIntToPos(): a leaf (no calls).
    // From DC 0x109a38 sceCdIntToPos. Matches TMB 0x210c58 sceCdIntToPos.
    SHARED_ROUTINE(sceCdIntToPos, SHARED_SIG(0x3084f38b019dc0a1ull, 0xc8), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = 0x4b;
        r[4].ud[0] = sx(r[4].uw[0] + 0x96);
        bozo::div(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[2].uw[0]);
        r[10].ud[0] = 0x3c;
        r[7].ud[0] = 0xa;
        r[29].ud[0] = sx(call.sp() + 0xffffffc0);
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        r[3].ud[0] = 0xa;
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[13].ud[0] = 0x4b;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[14].ud[0] = 0xa;
        dword(call, call.sp()) = r[16].ud[0];
        r[15].ud[0] = 0x3c;
        if (r[2].ud[0] == 0)
        {
            call.ctx->pc = call.at(0x3c);
            bozo_break(call.ram, call.ctx, call.rt, 0x7);
            goto L_0040;
        }
    L_0040:
        r[16].ud[0] = 0xa;
        r[17].ud[0] = 0x3c;
        r[18].ud[0] = 0xa;
        r[19].ud[0] = 0xa;
        r[2].ud[0] = r[5].ud[0] + 0;
        r[12].ud[0] = call.ctx->hi;
        r[4].ud[0] = call.ctx->lo;
        bozo::div(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[10].uw[0]);
        r[4].ud[0] = call.ctx->lo;
        r[6].ud[0] = call.ctx->hi;
        bozo::div(call.ctx->hi, call.ctx->lo, r[12].uw[0], r[7].uw[0]);
        r[9].ud[0] = call.ctx->hi;
        r[3].ud[0] = call.ctx->lo;
        r[3].ud[0] = sx(r[3].uw[0] << 4);
        r[3].ud[0] = sx(r[3].uw[0] + r[9].uw[0]);
        bozo::div(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[7].uw[0]);
        byte(call, r[5].uw[0] + 0x2) = static_cast<uint8_t>(r[3].uw[0]);
        r[11].ud[0] = call.ctx->hi;
        r[8].ud[0] = call.ctx->lo;
        r[8].ud[0] = sx(r[8].uw[0] << 4);
        r[8].ud[0] = sx(r[8].uw[0] + r[11].uw[0]);
        bozo::div(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[7].uw[0]);
        byte(call, r[5].uw[0] + 0x1) = static_cast<uint8_t>(r[8].uw[0]);
        r[19].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[4].ud[0] = call.ctx->lo;
        r[12].ud[0] = call.ctx->hi;
        r[4].ud[0] = sx(r[4].uw[0] << 4);
        r[4].ud[0] = sx(r[4].uw[0] + r[12].uw[0]);
        byte(call, r[5].uw[0]) = static_cast<uint8_t>(r[4].uw[0]);
        r[29].ud[0] = sx(call.sp() + 0x40);
        return;
    }

    // sceCdPosToInt(): a leaf (no calls).
    // From DC 0x109b00 sceCdPosToInt. Matches TMB 0x210d20 sceCdPosToInt.
    SHARED_ROUTINE(sceCdPosToInt, SHARED_SIG(0x52c97e988ff086eeull, 0x60), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[7].ud[0] = byte(call, r[4].uw[0]);
        r[9].ud[0] = 0xa;
        r[8].ud[0] = byte(call, r[4].uw[0] + 0x1);
        r[10].ud[0] = 0x3c;
        r[2].ud[0] = sx(r[7].uw[0] >> 4);
        r[5].ud[0] = byte(call, r[4].uw[0] + 0x2);
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[9].uw[0]);
        r[6].ud[0] = sx(r[8].uw[0] >> 4);
        r[7].ud[0] = r[7].ud[0] & 0xf;
        r[6].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[9].uw[0]);
        r[8].ud[0] = r[8].ud[0] & 0xf;
        r[3].ud[0] = sx(r[5].uw[0] >> 4);
        r[11].ud[0] = 0x4b;
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[9].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        r[5].ud[0] = r[5].ud[0] & 0xf;
        r[2].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[2].uw[0], r[10].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[8].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[11].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] - 0x96);
        return;
    }

    // sceCdReadChain(): it calls sceCdNcmdDiskReady, ncmd_prechk, printf, sceSifWriteBackDCache, sceSifCallRpc,
    // SignalSema.
    // From DC 0x10a1d0 sceCdReadChain.
    SHARED_ROUTINE(sceCdReadChain, SHARED_SIG(0xaf82224475a70a7full, 0x2f0), calls, v0, "ccgcgggghhggggggcgggcgcgcgcgcggggggcgggcgcgcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x4c: goto L_004c;
        case 0x6c: goto L_006c;
        case 0x88: goto L_0088;
        case 0x188: goto L_0188;
        case 0x1d8: goto L_01d8;
        case 0x1ec: goto L_01ec;
        case 0x1a8: goto L_01a8;
        case 0x20c: goto L_020c;
        case 0x218: goto L_0218;
        case 0x22c: goto L_022c;
        case 0x274: goto L_0274;
        case 0x298: goto L_0298;
        case 0x2b0: goto L_02b0;
        case 0x2bc: goto L_02bc;
        default: break;
        }
        call.open(0xb0, saves);
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0xa0) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x90) = r[30].ud[0];
        dword(call, call.sp() + 0x80) = r[23].ud[0];
        dword(call, call.sp() + 0x70) = r[22].ud[0];
        dword(call, call.sp() + 0x60) = r[21].ud[0];
        dword(call, call.sp() + 0x50) = r[20].ud[0];
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x38))) // sceCdNcmdDiskReady
            return;
    L_0038:
        r[3].ud[0] = 6;
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_02c0;
        }
        r[4].ud[0] = 3;
        if (call.callGuest(8, call.callee(1), call.at(0x4c))) // ncmd_prechk
            return;
    L_004c:
        {
            const bool c = r[2].ud[0] == 0;
            r[30].ud[0] = sx(call.hi(2));
            if (c)
                goto L_0298;
        }
        r[2].ud[0] = sx(word(call, call.ref(2)));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[21].ud[0] = r[30].ud[0] + 0;
            if (c)
                goto L_006c;
        }
        r[4].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(call.ref(4));
        if (call.callGuest(8, call.callee(3), call.at(0x6c))) // printf
            return;
    L_006c:
        r[2].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(word(call, r[16].uw[0]));
        r[2].ud[0] = r[2].ud[0] | call.lo(5);
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[17].ud[0] = 0 + 0;
            if (c)
                goto L_00c4;
        }
        r[22].ud[0] = sx(call.ref(8));
        r[23].ud[0] = sx(call.ref(9));
    L_0088:
        r[2].ud[0] = sx(r[17].uw[0] << 2);
        r[3].ud[0] = sx(r[22].uw[0] + call.lo(6));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x1);
        word(call, r[2].uw[0]) = r[4].uw[0];
        r[2].ud[0] = sd(r[17].ud[0]) < 192 ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[16].ud[0] = sx(r[16].uw[0] + 0x4);
            if (c)
                goto L_00cc;
        }
        r[3].ud[0] = sx(word(call, r[16].uw[0]));
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | call.lo(7);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[4].ud[0] = r[3].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x88)))
                    return;
                goto L_0088;
            }
        }
        r[2].ud[0] = 3;
        goto L_00d0;
    L_00c4:
        r[22].ud[0] = sx(call.ref(8));
        r[23].ud[0] = sx(call.ref(8));
    L_00cc:
        r[2].ud[0] = 3;
    L_00d0:
        r[5].ud[0] = sx(r[22].uw[0] + call.lo(10));
        bozo::div(call.ctx->hi, call.ctx->lo, r[17].uw[0], r[2].uw[0]);
        if (r[2].ud[0] == 0)
        {
            call.ctx->pc = call.at(0xdc);
            bozo_break(call.ram, call.ctx, call.rt, 0x7);
            goto L_00e0;
        }
    L_00e0:
        r[6].ud[0] = sx(call.hi(12));
        r[7].ud[0] = sx(r[23].uw[0] + call.lo(11));
        r[6].ud[0] = r[6].ud[0] | call.lo(12);
        r[8].ud[0] = 1;
        r[3].ud[0] = call.ctx->lo;
        r[2].ud[0] = sx(r[3].uw[0] << 1);
        r[19].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(r[19].uw[0] << 2);
        r[3].ud[0] = sx(r[19].uw[0] + 0x1);
        r[4].ud[0] = sx(r[4].uw[0] + r[5].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] << 2);
        r[2].ud[0] = sx(r[19].uw[0] + 0x2);
        word(call, r[4].uw[0]) = r[6].uw[0];
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        word(call, r[3].uw[0]) = r[6].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        word(call, r[2].uw[0]) = r[6].uw[0];
        r[3].ud[0] = byte(call, r[18].uw[0]);
        byte(call, r[5].uw[0] + 0x30c) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = byte(call, r[18].uw[0] + 0x1);
        byte(call, r[5].uw[0] + 0x30d) = static_cast<uint8_t>(r[2].uw[0]);
        r[3].ud[0] = byte(call, r[18].uw[0] + 0x2);
        word(call, r[5].uw[0] + 0x310) = r[7].uw[0];
        byte(call, r[5].uw[0] + 0x30e) = static_cast<uint8_t>(r[3].uw[0]);
        r[3].ud[0] = byte(call, r[18].uw[0] + 0x2);
        {
            const bool c = r[3].ud[0] == r[8].ud[0];
            r[2].ud[0] = sd(r[3].ud[0]) < 2 ? 1 : 0;
            if (c)
                goto L_016c;
        }
        {
            const bool c = r[2].ud[0] != 0;
            r[18].ud[0] = 0x800;
            if (c)
                goto L_0170;
        }
        r[2].ud[0] = 2;
        if (r[3].ud[0] == r[2].ud[0])
        {
            r[18].ud[0] = 0x924;
            goto L_0170;
        }
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(13)));
        goto L_0174;
    L_016c:
        r[18].ud[0] = 0x918;
    L_0170:
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(14)));
    L_0174:
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            word(call, r[23].uw[0] + call.lo(15)) = 0;
            if (c)
                goto L_0188;
        }
        r[4].ud[0] = sx(call.hi(17));
        r[4].ud[0] = sx(call.ref(17));
        if (call.callGuest(8, call.callee(16), call.at(0x188))) // printf
            return;
    L_0188:
        r[17].ud[0] = 1;
        r[2].ud[0] = sd(r[17].ud[0]) < sd(r[19].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(8));
            if (c)
                goto L_01fc;
        }
        r[20].ud[0] = sx(call.hi(21));
        r[2].ud[0] = sx(call.ref(18));
        r[16].ud[0] = (call.ref(6) + 0x8);
    L_01a8:
        r[5].ud[0] = sx(word(call, r[16].uw[0]));
        r[2].ud[0] = r[5].ud[0] & 0x1;
        if (r[2].ud[0] != 0)
        {
            r[17].ud[0] = sx(r[17].uw[0] + 0x3);
            goto L_01f0;
        }
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(19)));
        if (sd(r[2].ud[0]) <= 0)
        {
            r[5].ud[0] = sx(word(call, r[16].uw[0] - 0x4));
            goto L_01dc;
        }
        r[6].ud[0] = sx(word(call, r[16].uw[0] - 0x4));
        bozo::mult(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[18].uw[0]);
        r[6].ud[0] = call.ctx->lo;
        r[4].ud[0] = sx(r[20].uw[0] + call.lo(21));
        if (call.callGuest(8, call.callee(20), call.at(0x1d8))) // printf
            return;
    L_01d8:
        r[5].ud[0] = sx(word(call, r[16].uw[0] - 0x4));
    L_01dc:
        bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[18].uw[0]);
        r[5].ud[0] = call.ctx->lo;
        r[4].ud[0] = sx(word(call, r[16].uw[0]));
        if (call.callGuest(8, call.callee(22), call.at(0x1ec))) // sceSifWriteBackDCache
            return;
    L_01ec:
        r[17].ud[0] = sx(r[17].uw[0] + 0x3);
    L_01f0:
        r[2].ud[0] = sd(r[17].ud[0]) < sd(r[19].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[16].ud[0] = sx(r[16].uw[0] + 0xc);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1a8)))
                    return;
                goto L_01a8;
            }
        }
    L_01fc:
        r[16].ud[0] = sx(r[22].uw[0] + call.lo(23));
        r[5].ud[0] = 0x18;
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(24), call.at(0x20c))) // sceSifWriteBackDCache
            return;
    L_020c:
        r[4].ud[0] = sx(r[23].uw[0] + call.lo(25));
        r[5].ud[0] = 4;
        if (call.callGuest(8, call.callee(26), call.at(0x218))) // sceSifWriteBackDCache
            return;
    L_0218:
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(27)));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(29));
            if (c)
                goto L_022c;
        }
        r[4].ud[0] = sx(call.ref(29));
        if (call.callGuest(8, call.callee(28), call.at(0x22c))) // printf
            return;
    L_022c:
        r[2].ud[0] = 1;
        r[4].ud[0] = sx(call.hi(13));
        word(call, call.ref(30)) = r[2].uw[0];
        r[3].ud[0] = sx(call.ref(31));
        r[5].ud[0] = sx(call.ref(8));
        r[7].ud[0] = r[16].ud[0] + 0;
        r[4].ud[0] = sx(call.ref(32));
        r[6].ud[0] = 1;
        r[5].ud[0] = sx(call.hi(14));
        r[8].ud[0] = 0x314;
        word(call, call.ref(33)) = r[2].uw[0];
        r[9].ud[0] = 0 + 0;
        r[2].ud[0] = sx(call.hi(34));
        word(call, call.sp()) = r[3].uw[0];
        r[11].ud[0] = sx(call.ref(34));
        r[5].ud[0] = 0xf;
        r[10].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(35), call.at(0x274))) // sceSifCallRpc
            return;
    L_0274:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[30].uw[0] + call.lo(36)));
            goto L_02a0;
        }
        r[4].ud[0] = sx(call.hi(19));
        r[5].ud[0] = sx(call.hi(27));
        word(call, call.ref(37)) = 0;
        r[2].ud[0] = sx(call.hi(30));
        word(call, call.ref(38)) = 0;
        r[4].ud[0] = sx(word(call, call.ref(40)));
        if (call.callGuest(8, call.callee(39), call.at(0x298))) // SignalSema
            return;
    L_0298:
        r[2].ud[0] = 0 + 0;
        goto L_02c0;
    L_02a0:
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(42));
            if (c)
                goto L_02b0;
        }
        r[4].ud[0] = sx(call.ref(42));
        if (call.callGuest(8, call.callee(41), call.at(0x2b0))) // printf
            return;
    L_02b0:
        r[5].ud[0] = sx(call.hi(31));
        r[4].ud[0] = sx(word(call, call.ref(44)));
        if (call.callGuest(8, call.callee(43), call.at(0x2bc))) // SignalSema
            return;
    L_02bc:
        r[2].ud[0] = 1;
    L_02c0:
        r[31].ud[0] = dword(call, call.sp() + 0xa0);
        r[30].ud[0] = dword(call, call.sp() + 0x90);
        r[23].ud[0] = dword(call, call.sp() + 0x80);
        r[22].ud[0] = dword(call, call.sp() + 0x70);
        r[21].ud[0] = dword(call, call.sp() + 0x60);
        r[20].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0xb0, saves);
    }
    SHARED_RESUMES(sceCdReadChain, 0x38, 0x4c, 0x6c, 0x88, 0x188, 0x1d8, 0x1ec, 0x1a8, 0x20c, 0x218, 0x22c, 0x274,
                   0x298, 0x2b0, 0x2bc);

    // sceCdGetToc(): it calls ncmd_prechk, sceSifWriteBackDCache, sceSifCallRpc, SignalSema.
    // From DC 0x10a7d8 sceCdGetToc. Matches TMB 0x2119e0 sceCdGetToc.
    SHARED_ROUTINE(sceCdGetToc, SHARED_SIG(0x3420d2f72dfa830full, 0x290), calls, v0, "cgggcgcggcgcggghhhhhcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x5c: goto L_005c;
        case 0x6c: goto L_006c;
        case 0xa4: goto L_00a4;
        case 0xbc: goto L_00bc;
        case 0xf0: goto L_00f0;
        case 0x150: goto L_0150;
        case 0x1ac: goto L_01ac;
        case 0x20c: goto L_020c;
        case 0x268: goto L_0268;
        default: break;
        }
        call.open(0x80, saves);
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        r[19].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[31].ud[0];
        dword(call, call.sp() + 0x60) = r[21].ud[0];
        r[4].ud[0] = 8;
        dword(call, call.sp() + 0x50) = r[20].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // ncmd_prechk
            return;
    L_002c:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_003c;
        }
        r[2].ud[0] = 0 + 0;
        goto L_026c;
    L_003c:
        r[3].ud[0] = sx(call.hi(2));
        r[18].ud[0] = sx(r[2].uw[0] + call.lo(1));
        r[16].ud[0] = sx(call.ref(2));
        word(call, call.ref(3)) = r[18].uw[0];
        r[4].ud[0] = r[18].ud[0] + 0;
        r[5].ud[0] = 0x810;
        r[21].ud[0] = sx(call.hi(3));
        if (call.callGuest(8, call.callee(4), call.at(0x5c))) // sceSifWriteBackDCache
            return;
    L_005c:
        r[20].ud[0] = sx(r[21].uw[0] + call.lo(5));
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = 0xc;
        if (call.callGuest(8, call.callee(6), call.at(0x6c))) // sceSifWriteBackDCache
            return;
    L_006c:
        r[17].ud[0] = sx(call.ref(16));
        r[2].ud[0] = 3;
        r[4].ud[0] = sx(call.hi(5));
        word(call, call.ref(7)) = r[2].uw[0];
        r[4].ud[0] = sx(call.ref(8));
        r[7].ud[0] = r[16].ud[0] + 0;
        word(call, call.sp()) = 0;
        r[5].ud[0] = 4;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 0xc;
        r[9].ud[0] = r[20].ud[0] + 0;
        r[10].ud[0] = 8;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(9), call.at(0xa4))) // sceSifCallRpc
            return;
    L_00a4:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[20].uw[0] + 0x4));
            goto L_00c4;
        }
        word(call, r[17].uw[0] + call.lo(10)) = 0;
        r[2].ud[0] = sx(call.ref(18));
        r[4].ud[0] = sx(word(call, call.ref(12)));
        if (call.callGuest(8, call.callee(11), call.at(0xbc))) // SignalSema
            return;
    L_00bc:
        r[2].ud[0] = 0 + 0;
        goto L_026c;
    L_00c4:
        word(call, r[17].uw[0] + call.lo(13)) = 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[16].ud[0] = sx(word(call, r[21].uw[0] + call.lo(14)));
            if (c)
                goto L_018c;
        }
        r[3].ud[0] = sx(call.ref(15));
        r[5].ud[0] = r[19].ud[0] + 0;
        r[4].ud[0] = r[18].ud[0] | r[3].ud[0];
        r[2].ud[0] = r[4].ud[0] | r[5].ud[0];
        r[2].ud[0] = r[2].ud[0] & 0x7;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(r[4].uw[0] + 0x400);
            if (c)
                goto L_014c;
        }
        r[3].ud[0] = sx(call.ref(19));
    L_00f0:
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x7), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[4].uw[0], r[6].ud[0]);
        r[7].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0xf), r[7].ud[0]);
        r[7].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x8), r[7].ud[0]);
        r[8].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x17), r[8].ud[0]);
        r[8].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x10), r[8].ud[0]);
        r[9].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x1f), r[9].ud[0]);
        r[9].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x18), r[9].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x7), r[6].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[5].uw[0], r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0xf), r[7].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x8), r[7].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x17), r[8].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x10), r[8].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x1f), r[9].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x18), r[9].ud[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20);
        if (r[4].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0xf0)))
                return;
            goto L_00f0;
        }
        goto L_0260;
    L_014c:
        r[3].ud[0] = sx(call.ref(16));
    L_0150:
        r[6].ud[0] = dword(call, r[4].uw[0]);
        r[7].ud[0] = dword(call, r[4].uw[0] + 0x8);
        r[8].ud[0] = dword(call, r[4].uw[0] + 0x10);
        r[9].ud[0] = dword(call, r[4].uw[0] + 0x18);
        dword(call, r[5].uw[0]) = r[6].ud[0];
        dword(call, r[5].uw[0] + 0x8) = r[7].ud[0];
        dword(call, r[5].uw[0] + 0x10) = r[8].ud[0];
        dword(call, r[5].uw[0] + 0x18) = r[9].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20);
        if (r[4].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x150)))
                return;
            goto L_0150;
        }
        goto L_0260;
    L_018c:
        r[3].ud[0] = sx(call.ref(17));
        r[5].ud[0] = r[19].ud[0] + 0;
        r[4].ud[0] = r[18].ud[0] | r[3].ud[0];
        r[2].ud[0] = r[4].ud[0] | r[5].ud[0];
        r[2].ud[0] = r[2].ud[0] & 0x7;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(r[4].uw[0] + 0x800);
            if (c)
                goto L_0208;
        }
        r[3].ud[0] = sx(call.ref(16));
    L_01ac:
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x7), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[4].uw[0], r[6].ud[0]);
        r[7].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0xf), r[7].ud[0]);
        r[7].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x8), r[7].ud[0]);
        r[8].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x17), r[8].ud[0]);
        r[8].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x10), r[8].ud[0]);
        r[9].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x1f), r[9].ud[0]);
        r[9].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x18), r[9].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x7), r[6].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[5].uw[0], r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0xf), r[7].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x8), r[7].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x17), r[8].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x10), r[8].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x1f), r[9].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x18), r[9].ud[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20);
        if (r[4].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x1ac)))
                return;
            goto L_01ac;
        }
        goto L_0240;
    L_0208:
        r[3].ud[0] = sx(call.ref(16));
    L_020c:
        r[6].ud[0] = dword(call, r[4].uw[0]);
        r[7].ud[0] = dword(call, r[4].uw[0] + 0x8);
        r[8].ud[0] = dword(call, r[4].uw[0] + 0x10);
        r[9].ud[0] = dword(call, r[4].uw[0] + 0x18);
        dword(call, r[5].uw[0]) = r[6].ud[0];
        dword(call, r[5].uw[0] + 0x8) = r[7].ud[0];
        dword(call, r[5].uw[0] + 0x10) = r[8].ud[0];
        dword(call, r[5].uw[0] + 0x18) = r[9].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20);
        if (r[4].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x20c)))
                return;
            goto L_020c;
        }
    L_0240:
        r[2].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x7), r[2].ud[0]);
        r[2].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[4].uw[0], r[2].ud[0]);
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0xf), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x8), r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x7), r[2].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[5].uw[0], r[2].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0xf), r[6].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[5].uw[0] + 0x8), r[6].ud[0]);
    L_0260:
        r[4].ud[0] = sx(word(call, r[3].uw[0] + call.lo(21)));
        if (call.callGuest(8, call.callee(20), call.at(0x268))) // SignalSema
            return;
    L_0268:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_026c:
        r[31].ud[0] = dword(call, call.sp() + 0x70);
        r[21].ud[0] = dword(call, call.sp() + 0x60);
        r[20].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x80, saves);
    }
    SHARED_RESUMES(sceCdGetToc, 0x2c, 0x5c, 0x6c, 0xa4, 0xbc, 0xf0, 0x150, 0x1ac, 0x20c, 0x268);

    // sceCdStandby(): it calls sceCdNcmdDiskReady, ncmd_prechk, sceSifCallRpc, SignalSema.
    // From DC 0x10ab50 sceCdStandby.
    SHARED_ROUTINE(sceCdStandby, SHARED_SIG(0xb82e027daa20c34full, 0xc0), calls, v0, "ccgggggcggcggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0xa8: goto L_00a8;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // sceCdNcmdDiskReady
            return;
    L_0014:
        r[3].ud[0] = 6;
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00ac;
        }
        r[4].ud[0] = 0xa;
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // ncmd_prechk
            return;
    L_0028:
        {
            const bool c = r[2].ud[0] == 0;
            r[16].ud[0] = sx(call.hi(2));
            if (c)
                goto L_0094;
        }
        r[2].ud[0] = 5;
        word(call, call.ref(2)) = r[2].uw[0];
        r[3].ud[0] = sx(call.ref(3));
        r[17].ud[0] = sx(call.hi(3));
        r[2].ud[0] = 1;
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        word(call, call.ref(4)) = r[2].uw[0];
        r[4].ud[0] = sx(call.ref(5));
        word(call, call.sp()) = r[3].uw[0];
        r[11].ud[0] = sx(call.ref(6));
        r[5].ud[0] = 6;
        r[6].ud[0] = 1;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = 0 + 0;
        r[10].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0x78))) // sceSifCallRpc
            return;
    L_0078:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(call.hi(4));
            goto L_009c;
        }
        word(call, r[16].uw[0] + call.lo(8)) = 0;
        r[2].ud[0] = sx(call.hi(8));
        word(call, r[17].uw[0] + call.lo(9)) = 0;
        r[4].ud[0] = sx(word(call, call.ref(11)));
        if (call.callGuest(8, call.callee(10), call.at(0x94))) // SignalSema
            return;
    L_0094:
        r[2].ud[0] = 0 + 0;
        goto L_00ac;
    L_009c:
        r[4].ud[0] = sx(word(call, r[2].uw[0] + call.lo(12)));
        if (call.callGuest(8, call.callee(13), call.at(0xa8))) // SignalSema
            return;
    L_00a8:
        r[2].ud[0] = 1;
    L_00ac:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceCdStandby, 0x14, 0x28, 0x78, 0x94, 0xa8);

    // sceCdStop(): it calls sceCdNcmdDiskReady, ncmd_prechk, sceSifCallRpc, SignalSema.
    // From DC 0x10ac10 sceCdStop.
    SHARED_ROUTINE(sceCdStop, SHARED_SIG(0x2bdea39a9db80cf4ull, 0xc4), calls, v0, "ccgggggcggcggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        case 0x2c: goto L_002c;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0xa8: goto L_00a8;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[17].ud[0] = 6;
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x1c))) // sceCdNcmdDiskReady
            return;
    L_001c:
        {
            const bool c = r[2].ud[0] == r[17].ud[0];
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00ac;
        }
        r[4].ud[0] = 0xb;
        if (call.callGuest(8, call.callee(1), call.at(0x2c))) // ncmd_prechk
            return;
    L_002c:
        {
            const bool c = r[2].ud[0] == 0;
            r[16].ud[0] = sx(call.hi(2));
            if (c)
                goto L_0094;
        }
        r[18].ud[0] = sx(call.hi(3));
        word(call, call.ref(2)) = r[17].uw[0];
        r[3].ud[0] = sx(call.ref(3));
        r[2].ud[0] = 1;
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        word(call, call.ref(4)) = r[2].uw[0];
        word(call, call.sp()) = r[3].uw[0];
        r[4].ud[0] = sx(call.ref(5));
        r[11].ud[0] = sx(call.ref(6));
        r[5].ud[0] = 7;
        r[6].ud[0] = 1;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = 0 + 0;
        r[10].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0x78))) // sceSifCallRpc
            return;
    L_0078:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(call.hi(4));
            goto L_009c;
        }
        word(call, r[16].uw[0] + call.lo(8)) = 0;
        r[2].ud[0] = sx(call.hi(8));
        word(call, r[18].uw[0] + call.lo(9)) = 0;
        r[4].ud[0] = sx(word(call, call.ref(11)));
        if (call.callGuest(8, call.callee(10), call.at(0x94))) // SignalSema
            return;
    L_0094:
        r[2].ud[0] = 0 + 0;
        goto L_00ac;
    L_009c:
        r[4].ud[0] = sx(word(call, r[2].uw[0] + call.lo(12)));
        if (call.callGuest(8, call.callee(13), call.at(0xa8))) // SignalSema
            return;
    L_00a8:
        r[2].ud[0] = 1;
    L_00ac:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(sceCdStop, 0x1c, 0x2c, 0x78, 0x94, 0xa8);

    // sceCdPause(): it calls sceCdNcmdDiskReady, ncmd_prechk, sceSifCallRpc, SignalSema.
    // From DC 0x10acd8 sceCdPause.
    SHARED_ROUTINE(sceCdPause, SHARED_SIG(0x250647f9fe025261ull, 0xc0), calls, v0, "ccgggggcggcggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0xa8: goto L_00a8;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // sceCdNcmdDiskReady
            return;
    L_0014:
        r[3].ud[0] = 6;
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00ac;
        }
        r[4].ud[0] = 0xc;
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // ncmd_prechk
            return;
    L_0028:
        {
            const bool c = r[2].ud[0] == 0;
            r[16].ud[0] = sx(call.hi(2));
            if (c)
                goto L_0094;
        }
        r[2].ud[0] = 7;
        word(call, call.ref(2)) = r[2].uw[0];
        r[3].ud[0] = sx(call.ref(3));
        r[17].ud[0] = sx(call.hi(3));
        r[2].ud[0] = 1;
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        word(call, call.ref(4)) = r[2].uw[0];
        r[4].ud[0] = sx(call.ref(5));
        word(call, call.sp()) = r[3].uw[0];
        r[11].ud[0] = sx(call.ref(6));
        r[5].ud[0] = 8;
        r[6].ud[0] = 1;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = 0 + 0;
        r[10].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0x78))) // sceSifCallRpc
            return;
    L_0078:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(call.hi(4));
            goto L_009c;
        }
        word(call, r[16].uw[0] + call.lo(8)) = 0;
        r[2].ud[0] = sx(call.hi(8));
        word(call, r[17].uw[0] + call.lo(9)) = 0;
        r[4].ud[0] = sx(word(call, call.ref(11)));
        if (call.callGuest(8, call.callee(10), call.at(0x94))) // SignalSema
            return;
    L_0094:
        r[2].ud[0] = 0 + 0;
        goto L_00ac;
    L_009c:
        r[4].ud[0] = sx(word(call, r[2].uw[0] + call.lo(12)));
        if (call.callGuest(8, call.callee(13), call.at(0xa8))) // SignalSema
            return;
    L_00a8:
        r[2].ud[0] = 1;
    L_00ac:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceCdPause, 0x14, 0x28, 0x78, 0x94, 0xa8);

    // _sceCdRI(): it calls scmd_prechk, sceSifCallRpc, SignalSema.
    // From DC 0x10b790 _sceCdRI. Matches TMB 0x212950 _sceCdRI.
    SHARED_ROUTINE(_sceCdRI, SHARED_SIG(0x6534c0f86753e216ull, 0xd8), calls, v0, "cggchcggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x64: goto L_0064;
        case 0x78: goto L_0078;
        case 0xbc: goto L_00bc;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[4].ud[0] = 4;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // scmd_prechk
            return;
    L_0024:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = 0 + 0;
        goto L_00c0;
    L_0034:
        r[4].ud[0] = sx(call.hi(2));
        r[16].ud[0] = sx(r[2].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.ref(2));
        word(call, call.sp()) = 0;
        r[5].ud[0] = 6;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = r[16].ud[0] + 0;
        r[10].ud[0] = 0x10;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x64))) // sceSifCallRpc
            return;
    L_0064:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[5].ud[0] = sx(call.ref(4));
            if (c)
                goto L_0080;
        }
        r[2].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(word(call, call.ref(6)));
        if (call.callGuest(8, call.callee(5), call.at(0x78))) // SignalSema
            return;
    L_0078:
        r[2].ud[0] = 0 + 0;
        goto L_00c0;
    L_0080:
        r[2].ud[0] = sx(r[16].uw[0] + 0x8);
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[3].ud[0] = sx(r[16].uw[0] + 0x4);
        r[4].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[2].uw[0] + 0x7), r[4].ud[0]);
        r[4].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[2].uw[0], r[4].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[17].uw[0] + 0x7), r[4].ud[0]);
        r[3].ud[0] = r[3].ud[0] | r[5].ud[0];
        bozo::sdr(call.ram, call.ctx, call.rt, r[17].uw[0], r[4].ud[0]);
        r[5].ud[0] = r[16].ud[0] | r[5].ud[0];
        r[2].ud[0] = sx(word(call, r[3].uw[0]));
        r[6].ud[0] = sx(call.hi(7));
        word(call, r[18].uw[0]) = r[2].uw[0];
        r[4].ud[0] = sx(word(call, call.ref(7)));
        r[16].ud[0] = sx(word(call, r[5].uw[0]));
        if (call.callGuest(8, call.callee(8), call.at(0xbc))) // SignalSema
            return;
    L_00bc:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_00c0:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(_sceCdRI, 0x24, 0x64, 0x78, 0xbc);

    // _sceCdRM(): it calls scmd_prechk, sceSifCallRpc, SignalSema.
    // From DC 0x10b868 _sceCdRM. Matches TMB 0x212a28 _sceCdRM.
    SHARED_ROUTINE(_sceCdRM, SHARED_SIG(0xdd0f462232799d7bull, 0xe8), calls, v0, "cggchcggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x64: goto L_0064;
        case 0x78: goto L_0078;
        case 0xcc: goto L_00cc;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[4].ud[0] = 5;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // scmd_prechk
            return;
    L_0024:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = 0 + 0;
        goto L_00d0;
    L_0034:
        r[4].ud[0] = sx(call.hi(2));
        r[16].ud[0] = sx(r[2].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.ref(2));
        word(call, call.sp()) = 0;
        r[5].ud[0] = 0x1a;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 0 + 0;
        r[8].ud[0] = 0 + 0;
        r[9].ud[0] = r[16].ud[0] + 0;
        r[10].ud[0] = 0x18;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x64))) // sceSifCallRpc
            return;
    L_0064:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[5].ud[0] = sx(call.ref(4));
            if (c)
                goto L_0080;
        }
        r[2].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(word(call, call.ref(6)));
        if (call.callGuest(8, call.callee(5), call.at(0x78))) // SignalSema
            return;
    L_0078:
        r[2].ud[0] = 0 + 0;
        goto L_00d0;
    L_0080:
        r[2].ud[0] = sx(r[16].uw[0] + 0x8);
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[3].ud[0] = sx(r[16].uw[0] + 0x4);
        r[4].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[2].uw[0] + 0x7), r[4].ud[0]);
        r[4].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[2].uw[0], r[4].ud[0]);
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[2].uw[0] + 0xf), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[2].uw[0] + 0x8), r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[17].uw[0] + 0x7), r[4].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[17].uw[0], r[4].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[17].uw[0] + 0xf), r[6].ud[0]);
        r[3].ud[0] = r[3].ud[0] | r[5].ud[0];
        bozo::sdr(call.ram, call.ctx, call.rt, (r[17].uw[0] + 0x8), r[6].ud[0]);
        r[5].ud[0] = r[16].ud[0] | r[5].ud[0];
        r[2].ud[0] = sx(word(call, r[3].uw[0]));
        r[6].ud[0] = sx(call.hi(7));
        word(call, r[18].uw[0]) = r[2].uw[0];
        r[4].ud[0] = sx(word(call, call.ref(7)));
        r[16].ud[0] = sx(word(call, r[5].uw[0]));
        if (call.callGuest(8, call.callee(8), call.at(0xcc))) // SignalSema
            return;
    L_00cc:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_00d0:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(_sceCdRM, 0x24, 0x64, 0x78, 0xcc);

    // sceCdChangeThreadPriority(): it calls scmd_prechk, sceSifWriteBackDCache, sceSifCallRpc, SignalSema.
    // From DC 0x10ba10 sceCdChangeThreadPriority. Matches TMB 0x212bd0 sceCdChangeThreadPriority.
    SHARED_ROUTINE(sceCdChangeThreadPriority, SHARED_SIG(0xbef652de4c928d5eull, 0xbc), calls, v0, "cggcggccghgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        case 0x40: goto L_0040;
        case 0x74: goto L_0074;
        case 0x88: goto L_0088;
        case 0xa4: goto L_00a4;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[4].ud[0] = 0x23;
        if (call.callGuest(8, call.callee(0), call.at(0x1c))) // scmd_prechk
            return;
    L_001c:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_002c;
        }
        r[2].ud[0] = sx(0xffffffff);
        goto L_00a8;
    L_002c:
        r[5].ud[0] = 4;
        r[16].ud[0] = sx(r[2].uw[0] + call.lo(1));
        word(call, r[2].uw[0] + call.lo(2)) = r[17].uw[0];
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x40))) // sceSifWriteBackDCache
            return;
    L_0040:
        r[2].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(call.hi(4));
        r[17].ud[0] = sx(call.ref(4));
        r[4].ud[0] = sx(call.ref(5));
        r[7].ud[0] = r[16].ud[0] + 0;
        word(call, call.sp()) = 0;
        r[5].ud[0] = 0x23;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 4;
        r[9].ud[0] = r[17].ud[0] + 0;
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(6), call.at(0x74))) // sceSifCallRpc
            return;
    L_0074:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[3].ud[0] = sx(call.hi(8));
            if (c)
                goto L_0090;
        }
        r[2].ud[0] = sx(call.hi(10));
        r[4].ud[0] = sx(word(call, call.ref(8)));
        if (call.callGuest(8, call.callee(7), call.at(0x88))) // SignalSema
            return;
    L_0088:
        r[2].ud[0] = sx(0xffffffff);
        goto L_00a8;
    L_0090:
        r[2].ud[0] = sx(call.ref(9));
        r[2].ud[0] = r[17].ud[0] | r[2].ud[0];
        r[4].ud[0] = sx(word(call, r[3].uw[0] + call.lo(10)));
        r[16].ud[0] = sx(word(call, r[2].uw[0]));
        if (call.callGuest(8, call.callee(11), call.at(0xa4))) // SignalSema
            return;
    L_00a4:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_00a8:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceCdChangeThreadPriority, 0x1c, 0x40, 0x74, 0x88, 0xa4);

    // sceCdApplyNCmd(): it calls WaitSema, sceCdSync, printf, sceSifInitRpc, sceSifBindRpc, memcpy,
    // sceSifWriteBackDCache, sceSifCallRpc and others.
    // From DC 0x10bbc8 sceCdApplyNCmd. Matches TMB 0x212d88 sceCdApplyNCmd.
    SHARED_ROUTINE(sceCdApplyNCmd, SHARED_SIG(0x4b5c8294bfdc3387ull, 0x200), calls, v0, "gcgcgcgcgggcghcghghghhggcgcgcgggcgcgcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x5c: goto L_005c;
        case 0x70: goto L_0070;
        case 0x7c: goto L_007c;
        case 0xa0: goto L_00a0;
        case 0xd4: goto L_00d4;
        case 0xf4: goto L_00f4;
        case 0x100: goto L_0100;
        case 0xc0: goto L_00c0;
        case 0x98: goto L_0098;
        case 0x158: goto L_0158;
        case 0x16c: goto L_016c;
        case 0x178: goto L_0178;
        case 0x1a4: goto L_01a4;
        case 0x180: goto L_0180;
        case 0x1c0: goto L_01c0;
        case 0x1cc: goto L_01cc;
        default: break;
        }
        call.open(0xb0, saves);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x90) = r[30].ud[0];
        r[30].ud[0] = r[4].ud[0] & 0xff;
        dword(call, call.sp() + 0x80) = r[23].ud[0];
        dword(call, call.sp() + 0x60) = r[21].ud[0];
        r[23].ud[0] = r[5].ud[0] + 0;
        r[4].ud[0] = sx(word(call, call.ref(0)));
        r[21].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0xa0) = r[31].ud[0];
        r[18].ud[0] = sx(call.hi(2));
        dword(call, call.sp() + 0x70) = r[22].ud[0];
        dword(call, call.sp() + 0x50) = r[20].ud[0];
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x48))) // WaitSema
            return;
    L_0048:
        r[3].ud[0] = sx(call.hi(4));
        r[2].ud[0] = 0xe;
        word(call, call.ref(2)) = r[2].uw[0];
        r[4].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x5c))) // sceCdSync
            return;
    L_005c:
        r[3].ud[0] = sx(word(call, r[18].uw[0] + call.lo(4)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(6));
            if (c)
                goto L_0070;
        }
        r[4].ud[0] = sx(call.ref(6));
        if (call.callGuest(8, call.callee(5), call.at(0x70))) // printf
            return;
    L_0070:
        r[4].ud[0] = 0 + 0;
        r[17].ud[0] = sx(call.hi(8));
        if (call.callGuest(8, call.callee(7), call.at(0x7c))) // sceSifInitRpc
            return;
    L_007c:
        r[2].ud[0] = sx(word(call, r[17].uw[0] + call.lo(8)));
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[20].ud[0] = sx(call.ref(20));
            if (c)
                goto L_0134;
        }
        r[19].ud[0] = sx(call.ref(21));
        r[22].ud[0] = sx(call.ref(20));
        goto L_00bc;
    L_0098:
        r[3].ud[0] = sx(0xffffffff);
    L_00a0:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0xa0)))
                return;
            goto L_00a0;
        }
    L_00bc:
        r[16].ud[0] = sx(r[20].uw[0] + call.lo(9));
    L_00c0:
        r[5].ud[0] = sx(call.hi(10));
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[5].ud[0] | call.lo(10);
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(11), call.at(0xd4))) // sceSifBindRpc
            return;
    L_00d4:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x24));
            goto L_0124;
        }
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(12)));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[2].ud[0] = sx(call.ref(13));
            if (c)
                goto L_00f8;
        }
        r[4].ud[0] = sx(call.hi(15));
        r[4].ud[0] = sx(call.ref(15));
        if (call.callGuest(8, call.callee(14), call.at(0xf4))) // printf
            return;
    L_00f4:
        r[2].ud[0] = sx(call.ref(16));
    L_00f8:
        r[3].ud[0] = sx(0xffffffff);
    L_0100:
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x100)))
                return;
            goto L_0100;
        }
        r[16].ud[0] = sx(r[20].uw[0] + call.lo(17));
        if (call.checkpoint(32, call.at(0xc0)))
            return;
        goto L_00c0;
    L_0124:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(18));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x98)))
                    return;
                goto L_0098;
            }
        }
        word(call, r[17].uw[0] + call.lo(19)) = 0;
        goto L_013c;
    L_0134:
        r[19].ud[0] = sx(call.ref(20));
        r[22].ud[0] = sx(call.ref(20));
    L_013c:
        r[16].ud[0] = sx(r[19].uw[0] + call.lo(22));
        half(call, r[19].uw[0] + call.lo(23)) = static_cast<uint16_t>(r[30].uw[0]);
        r[5].ud[0] = r[23].ud[0] + 0;
        r[6].ud[0] = r[21].ud[0] + 0;
        half(call, r[16].uw[0] + 0x2) = static_cast<uint16_t>(r[21].uw[0]);
        r[4].ud[0] = sx(r[16].uw[0] + 0x4);
        if (call.callGuest(8, call.callee(24), call.at(0x158))) // memcpy
            return;
    L_0158:
        r[3].ud[0] = sx(word(call, r[18].uw[0] + call.lo(25)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(27));
            if (c)
                goto L_016c;
        }
        r[4].ud[0] = sx(call.ref(27));
        if (call.callGuest(8, call.callee(26), call.at(0x16c))) // printf
            return;
    L_016c:
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = 0x84;
        if (call.callGuest(8, call.callee(28), call.at(0x178))) // sceSifWriteBackDCache
            return;
    L_0178:
        word(call, call.sp()) = 0;
    L_0180:
        r[4].ud[0] = sx(r[20].uw[0] + call.lo(29));
        r[5].ud[0] = 0xc;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = sx(r[19].uw[0] + call.lo(30));
        r[8].ud[0] = 0x84;
        r[9].ud[0] = sx(r[22].uw[0] + call.lo(31));
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(32), call.at(0x1a4))) // sceSifCallRpc
            return;
    L_01a4:
        if (sd(r[2].ud[0]) < 0)
        {
            word(call, call.sp()) = 0;
            if (call.checkpoint(32, call.at(0x180)))
                return;
            goto L_0180;
        }
        r[2].ud[0] = sx(word(call, r[18].uw[0] + call.lo(33)));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(35));
            if (c)
                goto L_01c0;
        }
        r[4].ud[0] = sx(call.ref(35));
        if (call.callGuest(8, call.callee(34), call.at(0x1c0))) // printf
            return;
    L_01c0:
        r[2].ud[0] = sx(call.hi(12));
        r[4].ud[0] = sx(word(call, call.ref(37)));
        if (call.callGuest(8, call.callee(36), call.at(0x1cc))) // SignalSema
            return;
    L_01cc:
        r[31].ud[0] = dword(call, call.sp() + 0xa0);
        r[2].ud[0] = 1;
        r[30].ud[0] = dword(call, call.sp() + 0x90);
        r[23].ud[0] = dword(call, call.sp() + 0x80);
        r[22].ud[0] = dword(call, call.sp() + 0x70);
        r[21].ud[0] = dword(call, call.sp() + 0x60);
        r[20].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0xb0, saves);
    }
    SHARED_RESUMES(sceCdApplyNCmd, 0x48, 0x5c, 0x70, 0x7c, 0xa0, 0xd4, 0xf4, 0x100, 0xc0, 0x98, 0x158, 0x16c, 0x178,
                   0x1a4, 0x180, 0x1c0, 0x1cc);

    // sceCdTrayReq(): it calls scmd_prechk, sceSifWriteBackDCache, sceSifCallRpc, SignalSema.
    // From DC 0x10bdc8 sceCdTrayReq. Matches TMB 0x212f88 sceCdTrayReq.
    SHARED_ROUTINE(sceCdTrayReq, SHARED_SIG(0x17ba0ab1fcfb0a02ull, 0xe4), calls, v0, "cggcggcgchhgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x48: goto L_0048;
        case 0x7c: goto L_007c;
        case 0x90: goto L_0090;
        case 0xc8: goto L_00c8;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[4].ud[0] = 0x1a;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // scmd_prechk
            return;
    L_0024:
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(call.hi(1));
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = sx(0xffffffff);
        goto L_00cc;
    L_0034:
        r[5].ud[0] = 4;
        r[16].ud[0] = sx(r[2].uw[0] + call.lo(1));
        word(call, r[2].uw[0] + call.lo(2)) = r[17].uw[0];
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x48))) // sceSifWriteBackDCache
            return;
    L_0048:
        r[2].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(call.hi(4));
        r[17].ud[0] = sx(call.ref(4));
        r[4].ud[0] = sx(call.ref(5));
        r[7].ud[0] = r[16].ud[0] + 0;
        word(call, call.sp()) = 0;
        r[5].ud[0] = 5;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 4;
        r[9].ud[0] = r[17].ud[0] + 0;
        r[10].ud[0] = 8;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(6), call.at(0x7c))) // sceSifCallRpc
            return;
    L_007c:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = sx(call.hi(7));
            if (c)
                goto L_0098;
        }
        r[4].ud[0] = sx(word(call, call.ref(7)));
        if (call.callGuest(8, call.callee(8), call.at(0x90))) // SignalSema
            return;
    L_0090:
        r[2].ud[0] = sx(0xffffffff);
        goto L_00cc;
    L_0098:
        {
            const bool c = r[18].ud[0] == 0;
            r[2].ud[0] = sx(r[17].uw[0] + 0x4);
            if (c)
                goto L_00b0;
        }
        r[3].ud[0] = sx(call.ref(9));
        r[2].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[4].ud[0] = sx(word(call, r[2].uw[0]));
        word(call, r[18].uw[0]) = r[4].uw[0];
    L_00b0:
        r[3].ud[0] = sx(call.hi(11));
        r[2].ud[0] = sx(call.ref(10));
        r[2].ud[0] = r[17].ud[0] | r[2].ud[0];
        r[4].ud[0] = sx(word(call, call.ref(11)));
        r[16].ud[0] = sx(word(call, r[2].uw[0]));
        if (call.callGuest(8, call.callee(12), call.at(0xc8))) // SignalSema
            return;
    L_00c8:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_00cc:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(sceCdTrayReq, 0x24, 0x48, 0x7c, 0x90, 0xc8);

    // sceCdStSeekF(): it calls sceCdStream.
    // From DC 0x10bf18 sceCdStSeekF. Matches TMB 0x2130d8 sceCdStSeekF.
    SHARED_ROUTINE(sceCdStSeekF, SHARED_SIG(0xa7e3a997d8d097b0ull, 0x2c), calls, v0, "gc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        default: break;
        }
        call.open(0x10, saves);
        r[8].ud[0] = sx(call.hi(0));
        dword(call, call.sp()) = r[31].ud[0];
        r[8].ud[0] = sx(call.ref(0));
        r[5].ud[0] = 0 + 0;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 9;
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // sceCdStream
            return;
    L_0020:
        r[31].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceCdStSeekF, 0x20);

    // sceCdStSeek(): it calls sceCdStream.
    // From DC 0x10bf48 sceCdStSeek. Matches TMB 0x213108 sceCdStSeek.
    SHARED_ROUTINE(sceCdStSeek, SHARED_SIG(0x15f57606de325cf5ull, 0x2c), calls, v0, "gc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        default: break;
        }
        call.open(0x10, saves);
        r[8].ud[0] = sx(call.hi(0));
        dword(call, call.sp()) = r[31].ud[0];
        r[8].ud[0] = sx(call.ref(0));
        r[5].ud[0] = 0 + 0;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 4;
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // sceCdStream
            return;
    L_0020:
        r[31].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceCdStSeek, 0x20);

    // sceCdStStat(): it calls printf, sceCdStream.
    // From DC 0x10c1c8 sceCdStStat. Matches TMB 0x213388 sceCdStStat.
    SHARED_ROUTINE(sceCdStStat, SHARED_SIG(0xb8899aa1203cc9ebull, 0x48), calls, v0, "gcggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x3c: goto L_003c;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(call.sp() + 0xfffffff0);
        r[3].ud[0] = sx(word(call, call.ref(0)));
        {
            const bool c = sd(r[3].ud[0]) <= 0;
            dword(call, call.sp()) = r[31].ud[0];
            if (c)
                goto L_0020;
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(call.ref(2));
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // printf
            return;
    L_0020:
        r[8].ud[0] = sx(call.hi(3));
        r[4].ud[0] = 0 + 0;
        r[8].ud[0] = sx(call.ref(3));
        r[5].ud[0] = 0 + 0;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 6;
        if (call.callGuest(8, call.callee(4), call.at(0x3c))) // sceCdStream
            return;
    L_003c:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        return;
    }
    SHARED_RESUMES(sceCdStStat, 0x20, 0x3c);

    // sceCdStream(): it calls ncmd_prechk, printf, sceSifWriteBackDCache, sceSifCallRpc, SignalSema.
    // From DC 0x10c210 sceCdStream. Matches TMB 0x2133d0 sceCdStream.
    SHARED_ROUTINE(sceCdStream, SHARED_SIG(0xd956ed8a44bf1d16ull, 0x160), calls, v0, "cgcgghggcgcggcgcgcghgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x68: goto L_0068;
        case 0xb0: goto L_00b0;
        case 0xbc: goto L_00bc;
        case 0xf0: goto L_00f0;
        case 0x104: goto L_0104;
        case 0x11c: goto L_011c;
        case 0x134: goto L_0134;
        default: break;
        }
        call.open(0x90, saves);
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x60) = r[21].ud[0];
        r[18].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[20].ud[0];
        r[21].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        r[20].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        r[19].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x80) = r[31].ud[0];
        r[17].ud[0] = r[8].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[22].ud[0];
        r[4].ud[0] = 0xf;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x40))) // ncmd_prechk
            return;
    L_0040:
        {
            const bool c = r[2].ud[0] != 0;
            r[22].ud[0] = sx(call.hi(1));
            if (c)
                goto L_0050;
        }
        r[2].ud[0] = 0 + 0;
        goto L_0138;
    L_0050:
        r[4].ud[0] = sx(word(call, r[22].uw[0] + call.lo(1)));
        {
            const bool c = sd(r[4].ud[0]) <= 0;
            r[2].ud[0] = sx(call.ref(5));
            if (c)
                goto L_0070;
        }
        r[4].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(call.ref(3));
        if (call.callGuest(8, call.callee(2), call.at(0x68))) // printf
            return;
    L_0068:
        r[4].ud[0] = sx(word(call, r[22].uw[0] + call.lo(4)));
        r[2].ud[0] = sx(call.ref(5));
    L_0070:
        r[16].ud[0] = sx(r[2].uw[0] + call.lo(6));
        word(call, r[2].uw[0] + call.lo(7)) = r[18].uw[0];
        word(call, r[16].uw[0] + 0x4) = r[19].uw[0];
        word(call, r[16].uw[0] + 0x8) = r[20].uw[0];
        {
            const bool c = r[17].ud[0] == 0;
            word(call, r[16].uw[0] + 0xc) = r[21].uw[0];
            if (c)
                goto L_00a0;
        }
        r[2].ud[0] = byte(call, r[17].uw[0]);
        byte(call, r[16].uw[0] + 0x10) = static_cast<uint8_t>(r[2].uw[0]);
        r[3].ud[0] = byte(call, r[17].uw[0] + 0x1);
        byte(call, r[16].uw[0] + 0x11) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = byte(call, r[17].uw[0] + 0x2);
        byte(call, r[16].uw[0] + 0x12) = static_cast<uint8_t>(r[2].uw[0]);
    L_00a0:
        {
            const bool c = sd(r[4].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(9));
            if (c)
                goto L_00b0;
        }
        r[4].ud[0] = sx(call.ref(9));
        if (call.callGuest(8, call.callee(8), call.at(0xb0))) // printf
            return;
    L_00b0:
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = 0x14;
        if (call.callGuest(8, call.callee(10), call.at(0xbc))) // sceSifWriteBackDCache
            return;
    L_00bc:
        r[2].ud[0] = sx(call.ref(5));
        r[4].ud[0] = sx(call.ref(5));
        r[17].ud[0] = sx(call.ref(11));
        r[4].ud[0] = sx(call.ref(12));
        r[7].ud[0] = r[16].ud[0] + 0;
        word(call, call.sp()) = 0;
        r[5].ud[0] = 9;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 0x14;
        r[9].ud[0] = r[17].ud[0] + 0;
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(13), call.at(0xf0))) // sceSifCallRpc
            return;
    L_00f0:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[22].uw[0] + call.lo(14)));
            goto L_010c;
        }
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(word(call, call.ref(16)));
        if (call.callGuest(8, call.callee(15), call.at(0x104))) // SignalSema
            return;
    L_0104:
        r[2].ud[0] = 0 + 0;
        goto L_0138;
    L_010c:
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[4].ud[0] = sx(call.hi(18));
            if (c)
                goto L_011c;
        }
        r[4].ud[0] = sx(call.ref(18));
        if (call.callGuest(8, call.callee(17), call.at(0x11c))) // printf
            return;
    L_011c:
        r[3].ud[0] = sx(call.hi(14));
        r[2].ud[0] = sx(call.ref(19));
        r[2].ud[0] = r[17].ud[0] | r[2].ud[0];
        r[4].ud[0] = sx(word(call, call.ref(20)));
        r[16].ud[0] = sx(word(call, r[2].uw[0]));
        if (call.callGuest(8, call.callee(21), call.at(0x134))) // SignalSema
            return;
    L_0134:
        r[2].ud[0] = r[16].ud[0] + 0;
    L_0138:
        r[31].ud[0] = dword(call, call.sp() + 0x80);
        r[22].ud[0] = dword(call, call.sp() + 0x70);
        r[21].ud[0] = dword(call, call.sp() + 0x60);
        r[20].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x90, saves);
    }
    SHARED_RESUMES(sceCdStream, 0x40, 0x68, 0xb0, 0xbc, 0xf0, 0x104, 0x11c, 0x134);

    // memclr(): a leaf (no calls).
    // From DC 0x10c370 memclr. Matches VP2S 0x1231e8 memclr.
    SHARED_ROUTINE(memclr, SHARED_SIG(0x592595bc3d7f693aull, 0x34), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        {
            const bool c = r[5].ud[0] == 0;
            r[2].ud[0] = sx(r[5].uw[0] - 0x1);
            if (c)
                goto L_002c;
        }
        r[3].ud[0] = sx(0xffffffff);
    L_0010:
        byte(call, r[4].uw[0]) = static_cast<uint8_t>(0);
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
    L_002c:
        return;
    }
    SHARED_RESUMES(memclr, 0x10);

    // sceDmaDebug(): a leaf (no calls).
    // From DC 0x10c4b0 sceDmaDebug. Matches TMB 0x218868 set_terminate__FPFv_v, 0x218878 set_unexpected__FPFv_v, 0x21aba8 set_new_handler__FPFv_v.
    SHARED_ROUTINE(sceDmaDebug, SHARED_SIG(0x72f0d84d64d2b395ull, 0x10), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(word(call, call.ref(0)));
        word(call, call.ref(1)) = r[4].uw[0];
        return;
    }

    // sceDmaSendM(): a leaf (no calls).
    // From DC 0x10cc48 sceDmaSendM. Matches TMB 0x144fb0 JunkyardUpdate__Fv, 0x144fc0 junkyardUnlockCar__Fv, 0x144fd0 junkyardCleanupOnShutdown__Fv.
    SHARED_ROUTINE(sceDmaSendM, SHARED_SIG(0xd47415ff9013ab69ull, 0xc), leaf, v0, "tg")
    {
        auto &r = call.ctx->r;
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(call.ref(1)); call.tailCallRef(0); return;
    }

    // sceDmaSyncN(): it calls printf.
    // From DC 0x10cdf0 sceDmaSyncN.
    SHARED_ROUTINE(sceDmaSyncN, SHARED_SIG(0x1eea7983544f75c8ull, 0x24), calls, v0, "cg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        call.open(0x10, saves);
        r[4].ud[0] = sx(call.hi(1));
        dword(call, call.sp()) = r[31].ud[0];
        r[4].ud[0] = sx(call.ref(1));
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // printf
            return;
    L_0014:
        r[31].ud[0] = dword(call, call.sp());
        r[2].ud[0] = 0 + 0;
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceDmaSyncN, 0x14);

    // sceDmaLastSyncTime (DC 0x10ce18): the same code as sceDmaSendM (one shared routine binds both).


    // sceDmaCallback (DC 0x10ce68): the same code as sceDmaSyncN (one shared routine binds both).


    // sceGsGetGParam (DC 0x1123c0): the same code as _localeconv_r (one shared routine binds both).


    // sceGszbufaddr(): it calls sceGsGetGParam.
    // From DC 0x112768 sceGszbufaddr. Matches TMB 0x204db8 sceGszbufaddr; VP2S 0x122220 sceGszbufaddr.
    SHARED_ROUTINE(sceGszbufaddr, SHARED_SIG(0xa623384f18b16ecaull, 0xc8), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        default: break;
        }
        call.open(0x40, saves);
        r[6].ud[0] = sx(r[6].uw[0] << 16);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = sx(r[4].uw[0] << 16);
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[16].ud[0] = sx(r[5].uw[0] << 16);
        r[16].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[16].uw[0]) >> 16));
        r[17].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[17].uw[0]) >> 16));
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[18].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[6].uw[0]) >> 16));
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // sceGsGetGParam
            return;
    L_0030:
        r[3].ud[0] = sx(r[16].uw[0] + 0x3f);
        r[5].ud[0] = r[2].ud[0] + 0;
        r[4].ud[0] = sx(0xffffffff);
        r[16].ud[0] = sx(r[16].uw[0] + 0x7e);
        r[2].ud[0] = sd(r[4].ud[0]) < sd(r[3].ud[0]) ? 1 : 0;
        r[17].ud[0] = r[17].ud[0] & 0x2;
        if (r[2].ud[0] != 0) r[16].ud[0] = r[3].ud[0];
        {
            const bool c = r[17].ud[0] == 0;
            r[16].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[16].uw[0]) >> 6));
            if (c)
                goto L_006c;
        }
        r[2].ud[0] = sx(r[18].uw[0] + 0x3f);
        r[3].ud[0] = sx(r[18].uw[0] + 0x7e);
        r[4].ud[0] = sd(r[4].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        if (r[4].ud[0] != 0) r[3].ud[0] = r[2].ud[0];
        r[6].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 6));
        goto L_0080;
    L_006c:
        r[2].ud[0] = sx(r[18].uw[0] + 0x1f);
        r[3].ud[0] = sx(r[18].uw[0] + 0x3e);
        r[4].ud[0] = sd(r[4].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        if (r[4].ud[0] != 0) r[3].ud[0] = r[2].ud[0];
        r[6].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 5));
    L_0080:
        r[2].ud[0] = dword(call, r[5].uw[0]);
        r[3].ud[0] = 0xffff;
        r[3].ud[0] = r[3].ud[0] << 32;
        r[3].ud[0] = r[3].ud[0] | 0xffff;
        r[4].ud[0] = 1;
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[6].uw[0]);
            if (c)
                goto L_00a8;
        }
        r[2].ud[0] = sx(r[2].uw[0] << 16);
        goto L_00ac;
    L_00a8:
        r[2].ud[0] = sx(r[2].uw[0] << 17);
    L_00ac:
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[2].uw[0]) >> 16));
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceGszbufaddr, 0x30);

    // sceGsSwapDBuff(): it calls sceGsPutDispEnv, sceGsPutDrawEnv.
    // From DC 0x112ea0 sceGsSwapDBuff.
    SHARED_ROUTINE(sceGsSwapDBuff, SHARED_SIG(0x134f5901e18e9709ull, 0x5c), calls, v0, "ccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x38: goto L_0038;
        case 0x48: goto L_0048;
        default: break;
        }
        call.open(0x30, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp()) = r[16].ud[0];
        r[16].ud[0] = r[5].ud[0] & 0x1;
        r[4].ud[0] = 0x28;
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[4].uw[0]);
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[4].ud[0] = sx(r[2].uw[0] + r[17].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // sceGsPutDispEnv
            return;
    L_0028:
        if (r[16].ud[0] == 0)
            goto L_0040;
        r[4].ud[0] = sx(r[17].uw[0] + 0x140);
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // sceGsPutDrawEnv
            return;
    L_0038:
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        goto L_004c;
    L_0040:
        r[4].ud[0] = sx(r[17].uw[0] + 0x50);
        if (call.callGuest(8, call.callee(2), call.at(0x48))) // sceGsPutDrawEnv
            return;
    L_0048:
        r[31].ud[0] = dword(call, call.sp() + 0x20);
    L_004c:
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(sceGsSwapDBuff, 0x28, 0x38, 0x48);

    // sceSifStopDma(): a leaf (no calls).
    // From DC 0x1145f0 sceSifStopDma. Matches TMB 0x223870 sceSifStopDma; VP2S 0x1374b0 sceSifStopDma.
    SHARED_ROUTINE(sceSifStopDma, SHARED_SIG(0xb70eb62355fca514ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x6b;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // isceSifSetDma(): a leaf (no calls).
    // From DC 0x1146f0 isceSifSetDma. Matches TMB 0x223970 isceSifSetDma; VP2S 0x1375b0 isceSifSetDma.
    SHARED_ROUTINE(isceSifSetDma, SHARED_SIG(0x7a42e45a3073841full, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(0xffffff89);
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // sceSifSetReg(): a leaf (no calls).
    // From DC 0x114720 sceSifSetReg. Matches TMB 0x2239a0 sceSifSetReg; VP2S 0x1375e0 sceSifSetReg.
    SHARED_ROUTINE(sceSifSetReg, SHARED_SIG(0x066696d536ffa6b2ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x79;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // sceSifGetReg(): a leaf (no calls).
    // From DC 0x114730 sceSifGetReg. Matches TMB 0x2239b0 sceSifGetReg; VP2S 0x1375f0 sceSifGetReg.
    SHARED_ROUTINE(sceSifGetReg, SHARED_SIG(0x156c0d8c2a054a75ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = 0x7a;
        call.ctx->pc = call.at(0x4); bozo_syscall(call.ram, call.ctx, call.rt, 0x0);
        return;
    }

    // sceResetttyinit(): a leaf (no calls).
    // From DC 0x114790 sceResetttyinit. Matches TMB 0x1bc568 snd_SendCache, 0x223a10 sceResetttyinit.
    SHARED_ROUTINE(sceResetttyinit, SHARED_SIG(0x17a375ed67c39f83ull, 0xc), leaf, v0, "tg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(1));
        word(call, call.ref(1)) = 0;
        call.tailCallRef(0); // sceTtyInit, a tail call (it returns to the caller)
        return;
    }

    // write(): it calls sceTtyInit, sceTtyWrite.
    // From DC 0x114840 write. Matches TMB 0x223ac0 write; VP2S 0x1377a8 write.
    SHARED_ROUTINE(write, SHARED_SIG(0xd1e16623f5588a4full, 0x7c), calls, v0, "gcgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x58: goto L_0058;
        default: break;
        }
        call.open(0x40, saves);
        r[4].ud[0] = sx(r[4].uw[0] - 0x1);
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[4].ud[0] = r[4].ud[0] < 0x2 ? 1 : 0;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[17].ud[0] = r[5].ud[0] + 0;
        {
            const bool c = r[4].ud[0] == 0;
            dword(call, call.sp()) = r[16].ud[0];
            if (c)
                goto L_0060;
        }
        r[16].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(word(call, call.ref(0)));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = r[17].ud[0] + 0;
            if (c)
                goto L_0050;
        }
        if (call.callGuest(8, call.callee(1), call.at(0x40))) // sceTtyInit
            return;
    L_0040:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 1;
            if (c)
                goto L_0060;
        }
        word(call, r[16].uw[0] + call.lo(2)) = r[2].uw[0];
        r[4].ud[0] = r[17].ud[0] + 0;
    L_0050:
        r[5].ud[0] = r[18].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x58))) // sceTtyWrite
            return;
    L_0058:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        goto L_0068;
    L_0060:
        r[2].ud[0] = sx(0xffffffff);
        r[31].ud[0] = dword(call, call.sp() + 0x30);
    L_0068:
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(write, 0x40, 0x58);

    // read(): it calls sceTtyInit, sceTtyRead.
    // From DC 0x1148c0 read. Matches TMB 0x223b40 read; VP2S 0x137828 read.
    SHARED_ROUTINE(read, SHARED_SIG(0x092c13a4cb78d9d3ull, 0x74), calls, v0, "gcgc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x50: goto L_0050;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[17].ud[0] = r[5].ud[0] + 0;
        {
            const bool c = r[4].ud[0] != 0;
            dword(call, call.sp()) = r[16].ud[0];
            if (c)
                goto L_0058;
        }
        r[16].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(word(call, call.ref(0)));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = r[17].ud[0] + 0;
            if (c)
                goto L_0048;
        }
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // sceTtyInit
            return;
    L_0038:
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = 1;
            if (c)
                goto L_0058;
        }
        word(call, r[16].uw[0] + call.lo(2)) = r[2].uw[0];
        r[4].ud[0] = r[17].ud[0] + 0;
    L_0048:
        r[5].ud[0] = r[18].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x50))) // sceTtyRead
            return;
    L_0050:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        goto L_0060;
    L_0058:
        r[2].ud[0] = sx(0xffffffff);
        r[31].ud[0] = dword(call, call.sp() + 0x30);
    L_0060:
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(read, 0x38, 0x50);

    // open (DC 0x114938): the same code as unlink (one shared routine binds both).


    // close (DC 0x114960): the same code as ioctl (one shared routine binds both).


    // lseek (DC 0x114970): the same code as ioctl (one shared routine binds both).


    // fstat(): a leaf (no calls).
    // From DC 0x114a28 fstat. Matches TMB 0x223cb0 fstat; VP2S 0x137998 fn_137998.
    SHARED_ROUTINE(fstat, SHARED_SIG(0xedc2354e021fdbcdull, 0x14), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = 0x2000;
        dword(call, r[5].uw[0] + 0x48) = 0;
        word(call, r[5].uw[0] + 0x4) = r[2].uw[0];
        r[2].ud[0] = 0 + 0;
        return;
    }

    // getpid (DC 0x114a40): the same code as isatty (one shared routine binds both).


    // stat (DC 0x114a70): the same code as unlink (one shared routine binds both).


    // _sceSDC(): a leaf (no calls).
    // From DC 0x114b30 _sceSDC. Matches TMB 0x223db8 _sceSDC; VP2S 0x137a30 _sceSDC.
    SHARED_ROUTINE(_sceSDC, SHARED_SIG(0xbbf16fcb2ee8ed65ull, 0xa4), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[7].ud[0] = sx(call.hi(0));
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = r[7].ud[0] | call.lo(0);
    L_0010:
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x1c), bozo_cop0_read(call.ctx, call.rt, 28)));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = r[5].ud[0] < r[2].ud[0] ? 1 : 0;
        r[2].ud[0] = r[2].ud[0] < r[4].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
            goto L_004c;
        if (r[3].ud[0] != 0)
            goto L_004c;
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
    L_004c:
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x58), bozo_cop0_read(call.ctx, call.rt, 28)));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = r[5].ud[0] < r[2].ud[0] ? 1 : 0;
        r[2].ud[0] = r[2].ud[0] < r[4].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
            goto L_0088;
        if (r[3].ud[0] != 0)
            goto L_0088;
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
    L_0088:
        /* no caches, no pipeline to drain */
        r[6].ud[0] = sx(r[6].uw[0] + 0x40);
        r[2].ud[0] = sd(r[6].ud[0]) < 4096 ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
        return;
    }
    SHARED_RESUMES(_sceSDC, 0x10);

    // _sceIDC(): a leaf (no calls).
    // From DC 0x114c68 _sceIDC. Matches TMB 0x223ef0 _sceIDC; VP2S 0x137b70 _sceIDC.
    SHARED_ROUTINE(_sceIDC, SHARED_SIG(0xfe51f12ada15892dull, 0xa4), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[7].ud[0] = sx(call.hi(0));
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = r[7].ud[0] | call.lo(0);
    L_0010:
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x1c), bozo_cop0_read(call.ctx, call.rt, 28)));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = r[5].ud[0] < r[2].ud[0] ? 1 : 0;
        r[2].ud[0] = r[2].ud[0] < r[4].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
            goto L_004c;
        if (r[3].ud[0] != 0)
            goto L_004c;
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
    L_004c:
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x58), bozo_cop0_read(call.ctx, call.rt, 28)));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = r[5].ud[0] < r[2].ud[0] ? 1 : 0;
        r[2].ud[0] = r[2].ud[0] < r[4].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
            goto L_0088;
        if (r[3].ud[0] != 0)
            goto L_0088;
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
        /* no caches, no pipeline to drain */
    L_0088:
        /* no caches, no pipeline to drain */
        r[6].ud[0] = sx(r[6].uw[0] + 0x40);
        r[2].ud[0] = sd(r[6].ud[0]) < 4096 ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
        return;
    }
    SHARED_RESUMES(_sceIDC, 0x10);

    // _printf(): it calls __moddi3, __divdi3, __umoddi3, __udivdi3, fptodp, printfloat.
    // From DC 0x115e88 _printf. Matches TMB 0x224fc0 _printf.
    SHARED_ROUTINE(_printf, SHARED_SIG(0xa36cb40d2040c364ull, 0x5c8), calls, v0, "ggggccgccggccggggggggg")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0xe0: goto L_00e0;
        case 0x50: goto L_0050;
        case 0x4c: goto L_004c;
        case 0x10c: goto L_010c;
        case 0x170: goto L_0170;
        case 0x1c4: goto L_01c4;
        case 0x1b0: goto L_01b0;
        case 0x228: goto L_0228;
        case 0x284: goto L_0284;
        case 0x270: goto L_0270;
        case 0x2f8: goto L_02f8;
        case 0x310: goto L_0310;
        case 0x32c: goto L_032c;
        case 0x308: goto L_0308;
        case 0x374: goto L_0374;
        case 0x360: goto L_0360;
        case 0x3e8: goto L_03e8;
        case 0x404: goto L_0404;
        case 0x3e0: goto L_03e0;
        case 0x444: goto L_0444;
        case 0x430: goto L_0430;
        case 0x484: goto L_0484;
        case 0x494: goto L_0494;
        case 0x49c: goto L_049c;
        case 0x4cc: goto L_04cc;
        case 0x4d8: goto L_04d8;
        case 0x4e4: goto L_04e4;
        case 0x4f0: goto L_04f0;
        case 0x4fc: goto L_04fc;
        case 0x508: goto L_0508;
        case 0x534: goto L_0534;
        case 0x520: goto L_0520;
        case 0x568: goto L_0568;
        case 0x580: goto L_0580;
        case 0x30: goto L_0030;
        default: break;
        }
        call.open(0x90, saves);
        dword(call, call.sp() + 0x50) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[19].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x80) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[21].ud[0];
        dword(call, call.sp() + 0x60) = r[20].ud[0];
        dword(call, call.sp() + 0x40) = r[18].ud[0];
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        goto L_0598;
    L_0030:
        r[2].ud[0] = sx(r[3].uw[0] << 24);
        r[20].ud[0] = 0 + 0;
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[2].uw[0]) >> 24));
        r[2].ud[0] = 0x25;
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            r[7].ud[0] = 0 + 0;
            if (c)
                goto L_0570;
        }
    L_0048:
        r[18].ud[0] = sx(r[16].uw[0] + 0x1);
    L_004c:
        r[16].ud[0] = r[18].ud[0] + 0;
    L_0050:
        r[2].ud[0] = byte(call, r[16].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] - 0x30);
        r[2].ud[0] = sx(r[2].uw[0] << 24);
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[2].uw[0]) >> 24));
        r[3].ud[0] = r[4].ud[0] < 0x49 ? 1 : 0;
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(call.hi(0));
            if (c)
                goto L_0588;
        }
        r[3].ud[0] = sx(r[4].uw[0] << 2);
        r[2].ud[0] = sx(call.ref(0));
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(word(call, r[3].uw[0]));
        switch (r[4].uw[0] - call.entry()) // a jump table
        {
        case 0x84: goto L_0084;
        case 0x590: goto L_0590;
        case 0x548: goto L_0548;
        case 0x298: goto L_0298;
        case 0x458: goto L_0458;
        case 0x114: goto L_0114;
        case 0x108: goto L_0108;
        case 0x11c: goto L_011c;
        case 0x4a4: goto L_04a4;
        case 0x388: goto L_0388;
        case 0x1d8: goto L_01d8;
        default: break;
        }
        call.jumpGuest(r[4].uw[0]); // not a case of the table: the generated code dispatches it
        return;
    L_0084:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[18].uw[0] + 0x1)));
        r[5].ud[0] = sx(r[3].uw[0] - 0x30);
        r[2].ud[0] = r[5].ud[0] & 0xff;
        r[2].ud[0] = r[2].ud[0] < 0xa ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[6].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[18].uw[0] + 0x2)));
            if (c)
                goto L_010c;
        }
        r[2].ud[0] = sx(r[6].uw[0] - 0x30);
        r[2].ud[0] = r[2].ud[0] < 0xa ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[3].ud[0] = 0xa;
            if (c)
                goto L_00cc;
        }
        r[4].ud[0] = 0x1f;
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[3].uw[0]);
        r[16].ud[0] = sx(r[18].uw[0] + 0x2);
        r[3].ud[0] = sx(r[3].uw[0] - 0x30);
        r[5].ud[0] = sx(r[3].uw[0] + r[6].uw[0]);
        r[2].ud[0] = sd(r[5].ud[0]) < 32 ? 1 : 0;
        if (r[2].ud[0] == 0) r[5].ud[0] = r[4].ud[0];
        goto L_00d0;
    L_00cc:
        r[16].ud[0] = sx(r[18].uw[0] + 0x1);
    L_00d0:
        r[2].ud[0] = sx(call.sp() + 0x1f);
        {
            const bool c = sd(r[5].ud[0]) <= 0;
            r[20].ud[0] = sx(r[2].uw[0] - r[5].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
        r[18].ud[0] = sx(r[16].uw[0] + 0x1);
    L_00e0:
        r[2].ud[0] = 0x1f;
        r[4].ud[0] = 0x30;
        r[2].ud[0] = sx(r[2].uw[0] - r[5].uw[0]);
        r[3].ud[0] = sx(call.sp() + r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] - 0x1);
        byte(call, r[3].uw[0]) = static_cast<uint8_t>(r[4].uw[0]);
        if (sd(r[5].ud[0]) > 0)
        {
            if (call.checkpoint(32, call.at(0xe0)))
                return;
            goto L_00e0;
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_0108:
        r[7].ud[0] = 0x6c;
    L_010c:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.checkpoint(32, call.at(0x4c)))
            return;
        goto L_004c;
    L_0114:
        r[7].ud[0] = 0x68;
        if (call.checkpoint(32, call.at(0x10c)))
            return;
        goto L_010c;
    L_011c:
        r[2].ud[0] = 0x6c;
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x68;
            if (c)
                goto L_0134;
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[17].ud[0] = dword(call, r[19].uw[0] - 0x8);
        goto L_0148;
    L_0134:
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(r[19].uw[0] + 0x8);
            if (c)
                goto L_0144;
        }
        r[17].ud[0] = half(call, r[19].uw[0] - 0x8);
        goto L_0148;
    L_0144:
        r[17].ud[0] = word(call, r[19].uw[0] - 0x8);
    L_0148:
        r[16].ud[0] = sx(call.sp() + 0x1f);
        {
            const bool c = r[17].ud[0] != 0;
            byte(call, call.sp() + 0x1f) = static_cast<uint8_t>(0);
            if (c)
                goto L_0168;
        }
        r[2].ud[0] = 0x30;
        r[16].ud[0] = sx(call.sp() + 0x1e);
        byte(call, call.sp() + 0x1e) = static_cast<uint8_t>(r[2].uw[0]);
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        goto L_0190;
    L_0168:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
    L_0170:
        r[2].ud[0] = r[17].ud[0] & 0x7;
        r[16].ud[0] = sx(r[16].uw[0] - 0x1);
        r[2].ud[0] = r[2].ud[0] + 0x30;
        r[17].ud[0] = r[17].ud[0] >> 3;
        r[2].ud[0] = r[2].ud[0] & 0xff;
        byte(call, r[16].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        if (r[17].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x170)))
                return;
            goto L_0170;
        }
    L_0190:
        {
            const bool c = r[20].ud[0] == 0;
            r[2].ud[0] = r[20].ud[0] < r[16].ud[0] ? 1 : 0;
            if (c)
                goto L_019c;
        }
        if (r[2].ud[0] != 0) r[16].ud[0] = r[20].ud[0];
    L_019c:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
                goto L_0594;
        }
        r[21].ud[0] = sx(call.hi(1));
    L_01b0:
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(1)));
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 24));
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x1c4)))
            return;
    L_01c4:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1b0)))
                    return;
                goto L_01b0;
            }
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_01d8:
        r[2].ud[0] = 0x6c;
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x68;
            if (c)
                goto L_01f0;
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[17].ud[0] = dword(call, r[19].uw[0] - 0x8);
        goto L_0204;
    L_01f0:
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(r[19].uw[0] + 0x8);
            if (c)
                goto L_0200;
        }
        r[17].ud[0] = half(call, r[19].uw[0] - 0x8);
        goto L_0204;
    L_0200:
        r[17].ud[0] = word(call, r[19].uw[0] - 0x8);
    L_0204:
        r[16].ud[0] = sx(call.sp() + 0x1f);
        {
            const bool c = r[17].ud[0] != 0;
            byte(call, call.sp() + 0x1f) = static_cast<uint8_t>(0);
            if (c)
                goto L_0224;
        }
        r[2].ud[0] = 0x30;
        r[16].ud[0] = sx(call.sp() + 0x1e);
        byte(call, call.sp() + 0x1e) = static_cast<uint8_t>(r[2].uw[0]);
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        goto L_0250;
    L_0224:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
    L_0228:
        r[3].ud[0] = r[17].ud[0] & 0xf;
        r[2].ud[0] = r[3].ud[0] < 0xa ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = r[3].ud[0] + 0x30;
            if (c)
                goto L_023c;
        }
        r[2].ud[0] = r[3].ud[0] + 0x57;
    L_023c:
        r[16].ud[0] = sx(r[16].uw[0] - 0x1);
        r[2].ud[0] = r[2].ud[0] & 0xff;
        r[17].ud[0] = r[17].ud[0] >> 4;
        {
            const bool c = r[17].ud[0] != 0;
            byte(call, r[16].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x228)))
                    return;
                goto L_0228;
            }
        }
    L_0250:
        {
            const bool c = r[20].ud[0] == 0;
            r[2].ud[0] = r[20].ud[0] < r[16].ud[0] ? 1 : 0;
            if (c)
                goto L_025c;
        }
        if (r[2].ud[0] != 0) r[16].ud[0] = r[20].ud[0];
    L_025c:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
                goto L_0594;
        }
        r[21].ud[0] = sx(call.hi(2));
    L_0270:
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(2)));
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 24));
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x284)))
            return;
    L_0284:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x270)))
                    return;
                goto L_0270;
            }
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0298:
        r[2].ud[0] = 0x6c;
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x68;
            if (c)
                goto L_02b0;
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[17].ud[0] = dword(call, r[19].uw[0] - 0x8);
        goto L_02c4;
    L_02b0:
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(r[19].uw[0] + 0x8);
            if (c)
                goto L_02c0;
        }
        r[17].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(half(call, r[19].uw[0] - 0x8)));
        goto L_02c4;
    L_02c0:
        r[17].ud[0] = sx(word(call, r[19].uw[0] - 0x8));
    L_02c4:
        r[16].ud[0] = sx(call.sp() + 0x1f);
        {
            const bool c = r[17].ud[0] != 0;
            byte(call, call.sp() + 0x1f) = static_cast<uint8_t>(0);
            if (c)
                goto L_02e0;
        }
        r[2].ud[0] = 0x30;
        r[16].ud[0] = sx(call.sp() + 0x1e);
        byte(call, call.sp() + 0x1e) = static_cast<uint8_t>(r[2].uw[0]);
        goto L_0340;
    L_02e0:
        {
            const bool c = sd(r[17].ud[0]) >= 0;
            r[21].ud[0] = sx(call.hi(3));
            if (c)
                goto L_02f8;
        }
        r[17].ud[0] = 0 - r[17].ud[0];
        r[2].ud[0] = sx(word(call, call.ref(3)));
        r[4].ud[0] = 0x2d;
        if (call.callGuest(8, r[2].uw[0], call.at(0x2f8)))
            return;
    L_02f8:
        {
            const bool c = r[17].ud[0] == 0;
            r[18].ud[0] = sx(r[18].uw[0] + 0x1);
            if (c)
                goto L_0344;
        }
        r[4].ud[0] = r[17].ud[0] + 0;
    L_0308:
        r[5].ud[0] = 0xa;
        if (call.callGuest(8, call.callee(4), call.at(0x310))) // __moddi3
            return;
    L_0310:
        r[16].ud[0] = sx(r[16].uw[0] - 0x1);
        r[2].ud[0] = r[2].ud[0] + 0x30;
        r[4].ud[0] = r[17].ud[0] + 0;
        r[2].ud[0] = r[2].ud[0] & 0xff;
        r[5].ud[0] = 0xa;
        byte(call, r[16].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        if (call.callGuest(8, call.callee(5), call.at(0x32c))) // __divdi3
            return;
    L_032c:
        r[17].ud[0] = r[2].ud[0] + 0;
        {
            const bool c = r[17].ud[0] != 0;
            r[4].ud[0] = r[17].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x308)))
                    return;
                goto L_0308;
            }
        }
        goto L_0344;
    L_0340:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
    L_0344:
        {
            const bool c = r[20].ud[0] == 0;
            r[2].ud[0] = r[20].ud[0] < r[16].ud[0] ? 1 : 0;
            if (c)
                goto L_0350;
        }
        if (r[2].ud[0] != 0) r[16].ud[0] = r[20].ud[0];
    L_0350:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
                goto L_0594;
        }
        r[21].ud[0] = sx(call.hi(6));
    L_0360:
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(6)));
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 24));
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x374)))
            return;
    L_0374:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x360)))
                    return;
                goto L_0360;
            }
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0388:
        r[2].ud[0] = 0x6c;
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[2].ud[0] = 0x68;
            if (c)
                goto L_03a0;
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[17].ud[0] = dword(call, r[19].uw[0] - 0x8);
        goto L_03b4;
    L_03a0:
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(r[19].uw[0] + 0x8);
            if (c)
                goto L_03b0;
        }
        r[17].ud[0] = half(call, r[19].uw[0] - 0x8);
        goto L_03b4;
    L_03b0:
        r[17].ud[0] = word(call, r[19].uw[0] - 0x8);
    L_03b4:
        r[16].ud[0] = sx(call.sp() + 0x1f);
        {
            const bool c = r[17].ud[0] != 0;
            byte(call, call.sp() + 0x1f) = static_cast<uint8_t>(0);
            if (c)
                goto L_03d4;
        }
        r[2].ud[0] = 0x30;
        r[16].ud[0] = sx(call.sp() + 0x1e);
        byte(call, call.sp() + 0x1e) = static_cast<uint8_t>(r[2].uw[0]);
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        goto L_0410;
    L_03d4:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        r[4].ud[0] = r[17].ud[0] + 0;
    L_03e0:
        r[5].ud[0] = 0xa;
        if (call.callGuest(8, call.callee(7), call.at(0x3e8))) // __umoddi3
            return;
    L_03e8:
        r[16].ud[0] = sx(r[16].uw[0] - 0x1);
        r[2].ud[0] = r[2].ud[0] + 0x30;
        r[4].ud[0] = r[17].ud[0] + 0;
        r[2].ud[0] = r[2].ud[0] & 0xff;
        r[5].ud[0] = 0xa;
        byte(call, r[16].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        if (call.callGuest(8, call.callee(8), call.at(0x404))) // __udivdi3
            return;
    L_0404:
        r[17].ud[0] = r[2].ud[0] + 0;
        {
            const bool c = r[17].ud[0] != 0;
            r[4].ud[0] = r[17].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x3e0)))
                    return;
                goto L_03e0;
            }
        }
    L_0410:
        {
            const bool c = r[20].ud[0] == 0;
            r[2].ud[0] = r[20].ud[0] < r[16].ud[0] ? 1 : 0;
            if (c)
                goto L_041c;
        }
        if (r[2].ud[0] != 0) r[16].ud[0] = r[20].ud[0];
    L_041c:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
                goto L_0594;
        }
        r[21].ud[0] = sx(call.hi(9));
    L_0430:
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(9)));
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 24));
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x444)))
            return;
    L_0444:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = byte(call, r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x430)))
                    return;
                goto L_0430;
            }
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0458:
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        f[0] = 0;
        f[12] = word(call, r[19].uw[0] - 0x8);
        {
            const bool c = bozo::ps2f::eq(f[12], f[0]);
            call.leaveCondition(c);
            r[21].ud[0] = sx(call.hi(10));
            if (!c)
                goto L_048c;
        }
        r[4].ud[0] = 0x30;
        r[2].ud[0] = sx(word(call, call.ref(10)));
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x484)))
            return;
    L_0484:
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_048c:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.callGuest(8, call.callee(11), call.at(0x494))) // fptodp
            return;
    L_0494:
        r[4].ud[0] = r[2].ud[0] + 0;
        if (call.callGuest(8, call.callee(12), call.at(0x49c))) // printfloat
            return;
    L_049c:
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_04a4:
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[3].ud[0] = sx(word(call, r[19].uw[0] - 0x8));
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[3].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = byte(call, r[3].uw[0]);
            if (c)
                goto L_0510;
        }
        r[21].ud[0] = sx(call.hi(13));
        r[4].ud[0] = 0x28;
        r[2].ud[0] = sx(word(call, call.ref(13)));
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x4cc)))
            return;
    L_04cc:
        r[3].ud[0] = sx(word(call, r[21].uw[0] + call.lo(14)));
        r[4].ud[0] = 0x6e;
        if (call.callGuest(8, r[3].uw[0], call.at(0x4d8)))
            return;
    L_04d8:
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(15)));
        r[4].ud[0] = 0x75;
        if (call.callGuest(8, r[2].uw[0], call.at(0x4e4)))
            return;
    L_04e4:
        r[3].ud[0] = sx(word(call, r[21].uw[0] + call.lo(16)));
        r[4].ud[0] = 0x6c;
        if (call.callGuest(8, r[3].uw[0], call.at(0x4f0)))
            return;
    L_04f0:
        r[2].ud[0] = sx(word(call, r[21].uw[0] + call.lo(17)));
        r[4].ud[0] = 0x6c;
        if (call.callGuest(8, r[2].uw[0], call.at(0x4fc)))
            return;
    L_04fc:
        r[3].ud[0] = sx(word(call, r[21].uw[0] + call.lo(18)));
        r[4].ud[0] = 0x29;
        if (call.callGuest(8, r[3].uw[0], call.at(0x508)))
            return;
    L_0508:
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0510:
        r[16].ud[0] = r[3].ud[0] + 0;
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        r[21].ud[0] = sx(call.hi(14));
    L_0520:
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        r[3].ud[0] = sx(word(call, r[21].uw[0] + call.lo(19)));
        r[4].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 24));
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[3].uw[0], call.at(0x534)))
            return;
    L_0534:
        r[2].ud[0] = byte(call, r[16].uw[0]);
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = r[2].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x520)))
                    return;
                goto L_0520;
            }
        }
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0548:
        r[19].ud[0] = sx(r[19].uw[0] + 0x8);
        r[21].ud[0] = sx(call.hi(15));
        r[17].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[19].uw[0] - 0x8)));
        r[2].ud[0] = sx(word(call, call.ref(20)));
        r[4].ud[0] = r[17].ud[0] << 32;
        r[4].ud[0] = static_cast<uint64_t>(sd(r[4].ud[0]) >> 32);
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.callGuest(8, r[2].uw[0], call.at(0x568)))
            return;
    L_0568:
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0570:
        r[2].ud[0] = sx(call.hi(16));
        r[3].ud[0] = sx(word(call, call.ref(21)));
        r[18].ud[0] = sx(r[16].uw[0] + 0x1);
        if (call.callGuest(8, r[3].uw[0], call.at(0x580)))
            return;
    L_0580:
        r[16].ud[0] = r[18].ud[0] + 0;
        goto L_0598;
    L_0588:
        r[18].ud[0] = sx(r[16].uw[0] + 0x1);
        goto L_0594;
    L_0590:
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
    L_0594:
        r[16].ud[0] = r[18].ud[0] + 0;
    L_0598:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[16].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[3].ud[0] = byte(call, r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[31].ud[0] = dword(call, call.sp() + 0x80);
        r[21].ud[0] = dword(call, call.sp() + 0x70);
        r[20].ud[0] = dword(call, call.sp() + 0x60);
        r[19].ud[0] = dword(call, call.sp() + 0x50);
        r[18].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0x90, saves);
    }
    SHARED_RESUMES(_printf, 0x48, 0xe0, 0x50, 0x4c, 0x10c, 0x170, 0x1c4, 0x1b0, 0x228, 0x284, 0x270, 0x2f8, 0x310,
                   0x32c, 0x308, 0x374, 0x360, 0x3e8, 0x404, 0x3e0, 0x444, 0x430, 0x484, 0x494, 0x49c, 0x4cc, 0x4d8,
                   0x4e4, 0x4f0, 0x4fc, 0x508, 0x534, 0x520, 0x568, 0x580, 0x30);

    // sceSifGetDataTable (DC 0x116550): the same code as _localeconv_r (one shared routine binds both).


    // sceSifSetCmdBuffer(): a leaf (no calls).
    // From DC 0x116838 sceSifSetCmdBuffer. Matches TMB 0x225970 sceSifSetCmdBuffer; VP2S 0x13a2f8 fn_13a2f8.
    SHARED_ROUTINE(sceSifSetCmdBuffer, SHARED_SIG(0x89ab0d78e391f04full, 0x18), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.ref(0));
        r[2].ud[0] = sx(word(call, (call.ref(0) + 0x14)));
        word(call, (call.ref(0) + 0x18)) = r[5].uw[0];
        word(call, (call.ref(0) + 0x14)) = r[4].uw[0];
        return;
    }

    // sceSifSetSysCmdBuffer(): a leaf (no calls).
    // From DC 0x116850 sceSifSetSysCmdBuffer. Matches TMB 0x225988 sceSifSetSysCmdBuffer.
    SHARED_ROUTINE(sceSifSetSysCmdBuffer, SHARED_SIG(0xc939934fe8d58b87ull, 0x18), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.ref(0));
        r[2].ud[0] = sx(word(call, (call.ref(0) + 0xc)));
        word(call, (call.ref(0) + 0x10)) = r[5].uw[0];
        word(call, (call.ref(0) + 0xc)) = r[4].uw[0];
        return;
    }

    // sceSifAddCmdHandler(): a leaf (no calls).
    // From DC 0x116868 sceSifAddCmdHandler. Matches TMB 0x2259a0 sceSifAddCmdHandler.
    SHARED_ROUTINE(sceSifAddCmdHandler, SHARED_SIG(0x68a3b21342be5d6cull, 0x2c), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        {
            const bool c = sd(r[4].ud[0]) >= 0;
            r[3].ud[0] = sx(r[4].uw[0] << 3);
            if (c)
                goto L_0014;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(word(call, call.ref(0)));
        goto L_001c;
    L_0014:
        r[2].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(word(call, call.ref(1)));
    L_001c:
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        word(call, r[3].uw[0] + 0x4) = r[6].uw[0];
        word(call, r[3].uw[0]) = r[5].uw[0];
        return;
    }

    // sceSifRemoveCmdHandler(): a leaf (no calls).
    // From DC 0x116898 sceSifRemoveCmdHandler. Matches TMB 0x2259d0 sceSifRemoveCmdHandler.
    SHARED_ROUTINE(sceSifRemoveCmdHandler, SHARED_SIG(0xf3468ce8c7aa15dfull, 0x28), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        {
            const bool c = sd(r[4].ud[0]) >= 0;
            r[3].ud[0] = sx(r[4].uw[0] << 3);
            if (c)
                goto L_0014;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(word(call, call.ref(0)));
        goto L_001c;
    L_0014:
        r[2].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(word(call, call.ref(1)));
    L_001c:
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        word(call, r[3].uw[0]) = 0;
        return;
    }

    // _sceSifSendCmd(): it calls sceSifWriteBackDCache, isceSifSetDma, sceSifSetDma.
    // From DC 0x1168c0 _sceSifSendCmd. Matches TMB 0x2259f8 _sceSifSendCmd; VP2S 0x13a3f0 _sceSifSendCmd.
    SHARED_ROUTINE(_sceSifSendCmd, SHARED_SIG(0x533878266b46afc6ull, 0x134), calls, v0, "cgccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x88: goto L_0088;
        case 0xf0: goto L_00f0;
        case 0x104: goto L_0104;
        case 0x114: goto L_0114;
        default: break;
        }
        call.open(0x80, saves);
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        dword(call, call.sp() + 0x60) = r[20].ud[0];
        r[17].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[19].ud[0];
        r[20].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[2].ud[0] = sx(r[17].uw[0] - 0x10);
        r[19].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[31].ud[0];
        dword(call, call.sp() + 0x40) = r[18].ud[0];
        r[16].ud[0] = r[6].ud[0] + 0;
        r[4].ud[0] = r[8].ud[0] + 0;
        r[2].ud[0] = r[2].ud[0] < 0x61 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[5].ud[0] = r[10].ud[0] + 0;
            if (c)
                goto L_0048;
        }
        r[2].ud[0] = 0 + 0;
        goto L_0114;
    L_0048:
        {
            const bool c = sd(r[5].ud[0]) <= 0;
            r[18].ud[0] = 0 + 0;
            if (c)
                goto L_0090;
        }
        r[2].ud[0] = byte(call, r[16].uw[0]);
        r[3].ud[0] = sx(r[5].uw[0] << 8);
        word(call, r[16].uw[0] + 0x4) = r[9].uw[0];
        r[18].ud[0] = 1;
        r[2].ud[0] = r[2].ud[0] | r[3].ud[0];
        word(call, call.sp()) = r[4].uw[0];
        word(call, r[16].uw[0]) = r[2].uw[0];
        r[3].ud[0] = r[19].ud[0] & 0x4;
        word(call, call.sp() + 0x4) = r[9].uw[0];
        word(call, call.sp() + 0x8) = r[5].uw[0];
        {
            const bool c = r[3].ud[0] == 0;
            word(call, call.sp() + 0xc) = 0;
            if (c)
                goto L_009c;
        }
        if (call.callGuest(8, call.callee(0), call.at(0x88))) // sceSifWriteBackDCache
            return;
    L_0088:
        r[5].ud[0] = sx(r[18].uw[0] << 4);
        goto L_00a0;
    L_0090:
        r[2].ud[0] = byte(call, r[16].uw[0]);
        word(call, r[16].uw[0] + 0x4) = 0;
        word(call, r[16].uw[0]) = r[2].uw[0];
    L_009c:
        r[5].ud[0] = sx(r[18].uw[0] << 4);
    L_00a0:
        r[2].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(word(call, call.ref(1)));
        r[3].ud[0] = sx(call.sp() + r[5].uw[0]);
        word(call, r[3].uw[0]) = r[16].uw[0];
        r[2].ud[0] = sx(call.sp() + 0x4);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[3].ud[0] = sx(call.sp() + 0x8);
        word(call, r[2].uw[0]) = r[4].uw[0];
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        word(call, r[3].uw[0]) = r[17].uw[0];
        r[4].ud[0] = sx(call.sp() + 0xc);
        r[4].ud[0] = sx(r[4].uw[0] + r[5].uw[0]);
        word(call, r[16].uw[0] + 0x8) = r[20].uw[0];
        byte(call, r[16].uw[0]) = static_cast<uint8_t>(r[17].uw[0]);
        r[2].ud[0] = 0x44;
        word(call, r[4].uw[0]) = r[2].uw[0];
        r[5].ud[0] = r[17].ud[0] + 0;
        r[4].ud[0] = r[16].ud[0] + 0;
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        if (call.callGuest(8, call.callee(2), call.at(0xf0))) // sceSifWriteBackDCache
            return;
    L_00f0:
        r[2].ud[0] = r[19].ud[0] & 0x1;
        {
            const bool c = r[2].ud[0] == 0;
            r[5].ud[0] = r[18].ud[0] + 0;
            if (c)
                goto L_010c;
        }
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x104))) // isceSifSetDma
            return;
    L_0104:
        r[31].ud[0] = dword(call, call.sp() + 0x70);
        goto L_0118;
    L_010c:
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x114))) // sceSifSetDma
            return;
    L_0114:
        r[31].ud[0] = dword(call, call.sp() + 0x70);
    L_0118:
        r[20].ud[0] = dword(call, call.sp() + 0x60);
        r[19].ud[0] = dword(call, call.sp() + 0x50);
        r[18].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0x80, saves);
    }
    SHARED_RESUMES(_sceSifSendCmd, 0x88, 0xf0, 0x104, 0x114);

    // sceSifSendCmd(): it calls _sceSifSendCmd.
    // From DC 0x1169f8 sceSifSendCmd. Matches TMB 0x225b30 sceSifSendCmd; VP2S 0x13a528 sceSifSendCmd.
    SHARED_ROUTINE(sceSifSendCmd, SHARED_SIG(0x4dc013d84d9c1b93ull, 0x3c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        default: break;
        }
        r[2].ud[0] = r[6].ud[0] + 0;
        r[3].ud[0] = r[7].ud[0] + 0;
        r[11].ud[0] = r[8].ud[0] + 0;
        r[29].ud[0] = sx(call.sp() + 0xfffffff0);
        r[10].ud[0] = r[9].ud[0] + 0;
        r[6].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp()) = r[31].ud[0];
        r[7].ud[0] = r[2].ud[0] + 0;
        r[8].ud[0] = r[3].ud[0] + 0;
        r[9].ud[0] = r[11].ud[0] + 0;
        r[5].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // _sceSifSendCmd
            return;
    L_0030:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        return;
    }
    SHARED_RESUMES(sceSifSendCmd, 0x30);

    // _sceSifCmdIntrHdlr(): it calls isceSifSetDChain.
    // From DC 0x116a78 _sceSifCmdIntrHdlr. Matches TMB 0x225bb0 _sceSifCmdIntrHdlr.
    SHARED_ROUTINE(_sceSifCmdIntrHdlr, SHARED_SIG(0x65391a6b4be7b154ull, 0x120), calls, v0, "ggcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x7c: goto L_007c;
        case 0xc8: goto L_00c8;
        case 0x104: goto L_0104;
        default: break;
        }
        call.open(0x90, saves);
        r[3].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0x70) = r[16].ud[0];
        dword(call, call.sp() + 0x80) = r[31].ud[0];
        r[16].ud[0] = sx(call.ref(0));
        call.ctx->pc = call.at(0x14); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[7].ud[0] = sx(word(call, call.ref(1)));
        r[2].ud[0] = byte(call, r[7].uw[0]);
        r[5].ud[0] = r[2].ud[0] & 0xff;
        {
            const bool c = r[5].ud[0] == 0;
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_0110;
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0xf);
        r[3].ud[0] = sx(0xffffffff);
        r[4].ud[0] = sx(r[5].uw[0] + 0x1e);
        r[3].ud[0] = sd(r[3].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        if (r[3].ud[0] != 0) r[4].ud[0] = r[2].ud[0];
        r[6].ud[0] = r[7].ud[0] + 0;
        r[5].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[4].uw[0]) >> 4));
        byte(call, r[7].uw[0]) = static_cast<uint8_t>(0);
        {
            const bool c = sd(r[5].ud[0]) <= 0;
            r[4].ud[0] = r[5].ud[0] + 0;
            if (c)
                goto L_0074;
        }
        r[3].ud[0] = r[29].ud[0] + 0;
    L_0058:
        lq(call.ram, r[6].uw[0], &r[2]);
        r[4].ud[0] = sx(r[4].uw[0] - 0x1);
        r[6].ud[0] = sx(r[6].uw[0] + 0x10);
        sq(call.ram, r[3].uw[0], &r[2]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x10);
        if (r[4].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x58)))
                return;
            goto L_0058;
        }
    L_0074:
        if (call.callGuest(8, call.callee(2), call.at(0x7c))) // isceSifSetDChain
            return;
    L_007c:
        r[3].ud[0] = sx(word(call, call.sp() + 0x8));
        if (sd(r[3].ud[0]) >= 0)
            goto L_00d0;
        r[2].ud[0] = sx(word(call, call.sp() + 0x8));
        r[3].ud[0] = sx(call.hi(3));
        r[3].ud[0] = r[3].ud[0] | call.lo(3);
        r[4].ud[0] = sx(word(call, r[16].uw[0] + 0x10));
        r[5].ud[0] = r[2].ud[0] & r[3].ud[0];
        r[4].ud[0] = sd(r[5].ud[0]) < sd(r[4].ud[0]) ? 1 : 0;
        {
            const bool c = r[4].ud[0] == 0;
            r[2].ud[0] = sx(r[5].uw[0] << 3);
            if (c)
                goto L_0104;
        }
        r[3].ud[0] = sx(word(call, r[16].uw[0] + 0xc));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(word(call, r[2].uw[0]));
        if (r[6].ud[0] == 0)
            goto L_0104;
        r[5].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, r[6].uw[0], call.at(0xc8)))
            return;
    L_00c8:
        goto L_0104;
    L_00d0:
        r[5].ud[0] = sx(word(call, call.sp() + 0x8));
        r[2].ud[0] = sx(word(call, r[16].uw[0] + 0x18));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(r[5].uw[0] << 3);
            if (c)
                goto L_0104;
        }
        r[3].ud[0] = sx(word(call, r[16].uw[0] + 0x14));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(word(call, r[2].uw[0]));
        if (r[6].ud[0] == 0)
            goto L_0104;
        r[5].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, r[6].uw[0], call.at(0x104)))
            return;
    L_0104:
        /* no caches, no pipeline to drain */
        call.ctx->pc = call.at(0x108); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = 0 + 0;
    L_0110:
        r[31].ud[0] = dword(call, call.sp() + 0x80);
        r[16].ud[0] = dword(call, call.sp() + 0x70);
        goto out;
    out:
        call.close(0x90, saves);
    }
    SHARED_RESUMES(_sceSifCmdIntrHdlr, 0x58, 0x7c, 0xc8, 0x104);

    // _sceRpcGetPacket(): a leaf (no calls).
    // From DC 0x116e30 _sceRpcGetPacket. Matches TMB 0x225f68 _sceRpcGetPacket.
    SHARED_ROUTINE(_sceRpcGetPacket, SHARED_SIG(0xd8a939300807f40eull, 0xa4), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x40: goto L_0040;
        default: break;
        }
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        r[5].ud[0] = sx(call.ref(0));
        r[6].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
    L_0010:
        call.ctx->pc = call.at(0x10); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x18), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[5].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
        r[5].ud[0] = r[3].ud[0] + 0;
        {
            const bool c = sd(r[6].ud[0]) <= 0;
            r[3].ud[0] = 0 + 0;
            if (c)
                goto L_0098;
        }
        r[7].ud[0] = 1;
    L_0040:
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x10));
        r[2].ud[0] = r[2].ud[0] & 0x1;
        if (r[2].ud[0] != 0)
        {
            r[3].ud[0] = sx(r[3].uw[0] + 0x1);
            goto L_008c;
        }
        r[2].ud[0] = sx(r[3].uw[0] << 16);
        r[2].ud[0] = r[2].ud[0] | 0x5;
        word(call, r[5].uw[0] + 0x10) = r[2].uw[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[3].ud[0] = sx(r[2].uw[0] + 0x1);
        {
            const bool c = r[3].ud[0] != r[7].ud[0];
            word(call, r[4].uw[0]) = r[3].uw[0];
            if (c)
                goto L_0078;
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x2);
        r[3].ud[0] = 1;
        word(call, r[4].uw[0]) = r[2].uw[0];
    L_0078:
        word(call, r[5].uw[0] + 0x18) = r[3].uw[0];
        word(call, r[5].uw[0] + 0x14) = r[5].uw[0];
        call.ctx->pc = call.at(0x80); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = r[5].ud[0] + 0;
        return;
    L_008c:
        r[2].ud[0] = sd(r[3].ud[0]) < sd(r[6].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[5].ud[0] = sx(r[5].uw[0] + 0x40);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x40)))
                    return;
                goto L_0040;
            }
        }
    L_0098:
        call.ctx->pc = call.at(0x98); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = 0 + 0;
        return;
    }
    SHARED_RESUMES(_sceRpcGetPacket, 0x10, 0x40);

    // _sceRpcFreePacket(): a leaf (no calls).
    // From DC 0x116ed8 _sceRpcFreePacket. Matches TMB 0x226010 _sceRpcFreePacket; VP2S 0x13aa10 fn_13aa10.
    SHARED_ROUTINE(_sceRpcFreePacket, SHARED_SIG(0xebb9cf66eb998a22ull, 0x1c), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x10));
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        word(call, r[4].uw[0] + 0x18) = 0;
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        word(call, r[4].uw[0] + 0x10) = r[3].uw[0];
        return;
    }

    // _sceRpcGetFPacket(): a leaf (no calls).
    // From DC 0x116ef8 _sceRpcGetFPacket. Matches TMB 0x226030 _sceRpcGetFPacket; VP2S 0x13aa30 _sceRpcGetFPacket.
    SHARED_ROUTINE(_sceRpcGetFPacket, SHARED_SIG(0x0e08e1d690eb56e2ull, 0x30), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0x24));
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x18));
        bozo::div(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[3].uw[0]);
        if (r[3].ud[0] == 0)
        {
            call.ctx->pc = call.at(0x10);
            bozo_break(call.ram, call.ctx, call.rt, 0x7);
            goto L_0014;
        }
    L_0014:
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
        r[2].ud[0] = call.ctx->hi;
        r[3].ud[0] = sx(r[2].uw[0] + 0x1);
        r[2].ud[0] = sx(r[2].uw[0] << 6);
        word(call, r[4].uw[0] + 0x24) = r[3].uw[0];
        r[2].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        return;
    }

    // _sceRpcGetFPacket2(): it calls _sceRpcGetFPacket.
    // From DC 0x116f28 _sceRpcGetFPacket2. Matches TMB 0x226060 _sceRpcGetFPacket2; VP2S 0x13aa60 _sceRpcGetFPacket2.
    SHARED_ROUTINE(_sceRpcGetFPacket2, SHARED_SIG(0xa9faf6881806450full, 0x40), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        call.open(0x10, saves);
        {
            const bool c = sd(r[5].ud[0]) < 0;
            dword(call, call.sp()) = r[31].ud[0];
            if (c)
                goto L_001c;
        }
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x20));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            r[3].ud[0] = sx(word(call, r[4].uw[0] + 0x1c));
            goto L_002c;
        }
    L_001c:
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // _sceRpcGetFPacket
            return;
    L_0024:
        r[31].ud[0] = dword(call, call.sp());
        goto L_0038;
    L_002c:
        r[2].ud[0] = sx(r[5].uw[0] << 6);
        r[2].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[31].ud[0] = dword(call, call.sp());
    L_0038:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(_sceRpcGetFPacket2, 0x24);

    // sceSifSetRpcQueue(): a leaf (no calls).
    // From DC 0x1176d8 sceSifSetRpcQueue. Matches TMB 0x226810 sceSifSetRpcQueue.
    SHARED_ROUTINE(sceSifSetRpcQueue, SHARED_SIG(0xaea74727d0e06215ull, 0x90), leaf, v0, "hg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x68: goto L_0068;
        default: break;
        }
        r[3].ud[0] = sx(call.ref(0));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        r[2].ud[0] = sx(call.hi(1));
        word(call, r[4].uw[0]) = r[5].uw[0];
        r[2].ud[0] = sx(call.ref(1));
        word(call, r[4].uw[0] + 0x4) = 0;
        r[3].ud[0] = sx(word(call, (call.ref(1) + 0x28)));
        word(call, r[4].uw[0] + 0x8) = 0;
        word(call, r[4].uw[0] + 0xc) = 0;
        word(call, r[4].uw[0] + 0x10) = 0;
        {
            const bool c = r[3].ud[0] != 0;
            word(call, r[4].uw[0] + 0x14) = 0;
            if (c)
                goto L_0054;
        }
        word(call, (call.ref(1) + 0x28)) = r[4].uw[0];
        goto L_0088;
    L_0054:
        r[5].ud[0] = r[3].ud[0] + 0;
        r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
        if (r[3].ud[0] == 0)
        {
            word(call, r[5].uw[0] + 0x14) = r[4].uw[0];
            goto L_0088;
        }
    L_0068:
        r[5].ud[0] = r[3].ud[0] + 0;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
        r[3].ud[0] = r[2].ud[0] + 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x68)))
                return;
            goto L_0068;
        }
        word(call, r[5].uw[0] + 0x14) = r[4].uw[0];
    L_0088:
        call.ctx->pc = call.at(0x8c); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        return;
    }
    SHARED_RESUMES(sceSifSetRpcQueue, 0x8, 0x68);

    // sceSifRegisterRpc(): a leaf (no calls).
    // From DC 0x117768 sceSifRegisterRpc. Matches TMB 0x2268a0 sceSifRegisterRpc.
    SHARED_ROUTINE(sceSifRegisterRpc, SHARED_SIG(0x2199a353c033e4daull, 0x90), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x68: goto L_0068;
        default: break;
        }
        r[3].ud[0] = sx(call.ref(0));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        word(call, r[4].uw[0] + 0x3c) = 0;
        word(call, r[4].uw[0] + 0x38) = 0;
        word(call, r[4].uw[0]) = r[5].uw[0];
        r[2].ud[0] = sx(word(call, r[10].uw[0] + 0x8));
        word(call, r[4].uw[0] + 0x4) = r[6].uw[0];
        word(call, r[4].uw[0] + 0x8) = r[7].uw[0];
        word(call, r[4].uw[0] + 0x10) = r[8].uw[0];
        word(call, r[4].uw[0] + 0x14) = r[9].uw[0];
        {
            const bool c = r[2].ud[0] != 0;
            word(call, r[4].uw[0] + 0x40) = r[10].uw[0];
            if (c)
                goto L_0054;
        }
        word(call, r[10].uw[0] + 0x8) = r[4].uw[0];
        goto L_0088;
    L_0054:
        r[5].ud[0] = r[2].ud[0] + 0;
        r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x38));
        if (r[3].ud[0] == 0)
        {
            word(call, r[5].uw[0] + 0x38) = r[4].uw[0];
            goto L_0088;
        }
    L_0068:
        r[5].ud[0] = r[3].ud[0] + 0;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x38));
        r[3].ud[0] = r[2].ud[0] + 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x68)))
                return;
            goto L_0068;
        }
        word(call, r[5].uw[0] + 0x38) = r[4].uw[0];
    L_0088:
        call.ctx->pc = call.at(0x8c); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        return;
    }
    SHARED_RESUMES(sceSifRegisterRpc, 0x8, 0x68);

    // sceSifRemoveRpc(): a leaf (no calls).
    // From DC 0x1177f8 sceSifRemoveRpc. Matches TMB 0x226930 sceSifRemoveRpc.
    SHARED_ROUTINE(sceSifRemoveRpc, SHARED_SIG(0xf07c1ffb2ffa2c41ull, 0x7c), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x50: goto L_0050;
        default: break;
        }
        r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x8));
        r[6].ud[0] = sx(call.ref(0));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[6].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        r[6].ud[0] = r[3].ud[0] + 0;
        if (r[6].ud[0] != r[4].ud[0])
            goto L_003c;
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x38));
        word(call, r[5].uw[0] + 0x8) = r[2].uw[0];
        goto L_0070;
    L_003c:
        if (r[6].ud[0] == 0)
            goto L_0070;
        r[3].ud[0] = sx(word(call, r[6].uw[0] + 0x38));
        if (r[3].ud[0] == r[4].ud[0])
        {
            r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x38));
            goto L_006c;
        }
    L_0050:
        r[6].ud[0] = r[3].ud[0] + 0;
        if (r[6].ud[0] == 0)
            goto L_0070;
        r[2].ud[0] = sx(word(call, r[6].uw[0] + 0x38));
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            r[3].ud[0] = r[2].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x50)))
                    return;
                goto L_0050;
            }
        }
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x38));
    L_006c:
        word(call, r[6].uw[0] + 0x38) = r[2].uw[0];
    L_0070:
        call.ctx->pc = call.at(0x70); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = r[6].ud[0] + 0;
        return;
    }
    SHARED_RESUMES(sceSifRemoveRpc, 0x8, 0x50);

    // sceSifRemoveRpcQueue(): a leaf (no calls).
    // From DC 0x117878 sceSifRemoveRpcQueue. Matches TMB 0x2269b0 sceSifRemoveRpcQueue.
    SHARED_ROUTINE(sceSifRemoveRpcQueue, SHARED_SIG(0x8ab58e0142cff7d7ull, 0x84), leaf, v0, "hg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0x58: goto L_0058;
        default: break;
        }
        r[3].ud[0] = sx(call.ref(0));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        r[2].ud[0] = sx(call.hi(1));
        r[3].ud[0] = sx(call.ref(1));
        r[5].ud[0] = sx(word(call, (call.ref(1) + 0x28)));
        if (r[5].ud[0] != r[4].ud[0])
            goto L_0044;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
        word(call, (call.ref(1) + 0x28)) = r[2].uw[0];
        goto L_0078;
    L_0044:
        if (r[5].ud[0] == 0)
            goto L_0078;
        r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
        if (r[3].ud[0] == r[4].ud[0])
        {
            r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
            goto L_0074;
        }
    L_0058:
        r[5].ud[0] = r[3].ud[0] + 0;
        if (r[5].ud[0] == 0)
            goto L_0078;
        r[2].ud[0] = sx(word(call, r[5].uw[0] + 0x14));
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            r[3].ud[0] = r[2].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x58)))
                    return;
                goto L_0058;
            }
        }
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
    L_0074:
        word(call, r[5].uw[0] + 0x14) = r[2].uw[0];
    L_0078:
        call.ctx->pc = call.at(0x78); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = r[5].ud[0] + 0;
        return;
    }
    SHARED_RESUMES(sceSifRemoveRpcQueue, 0x8, 0x58);

    // sceSifGetNextRequest(): a leaf (no calls).
    // From DC 0x117900 sceSifGetNextRequest. Matches TMB 0x226a38 sceSifGetNextRequest.
    SHARED_ROUTINE(sceSifGetNextRequest, SHARED_SIG(0x02ceb884470a4399ull, 0x4c), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        default: break;
        }
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0xc));
        r[3].ud[0] = sx(call.ref(0));
    L_0008:
        call.ctx->pc = call.at(0x8); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x8)))
                return;
            goto L_0008;
        }
        if (r[5].ud[0] != 0)
        {
            r[3].ud[0] = sx(word(call, r[5].uw[0] + 0x3c));
            goto L_0034;
        }
        word(call, r[4].uw[0] + 0x4) = 0;
        goto L_0040;
    L_0034:
        r[2].ud[0] = 1;
        word(call, r[4].uw[0] + 0x4) = r[2].uw[0];
        word(call, r[4].uw[0] + 0xc) = r[3].uw[0];
    L_0040:
        call.ctx->pc = call.at(0x40); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = r[5].ud[0] + 0;
        return;
    }
    SHARED_RESUMES(sceSifGetNextRequest, 0x8);

    // sceSifExecRequest(): it calls sceSifWriteBackDCache, _sceRpcGetFPacket2, _sceRpcGetFPacket, sceSifSendCmd,
    // sceSifSetDma.
    // From DC 0x117950 sceSifExecRequest. Matches TMB 0x226a88 sceSifExecRequest.
    SHARED_ROUTINE(sceSifExecRequest, SHARED_SIG(0x8c2804c140c461e5ull, 0x1dc), calls, v0, "cchgccgggcch")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x58: goto L_0058;
        case 0x68: goto L_0068;
        case 0x78: goto L_0078;
        case 0xac: goto L_00ac;
        case 0xbc: goto L_00bc;
        case 0x108: goto L_0108;
        case 0xe8: goto L_00e8;
        case 0x188: goto L_0188;
        case 0x198: goto L_0198;
        case 0x180: goto L_0180;
        default: break;
        }
        call.open(0x80, saves);
        dword(call, call.sp() + 0x60) = r[20].ud[0];
        dword(call, call.sp() + 0x50) = r[19].ud[0];
        r[20].ud[0] = 0 + 0;
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        dword(call, call.sp() + 0x70) = r[31].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[18].ud[0];
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[2].ud[0] = sx(word(call, r[17].uw[0] + 0x4));
        r[4].ud[0] = sx(word(call, r[17].uw[0] + 0x24));
        r[5].ud[0] = sx(word(call, r[17].uw[0] + 0x8));
        r[6].ud[0] = sx(word(call, r[17].uw[0] + 0xc));
        if (call.callGuest(8, r[2].uw[0], call.at(0x38)))
            return;
    L_0038:
        r[19].ud[0] = r[2].ud[0] + 0;
        if (r[19].ud[0] != 0)
        {
            r[20].ud[0] = sx(word(call, r[17].uw[0] + 0x2c));
            goto L_0044;
        }
    L_0044:
        r[5].ud[0] = sx(word(call, r[17].uw[0] + 0xc));
        if (sd(r[5].ud[0]) <= 0)
            goto L_0058;
        r[4].ud[0] = sx(word(call, r[17].uw[0] + 0x8));
        if (call.callGuest(8, call.callee(0), call.at(0x58))) // sceSifWriteBackDCache
            return;
    L_0058:
        {
            const bool c = sd(r[20].ud[0]) <= 0;
            r[4].ud[0] = r[19].ud[0] + 0;
            if (c)
                goto L_0068;
        }
        r[5].ud[0] = r[20].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x68))) // sceSifWriteBackDCache
            return;
    L_0068:
        r[5].ud[0] = sx(word(call, r[17].uw[0] + 0x34));
        r[4].ud[0] = sx(call.hi(3));
        r[3].ud[0] = sx(call.ref(2));
    L_0078:
        call.ctx->pc = call.at(0x78); bozo_set_interrupts(call.ram, call.ctx, call.rt, false);
        /* no caches, no pipeline to drain */
        r[2].ud[0] = sx((call.ctx->pc = call.at(0x80), bozo_cop0_read(call.ctx, call.rt, 12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x78)))
                return;
            goto L_0078;
        }
        r[2].ud[0] = r[5].ud[0] & 0x4;
        if (r[2].ud[0] == 0)
            goto L_00b4;
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(3));
        r[5].ud[0] = sx(r[5].uw[0] >> 16);
        if (call.callGuest(8, call.callee(4), call.at(0xac))) // _sceRpcGetFPacket2
            return;
    L_00ac:
        r[16].ud[0] = r[2].ud[0] + 0;
        goto L_00c0;
    L_00b4:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(6));
        if (call.callGuest(8, call.callee(5), call.at(0xbc))) // _sceRpcGetFPacket
            return;
    L_00bc:
        r[16].ud[0] = r[2].ud[0] + 0;
    L_00c0:
        call.ctx->pc = call.at(0xc0); bozo_set_interrupts(call.ram, call.ctx, call.rt, true);
        r[2].ud[0] = sx(call.hi(7));
        r[3].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        r[2].ud[0] = r[2].ud[0] | call.lo(7);
        word(call, r[16].uw[0] + 0x20) = r[2].uw[0];
        word(call, r[16].uw[0] + 0x1c) = r[3].uw[0];
        r[2].ud[0] = sx(word(call, r[17].uw[0] + 0x30));
        if (r[2].ud[0] == 0)
        {
            word(call, r[16].uw[0] + 0x18) = 0;
            goto L_0118;
        }
    L_00e8:
        r[4].ud[0] = sx(call.hi(8));
        r[8].ud[0] = sx(word(call, r[17].uw[0] + 0x28));
        r[4].ud[0] = r[4].ud[0] | call.lo(8);
        r[5].ud[0] = r[16].ud[0] + 0;
        r[6].ud[0] = 0x40;
        r[7].ud[0] = r[19].ud[0] + 0;
        r[9].ud[0] = r[20].ud[0] + 0;
        if (call.callGuest(8, call.callee(9), call.at(0x108))) // sceSifSendCmd
            return;
    L_0108:
        {
            const bool c = r[2].ud[0] == 0;
            r[31].ud[0] = dword(call, call.sp() + 0x70);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xe8)))
                    return;
                goto L_00e8;
            }
        }
        r[20].ud[0] = dword(call, call.sp() + 0x60);
        goto L_01c4;
    L_0118:
        r[18].ud[0] = 0 + 0;
        {
            const bool c = sd(r[20].ud[0]) <= 0;
            word(call, r[16].uw[0] + 0x10) = 0;
            if (c)
                goto L_013c;
        }
        r[2].ud[0] = sx(word(call, r[17].uw[0] + 0x28));
        r[18].ud[0] = 1;
        word(call, call.sp()) = r[19].uw[0];
        word(call, call.sp() + 0x4) = r[2].uw[0];
        word(call, call.sp() + 0x8) = r[20].uw[0];
        word(call, call.sp() + 0xc) = 0;
    L_013c:
        r[5].ud[0] = sx(r[18].uw[0] << 4);
        r[4].ud[0] = sx(word(call, r[17].uw[0] + 0x20));
        r[3].ud[0] = sx(call.sp() + r[5].uw[0]);
        r[2].ud[0] = sx(call.sp() + 0x4);
        word(call, r[3].uw[0]) = r[16].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        word(call, r[2].uw[0]) = r[4].uw[0];
        r[3].ud[0] = sx(call.sp() + 0x8);
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        r[4].ud[0] = 0x40;
        r[2].ud[0] = sx(call.sp() + 0xc);
        word(call, r[3].uw[0]) = r[4].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[18].ud[0] = sx(r[18].uw[0] + 0x1);
        word(call, r[2].uw[0]) = 0;
        r[4].ud[0] = r[29].ud[0] + 0;
    L_0180:
        r[5].ud[0] = r[18].ud[0] + 0;
        if (call.callGuest(8, call.callee(10), call.at(0x188))) // sceSifSetDma
            return;
    L_0188:
        {
            const bool c = r[2].ud[0] != 0;
            r[31].ud[0] = dword(call, call.sp() + 0x70);
            if (c)
                goto L_01c0;
        }
        r[3].ud[0] = sx(call.ref(11));
        r[4].ud[0] = sx(0xffffffff);
    L_0198:
        r[3].ud[0] = sx(r[3].uw[0] - 0x1);
        if (r[3].ud[0] != r[4].ud[0])
        {
            if (call.checkpoint(32, call.at(0x198)))
                return;
            goto L_0198;
        }
        if (r[2].ud[0] == 0)
        {
            r[4].ud[0] = r[29].ud[0] + 0;
            if (call.checkpoint(32, call.at(0x180)))
                return;
            goto L_0180;
        }
        r[31].ud[0] = dword(call, call.sp() + 0x70);
    L_01c0:
        r[20].ud[0] = dword(call, call.sp() + 0x60);
    L_01c4:
        r[19].ud[0] = dword(call, call.sp() + 0x50);
        r[18].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0x80, saves);
    }
    SHARED_RESUMES(sceSifExecRequest, 0x38, 0x58, 0x68, 0x78, 0xac, 0xbc, 0x108, 0xe8, 0x188, 0x198, 0x180);

    // sceSifRpcLoop(): it calls sceSifExecRequest, sceSifGetNextRequest, SleepThread.
    // From DC 0x117b30 sceSifRpcLoop. Matches TMB 0x226c68 sceSifRpcLoop.
    SHARED_ROUTINE(sceSifRpcLoop, SHARED_SIG(0x2b914bd43445dafaull, 0x40), calls, v0, "ccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x18: goto L_0018;
        case 0x38: goto L_0038;
        default: break;
        }
        call.open(0x20, saves);
        dword(call, call.sp()) = r[16].ud[0];
        dword(call, call.sp() + 0x10) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        goto L_0020;
    L_0018:
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // sceSifExecRequest
            return;
    L_0020:
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // sceSifGetNextRequest
            return;
    L_0028:
        {
            const bool c = r[2].ud[0] != 0;
            r[4].ud[0] = r[2].ud[0] + 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x18)))
                    return;
                goto L_0018;
            }
        }
        if (call.callGuest(8, call.callee(2), call.at(0x38))) // SleepThread
            return;
    L_0038:
        if (call.checkpoint(32, call.at(0x20)))
            return;
        goto L_0020;
    }
    SHARED_RESUMES(sceSifRpcLoop, 0x20, 0x28, 0x18, 0x38);

    // _sceFsSemInit (DC 0x117c08): the same code as __unwinding_cleanup (one shared routine binds both).


    // _sceFsSemExit (DC 0x117c10): the same code as __unwinding_cleanup (one shared routine binds both).


    // _sceFsDbChk (DC 0x117c18): the same code as sceMSIn_ATick (one shared routine binds both).


    // _sceFsSigSema (DC 0x117c20): the same code as __unwinding_cleanup (one shared routine binds both).


    // _sceFsIntrSigSema (DC 0x117c28): the same code as __unwinding_cleanup (one shared routine binds both).


    // sceSifLoadIopHeap(): it calls sceSifCallRpc.
    // From DC 0x1189f8 sceSifLoadIopHeap. Matches TMB 0x227b30 sceSifLoadIopHeap; VP2S 0x13f6a0 sceSifLoadIopHeap.
    SHARED_ROUTINE(sceSifLoadIopHeap, SHARED_SIG(0xff4e293a278f323aull, 0xf0), calls, v0, "ggghhggggggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0xd4: goto L_00d4;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(call.sp() + 0xffffffd0);
        r[3].ud[0] = sx(word(call, call.ref(0)));
        r[6].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        {
            const bool c = sd(r[3].ud[0]) >= 0;
            dword(call, call.sp() + 0x10) = r[16].ud[0];
            if (c)
                goto L_0024;
        }
        r[2].ud[0] = 0 + 0;
        goto L_00e0;
    L_0024:
        r[2].ud[0] = byte(call, r[6].uw[0]);
        r[7].ud[0] = sx(call.ref(3));
        r[3].ud[0] = sx(call.ref(1));
        byte(call, (call.ref(1) + 0x4)) = static_cast<uint8_t>(r[2].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 24);
        {
            const bool c = r[2].ud[0] == 0;
            r[8].ud[0] = 0 + 0;
            if (c)
                goto L_0080;
        }
        r[9].ud[0] = sx(call.ref(4));
        r[16].ud[0] = sx(call.ref(3));
        r[8].ud[0] = sx(r[8].uw[0] + 0x1);
    L_0050:
        r[2].ud[0] = sd(r[8].ud[0]) < 252 ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[2].ud[0] = sx(r[6].uw[0] + r[8].uw[0]);
            if (c)
                goto L_0088;
        }
        r[3].ud[0] = sx(r[7].uw[0] + call.lo(2));
        r[4].ud[0] = byte(call, r[2].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[8].uw[0]);
        byte(call, r[3].uw[0] + 0x4) = static_cast<uint8_t>(r[4].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] << 24);
        if (r[4].ud[0] != 0)
        {
            r[8].ud[0] = sx(r[8].uw[0] + 0x1);
            if (call.checkpoint(32, call.at(0x50)))
                return;
            goto L_0050;
        }
        r[2].ud[0] = 0xfc;
        goto L_008c;
    L_0080:
        r[9].ud[0] = sx(call.ref(3));
        r[16].ud[0] = sx(call.ref(3));
    L_0088:
        r[2].ud[0] = 0xfc;
    L_008c:
        if (r[8].ud[0] != r[2].ud[0])
        {
            word(call, r[7].uw[0] + call.lo(5)) = r[5].uw[0];
            goto L_00a4;
        }
        r[2].ud[0] = sx(r[7].uw[0] + call.lo(6));
        r[8].ud[0] = 0xfb;
        byte(call, r[2].uw[0] + 0xff) = static_cast<uint8_t>(0);
        word(call, r[7].uw[0] + call.lo(7)) = r[5].uw[0];
    L_00a4:
        r[2].ud[0] = sx(r[7].uw[0] + call.lo(8));
        r[4].ud[0] = sx(r[9].uw[0] + call.lo(9));
        byte(call, r[2].uw[0] + 0xff) = static_cast<uint8_t>(0);
        r[7].ud[0] = r[2].ud[0] + 0;
        r[8].ud[0] = sx(r[8].uw[0] + 0x5);
        word(call, call.sp()) = 0;
        r[5].ud[0] = 3;
        r[6].ud[0] = 0 + 0;
        r[9].ud[0] = sx(r[16].uw[0] + call.lo(10));
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(11), call.at(0xd4))) // sceSifCallRpc
            return;
    L_00d4:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = sx(word(call, r[16].uw[0] + call.lo(12)));
            if (c)
                goto L_00e0;
        }
        r[2].ud[0] = sx(0xffffffff);
    L_00e0:
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        r[29].ud[0] = sx(call.sp() + 0x30);
        return;
    }
    SHARED_RESUMES(sceSifLoadIopHeap, 0x50, 0xd4);

    // _sceSifLoadModule(): it calls _lf_bind, _lf_version, strncpy, memcpy, sceSifCallRpc.
    // From DC 0x118e78 _sceSifLoadModule. Matches TMB 0x227fb0 _sceSifLoadModule.
    SHARED_ROUTINE(_sceSifLoadModule, SHARED_SIG(0x61534954ba7a78e2ull, 0x200), calls, v0, "chcggchhgchhhggcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x3c: goto L_003c;
        case 0x64: goto L_0064;
        case 0x9c: goto L_009c;
        case 0x104: goto L_0104;
        case 0x194: goto L_0194;
        case 0x1d4: goto L_01d4;
        default: break;
        }
        call.open(0x60, saves);
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[19].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[31].ud[0];
        r[16].ud[0] = r[6].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // _lf_bind
            return;
    L_002c:
        {
            const bool c = sd(r[2].ud[0]) < 0;
            r[2].ud[0] = sx(call.ref(1));
            if (c)
                goto L_01e4;
        }
        if (call.callGuest(8, call.callee(2), call.at(0x3c))) // _lf_version
            return;
    L_003c:
        if (r[2].ud[0] == 0)
        {
            r[2].ud[0] = sx(call.ref(6));
            goto L_0050;
        }
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | call.lo(3);
        goto L_01e4;
    L_0050:
        r[5].ud[0] = r[17].ud[0] + 0;
        r[17].ud[0] = sx(r[2].uw[0] + call.lo(4));
        r[6].ud[0] = 0xfc;
        r[4].ud[0] = r[17].ud[0] + 0;
        if (call.callGuest(8, call.callee(5), call.at(0x64))) // strncpy
            return;
    L_0064:
        r[2].ud[0] = sx(r[17].uw[0] - 0x8);
        {
            const bool c = r[16].ud[0] == 0;
            byte(call, r[2].uw[0] + 0x103) = static_cast<uint8_t>(0);
            if (c)
                goto L_019c;
        }
        r[2].ud[0] = sd(r[18].ud[0]) < 253 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[5].ud[0] = r[16].ud[0] + 0;
            if (c)
                goto L_0184;
        }
        r[4].ud[0] = sx(r[17].uw[0] + 0xfc);
        r[2].ud[0] = r[16].ud[0] | r[4].ud[0];
        r[2].ud[0] = r[2].ud[0] & 0x7;
        {
            const bool c = r[2].ud[0] == 0;
            r[3].ud[0] = r[16].ud[0] + 0;
            if (c)
                goto L_00f8;
        }
        r[2].ud[0] = sx(r[16].uw[0] + 0xe0);
        r[5].ud[0] = sx(call.ref(7));
        r[16].ud[0] = sx(call.ref(10));
    L_009c:
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x7), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[3].uw[0], r[6].ud[0]);
        r[7].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0xf), r[7].ud[0]);
        r[7].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x8), r[7].ud[0]);
        r[8].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x17), r[8].ud[0]);
        r[8].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x10), r[8].ud[0]);
        r[9].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x1f), r[9].ud[0]);
        r[9].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x18), r[9].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x7), r[6].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[4].uw[0], r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0xf), r[7].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x8), r[7].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x17), r[8].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x10), r[8].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x1f), r[9].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x18), r[9].ud[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x20);
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        if (r[3].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x9c)))
                return;
            goto L_009c;
        }
        goto L_0138;
    L_00f8:
        r[2].ud[0] = sx(r[16].uw[0] + 0xe0);
        r[5].ud[0] = sx(call.ref(11));
        r[16].ud[0] = sx(call.ref(12));
    L_0104:
        r[6].ud[0] = dword(call, r[3].uw[0]);
        r[7].ud[0] = dword(call, r[3].uw[0] + 0x8);
        r[8].ud[0] = dword(call, r[3].uw[0] + 0x10);
        r[9].ud[0] = dword(call, r[3].uw[0] + 0x18);
        dword(call, r[4].uw[0]) = r[6].ud[0];
        dword(call, r[4].uw[0] + 0x8) = r[7].ud[0];
        dword(call, r[4].uw[0] + 0x10) = r[8].ud[0];
        dword(call, r[4].uw[0] + 0x18) = r[9].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x20);
        r[4].ud[0] = sx(r[4].uw[0] + 0x20);
        if (r[3].ud[0] != r[2].ud[0])
        {
            if (call.checkpoint(32, call.at(0x104)))
                return;
            goto L_0104;
        }
    L_0138:
        r[6].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x7), r[6].ud[0]);
        r[6].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, r[3].uw[0], r[6].ud[0]);
        r[7].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0xf), r[7].ud[0]);
        r[7].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x8), r[7].ud[0]);
        r[8].ud[0] = bozo::ldl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x17), r[8].ud[0]);
        r[8].ud[0] = bozo::ldr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x10), r[8].ud[0]);
        r[9].ud[0] = bozo::lwl(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x1b), r[9].ud[0]);
        r[9].ud[0] = bozo::lwr(call.ram, call.ctx, call.rt, (r[3].uw[0] + 0x18), r[9].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x7), r[6].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, r[4].uw[0], r[6].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0xf), r[7].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x8), r[7].ud[0]);
        bozo::sdl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x17), r[8].ud[0]);
        bozo::sdr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x10), r[8].ud[0]);
        bozo::swl(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x1b), r[9].ud[0]);
        r[2].ud[0] = 0xfc;
        bozo::swr(call.ram, call.ctx, call.rt, (r[4].uw[0] + 0x18), r[9].ud[0]);
        word(call, r[16].uw[0] + call.lo(8)) = r[2].uw[0];
        goto L_01ac;
    L_0184:
        r[4].ud[0] = sx(r[17].uw[0] + 0xfc);
        r[6].ud[0] = r[18].ud[0] + 0;
        r[16].ud[0] = sx(call.ref(6));
        if (call.callGuest(8, call.callee(9), call.at(0x194))) // memcpy
            return;
    L_0194:
        word(call, r[17].uw[0] - 0x8) = r[18].uw[0];
        goto L_01a8;
    L_019c:
        byte(call, r[2].uw[0] + 0x104) = static_cast<uint8_t>(0);
        r[16].ud[0] = sx(call.ref(6));
        word(call, r[17].uw[0] - 0x8) = 0;
    L_01a8:
        r[5].ud[0] = sx(call.ref(6));
    L_01ac:
        r[7].ud[0] = sx(r[16].uw[0] + call.lo(13));
        r[4].ud[0] = sx(r[5].uw[0] + call.lo(14));
        r[5].ud[0] = r[19].ud[0] + 0;
        word(call, call.sp()) = 0;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 0x200;
        r[9].ud[0] = r[7].ud[0] + 0;
        r[10].ud[0] = 4;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(15), call.at(0x1d4))) // sceSifCallRpc
            return;
    L_01d4:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[16].uw[0] + call.lo(16)));
            goto L_01e4;
        }
        r[2].ud[0] = sx(call.hi(17));
        r[2].ud[0] = r[2].ud[0] | call.lo(17);
    L_01e4:
        r[31].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x60, saves);
    }
    SHARED_RESUMES(_sceSifLoadModule, 0x2c, 0x3c, 0x64, 0x9c, 0x104, 0x194, 0x1d4);

    // _sceSifLoadElfPart(): it calls _lf_bind, _lf_version, strncpy, sceSifCallRpc.
    // From DC 0x119098 _sceSifLoadElfPart. Matches TMB 0x2281d0 _sceSifLoadElfPart; VP2S 0x140420 _sceSifLoadElfPart.
    SHARED_ROUTINE(_sceSifLoadElfPart, SHARED_SIG(0xe10ad50bac857790ull, 0x104), calls, v0, "chcggccgcgg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x6c: goto L_006c;
        case 0x80: goto L_0080;
        case 0xb0: goto L_00b0;
        default: break;
        }
        call.open(0x70, saves);
        dword(call, call.sp() + 0x50) = r[20].ud[0];
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        r[20].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[19].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x60) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // _lf_bind
            return;
    L_0030:
        {
            const bool c = sd(r[2].ud[0]) < 0;
            r[2].ud[0] = sx(call.ref(1));
            if (c)
                goto L_00e4;
        }
        if (call.callGuest(8, call.callee(2), call.at(0x40))) // _lf_version
            return;
    L_0040:
        if (r[2].ud[0] == 0)
        {
            r[2].ud[0] = sx(call.hi(4));
            goto L_0054;
        }
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | call.lo(3);
        goto L_00e4;
    L_0054:
        r[5].ud[0] = r[16].ud[0] + 0;
        r[17].ud[0] = sx(r[2].uw[0] + call.lo(4));
        r[6].ud[0] = 0xfc;
        r[4].ud[0] = r[17].ud[0] + 0;
        r[16].ud[0] = sx(r[17].uw[0] - 0x8);
        if (call.callGuest(8, call.callee(5), call.at(0x6c))) // strncpy
            return;
    L_006c:
        r[5].ud[0] = r[18].ud[0] + 0;
        byte(call, r[16].uw[0] + 0x103) = static_cast<uint8_t>(0);
        r[4].ud[0] = sx(r[17].uw[0] + 0xfc);
        r[6].ud[0] = 0xfc;
        if (call.callGuest(8, call.callee(6), call.at(0x80))) // strncpy
            return;
    L_0080:
        r[4].ud[0] = sx(call.hi(7));
        byte(call, r[16].uw[0] + 0x1ff) = static_cast<uint8_t>(0);
        r[5].ud[0] = r[19].ud[0] + 0;
        r[4].ud[0] = sx(call.ref(7));
        word(call, call.sp()) = 0;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = r[16].ud[0] + 0;
        r[8].ud[0] = 0x200;
        r[9].ud[0] = r[16].ud[0] + 0;
        r[10].ud[0] = 0x10;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(8), call.at(0xb0))) // sceSifCallRpc
            return;
    L_00b0:
        if (sd(r[2].ud[0]) >= 0)
        {
            r[2].ud[0] = sx(word(call, r[17].uw[0] - 0x8));
            goto L_00c4;
        }
        r[2].ud[0] = sx(call.hi(9));
        r[2].ud[0] = r[2].ud[0] | call.lo(9);
        goto L_00e4;
    L_00c4:
        if (r[2].ud[0] != 0)
        {
            word(call, r[20].uw[0]) = r[2].uw[0];
            goto L_00d8;
        }
        r[2].ud[0] = sx(call.hi(10));
        r[2].ud[0] = r[2].ud[0] | call.lo(10);
        goto L_00e4;
    L_00d8:
        r[2].ud[0] = 0 + 0;
        r[3].ud[0] = sx(word(call, r[16].uw[0] + 0x4));
        word(call, r[20].uw[0] + 0x4) = r[3].uw[0];
    L_00e4:
        r[31].ud[0] = dword(call, call.sp() + 0x60);
        r[20].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x70, saves);
    }
    SHARED_RESUMES(_sceSifLoadElfPart, 0x30, 0x40, 0x6c, 0x80, 0xb0);

    // sceSifLoadElfPart(): it calls _sceSifLoadElfPart.
    // From DC 0x1191a0 sceSifLoadElfPart. Matches TMB 0x2282d8 sceSifLoadElfPart; VP2S 0x140528 fn_140528.
    SHARED_ROUTINE(sceSifLoadElfPart, SHARED_SIG(0x098406f4d061bbe3ull, 0x1c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        call.open(0x10, saves);
        dword(call, call.sp()) = r[31].ud[0];
        r[7].ud[0] = 1;
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // _sceSifLoadElfPart
            return;
    L_0010:
        r[31].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(sceSifLoadElfPart, 0x10);

    // sceSifLoadElf(): it calls _sceSifLoadElfPart.
    // From DC 0x1191c0 sceSifLoadElf. Matches TMB 0x2282f8 sceSifLoadElf.
    SHARED_ROUTINE(sceSifLoadElf, SHARED_SIG(0x076603e68446d272ull, 0x28), calls, v0, "gc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        r[6].ud[0] = r[5].ud[0] + 0;
        r[29].ud[0] = sx(call.sp() + 0xfffffff0);
        r[5].ud[0] = sx(call.hi(0));
        dword(call, call.sp()) = r[31].ud[0];
        r[5].ud[0] = sx(call.ref(0));
        r[7].ud[0] = 1;
        if (call.callGuest(8, call.callee(1), call.at(0x1c))) // _sceSifLoadElfPart
            return;
    L_001c:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        return;
    }
    SHARED_RESUMES(sceSifLoadElf, 0x1c);

    // sceSifGetIopAddr(): it calls _lf_bind, sceSifCallRpc.
    // From DC 0x1191e8 sceSifGetIopAddr. Matches TMB 0x228320 sceSifGetIopAddr; VP2S 0x140570 sceSifGetIopAddr.
    SHARED_ROUTINE(sceSifGetIopAddr, SHARED_SIG(0x543a94df7e345d4aull, 0xec), calls, v0, "chgggcggggg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x78: goto L_0078;
        default: break;
        }
        call.open(0x60, saves);
        dword(call, call.sp() + 0x40) = r[19].ud[0];
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        r[19].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[31].ud[0];
        r[16].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // _lf_bind
            return;
    L_0028:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[2].ud[0] = r[16].ud[0] < 0x3 ? 1 : 0;
            if (c)
                goto L_0038;
        }
        r[2].ud[0] = sx(call.ref(1));
        goto L_00d0;
    L_0038:
        {
            const bool c = r[2].ud[0] == 0;
            r[17].ud[0] = sx(call.hi(2));
            if (c)
                goto L_00bc;
        }
        r[4].ud[0] = sx(call.hi(3));
        r[2].ud[0] = sx(call.ref(2));
        word(call, call.ref(3)) = r[19].uw[0];
        r[7].ud[0] = r[2].ud[0] + 0;
        word(call, (call.ref(2) + 0x4)) = r[16].uw[0];
        r[4].ud[0] = sx(call.ref(4));
        r[5].ud[0] = 3;
        word(call, call.sp()) = 0;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 0x20;
        r[9].ud[0] = r[7].ud[0] + 0;
        r[10].ud[0] = 0x20;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(5), call.at(0x78))) // sceSifCallRpc
            return;
    L_0078:
        if (sd(r[2].ud[0]) >= 0)
            goto L_008c;
        r[2].ud[0] = sx(call.hi(6));
        r[2].ud[0] = r[2].ud[0] | call.lo(6);
        goto L_00d0;
    L_008c:
        {
            const bool c = r[16].ud[0] != 0;
            r[2].ud[0] = 1;
            if (c)
                goto L_00a0;
        }
        r[2].ud[0] = byte(call, r[17].uw[0] + call.lo(7));
        byte(call, r[18].uw[0]) = static_cast<uint8_t>(r[2].uw[0]);
        goto L_00cc;
    L_00a0:
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            r[2].ud[0] = 2;
            if (c)
                goto L_00b4;
        }
        r[2].ud[0] = half(call, r[17].uw[0] + call.lo(8));
        half(call, r[18].uw[0]) = static_cast<uint16_t>(r[2].uw[0]);
        goto L_00cc;
    L_00b4:
        if (r[16].ud[0] == r[2].ud[0])
        {
            r[2].ud[0] = sx(word(call, r[17].uw[0] + call.lo(9)));
            goto L_00c8;
        }
    L_00bc:
        r[2].ud[0] = sx(call.hi(10));
        r[2].ud[0] = r[2].ud[0] | call.lo(10);
        goto L_00d0;
    L_00c8:
        word(call, r[18].uw[0]) = r[2].uw[0];
    L_00cc:
        r[2].ud[0] = 0 + 0;
    L_00d0:
        r[31].ud[0] = dword(call, call.sp() + 0x50);
        r[19].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x60, saves);
    }
    SHARED_RESUMES(sceSifGetIopAddr, 0x28, 0x78);

    // sceSifSetIopAddr(): it calls _lf_bind, sceSifCallRpc.
    // From DC 0x1192d8 sceSifSetIopAddr. Matches TMB 0x228410 sceSifSetIopAddr; VP2S 0x140660 sceSifSetIopAddr.
    SHARED_ROUTINE(sceSifSetIopAddr, SHARED_SIG(0x643b08b462ebdcf7ull, 0xdc), calls, v0, "chgggggcg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0xac: goto L_00ac;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        r[18].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[17].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[16].ud[0] = r[6].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // _lf_bind
            return;
    L_0024:
        {
            const bool c = sd(r[2].ud[0]) >= 0;
            r[7].ud[0] = sx(call.hi(2));
            if (c)
                goto L_0034;
        }
        r[2].ud[0] = sx(call.ref(1));
        goto L_00c4;
    L_0034:
        r[3].ud[0] = sx(r[7].uw[0] + call.lo(2));
        word(call, r[7].uw[0] + call.lo(3)) = r[18].uw[0];
        {
            const bool c = r[16].ud[0] != 0;
            word(call, r[3].uw[0] + 0x4) = r[16].uw[0];
            if (c)
                goto L_0050;
        }
        r[2].ud[0] = byte(call, r[17].uw[0]);
        byte(call, r[3].uw[0] + 0x8) = static_cast<uint8_t>(r[2].uw[0]);
        goto L_0080;
    L_0050:
        r[2].ud[0] = 1;
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            r[2].ud[0] = 2;
            if (c)
                goto L_0068;
        }
        r[2].ud[0] = half(call, r[17].uw[0]);
        half(call, r[3].uw[0] + 0x8) = static_cast<uint16_t>(r[2].uw[0]);
        goto L_0080;
    L_0068:
        if (r[16].ud[0] == r[2].ud[0])
        {
            r[2].ud[0] = sx(word(call, r[17].uw[0]));
            goto L_007c;
        }
        r[2].ud[0] = sx(call.hi(4));
        r[2].ud[0] = r[2].ud[0] | call.lo(4);
        goto L_00c4;
    L_007c:
        word(call, r[3].uw[0] + 0x8) = r[2].uw[0];
    L_0080:
        r[7].ud[0] = sx(r[7].uw[0] + call.lo(5));
        r[4].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(call.ref(6));
        word(call, call.sp()) = 0;
        r[5].ud[0] = 2;
        r[6].ud[0] = 0 + 0;
        r[8].ud[0] = 0x20;
        r[9].ud[0] = r[7].ud[0] + 0;
        r[10].ud[0] = 0x10;
        r[11].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0xac))) // sceSifCallRpc
            return;
    L_00ac:
        r[4].ud[0] = sx(call.hi(8));
        r[3].ud[0] = sx(0xffffffff);
        r[3].ud[0] = sd(r[3].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        r[4].ud[0] = r[4].ud[0] | call.lo(8);
        r[2].ud[0] = r[4].ud[0] + 0;
        if (r[3].ud[0] != 0) r[2].ud[0] = 0;
    L_00c4:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(sceSifSetIopAddr, 0x24, 0xac);

    // mceIntrReadFixAlign(): a leaf (no calls).
    // From DC 0x11e458 mceIntrReadFixAlign. Matches TMB 0x206bd0 mceIntrReadFixAlign.
    SHARED_ROUTINE(mceIntrReadFixAlign, SHARED_SIG(0x35d72f37600cb372ull, 0x90), leaf, v0, "h")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x68: goto L_0068;
        default: break;
        }
        r[2].ud[0] = sx(call.ref(0));
        r[4].ud[0] = r[4].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        if (r[2].ud[0] == 0)
        {
            r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
            goto L_004c;
        }
        r[6].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0048;
        }
        r[7].ud[0] = sx(r[4].uw[0] + 0x10);
    L_0028:
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[6].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[6].ud[0] = sx(r[6].uw[0] + 0x1);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
    L_0048:
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
    L_004c:
        if (r[2].ud[0] == 0)
            goto L_0088;
        r[6].ud[0] = sx(word(call, r[4].uw[0] + 0xc));
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[5].ud[0] = 0 + 0;
            if (c)
                goto L_0088;
        }
        r[7].ud[0] = sx(r[4].uw[0] + 0x50);
    L_0068:
        r[2].ud[0] = sx(r[7].uw[0] + r[5].uw[0]);
        r[3].ud[0] = byte(call, r[2].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x1);
        byte(call, r[6].uw[0]) = static_cast<uint8_t>(r[3].uw[0]);
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        r[2].ud[0] = sd(r[5].ud[0]) < sd(r[2].ud[0]) ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[6].ud[0] = sx(r[6].uw[0] + 0x1);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x68)))
                    return;
                goto L_0068;
            }
        }
    L_0088:
        return;
    }
    SHARED_RESUMES(mceIntrReadFixAlign, 0x28, 0x68);

    // mceGetInfoApdx(): a leaf (no calls).
    // From DC 0x11e7e8 mceGetInfoApdx. Matches TMB 0x206f60 mceGetInfoApdx.
    SHARED_ROUTINE(mceGetInfoApdx, SHARED_SIG(0x6288b063eae8bbc0ull, 0x54), leaf, v0, "hgghg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.ref(3));
        r[3].ud[0] = sx(call.ref(0));
        r[5].ud[0] = sx(word(call, call.ref(1)));
        {
            const bool c = r[5].ud[0] == 0;
            r[4].ud[0] = r[4].ud[0] | r[3].ud[0];
            if (c)
                goto L_001c;
        }
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        word(call, r[5].uw[0]) = r[2].uw[0];
    L_001c:
        r[2].ud[0] = sx(call.ref(3));
        r[3].ud[0] = sx(word(call, call.ref(2)));
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(call.ref(3));
            if (c)
                goto L_0038;
        }
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        word(call, r[3].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(call.ref(3));
    L_0038:
        r[3].ud[0] = sx(word(call, r[2].uw[0] + call.lo(4)));
        if (r[3].ud[0] == 0)
            goto L_004c;
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x90));
        word(call, r[3].uw[0]) = r[2].uw[0];
    L_004c:
        return;
    }

    // mceStorePwd(): it calls strlen, memcpy.
    // From DC 0x11ea60 mceStorePwd. Matches TMB 0x2071d8 mceStorePwd.
    SHARED_ROUTINE(mceStorePwd, SHARED_SIG(0x565bc3c84464bb0eull, 0x84), calls, v0, "hgccghc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0x48: goto L_0048;
        case 0x64: goto L_0064;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        {
            const bool c = r[17].ud[0] == 0;
            dword(call, call.sp()) = r[16].ud[0];
            if (c)
                goto L_006c;
        }
        r[18].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(call.ref(0));
        r[3].ud[0] = sx(call.ref(1));
        r[16].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(2), call.at(0x34))) // strlen
            return;
    L_0034:
        r[2].ud[0] = r[2].ud[0] < 0x400 ? 1 : 0;
        if (r[2].ud[0] == 0)
        {
            r[16].ud[0] = 0x3ff;
            goto L_004c;
        }
        r[4].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x48))) // strlen
            return;
    L_0048:
        r[16].ud[0] = r[2].ud[0] + 0;
    L_004c:
        r[2].ud[0] = sx(r[18].uw[0] + call.lo(4));
        r[5].ud[0] = sx(call.ref(5));
        r[5].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[4].ud[0] = r[17].ud[0] + 0;
        r[6].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(6), call.at(0x64))) // memcpy
            return;
    L_0064:
        r[3].ud[0] = sx(r[17].uw[0] + r[16].uw[0]);
        byte(call, r[3].uw[0]) = static_cast<uint8_t>(0);
    L_006c:
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(mceStorePwd, 0x34, 0x48, 0x64);

    // scePadGetButtonMask(): it calls scePadGetDmaStr.
    // From DC 0x120268 scePadGetButtonMask. Matches TMB 0x205d40 scePadGetButtonMask.
    SHARED_ROUTINE(scePadGetButtonMask, SHARED_SIG(0x67290bcdb47c7c07ull, 0xb4), calls, v0, "gc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        default: break;
        }
        r[6].ud[0] = r[4].ud[0] + 0;
        r[3].ud[0] = 0x70;
        r[4].ud[0] = 0x1c;
        r[3].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[6].uw[0], r[3].uw[0]);
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[4].uw[0]);
        r[29].ud[0] = sx(call.sp() + 0xfffffff0);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp()) = r[31].ud[0];
        r[2].ud[0] = sx(call.ref(0));
        r[4].ud[0] = sx(r[4].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(word(call, r[2].uw[0] + 0x10));
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00a8;
        }
        r[4].ud[0] = r[6].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x40))) // scePadGetDmaStr
            return;
    L_0040:
        r[6].ud[0] = r[2].ud[0] + 0;
        r[3].ud[0] = 1;
        r[2].ud[0] = byte(call, r[6].uw[0] + 0x72);
        if (r[2].ud[0] == r[3].ud[0])
        {
            r[2].ud[0] = byte(call, r[6].uw[0] + 0x64);
            goto L_005c;
        }
        r[2].ud[0] = 0 + 0;
        goto L_00a8;
    L_005c:
        r[2].ud[0] = r[2].ud[0] < 0x2 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00a8;
        }
        r[2].ud[0] = byte(call, r[6].uw[0] + 0x66);
        r[2].ud[0] = r[2].ud[0] < 0x2 ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = 0 + 0;
            if (c)
                goto L_00a8;
        }
        r[5].ud[0] = byte(call, r[6].uw[0] + 0x7a);
        r[4].ud[0] = byte(call, r[6].uw[0] + 0x7c);
        r[3].ud[0] = byte(call, r[6].uw[0] + 0x7b);
        r[5].ud[0] = r[5].ud[0] << 8;
        r[2].ud[0] = byte(call, r[6].uw[0] + 0x79);
        r[4].ud[0] = r[4].ud[0] << 24;
        r[3].ud[0] = r[3].ud[0] << 16;
        r[2].ud[0] = r[2].ud[0] + r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] + r[5].ud[0];
        r[2].ud[0] = r[2].ud[0] + r[3].ud[0];
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 32);
    L_00a8:
        r[31].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x10);
        return;
    }
    SHARED_RESUMES(scePadGetButtonMask, 0x40);

    // sceGifPkInit(): a leaf (no calls).
    // From DC 0x120750 sceGifPkInit.
    SHARED_ROUTINE(sceGifPkInit, SHARED_SIG(0x662614cf28c2765cull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        word(call, r[4].uw[0]) = r[5].uw[0];
        word(call, r[4].uw[0] + 0x8) = 0;
        word(call, r[4].uw[0] + 0x4) = r[5].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkReset(): a leaf (no calls).
    // From DC 0x120760 sceGifPkReset.
    SHARED_ROUTINE(sceGifPkReset, SHARED_SIG(0x37d0e914e898e240ull, 0x10), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0] + 0x4));
        word(call, r[4].uw[0] + 0x8) = 0;
        word(call, r[4].uw[0]) = r[2].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkTerminate(): a leaf (no calls).
    // From DC 0x120770 sceGifPkTerminate.
    SHARED_ROUTINE(sceGifPkTerminate, SHARED_SIG(0x4f671753f6c9238full, 0x58), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[5].ud[0] = sx(word(call, r[4].uw[0]));
        r[2].ud[0] = r[5].ud[0] & 0xc;
        {
            const bool c = r[2].ud[0] == 0;
            r[6].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
            if (c)
                goto L_002c;
        }
    L_0010:
        word(call, r[5].uw[0]) = 0;
        r[5].ud[0] = sx(r[5].uw[0] + 0x4);
        r[2].ud[0] = r[5].ud[0] & 0xc;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x10)))
                return;
            goto L_0010;
        }
    L_002c:
        {
            const bool c = r[6].ud[0] == 0;
            r[2].ud[0] = sx(r[5].uw[0] - r[6].uw[0]);
            if (c)
                goto L_0048;
        }
        r[3].ud[0] = sx(word(call, r[6].uw[0]));
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[2].uw[0]) >> 4));
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        word(call, r[6].uw[0]) = r[3].uw[0];
    L_0048:
        word(call, r[4].uw[0] + 0x8) = 0;
        r[2].ud[0] = r[5].ud[0] + 0;
        word(call, r[4].uw[0]) = r[5].uw[0];
        return;
    }
    SHARED_RESUMES(sceGifPkTerminate, 0x10);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkCnt(): it calls sceGifPkTerminate.
    // From DC 0x1207c8 sceGifPkCnt.
    SHARED_ROUTINE(sceGifPkCnt, SHARED_SIG(0xea08997bb184f53full, 0x74), calls, v0, "ch")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[19].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp()) = r[16].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[16].ud[0] = r[7].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // sceGifPkTerminate
            return;
    L_002c:
        r[3].ud[0] = sx(word(call, r[17].uw[0]));
        r[4].ud[0] = sx(call.ref(1));
        r[16].ud[0] = r[16].ud[0] | r[4].ud[0];
        word(call, r[17].uw[0] + 0x8) = r[2].uw[0];
        word(call, r[3].uw[0]) = r[16].uw[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x4);
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[2].ud[0] = sx(r[3].uw[0] + 0xc);
        word(call, r[3].uw[0] + 0x4) = r[18].uw[0];
        word(call, r[17].uw[0]) = r[2].uw[0];
        word(call, r[3].uw[0] + 0x8) = r[19].uw[0];
        r[19].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        word(call, r[3].uw[0]) = 0;
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(sceGifPkCnt, 0x2c);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkRef (DC 0x120840): the same code as sceVif1PkRef (one shared routine binds both).


    // sceGifPkEnd (DC 0x1208d8): the same code as sceGifPkCnt (one shared routine binds both).


    // sceGifPkReserve(): a leaf (no calls).
    // From DC 0x120950 sceGifPkReserve.
    SHARED_ROUTINE(sceGifPkReserve, SHARED_SIG(0xce2030d11bd54332ull, 0x14), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] << 2);
        r[5].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        word(call, r[4].uw[0]) = r[5].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkOpenGifTag(): a leaf (no calls).
    // From DC 0x120968 sceGifPkOpenGifTag.
    SHARED_ROUTINE(sceGifPkOpenGifTag, SHARED_SIG(0xd473c6bf060a457dull, 0x18), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[3].ud[0] = sx(r[2].uw[0] + 0x10);
        sq(call.ram, r[2].uw[0], &r[5]);
        word(call, r[4].uw[0]) = r[3].uw[0];
        word(call, r[4].uw[0] + 0xc) = r[2].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkCloseGifTag(): a leaf (no calls).
    // From DC 0x120980 sceGifPkCloseGifTag.
    SHARED_ROUTINE(sceGifPkCloseGifTag, SHARED_SIG(0x470bf054f2e04228ull, 0x9c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x78: goto L_0078;
        default: break;
        }
        r[10].ud[0] = r[4].ud[0] + 0;
        r[7].ud[0] = 0xc000;
        r[7].ud[0] = r[7].ud[0] << 44;
        r[8].ud[0] = sx(word(call, r[10].uw[0] + 0xc));
        r[5].ud[0] = 0x10;
        r[2].ud[0] = sx(word(call, r[10].uw[0]));
        r[6].ud[0] = dword(call, r[8].uw[0]);
        r[3].ud[0] = sx(r[2].uw[0] - r[8].uw[0]);
        r[9].ud[0] = r[2].ud[0] + 0;
        r[3].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 3));
        r[7].ud[0] = r[6].ud[0] & r[7].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] - 0x2);
        r[4].ud[0] = r[6].ud[0] >> 60;
        r[2].ud[0] = sx(r[3].uw[0] >> 1);
        if (r[4].ud[0] != 0) r[5].ud[0] = r[4].ud[0];
        if (r[7].ud[0] != 0) r[2].ud[0] = r[3].ud[0];
        if (r[5].ud[0] == 0)
        {
            call.ctx->pc = call.at(0x44);
            bozo_break(call.ram, call.ctx, call.rt, 0x7);
            goto L_0048;
        }
    L_0048:
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        word(call, r[10].uw[0] + 0xc) = 0;
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        r[3].ud[0] = r[9].ud[0] & 0xc;
        bozo::divu(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[5].uw[0]);
        r[2].ud[0] = call.ctx->lo;
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = r[2].ud[0] >> 32;
        r[6].ud[0] = r[6].ud[0] + r[2].ud[0];
        {
            const bool c = r[3].ud[0] == 0;
            dword(call, r[8].uw[0]) = r[6].ud[0];
            if (c)
                goto L_0094;
        }
    L_0078:
        word(call, r[9].uw[0]) = 0;
        r[9].ud[0] = sx(r[9].uw[0] + 0x4);
        r[2].ud[0] = r[9].ud[0] & 0xc;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x78)))
                return;
            goto L_0078;
        }
    L_0094:
        word(call, r[10].uw[0]) = r[9].uw[0];
        return;
    }
    SHARED_RESUMES(sceGifPkCloseGifTag, 0x78);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkAddGsAD(): a leaf (no calls).
    // From DC 0x120a20 sceGifPkAddGsAD.
    SHARED_ROUTINE(sceGifPkAddGsAD, SHARED_SIG(0xef9ef3f5f5b98155ull, 0x24), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[5].ud[0] = r[5].ud[0] << 32;
        r[5].ud[0] = r[5].ud[0] >> 32;
        dword(call, r[2].uw[0]) = r[6].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + 0x8);
        dword(call, r[2].uw[0]) = r[5].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + 0x8);
        word(call, r[4].uw[0]) = r[2].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceGifPkRefLoadImage(): it calls sceGifPkCnt, sceGifPkOpenGifTag, sceGifPkAddGsAD, sceGifPkCloseGifTag,
    // sceGifPkReserve, sceGifPkRef.
    // From DC 0x120a48 sceGifPkRefLoadImage.
    SHARED_ROUTINE(sceGifPkRefLoadImage, SHARED_SIG(0xda4a325ea43c3283ull, 0x1c0), calls, v0, "ggccccccchccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x7c: goto L_007c;
        case 0x88: goto L_0088;
        case 0xa8: goto L_00a8;
        case 0xc0: goto L_00c0;
        case 0xe4: goto L_00e4;
        case 0xf4: goto L_00f4;
        case 0xfc: goto L_00fc;
        case 0x138: goto L_0138;
        case 0x144: goto L_0144;
        case 0x184: goto L_0184;
        case 0x118: goto L_0118;
        default: break;
        }
        call.open(0xc0, saves);
        r[2].ud[0] = sx(call.hi(0));
        dword(call, call.sp() + 0xa0) = r[30].ud[0];
        r[3].ud[0] = sx(call.ref(0));
        r[30].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x90) = r[23].ud[0];
        dword(call, call.sp() + 0x80) = r[22].ud[0];
        r[23].ud[0] = r[9].ud[0] + 0;
        dword(call, call.sp() + 0x70) = r[21].ud[0];
        r[22].ud[0] = r[10].ud[0] + 0;
        dword(call, call.sp() + 0x60) = r[20].ud[0];
        r[21].ud[0] = r[8].ud[0] + 0;
        dword(call, call.sp() + 0x50) = r[19].ud[0];
        r[20].ud[0] = r[11].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[18].ud[0];
        r[19].ud[0] = r[6].ud[0] & 0xff;
        dword(call, call.sp() + 0x30) = r[17].ud[0];
        r[18].ud[0] = r[7].ud[0] & 0xffff;
        dword(call, call.sp() + 0x20) = r[16].ud[0];
        r[6].ud[0] = 0 + 0;
        dword(call, call.sp() + 0xb0) = r[31].ud[0];
        r[16].ud[0] = r[5].ud[0] & 0xffff;
        r[4].ud[0] = dword(call, call.ref(1));
        r[5].ud[0] = 0 + 0;
        r[12].ud[0] = dword(call, (call.ref(0) + 0x8));
        r[7].ud[0] = 0 + 0;
        dword(call, call.sp()) = r[4].ud[0];
        r[17].ud[0] = sx(word(call, call.sp() + 0xc0));
        r[4].ud[0] = r[30].ud[0] + 0;
        dword(call, call.sp() + 0x8) = r[12].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0x7c))) // sceGifPkCnt
            return;
    L_007c:
        lq(call.ram, call.sp(), &r[5]);
        r[4].ud[0] = r[30].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x88))) // sceGifPkOpenGifTag
            return;
    L_0088:
        r[16].ud[0] = r[16].ud[0] << 32;
        r[18].ud[0] = r[18].ud[0] << 48;
        r[16].ud[0] = r[16].ud[0] | r[18].ud[0];
        r[19].ud[0] = r[19].ud[0] << 56;
        r[6].ud[0] = r[16].ud[0] | r[19].ud[0];
        r[4].ud[0] = r[30].ud[0] + 0;
        r[5].ud[0] = 0x50;
        if (call.callGuest(8, call.callee(4), call.at(0xa8))) // sceGifPkAddGsAD
            return;
    L_00a8:
        r[22].ud[0] = r[22].ud[0] << 32;
        r[20].ud[0] = r[20].ud[0] << 48;
        r[6].ud[0] = r[22].ud[0] | r[20].ud[0];
        r[4].ud[0] = r[30].ud[0] + 0;
        r[5].ud[0] = 0x51;
        if (call.callGuest(8, call.callee(5), call.at(0xc0))) // sceGifPkAddGsAD
            return;
    L_00c0:
        r[2].ud[0] = sx(word(call, call.sp() + 0xc8));
        r[17].ud[0] = r[17].ud[0] << 32;
        r[17].ud[0] = r[17].ud[0] >> 32;
        r[4].ud[0] = r[30].ud[0] + 0;
        r[2].ud[0] = r[2].ud[0] << 32;
        r[5].ud[0] = 0x52;
        dword(call, call.sp() + 0x10) = r[2].ud[0];
        r[6].ud[0] = r[17].ud[0] | r[2].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xe4))) // sceGifPkAddGsAD
            return;
    L_00e4:
        r[4].ud[0] = r[30].ud[0] + 0;
        r[5].ud[0] = 0x53;
        r[6].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(7), call.at(0xf4))) // sceGifPkAddGsAD
            return;
    L_00f4:
        r[4].ud[0] = r[30].ud[0] + 0;
        if (call.callGuest(8, call.callee(8), call.at(0xfc))) // sceGifPkCloseGifTag
            return;
    L_00fc:
        {
            const bool c = r[23].ud[0] == 0;
            r[17].ud[0] = 0x7fff;
            if (c)
                goto L_0190;
        }
        r[19].ud[0] = sx(call.ref(9));
        r[19].ud[0] = r[19].ud[0] << 32;
        r[19].ud[0] = r[19].ud[0] | 0x8000;
        r[18].ud[0] = 0x8000;
        r[18].ud[0] = r[18].ud[0] << 44;
    L_0118:
        r[2].ud[0] = r[17].ud[0] < r[23].ud[0] ? 1 : 0;
        r[16].ud[0] = r[17].ud[0] + 0;
        if (r[2].ud[0] == 0) r[16].ud[0] = r[23].ud[0];
        r[4].ud[0] = r[30].ud[0] + 0;
        r[5].ud[0] = 0 + 0;
        r[6].ud[0] = 0 + 0;
        r[7].ud[0] = 0 + 0;
        if (call.callGuest(8, call.callee(10), call.at(0x138))) // sceGifPkCnt
            return;
    L_0138:
        r[4].ud[0] = r[30].ud[0] + 0;
        r[5].ud[0] = 4;
        if (call.callGuest(8, call.callee(11), call.at(0x144))) // sceGifPkReserve
            return;
    L_0144:
        r[3].ud[0] = r[16].ud[0] << 32;
        r[5].ud[0] = r[16].ud[0] ^ r[23].ud[0];
        r[3].ud[0] = r[3].ud[0] >> 32;
        r[6].ud[0] = r[16].ud[0] + 0;
        r[4].ud[0] = r[3].ud[0] | r[19].ud[0];
        dword(call, r[2].uw[0] + 0x8) = 0;
        r[3].ud[0] = r[3].ud[0] | r[18].ud[0];
        r[7].ud[0] = 0 + 0;
        if (r[5].ud[0] == 0) r[3].ud[0] = r[4].ud[0];
        r[8].ud[0] = 0 + 0;
        r[5].ud[0] = r[21].ud[0] + 0;
        dword(call, r[2].uw[0]) = r[3].ud[0];
        r[4].ud[0] = r[30].ud[0] + 0;
        r[9].ud[0] = 0 + 0;
        r[23].ud[0] = sx(r[23].uw[0] - r[16].uw[0]);
        if (call.callGuest(8, call.callee(12), call.at(0x184))) // sceGifPkRef
            return;
    L_0184:
        r[16].ud[0] = sx(r[16].uw[0] << 4);
        {
            const bool c = r[23].ud[0] != 0;
            r[21].ud[0] = sx(r[21].uw[0] + r[16].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x118)))
                    return;
                goto L_0118;
            }
        }
    L_0190:
        r[31].ud[0] = dword(call, call.sp() + 0xb0);
        r[30].ud[0] = dword(call, call.sp() + 0xa0);
        r[23].ud[0] = dword(call, call.sp() + 0x90);
        r[22].ud[0] = dword(call, call.sp() + 0x80);
        r[21].ud[0] = dword(call, call.sp() + 0x70);
        r[20].ud[0] = dword(call, call.sp() + 0x60);
        r[19].ud[0] = dword(call, call.sp() + 0x50);
        r[18].ud[0] = dword(call, call.sp() + 0x40);
        r[17].ud[0] = dword(call, call.sp() + 0x30);
        r[16].ud[0] = dword(call, call.sp() + 0x20);
        goto out;
    out:
        call.close(0xc0, saves);
    }
    SHARED_RESUMES(sceGifPkRefLoadImage, 0x7c, 0x88, 0xa8, 0xc0, 0xe4, 0xf4, 0xfc, 0x138, 0x144, 0x184, 0x118);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkInit (DC 0x120c08): the same code as sceGifPkInit (one shared routine binds both).


    // sceVif1PkReset (DC 0x120c18): the same code as sceGifPkReset (one shared routine binds both).


    // sceVif1PkTerminate (DC 0x120c28): the same code as sceGifPkTerminate (one shared routine binds both).


    // sceVif1PkCnt(): it calls sceVif1PkTerminate.
    // From DC 0x120c80 sceVif1PkCnt.
    SHARED_ROUTINE(sceVif1PkCnt, SHARED_SIG(0x81774121401ce6f4ull, 0x58), calls, v0, "ch")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        call.open(0x30, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp()) = r[16].ud[0];
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[16].ud[0] = r[5].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x1c))) // sceVif1PkTerminate
            return;
    L_001c:
        r[4].ud[0] = sx(word(call, r[17].uw[0]));
        r[3].ud[0] = sx(call.ref(1));
        r[16].ud[0] = r[16].ud[0] | r[3].ud[0];
        word(call, r[17].uw[0] + 0x8) = r[2].uw[0];
        word(call, r[4].uw[0]) = r[16].uw[0];
        r[4].ud[0] = sx(r[4].uw[0] + 0x4);
        word(call, r[17].uw[0] + 0xc) = 0;
        r[2].ud[0] = sx(r[4].uw[0] + 0x4);
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        word(call, r[17].uw[0]) = r[2].uw[0];
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        word(call, r[4].uw[0]) = 0;
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(sceVif1PkCnt, 0x1c);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkCall(): it calls sceVif1PkTerminate.
    // From DC 0x120d70 sceVif1PkCall.
    SHARED_ROUTINE(sceVif1PkCall, SHARED_SIG(0x62732bf59855c601ull, 0x70), calls, v0, "chg")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        call.open(0x40, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[17].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[18].ud[0] = r[5].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[31].ud[0];
        r[16].ud[0] = r[6].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // sceVif1PkTerminate
            return;
    L_0024:
        r[5].ud[0] = sx(word(call, r[17].uw[0]));
        r[3].ud[0] = sx(call.ref(1));
        r[16].ud[0] = r[16].ud[0] | r[3].ud[0];
        r[4].ud[0] = sx(call.hi(2));
        word(call, r[5].uw[0]) = r[16].uw[0];
        r[4].ud[0] = r[4].ud[0] | call.lo(2);
        r[5].ud[0] = sx(r[5].uw[0] + 0x4);
        r[18].ud[0] = r[18].ud[0] & r[4].ud[0];
        r[3].ud[0] = sx(r[5].uw[0] + 0x4);
        word(call, r[17].uw[0] + 0x8) = r[2].uw[0];
        word(call, r[5].uw[0]) = r[18].uw[0];
        word(call, r[17].uw[0]) = r[3].uw[0];
        word(call, r[17].uw[0] + 0xc) = 0;
        r[31].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(sceVif1PkCall, 0x24);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkEnd (DC 0x120de0): the same code as sceVif1PkCnt (one shared routine binds both).


    // sceVif1PkOpenDirectCode(): it calls sceVif1PkAlign.
    // From DC 0x120e38 sceVif1PkOpenDirectCode.
    SHARED_ROUTINE(sceVif1PkOpenDirectCode, SHARED_SIG(0x4f301b059b41cde9ull, 0x58), calls, v0, "chh")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        call.open(0x30, saves);
        r[6].ud[0] = 3;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = r[5].ud[0] + 0;
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[5].ud[0] = 2;
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // sceVif1PkAlign
            return;
    L_0024:
        r[5].ud[0] = sx(word(call, r[16].uw[0]));
        r[2].ud[0] = sx(call.ref(1));
        r[4].ud[0] = sx(call.ref(2));
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        r[3].ud[0] = sx(r[5].uw[0] + 0x4);
        if (r[17].ud[0] != 0) r[4].ud[0] = r[2].ud[0];
        word(call, r[16].uw[0]) = r[3].uw[0];
        word(call, r[16].uw[0] + 0xc) = r[5].uw[0];
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        word(call, r[5].uw[0]) = r[4].uw[0];
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(sceVif1PkOpenDirectCode, 0x24);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkCloseDirectCode(): a leaf (no calls).
    // From DC 0x120e90 sceVif1PkCloseDirectCode.
    SHARED_ROUTINE(sceVif1PkCloseDirectCode, SHARED_SIG(0x3e6f38ffdaedb0e0ull, 0x2c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[5].ud[0] = sx(word(call, r[4].uw[0] + 0xc));
        r[2].ud[0] = sx(r[2].uw[0] - 0x4);
        word(call, r[4].uw[0] + 0xc) = 0;
        r[2].ud[0] = sx(r[2].uw[0] - r[5].uw[0]);
        r[3].ud[0] = sx(word(call, r[5].uw[0]));
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[2].uw[0]) >> 2));
        r[2].ud[0] = sx(r[2].uw[0] >> 2);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        word(call, r[5].uw[0]) = r[3].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkOpenGifTag(): a leaf (no calls).
    // From DC 0x120ec0 sceVif1PkOpenGifTag.
    SHARED_ROUTINE(sceVif1PkOpenGifTag, SHARED_SIG(0x5b81171b2a397cf5ull, 0x18), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[3].ud[0] = sx(r[2].uw[0] + 0x10);
        sq(call.ram, r[2].uw[0], &r[5]);
        word(call, r[4].uw[0]) = r[3].uw[0];
        word(call, r[4].uw[0] + 0x14) = r[2].uw[0];
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkCloseGifTag(): a leaf (no calls).
    // From DC 0x120ed8 sceVif1PkCloseGifTag.
    SHARED_ROUTINE(sceVif1PkCloseGifTag, SHARED_SIG(0x7e63ad5d811f1cb8ull, 0x9c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x78: goto L_0078;
        default: break;
        }
        r[10].ud[0] = r[4].ud[0] + 0;
        r[7].ud[0] = 0xc000;
        r[7].ud[0] = r[7].ud[0] << 44;
        r[8].ud[0] = sx(word(call, r[10].uw[0] + 0x14));
        r[5].ud[0] = 0x10;
        r[2].ud[0] = sx(word(call, r[10].uw[0]));
        r[6].ud[0] = dword(call, r[8].uw[0]);
        r[3].ud[0] = sx(r[2].uw[0] - r[8].uw[0]);
        r[9].ud[0] = r[2].ud[0] + 0;
        r[3].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 3));
        r[7].ud[0] = r[6].ud[0] & r[7].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] - 0x2);
        r[4].ud[0] = r[6].ud[0] >> 60;
        r[2].ud[0] = sx(r[3].uw[0] >> 1);
        if (r[4].ud[0] != 0) r[5].ud[0] = r[4].ud[0];
        if (r[7].ud[0] != 0) r[2].ud[0] = r[3].ud[0];
        if (r[5].ud[0] == 0)
        {
            call.ctx->pc = call.at(0x44);
            bozo_break(call.ram, call.ctx, call.rt, 0x7);
            goto L_0048;
        }
    L_0048:
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        word(call, r[10].uw[0] + 0x14) = 0;
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        r[3].ud[0] = r[9].ud[0] & 0xc;
        bozo::divu(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[5].uw[0]);
        r[2].ud[0] = call.ctx->lo;
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = r[2].ud[0] >> 32;
        r[6].ud[0] = r[6].ud[0] + r[2].ud[0];
        {
            const bool c = r[3].ud[0] == 0;
            dword(call, r[8].uw[0]) = r[6].ud[0];
            if (c)
                goto L_0094;
        }
    L_0078:
        word(call, r[9].uw[0]) = 0;
        r[9].ud[0] = sx(r[9].uw[0] + 0x4);
        r[2].ud[0] = r[9].ud[0] & 0xc;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x78)))
                return;
            goto L_0078;
        }
    L_0094:
        word(call, r[10].uw[0]) = r[9].uw[0];
        return;
    }
    SHARED_RESUMES(sceVif1PkCloseGifTag, 0x78);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkReserve (DC 0x120f78): the same code as sceGifPkReserve (one shared routine binds both).


    // sceVif1PkAlign(): a leaf (no calls).
    // From DC 0x120f90 sceVif1PkAlign.
    SHARED_ROUTINE(sceVif1PkAlign, SHARED_SIG(0xe88104d6b349dc20ull, 0x7c), leaf, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        default: break;
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x2);
        r[3].ud[0] = 0x20;
        r[5].ud[0] = r[5].ud[0] & 0x1f;
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(r[3].uw[0] - r[5].uw[0]);
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        r[5].ud[0] = sx(word(call, r[4].uw[0]));
        r[7].ud[0] = sx(r[2].uw[0] >> (r[3].uw[0] & 31));
        r[2].ud[0] = ~(0 | r[7].ud[0]);
        r[6].ud[0] = sx(r[6].uw[0] << 2);
        r[2].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[6].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = r[6].ud[0] < r[5].ud[0] ? 1 : 0;
        {
            const bool c = r[3].ud[0] == 0;
            r[2].ud[0] = sx(r[6].uw[0] + 0x1);
            if (c)
                goto L_0040;
        }
        r[6].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
    L_0040:
        r[2].ud[0] = r[5].ud[0] < r[6].ud[0] ? 1 : 0;
        {
            const bool c = r[2].ud[0] == 0;
            r[3].ud[0] = sx(r[5].uw[0] + 0x4);
            if (c)
                goto L_0074;
        }
        word(call, r[5].uw[0]) = 0;
        goto L_0064;
    L_0058:
        r[5].ud[0] = r[3].ud[0] + 0;
        r[3].ud[0] = sx(r[5].uw[0] + 0x4);
        word(call, r[5].uw[0]) = 0;
    L_0064:
        word(call, r[4].uw[0]) = r[3].uw[0];
        r[2].ud[0] = r[3].ud[0] < r[6].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x58)))
                return;
            goto L_0058;
        }
    L_0074:
        return;
    }
    SHARED_RESUMES(sceVif1PkAlign, 0x58);
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVif1PkAddGsAD(): a leaf (no calls).
    // From DC 0x121028 sceVif1PkAddGsAD.
    SHARED_ROUTINE(sceVif1PkAddGsAD, SHARED_SIG(0xf6c6d488c1f3fd63ull, 0x30), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(word(call, r[4].uw[0]));
        r[3].ud[0] = r[6].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(sd(r[3].ud[0]) >> 32);
        r[6].ud[0] = static_cast<uint64_t>(sd(r[6].ud[0]) >> 32);
        word(call, r[2].uw[0]) = r[3].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + 0x4);
        r[3].ud[0] = sx(r[2].uw[0] + 0xc);
        word(call, r[2].uw[0]) = r[6].uw[0];
        word(call, r[4].uw[0]) = r[3].uw[0];
        word(call, r[2].uw[0] + 0x4) = r[5].uw[0];
        word(call, r[2].uw[0] + 0x8) = 0;
        return;
    }
    // DC_REPLACED in DC:  the port's native renderer builds its packets

    // sceVu0MulMatrix(): a leaf (no calls).
    // From DC 0x1215b8 sceVu0MulMatrix.
    SHARED_ROUTINE(sceVu0MulMatrix, SHARED_SIG(0x4ac21d0845958979ull, 0x44), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        lq(call.ram, r[5].uw[0], &vf[4]);
        lq(call.ram, (r[5].uw[0] + 0x10), &vf[5]);
        lq(call.ram, (r[5].uw[0] + 0x20), &vf[6]);
        lq(call.ram, (r[5].uw[0] + 0x30), &vf[7]);
        r[7].ud[0] = 4;
    L_0014:
        lq(call.ram, r[6].uw[0], &vf[8]);
        bozo::vu0::mul(call.ctx, acc, vf[4], bozo::vu0::bc(vf[8], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[5], bozo::vu0::bc(vf[8], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[6], bozo::vu0::bc(vf[8], 2), 15);
        bozo::vu0::madd(call.ctx, vf[9], acc, vf[7], bozo::vu0::bc(vf[8], 3), 15);
        sq(call.ram, r[4].uw[0], &vf[9]);
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[6].ud[0] = sx(r[6].uw[0] + 0x10);
        {
            const bool c = 0 != r[7].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x10);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x14)))
                    return;
                goto L_0014;
            }
        }
        return;
    }
    SHARED_RESUMES(sceVu0MulMatrix, 0x14);

    // sceVu0DivVector(): a leaf (no calls).
    // From DC 0x121738 sceVu0DivVector.
    SHARED_ROUTINE(sceVu0DivVector, SHARED_SIG(0xa9d232a9a00a9ae0ull, 0x20), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        lq(call.ram, r[5].uw[0], &vf[4]);
        r[8].ud[0] = sx(f[12]);
        std::memcpy(&vf[5], &r[8], 16);
        call.ctx->vu0_q_bits = bozo::vu0::div(call.ctx, vf[0].u[3], vf[5].u[0]);
        /* vwaitq: Q is ready at once */
        bozo::vu0::mul(call.ctx, vf[4], vf[4], bozo::vu0::broadcast(call.ctx->vu0_q_bits), 15);
        sq(call.ram, r[4].uw[0], &vf[4]);
        return;
    }

    // sceVu0DivVectorXYZ(): a leaf (no calls).
    // From DC 0x121758 sceVu0DivVectorXYZ.
    SHARED_ROUTINE(sceVu0DivVectorXYZ, SHARED_SIG(0x173f7f8465ee5280ull, 0x20), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        lq(call.ram, r[5].uw[0], &vf[4]);
        r[8].ud[0] = sx(f[12]);
        std::memcpy(&vf[5], &r[8], 16);
        call.ctx->vu0_q_bits = bozo::vu0::div(call.ctx, vf[0].u[3], vf[5].u[0]);
        /* vwaitq: Q is ready at once */
        bozo::vu0::mul(call.ctx, vf[4], vf[4], bozo::vu0::broadcast(call.ctx->vu0_q_bits), 14);
        sq(call.ram, r[4].uw[0], &vf[4]);
        return;
    }

    // sceVu0InterVector(): a leaf (no calls).
    // From DC 0x121778 sceVu0InterVector.
    SHARED_ROUTINE(sceVu0InterVector, SHARED_SIG(0x2d6d321c7808e697ull, 0x28), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        lq(call.ram, r[5].uw[0], &vf[4]);
        lq(call.ram, r[6].uw[0], &vf[5]);
        r[8].ud[0] = sx(f[12]);
        std::memcpy(&vf[6], &r[8], 16);
        bozo::vu0::add(call.ctx, vf[7], vf[0], bozo::vu0::bc(vf[0], 3), 8);
        bozo::vu0::sub(call.ctx, vf[8], vf[7], vf[6], 8);
        bozo::vu0::mul(call.ctx, acc, vf[4], bozo::vu0::bc(vf[6], 0), 15);
        bozo::vu0::madd(call.ctx, vf[9], acc, vf[5], bozo::vu0::bc(vf[8], 0), 15);
        sq(call.ram, r[4].uw[0], &vf[9]);
        return;
    }

    // sceVu0MulVector(): a leaf (no calls).
    // From DC 0x1217d0 sceVu0MulVector.
    SHARED_ROUTINE(sceVu0MulVector, SHARED_SIG(0xec90576f79f3a8c6ull, 0x14), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        lq(call.ram, r[6].uw[0], &vf[5]);
        bozo::vu0::mul(call.ctx, vf[6], vf[4], vf[5], 15);
        sq(call.ram, r[4].uw[0], &vf[6]);
        return;
    }

    // sceVu0FTOI4Vector(): a leaf (no calls).
    // From DC 0x121868 sceVu0FTOI4Vector.
    SHARED_ROUTINE(sceVu0FTOI4Vector, SHARED_SIG(0x3dcec9697ce33d17ull, 0x10), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::ftoi(vf[5], vf[4], 15, 4);
        sq(call.ram, r[4].uw[0], &vf[5]);
        return;
    }

    // sceVu0FTOI0Vector(): a leaf (no calls).
    // From DC 0x121878 sceVu0FTOI0Vector.
    SHARED_ROUTINE(sceVu0FTOI0Vector, SHARED_SIG(0xd94b280c53b36922ull, 0x10), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::ftoi(vf[5], vf[4], 15, 0);
        sq(call.ram, r[4].uw[0], &vf[5]);
        return;
    }

    // sceVu0ITOF4Vector(): a leaf (no calls).
    // From DC 0x121888 sceVu0ITOF4Vector.
    SHARED_ROUTINE(sceVu0ITOF4Vector, SHARED_SIG(0x055cf979cd2e1bd7ull, 0x10), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::itof(vf[5], vf[4], 15, 4);
        sq(call.ram, r[4].uw[0], &vf[5]);
        return;
    }

    // sceVu0ITOF0Vector(): a leaf (no calls).
    // From DC 0x121898 sceVu0ITOF0Vector.
    SHARED_ROUTINE(sceVu0ITOF0Vector, SHARED_SIG(0x7535721a6a61bce2ull, 0x10), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::itof(vf[5], vf[4], 15, 0);
        sq(call.ram, r[4].uw[0], &vf[5]);
        return;
    }

    // _sceVu0ecossin(): a leaf (no calls).
    // From DC 0x1218d0 _sceVu0ecossin.
    SHARED_ROUTINE(_sceVu0ecossin, SHARED_SIG(0x7f2d887c28f2626full, 0x74), leaf, v0, "g")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        r[8].ud[0] = sx(call.hi(0));
        r[8].ud[0] = sx(call.ref(0));
        lq(call.ram, r[8].uw[0], &vf[5]);
        bozo::vu0::mr32(vf[6], vf[6], 1);
        bozo::vu0::add(call.ctx, vf[4], vf[0], bozo::vu0::bc(vf[6], 0), 8);
        bozo::vu0::mul(call.ctx, vf[6], vf[6], vf[6], 8);
        bozo::vu0::mul(call.ctx, vf[4], vf[4], bozo::vu0::bc(vf[0], 0), 7);
        bozo::vu0::mul(call.ctx, vf[8], vf[5], bozo::vu0::bc(vf[6], 3), 15);
        bozo::vu0::sub(call.ctx, vf[5], vf[0], vf[0], 15);
        bozo::vu0::mul(call.ctx, vf[8], vf[8], bozo::vu0::bc(vf[6], 0), 15);
        bozo::vu0::mul(call.ctx, vf[8], vf[8], bozo::vu0::bc(vf[6], 0), 14);
        bozo::vu0::add(call.ctx, vf[4], vf[4], bozo::vu0::bc(vf[8], 3), 8);
        bozo::vu0::mul(call.ctx, vf[8], vf[8], bozo::vu0::bc(vf[6], 0), 12);
        bozo::vu0::add(call.ctx, vf[4], vf[4], bozo::vu0::bc(vf[8], 2), 8);
        bozo::vu0::mul(call.ctx, vf[8], vf[8], bozo::vu0::bc(vf[6], 0), 8);
        bozo::vu0::add(call.ctx, vf[4], vf[4], bozo::vu0::bc(vf[8], 1), 8);
        bozo::vu0::add(call.ctx, vf[4], vf[4], bozo::vu0::bc(vf[8], 0), 8);
        bozo::vu0::add(call.ctx, vf[4], vf[5], bozo::vu0::bc(vf[4], 0), 12);
        bozo::vu0::mul(call.ctx, vf[7], vf[4], vf[4], 8);
        bozo::vu0::sub(call.ctx, vf[7], vf[0], bozo::vu0::bc(vf[7], 0), 1);
        call.ctx->vu0_q_bits = bozo::vu0::sqrt(call.ctx, vf[7].u[3]);
        /* vwaitq: Q is ready at once */
        {
            const bool c = r[7].ud[0] != 0;
            bozo::vu0::add(call.ctx, vf[7], vf[0], bozo::vu0::broadcast(call.ctx->vu0_q_bits), 8);
            if (c)
                goto L_0068;
        }
        bozo::vu0::add(call.ctx, vf[4], vf[5], bozo::vu0::bc(vf[7], 0), 8);
        goto L_006c;
    L_0068:
        bozo::vu0::sub(call.ctx, vf[4], vf[5], bozo::vu0::bc(vf[7], 0), 8);
    L_006c:
        return;
    }

    // sceVu0RotMatrixZ(): it calls _sceVu0ecossin.
    // From DC 0x121948 sceVu0RotMatrixZ.
    SHARED_ROUTINE(sceVu0RotMatrixZ, SHARED_SIG(0x65c380dbb13bb4ceull, 0xa4), calls, v0, "glc")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0x74: goto L_0074;
        default: break;
        }
        f[0] = 0;
        {
            // c.lt.s f12, f0: against 0, before f0 becomes pi/2 (the branch tests it below).
            const bool negative = bozo::ps2f::lt(f[12], f[0]);
            r[1].ud[0] = sx(call.hi(0));
            r[1].ud[0] = r[1].ud[0] | call.lo(0);
            f[0] = r[1].uw[0];
            call.leaveCondition(negative);
            if (!negative)
                goto L_0028;
        }
        f[12] = bozo::fadd(call.ctx, f[0], f[12]);
        r[7].ud[0] = 1;
        goto L_0030;
    L_0028:
        f[12] = bozo::fsub(call.ctx, f[0], f[12]);
        r[7].ud[0] = 0 + 0;
    L_0030:
        r[8].ud[0] = sx(f[12]);
        std::memcpy(&vf[6], &r[8], 16);
        r[6].ud[0] = r[31].ud[0] + 0;
        if (call.callGuest(8, call.callee(2), call.at(0x44))) // _sceVu0ecossin
            return;
    L_0044:
        r[31].ud[0] = r[6].ud[0] + 0;
        bozo::vu0::move(vf[6], vf[5], 15);
        bozo::vu0::move(vf[7], vf[5], 15);
        bozo::vu0::move(vf[9], vf[0], 15);
        bozo::vu0::sub(call.ctx, vf[9], vf[9], vf[9], 14);
        bozo::vu0::mr32(vf[8], vf[9], 15);
        bozo::vu0::sub(call.ctx, vf[4], vf[4], vf[4], 3);
        bozo::vu0::add(call.ctx, vf[6], vf[5], bozo::vu0::bc(vf[4], 0), 4);
        bozo::vu0::add(call.ctx, vf[6], vf[5], bozo::vu0::bc(vf[4], 1), 8);
        bozo::vu0::sub(call.ctx, vf[7], vf[5], bozo::vu0::bc(vf[4], 0), 8);
        bozo::vu0::add(call.ctx, vf[7], vf[5], bozo::vu0::bc(vf[4], 1), 4);
        r[7].ud[0] = 4;
    L_0074:
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::mul(call.ctx, acc, vf[6], bozo::vu0::bc(vf[4], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[7], bozo::vu0::bc(vf[4], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[8], bozo::vu0::bc(vf[4], 2), 15);
        bozo::vu0::madd(call.ctx, vf[5], acc, vf[9], bozo::vu0::bc(vf[4], 3), 15);
        sq(call.ram, r[4].uw[0], &vf[5]);
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[5].ud[0] = sx(r[5].uw[0] + 0x10);
        {
            const bool c = 0 != r[7].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x10);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x74)))
                    return;
                goto L_0074;
            }
        }
        return;
    }
    SHARED_RESUMES(sceVu0RotMatrixZ, 0x44, 0x74);

    // sceVu0RotMatrixX(): it calls _sceVu0ecossin.
    // From DC 0x1219f0 sceVu0RotMatrixX.
    SHARED_ROUTINE(sceVu0RotMatrixX, SHARED_SIG(0x0d5fd2560eebea0bull, 0xa8), calls, v0, "glc")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0x78: goto L_0078;
        default: break;
        }
        f[0] = 0;
        {
            // c.lt.s f12, f0: against 0, before f0 becomes pi/2 (the branch tests it below).
            const bool negative = bozo::ps2f::lt(f[12], f[0]);
            r[1].ud[0] = sx(call.hi(0));
            r[1].ud[0] = r[1].ud[0] | call.lo(0);
            f[0] = r[1].uw[0];
            call.leaveCondition(negative);
            if (!negative)
                goto L_0028;
        }
        f[12] = bozo::fadd(call.ctx, f[0], f[12]);
        r[7].ud[0] = 1;
        goto L_0030;
    L_0028:
        f[12] = bozo::fsub(call.ctx, f[0], f[12]);
        r[7].ud[0] = 0 + 0;
    L_0030:
        r[8].ud[0] = sx(f[12]);
        std::memcpy(&vf[6], &r[8], 16);
        r[6].ud[0] = r[31].ud[0] + 0;
        if (call.callGuest(8, call.callee(2), call.at(0x44))) // _sceVu0ecossin
            return;
    L_0044:
        r[31].ud[0] = r[6].ud[0] + 0;
        bozo::vu0::move(vf[6], vf[5], 15);
        bozo::vu0::move(vf[7], vf[5], 15);
        bozo::vu0::move(vf[8], vf[5], 15);
        bozo::vu0::move(vf[9], vf[5], 15);
        bozo::vu0::add(call.ctx, vf[6], vf[5], bozo::vu0::bc(vf[0], 3), 8);
        bozo::vu0::add(call.ctx, vf[9], vf[5], bozo::vu0::bc(vf[0], 3), 1);
        bozo::vu0::sub(call.ctx, vf[4], vf[4], vf[4], 3);
        bozo::vu0::add(call.ctx, vf[7], vf[5], bozo::vu0::bc(vf[4], 0), 2);
        bozo::vu0::add(call.ctx, vf[7], vf[5], bozo::vu0::bc(vf[4], 1), 4);
        bozo::vu0::sub(call.ctx, vf[8], vf[5], bozo::vu0::bc(vf[4], 0), 4);
        bozo::vu0::add(call.ctx, vf[8], vf[5], bozo::vu0::bc(vf[4], 1), 2);
        r[7].ud[0] = 4;
    L_0078:
        lq(call.ram, r[5].uw[0], &vf[4]);
        bozo::vu0::mul(call.ctx, acc, vf[6], bozo::vu0::bc(vf[4], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[7], bozo::vu0::bc(vf[4], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[8], bozo::vu0::bc(vf[4], 2), 15);
        bozo::vu0::madd(call.ctx, vf[5], acc, vf[9], bozo::vu0::bc(vf[4], 3), 15);
        sq(call.ram, r[4].uw[0], &vf[5]);
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[5].ud[0] = sx(r[5].uw[0] + 0x10);
        {
            const bool c = 0 != r[7].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x10);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x78)))
                    return;
                goto L_0078;
            }
        }
        return;
    }
    SHARED_RESUMES(sceVu0RotMatrixX, 0x44, 0x78);

    // sceVu0RotMatrix(): it calls sceVu0RotMatrixZ, sceVu0RotMatrixY.
    // From DC 0x121b40 sceVu0RotMatrix.
    SHARED_ROUTINE(sceVu0RotMatrix, SHARED_SIG(0xc5d4af6b7061f08cull, 0x50), calls, v0, "cct")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        default: break;
        }
        call.open(0x30, saves);
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        dword(call, call.sp()) = r[16].ud[0];
        r[17].ud[0] = r[6].ud[0] + 0;
        dword(call, call.sp() + 0x20) = r[31].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        f[12] = word(call, r[17].uw[0] + 0x8);
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // sceVu0RotMatrixZ
            return;
    L_0020:
        f[12] = word(call, r[17].uw[0] + 0x4);
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[16].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x30))) // sceVu0RotMatrixY
            return;
    L_0030:
        r[4].ud[0] = r[16].ud[0] + 0;
        f[12] = word(call, r[17].uw[0]);
        r[31].ud[0] = dword(call, call.sp() + 0x20);
        r[5].ud[0] = r[4].ud[0] + 0;
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x30);
        call.tailCallRef(2); // sceVu0RotMatrixX, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(sceVu0RotMatrix, 0x20, 0x30);

    // sceVu0ClampVector(): a leaf (no calls).
    // From DC 0x121b90 sceVu0ClampVector.
    SHARED_ROUTINE(sceVu0ClampVector, SHARED_SIG(0x859a24a30a650b71ull, 0x24), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        r[8].ud[0] = sx(f[12]);
        r[9].ud[0] = sx(f[13]);
        lq(call.ram, r[5].uw[0], &vf[6]);
        std::memcpy(&vf[4], &r[8], 16);
        std::memcpy(&vf[5], &r[9], 16);
        bozo::vu0::max(vf[6], vf[6], bozo::vu0::bc(vf[4], 0), 15);
        bozo::vu0::mini(vf[6], vf[6], bozo::vu0::bc(vf[5], 0), 15);
        sq(call.ram, r[4].uw[0], &vf[6]);
        return;
    }

    // sceVu0NormalLightMatrix(): it calls sceVu0ScaleVector, sceVu0Normalize, sceVu0TransposeMatrix.
    // From DC 0x121c68 sceVu0NormalLightMatrix.
    SHARED_ROUTINE(sceVu0NormalLightMatrix, SHARED_SIG(0xc7041bd9c4a845b1ull, 0xc0), calls, v0, "hcccccchc")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x44: goto L_0044;
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0x70: goto L_0070;
        case 0x7c: goto L_007c;
        case 0xa4: goto L_00a4;
        default: break;
        }
        call.open(0x60, saves);
        word(call, call.sp() + 0x50) = f[20];
        r[1].ud[0] = sx(call.ref(0));
        f[20] = r[1].uw[0];
        dword(call, call.sp() + 0x10) = r[16].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[18].ud[0];
        dword(call, call.sp() + 0x20) = r[17].ud[0];
        r[18].ud[0] = r[7].ud[0] + 0;
        r[17].ud[0] = r[6].ud[0] + 0;
        f[12] = f[20];
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // sceVu0ScaleVector
            return;
    L_0038:
        r[4].ud[0] = r[16].ud[0] + 0;
        r[5].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(2), call.at(0x44))) // sceVu0Normalize
            return;
    L_0044:
        r[5].ud[0] = r[17].ud[0] + 0;
        f[12] = f[20];
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(3), call.at(0x54))) // sceVu0ScaleVector
            return;
    L_0054:
        r[4].ud[0] = sx(r[16].uw[0] + 0x10);
        r[5].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(4), call.at(0x60))) // sceVu0Normalize
            return;
    L_0060:
        r[5].ud[0] = r[18].ud[0] + 0;
        f[12] = f[20];
        r[4].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(5), call.at(0x70))) // sceVu0ScaleVector
            return;
    L_0070:
        r[4].ud[0] = sx(r[16].uw[0] + 0x20);
        r[5].ud[0] = r[29].ud[0] + 0;
        if (call.callGuest(8, call.callee(6), call.at(0x7c))) // sceVu0Normalize
            return;
    L_007c:
        f[0] = 0;
        r[4].ud[0] = r[16].ud[0] + 0;
        r[1].ud[0] = sx(call.ref(7));
        f[1] = r[1].uw[0];
        r[5].ud[0] = r[4].ud[0] + 0;
        word(call, r[16].uw[0] + 0x30) = f[0];
        word(call, r[16].uw[0] + 0x3c) = f[1];
        word(call, r[16].uw[0] + 0x38) = f[0];
        word(call, r[16].uw[0] + 0x34) = f[0];
        if (call.callGuest(8, call.callee(8), call.at(0xa4))) // sceVu0TransposeMatrix
            return;
    L_00a4:
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[18].ud[0] = dword(call, call.sp() + 0x30);
        r[17].ud[0] = dword(call, call.sp() + 0x20);
        r[16].ud[0] = dword(call, call.sp() + 0x10);
        f[20] = word(call, call.sp() + 0x50);
        goto out;
    out:
        call.close(0x60, saves);
    }
    SHARED_RESUMES(sceVu0NormalLightMatrix, 0x38, 0x44, 0x54, 0x60, 0x70, 0x7c, 0xa4);

    // sceVu0LightColorMatrix(): it calls sceVu0CopyVector.
    // From DC 0x121d28 sceVu0LightColorMatrix.
    SHARED_ROUTINE(sceVu0LightColorMatrix, SHARED_SIG(0x371dbaf2bf48fc7aull, 0x68), calls, v0, "ccct")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x38: goto L_0038;
        case 0x44: goto L_0044;
        default: break;
        }
        call.open(0x50, saves);
        dword(call, call.sp()) = r[16].ud[0];
        r[16].ud[0] = r[4].ud[0] + 0;
        dword(call, call.sp() + 0x30) = r[19].ud[0];
        dword(call, call.sp() + 0x20) = r[18].ud[0];
        r[19].ud[0] = r[8].ud[0] + 0;
        dword(call, call.sp() + 0x10) = r[17].ud[0];
        r[18].ud[0] = r[7].ud[0] + 0;
        dword(call, call.sp() + 0x40) = r[31].ud[0];
        r[17].ud[0] = r[6].ud[0] + 0;
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // sceVu0CopyVector
            return;
    L_002c:
        r[5].ud[0] = r[17].ud[0] + 0;
        r[4].ud[0] = sx(r[16].uw[0] + 0x10);
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // sceVu0CopyVector
            return;
    L_0038:
        r[5].ud[0] = r[18].ud[0] + 0;
        r[4].ud[0] = sx(r[16].uw[0] + 0x20);
        if (call.callGuest(8, call.callee(2), call.at(0x44))) // sceVu0CopyVector
            return;
    L_0044:
        r[4].ud[0] = sx(r[16].uw[0] + 0x30);
        r[5].ud[0] = r[19].ud[0] + 0;
        r[31].ud[0] = dword(call, call.sp() + 0x40);
        r[19].ud[0] = dword(call, call.sp() + 0x30);
        r[18].ud[0] = dword(call, call.sp() + 0x20);
        r[17].ud[0] = dword(call, call.sp() + 0x10);
        r[16].ud[0] = dword(call, call.sp());
        r[29].ud[0] = sx(call.sp() + 0x50);
        call.tailCallRef(3); // sceVu0CopyVector, a tail call (it returns to the caller)
        return;
    }
    SHARED_RESUMES(sceVu0LightColorMatrix, 0x2c, 0x38, 0x44);

    // sceVu0ViewScreenMatrix(): it calls sceVu0UnitMatrix, sceVu0MulMatrix.
    // From DC 0x121d90 sceVu0ViewScreenMatrix.
    SHARED_ROUTINE(sceVu0ViewScreenMatrix, SHARED_SIG(0x73f747decdfe01cdull, 0x104), calls, v0, "chcc")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        static constexpr std::initializer_list<Call::Save> saves = {};
        switch (call.fromOffset())
        {
        case 0x88: goto L_0088;
        case 0xb0: goto L_00b0;
        case 0xd8: goto L_00d8;
        default: break;
        }
        call.open(0xa0, saves);
        f[0] = f[17] ^ 0x80000000;
        word(call, call.sp() + 0x60) = f[20];
        f[20] = f[18] ^ 0x80000000;
        f[1] = word(call, call.sp() + 0xa0);
        word(call, call.sp() + 0x68) = f[21];
        f[0] = bozo::fadd(call.ctx, f[0], f[18]);
        f[21] = bozo::fmul(call.ctx, f[1], f[19]);
        dword(call, call.sp() + 0x40) = r[16].ud[0];
        f[20] = bozo::fmul(call.ctx, f[20], f[19]);
        r[16].ud[0] = r[4].ud[0] + 0;
        f[17] = bozo::fmul(call.ctx, f[17], f[1]);
        word(call, call.sp() + 0x90) = f[26];
        f[19] = f[19] ^ 0x80000000;
        word(call, call.sp() + 0x88) = f[25];
        f[21] = bozo::fmul(call.ctx, f[21], f[0]);
        word(call, call.sp() + 0x80) = f[24];
        f[20] = bozo::fadd(call.ctx, f[20], f[17]);
        word(call, call.sp() + 0x78) = f[23];
        f[19] = bozo::fadd(call.ctx, f[19], f[1]);
        word(call, call.sp() + 0x70) = f[22];
        f[22] = f[12];
        f[24] = f[13];
        f[23] = f[14];
        f[26] = f[15];
        f[21] = bozo::fdiv(call.ctx, f[21], f[19]);
        f[20] = bozo::fdiv(call.ctx, f[20], f[19]);
        dword(call, call.sp() + 0x50) = r[31].ud[0];
        f[25] = f[16];
        if (call.callGuest(8, call.callee(0), call.at(0x88))) // sceVu0UnitMatrix
            return;
    L_0088:
        r[1].ud[0] = sx(call.ref(1));
        f[0] = r[1].uw[0];
        r[4].ud[0] = r[29].ud[0] + 0;
        word(call, r[16].uw[0] + 0x14) = f[22];
        word(call, r[16].uw[0]) = f[22];
        word(call, r[16].uw[0] + 0x28) = 0;
        word(call, r[16].uw[0] + 0x3c) = 0;
        word(call, r[16].uw[0] + 0x2c) = f[0];
        word(call, r[16].uw[0] + 0x38) = f[0];
        if (call.callGuest(8, call.callee(2), call.at(0xb0))) // sceVu0UnitMatrix
            return;
    L_00b0:
        r[4].ud[0] = r[16].ud[0] + 0;
        word(call, call.sp()) = f[24];
        word(call, call.sp() + 0x14) = f[23];
        r[5].ud[0] = r[29].ud[0] + 0;
        word(call, call.sp() + 0x28) = f[21];
        r[6].ud[0] = r[4].ud[0] + 0;
        word(call, call.sp() + 0x30) = f[26];
        word(call, call.sp() + 0x34) = f[25];
        word(call, call.sp() + 0x38) = f[20];
        if (call.callGuest(8, call.callee(3), call.at(0xd8))) // sceVu0MulMatrix
            return;
    L_00d8:
        r[31].ud[0] = dword(call, call.sp() + 0x50);
        r[16].ud[0] = dword(call, call.sp() + 0x40);
        f[26] = word(call, call.sp() + 0x90);
        f[25] = word(call, call.sp() + 0x88);
        f[24] = word(call, call.sp() + 0x80);
        f[23] = word(call, call.sp() + 0x78);
        f[22] = word(call, call.sp() + 0x70);
        f[21] = word(call, call.sp() + 0x68);
        f[20] = word(call, call.sp() + 0x60);
        goto out;
    out:
        call.close(0xa0, saves);
    }
    SHARED_RESUMES(sceVu0ViewScreenMatrix, 0x88, 0xb0, 0xd8);

    // sceVu0DropShadowMatrix(): a leaf (no calls).
    // From DC 0x121e98 sceVu0DropShadowMatrix.
    SHARED_ROUTINE(sceVu0DropShadowMatrix, SHARED_SIG(0x632c07fc22de02c0ull, 0x190), leaf, v0, "hh")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        f[16] = f[12];
        {
            const bool c = r[6].ud[0] == 0;
            f[15] = f[13];
            if (c)
                goto L_00b0;
        }
        f[1] = word(call, r[5].uw[0]);
        f[2] = word(call, r[5].uw[0] + 0x4);
        f[9] = bozo::fmul(call.ctx, f[16], f[1]);
        f[3] = word(call, r[5].uw[0] + 0x8);
        f[10] = bozo::fmul(call.ctx, f[15], f[2]);
        r[1].ud[0] = sx(call.ref(0));
        f[5] = r[1].uw[0];
        f[6] = bozo::fmul(call.ctx, f[14], f[3]);
        word(call, r[4].uw[0] + 0xc) = f[16];
        f[7] = f[1] ^ 0x80000000;
        word(call, r[4].uw[0] + 0x1c) = f[15];
        f[0] = bozo::fadd(call.ctx, f[9], f[10]);
        word(call, r[4].uw[0] + 0x2c) = f[14];
        f[4] = f[2] ^ 0x80000000;
        word(call, r[4].uw[0] + 0x30) = f[7];
        f[8] = f[3] ^ 0x80000000;
        f[0] = bozo::fadd(call.ctx, f[0], f[6]);
        word(call, r[4].uw[0] + 0x34) = f[4];
        f[7] = bozo::fmul(call.ctx, f[15], f[1]);
        f[4] = bozo::fmul(call.ctx, f[16], f[2]);
        word(call, r[4].uw[0] + 0x38) = f[8];
        f[0] = bozo::fsub(call.ctx, f[5], f[0]);
        f[1] = bozo::fmul(call.ctx, f[14], f[1]);
        word(call, r[4].uw[0] + 0x10) = f[7];
        f[2] = bozo::fmul(call.ctx, f[14], f[2]);
        word(call, r[4].uw[0] + 0x4) = f[4];
        f[5] = bozo::fsub(call.ctx, f[0], f[5]);
        f[9] = bozo::fadd(call.ctx, f[9], f[0]);
        word(call, r[4].uw[0] + 0x20) = f[1];
        f[10] = bozo::fadd(call.ctx, f[10], f[0]);
        word(call, r[4].uw[0] + 0x24) = f[2];
        f[6] = bozo::fadd(call.ctx, f[6], f[0]);
        word(call, r[4].uw[0] + 0x3c) = f[5];
        f[0] = bozo::fmul(call.ctx, f[16], f[3]);
        word(call, r[4].uw[0]) = f[9];
        f[3] = bozo::fmul(call.ctx, f[15], f[3]);
        word(call, r[4].uw[0] + 0x14) = f[10];
        word(call, r[4].uw[0] + 0x28) = f[6];
        word(call, r[4].uw[0] + 0x8) = f[0];
        word(call, r[4].uw[0] + 0x18) = f[3];
        return;
    L_00b0:
        f[2] = word(call, r[5].uw[0]);
        f[4] = word(call, r[5].uw[0] + 0x4);
        f[5] = bozo::fmul(call.ctx, f[16], f[2]);
        f[7] = word(call, r[5].uw[0] + 0x8);
        f[6] = bozo::fmul(call.ctx, f[15], f[4]);
        r[1].ud[0] = sx(call.ref(1));
        f[1] = r[1].uw[0];
        f[8] = bozo::fmul(call.ctx, f[14], f[7]);
        word(call, r[4].uw[0] + 0xc) = 0;
        f[9] = f[2] ^ 0x80000000;
        word(call, r[4].uw[0] + 0x1c) = 0;
        f[0] = bozo::fadd(call.ctx, f[5], f[6]);
        word(call, r[4].uw[0] + 0x2c) = 0;
        f[10] = bozo::fmul(call.ctx, f[14], f[4]);
        f[11] = f[4] ^ 0x80000000;
        f[0] = bozo::fadd(call.ctx, f[0], f[8]);
        f[3] = bozo::fmul(call.ctx, f[15], f[2]);
        f[12] = bozo::fmul(call.ctx, f[16], f[7]);
        f[1] = bozo::fdiv(call.ctx, f[1], f[0]);
        f[5] = bozo::fsub(call.ctx, f[5], f[0]);
        f[6] = bozo::fsub(call.ctx, f[6], f[0]);
        f[8] = bozo::fsub(call.ctx, f[8], f[0]);
        f[13] = bozo::fmul(call.ctx, f[15], f[7]);
        f[0] = f[0] ^ 0x80000000;
        f[2] = bozo::fmul(call.ctx, f[14], f[2]);
        f[4] = bozo::fmul(call.ctx, f[16], f[4]);
        f[7] = f[7] ^ 0x80000000;
        f[0] = bozo::fmul(call.ctx, f[1], f[0]);
        f[5] = bozo::fmul(call.ctx, f[1], f[5]);
        f[3] = bozo::fmul(call.ctx, f[1], f[3]);
        f[2] = bozo::fmul(call.ctx, f[1], f[2]);
        word(call, r[4].uw[0] + 0x3c) = f[0];
        f[9] = bozo::fmul(call.ctx, f[1], f[9]);
        word(call, r[4].uw[0]) = f[5];
        f[4] = bozo::fmul(call.ctx, f[1], f[4]);
        word(call, r[4].uw[0] + 0x10) = f[3];
        f[6] = bozo::fmul(call.ctx, f[1], f[6]);
        word(call, r[4].uw[0] + 0x20) = f[2];
        f[10] = bozo::fmul(call.ctx, f[1], f[10]);
        word(call, r[4].uw[0] + 0x30) = f[9];
        f[11] = bozo::fmul(call.ctx, f[1], f[11]);
        word(call, r[4].uw[0] + 0x4) = f[4];
        f[12] = bozo::fmul(call.ctx, f[1], f[12]);
        word(call, r[4].uw[0] + 0x14) = f[6];
        f[13] = bozo::fmul(call.ctx, f[1], f[13]);
        word(call, r[4].uw[0] + 0x24) = f[10];
        f[8] = bozo::fmul(call.ctx, f[1], f[8]);
        word(call, r[4].uw[0] + 0x34) = f[11];
        f[1] = bozo::fmul(call.ctx, f[1], f[7]);
        word(call, r[4].uw[0] + 0x8) = f[12];
        word(call, r[4].uw[0] + 0x18) = f[13];
        word(call, r[4].uw[0] + 0x28) = f[8];
        word(call, r[4].uw[0] + 0x38) = f[1];
        return;
    }

    // sceVu0RotTransPersN(): a leaf (no calls).
    // From DC 0x122028 sceVu0RotTransPersN.
    SHARED_ROUTINE(sceVu0RotTransPersN, SHARED_SIG(0xcec503b110318032ull, 0x58), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        lq(call.ram, r[5].uw[0], &vf[4]);
        lq(call.ram, (r[5].uw[0] + 0x10), &vf[5]);
        lq(call.ram, (r[5].uw[0] + 0x20), &vf[6]);
        lq(call.ram, (r[5].uw[0] + 0x30), &vf[7]);
    L_0010:
        lq(call.ram, r[6].uw[0], &vf[8]);
        bozo::vu0::mul(call.ctx, acc, vf[4], bozo::vu0::bc(vf[8], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[5], bozo::vu0::bc(vf[8], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[6], bozo::vu0::bc(vf[8], 2), 15);
        bozo::vu0::madd(call.ctx, vf[9], acc, vf[7], bozo::vu0::bc(vf[8], 3), 15);
        call.ctx->vu0_q_bits = bozo::vu0::div(call.ctx, vf[0].u[3], vf[9].u[3]);
        /* vwaitq: Q is ready at once */
        bozo::vu0::mul(call.ctx, vf[9], vf[9], bozo::vu0::broadcast(call.ctx->vu0_q_bits), 14);
        {
            const bool c = r[8].ud[0] == 0;
            bozo::vu0::ftoi(vf[10], vf[9], 15, 4);
            if (c)
                goto L_003c;
        }
        bozo::vu0::ftoi(vf[10], vf[9], 3, 0);
    L_003c:
        sq(call.ram, r[4].uw[0], &vf[10]);
        r[7].ud[0] = sx(r[7].uw[0] - 0x1);
        r[6].ud[0] = sx(r[6].uw[0] + 0x10);
        {
            const bool c = 0 != r[7].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x10);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
        return;
    }
    SHARED_RESUMES(sceVu0RotTransPersN, 0x10);

    // sceVu0RotTransPers(): a leaf (no calls).
    // From DC 0x122080 sceVu0RotTransPers.
    SHARED_ROUTINE(sceVu0RotTransPers, SHARED_SIG(0x5e3757e162d810edull, 0x44), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[4]);
        lq(call.ram, (r[5].uw[0] + 0x10), &vf[5]);
        lq(call.ram, (r[5].uw[0] + 0x20), &vf[6]);
        lq(call.ram, (r[5].uw[0] + 0x30), &vf[7]);
        lq(call.ram, r[6].uw[0], &vf[8]);
        bozo::vu0::mul(call.ctx, acc, vf[4], bozo::vu0::bc(vf[8], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[5], bozo::vu0::bc(vf[8], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[6], bozo::vu0::bc(vf[8], 2), 15);
        bozo::vu0::madd(call.ctx, vf[9], acc, vf[7], bozo::vu0::bc(vf[8], 3), 15);
        call.ctx->vu0_q_bits = bozo::vu0::div(call.ctx, vf[0].u[3], vf[9].u[3]);
        /* vwaitq: Q is ready at once */
        bozo::vu0::mul(call.ctx, vf[9], vf[9], bozo::vu0::broadcast(call.ctx->vu0_q_bits), 14);
        {
            const bool c = r[7].ud[0] == 0;
            bozo::vu0::ftoi(vf[10], vf[9], 15, 4);
            if (c)
                goto L_003c;
        }
        bozo::vu0::ftoi(vf[10], vf[9], 3, 0);
    L_003c:
        sq(call.ram, r[4].uw[0], &vf[10]);
        return;
    }

    // sceVu0ClipScreen(): a leaf (no calls).
    // From DC 0x122130 sceVu0ClipScreen.
    SHARED_ROUTINE(sceVu0ClipScreen, SHARED_SIG(0x50878e7586c2a314ull, 0x48), leaf, v0, "h")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        bozo::vu0::sub(call.ctx, vf[4], vf[0], vf[0], 15);
        r[2].ud[0] = sx(call.ref(0));
        r[2].ud[0] = r[2].ud[0] << 16;
        r[2].ud[0] = r[2].ud[0] | 0x4580;
        r[2].ud[0] = r[2].ud[0] << 16;
        lq(call.ram, r[4].uw[0], &vf[7]);
        std::memcpy(&vf[6], &r[2], 16);
        bozo::vu0::writeControl(call.ctx, call.rt, 16, 0);
        bozo::vu0::sub(call.ctx, vf[5], vf[7], vf[4], 13);
        bozo::vu0::sub(call.ctx, vf[5], vf[6], vf[7], 12);
        /* vnop */
        /* vnop */
        /* vnop */
        /* vnop */
        /* vnop */
        r[2].ud[0] = sx(bozo::vu0::readControl(call.ctx, call.rt, 16));
        r[2].ud[0] = r[2].ud[0] & 0xc0;
        return;
    }

    // sceVu0ClipScreen3(): a leaf (no calls).
    // From DC 0x122178 sceVu0ClipScreen3.
    SHARED_ROUTINE(sceVu0ClipScreen3, SHARED_SIG(0x7ab14835adb0eb1cull, 0x60), leaf, v0, "h")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        bozo::vu0::sub(call.ctx, vf[4], vf[0], vf[0], 15);
        r[2].ud[0] = sx(call.ref(0));
        r[2].ud[0] = r[2].ud[0] << 16;
        r[2].ud[0] = r[2].ud[0] | 0x4580;
        r[2].ud[0] = r[2].ud[0] << 16;
        lq(call.ram, r[4].uw[0], &vf[6]);
        lq(call.ram, r[5].uw[0], &vf[8]);
        lq(call.ram, r[6].uw[0], &vf[9]);
        std::memcpy(&vf[7], &r[2], 16);
        bozo::vu0::writeControl(call.ctx, call.rt, 16, 0);
        bozo::vu0::sub(call.ctx, vf[5], vf[6], vf[4], 13);
        bozo::vu0::sub(call.ctx, vf[5], vf[7], vf[6], 12);
        bozo::vu0::sub(call.ctx, vf[5], vf[8], vf[4], 13);
        bozo::vu0::sub(call.ctx, vf[5], vf[7], vf[8], 12);
        bozo::vu0::sub(call.ctx, vf[5], vf[9], vf[4], 13);
        bozo::vu0::sub(call.ctx, vf[5], vf[7], vf[9], 12);
        /* vnop */
        /* vnop */
        /* vnop */
        /* vnop */
        /* vnop */
        r[2].ud[0] = sx(bozo::vu0::readControl(call.ctx, call.rt, 16));
        r[2].ud[0] = r[2].ud[0] & 0xc0;
        return;
    }

    // sceVu0ClipAll(): a leaf (no calls).
    // From DC 0x1221d8 sceVu0ClipAll.
    SHARED_ROUTINE(sceVu0ClipAll, SHARED_SIG(0x99a1f7664a8f7008ull, 0x8c), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        lq(call.ram, r[7].uw[0], &vf[8]);
        lq(call.ram, r[6].uw[0], &vf[4]);
        lq(call.ram, (r[6].uw[0] + 0x10), &vf[5]);
        lq(call.ram, (r[6].uw[0] + 0x20), &vf[6]);
        lq(call.ram, (r[6].uw[0] + 0x30), &vf[7]);
        lq(call.ram, r[4].uw[0], &vf[9]);
        lq(call.ram, r[5].uw[0], &vf[10]);
        lq(call.ram, r[4].uw[0], &vf[11]);
        lq(call.ram, r[5].uw[0], &vf[12]);
    L_0024:
        bozo::vu0::mul(call.ctx, acc, vf[4], bozo::vu0::bc(vf[8], 0), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[5], bozo::vu0::bc(vf[8], 1), 15);
        bozo::vu0::madd(call.ctx, acc, acc, vf[6], bozo::vu0::bc(vf[8], 2), 15);
        bozo::vu0::madd(call.ctx, vf[8], acc, vf[7], bozo::vu0::bc(vf[8], 3), 15);
        bozo::vu0::mul(call.ctx, vf[11], vf[9], bozo::vu0::bc(vf[8], 3), 14);
        bozo::vu0::mul(call.ctx, vf[12], vf[10], bozo::vu0::bc(vf[8], 3), 14);
        /* vnop */
        /* vnop */
        bozo::vu0::writeControl(call.ctx, call.rt, 16, 0);
        bozo::vu0::sub(call.ctx, vf[11], vf[8], vf[11], 13);
        bozo::vu0::sub(call.ctx, vf[12], vf[12], vf[8], 13);
        bozo::vu0::move(vf[11], vf[9], 1);
        bozo::vu0::move(vf[12], vf[10], 1);
        /* vnop */
        r[7].ud[0] = sx(r[7].uw[0] + 0x10);
        lq(call.ram, r[7].uw[0], &vf[8]);
        r[8].ud[0] = sx(r[8].uw[0] - 0x1);
        r[2].ud[0] = sx(bozo::vu0::readControl(call.ctx, call.rt, 16));
        r[2].ud[0] = r[2].ud[0] & 0xc0;
        if (r[2].ud[0] == 0)
            goto L_0084;
        if (0 != r[8].ud[0])
        {
            if (call.checkpoint(32, call.at(0x24)))
                return;
            goto L_0024;
        }
        r[2].ud[0] = 1;
    L_0084:
        return;
    }
    SHARED_RESUMES(sceVu0ClipAll, 0x24);

    // sceVpu0Reset(): a leaf (no calls).
    // From DC 0x122268 sceVpu0Reset.
    SHARED_ROUTINE(sceVpu0Reset, SHARED_SIG(0x228a6d8fc7e73f0bull, 0x5c), leaf, v0, "ggggg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | call.lo(0);
        r[4].ud[0] = r[4].ud[0] | call.lo(1);
        word(call, r[2].uw[0]) = 0;
        r[3].ud[0] = sx(call.hi(2));
        word(call, r[4].uw[0]) = 0;
        r[3].ud[0] = r[3].ud[0] | call.lo(2);
        r[2].ud[0] = 1;
        word(call, r[3].uw[0]) = r[2].uw[0];
        r[8].ud[0] = sx(bozo::vu0::readControl(call.ctx, call.rt, 28));
        r[8].ud[0] = r[8].ud[0] | 0x2;
        bozo::vu0::writeControl(call.ctx, call.rt, 28, r[8].uw[0]);
        /* no caches, no pipeline to drain */
        r[4].ud[0] = sx(call.hi(3));
        r[5].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(call.ref(3));
        r[5].ud[0] = r[5].ud[0] | call.lo(4);
        lq(call.ram, r[4].uw[0], &r[2]);
        sq(call.ram, r[5].uw[0], &r[2]);
        lq(call.ram, ((call.ref(3) + 0x10)), &r[3]);
        sq(call.ram, r[5].uw[0], &r[3]);
        return;
    }
}
