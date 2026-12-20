// SPDX-License-Identifier: MIT
// Sony's libcdvd, the N commands TMB's SDK build adds (eecdvd.c): shared decomp routines (docs/specs/shared-decomp.md,
// step 3), written from TMB's code (SCUS_971.01): the generated code of each function, statement for statement (in
// TMB's lifter's form), every address of TMB's turned into a reference (call.ref, hi, lo, callee, tailCallRef, at).
// Each routine names the TMB function it was written from and the VP2S and DC functions whose signature it matches
// (docs/shared-decomp-matches.md).
//
// Guest memory through Call only: ld/st/ld128/st128 (access.h) reach RAM and the scratchpad through Call::read/write
// (every store reported) and a device register (the IPU's, the DMAC's) through the port's io hooks (Call::ioRead...).

#include "access.h"
#include "bozo/decomp/shared.h"
#include "bozo/ops_fpu.h"
#include "bozo/ops_mmi.h"
#include "bozo/recomp.h"
#include <cstdint>

namespace bozo::decomp::lib
{
    using namespace access;

    // int sceCdReadChain(sceCdRChain *tag, sceCdRMode *mode): a chained read: the chain's buffers written back, then
    // the N command over RPC. It calls sceCdNcmdDiskReady, ncmd_prechk, printf, sceSifWriteBackDCache, sceSifCallRpc,
    // SignalSema.
    // From TMB 0x2113f0 sceCdReadChain.
    SHARED_ROUTINE(sceCdReadChain_2130, SHARED_SIG(0x47d1556ef4ca2161ull, 0x2e8), calls, v0, "ccgcgggghhggggggcgggcgcgcgcgcggggggcgggcgcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x4c: goto L_004c;
        case 0x6c: goto L_006c;
        case 0x88: goto L_0088;
        case 0xc4: goto L_00c4;
        case 0xcc: goto L_00cc;
        case 0xd0: goto L_00d0;
        case 0xe0: goto L_00e0;
        case 0x16c: goto L_016c;
        case 0x170: goto L_0170;
        case 0x174: goto L_0174;
        case 0x188: goto L_0188;
        case 0x1a8: goto L_01a8;
        case 0x1d8: goto L_01d8;
        case 0x1dc: goto L_01dc;
        case 0x1ec: goto L_01ec;
        case 0x1f0: goto L_01f0;
        case 0x1fc: goto L_01fc;
        case 0x20c: goto L_020c;
        case 0x218: goto L_0218;
        case 0x22c: goto L_022c;
        case 0x274: goto L_0274;
        case 0x298: goto L_0298;
        case 0x2a0: goto L_02a0;
        case 0x2b4: goto L_02b4;
        case 0x2b8: goto L_02b8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff50u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[23].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x38)))
            return;
    L_0038:
        r[3].ud[0] = sx(r[0].uw[0] + 0x6u);
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_02b8;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(1), call.at(0x4c))) // ncmd_prechk
            return;
    L_004c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[30].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0298;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(2))));
        {
            const bool c = r[2].sd[0] <= 0;
            r[21].ud[0] = r[30].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_006c;
            }
        }
        r[4].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0x6c)))
            return;
    L_006c:
        r[2].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(5));
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00c4;
            }
        }
        r[22].ud[0] = sx(call.hi(6));
        r[23].ud[0] = sx(call.hi(11));
    L_0088:
        r[2].ud[0] = sx(r[17].uw[0] << 2);
        r[3].ud[0] = sx(r[22].uw[0] + call.lo(6));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x1u);
        st<uint32_t>(call, r[2].uw[0], r[4].uw[0]);
        r[2].ud[0] = r[17].sd[0] < 192ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(r[16].uw[0] + 0x4u);
            if (c)
            {
                goto L_00cc;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(7));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[4].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x88)))
                    return;
                goto L_0088;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        goto L_00d0;
    L_00c4:
        r[22].ud[0] = sx(call.hi(8));
        r[23].ud[0] = sx(call.hi(9));
    L_00cc:
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
    L_00d0:
        r[5].ud[0] = sx(r[22].uw[0] + call.lo(10));
        bozo::div(call.ctx->hi, call.ctx->lo, r[17].uw[0], r[2].uw[0]);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                call.ctx->pc = call.at(0xdc);
                call.breakpoint(0x7);
                goto L_00e0;
            }
        }
    L_00e0:
        r[6].ud[0] = sx(call.hi(12));
        r[7].ud[0] = sx(r[23].uw[0] + call.lo(11));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(12));
        r[8].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = call.ctx->lo;
        r[2].ud[0] = sx(r[3].uw[0] << 1);
        r[19].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(r[19].uw[0] << 2);
        r[3].ud[0] = sx(r[19].uw[0] + 0x1u);
        r[4].ud[0] = sx(r[4].uw[0] + r[5].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] << 2);
        r[2].ud[0] = sx(r[19].uw[0] + 0x2u);
        st<uint32_t>(call, r[4].uw[0], r[6].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        st<uint32_t>(call, r[3].uw[0], r[6].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        st<uint32_t>(call, r[2].uw[0], r[6].uw[0]);
        r[3].ud[0] = ld<uint8_t>(call, r[18].uw[0]);
        st<uint8_t>(call, (r[5].uw[0] + 0x30cu), static_cast<uint8_t>(r[3].uw[0]));
        r[2].ud[0] = ld<uint8_t>(call, (r[18].uw[0] + 0x1u));
        st<uint8_t>(call, (r[5].uw[0] + 0x30du), static_cast<uint8_t>(r[2].uw[0]));
        r[3].ud[0] = ld<uint8_t>(call, (r[18].uw[0] + 0x2u));
        st<uint32_t>(call, (r[5].uw[0] + 0x310u), r[7].uw[0]);
        st<uint8_t>(call, (r[5].uw[0] + 0x30eu), static_cast<uint8_t>(r[3].uw[0]));
        r[3].ud[0] = ld<uint8_t>(call, (r[18].uw[0] + 0x2u));
        {
            const bool c = r[3].ud[0] == r[8].ud[0];
            r[2].ud[0] = r[3].sd[0] < 2ll ? 1u : 0u;
            if (c)
            {
                goto L_016c;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[18].ud[0] = sx(r[0].uw[0] + 0x800u);
            if (c)
            {
                goto L_0170;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                r[18].ud[0] = sx(r[0].uw[0] + 0x924u);
                goto L_0170;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(13))));
        goto L_0174;
    L_016c:
        r[18].ud[0] = sx(r[0].uw[0] + 0x918u);
    L_0170:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(14))));
    L_0174:
        {
            const bool c = r[2].sd[0] <= 0;
            st<uint32_t>(call, (r[23].uw[0] + call.lo(15)), r[0].uw[0]);
            if (c)
            {
                goto L_0188;
            }
        }
        r[4].ud[0] = sx(call.hi(17));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(17));
        if (call.callGuest(8, call.callee(16), call.at(0x188)))
            return;
    L_0188:
        r[17].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = r[17].sd[0] < r[19].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(18));
            if (c)
            {
                goto L_01fc;
            }
        }
        r[20].ud[0] = sx(call.hi(21));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(18));
        r[16].ud[0] = sx(r[2].uw[0] + 0x8u);
    L_01a8:
        r[5].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = r[5].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[17].ud[0] = sx(r[17].uw[0] + 0x3u);
                goto L_01f0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(19))));
        {
            const bool c = r[2].sd[0] <= 0;
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xfffffffcu)));
                goto L_01dc;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xfffffffcu)));
        bozo::mult(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[18].uw[0]);
        r[6].ud[0] = call.ctx->lo;
        r[4].ud[0] = sx(r[20].uw[0] + call.lo(21));
        if (call.callGuest(8, call.callee(20), call.at(0x1d8)))
            return;
    L_01d8:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xfffffffcu)));
    L_01dc:
        bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[18].uw[0]);
        r[5].ud[0] = call.ctx->lo;
        r[4].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        if (call.callGuest(8, call.callee(22), call.at(0x1ec)))
            return;
    L_01ec:
        r[17].ud[0] = sx(r[17].uw[0] + 0x3u);
    L_01f0:
        r[2].ud[0] = r[17].sd[0] < r[19].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[16].ud[0] = sx(r[16].uw[0] + 0xcu);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1a8)))
                    return;
                goto L_01a8;
            }
        }
    L_01fc:
        r[16].ud[0] = sx(r[22].uw[0] + call.lo(23));
        r[5].ud[0] = sx(r[0].uw[0] + 0x18u);
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(24), call.at(0x20c)))
            return;
    L_020c:
        r[4].ud[0] = sx(r[23].uw[0] + call.lo(25));
        r[5].ud[0] = sx(r[0].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(26), call.at(0x218)))
            return;
    L_0218:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(27))));
        {
            const bool c = r[2].sd[0] <= 0;
            r[4].ud[0] = sx(call.hi(29));
            if (c)
            {
                goto L_022c;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(29));
        if (call.callGuest(8, call.callee(28), call.at(0x22c)))
            return;
    L_022c:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(call.hi(30));
        st<uint32_t>(call, (r[4].uw[0] + call.lo(30)), r[2].uw[0]);
        r[3].ud[0] = sx(r[4].uw[0] + call.lo(31));
        r[5].ud[0] = sx(call.hi(32));
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[5].uw[0] + call.lo(32));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[5].ud[0] = sx(call.hi(33));
        r[8].ud[0] = sx(r[0].uw[0] + 0x314u);
        st<uint32_t>(call, (r[5].uw[0] + call.lo(33)), r[2].uw[0]);
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(call.hi(34));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[11].ud[0] = sx(r[2].uw[0] + call.lo(34));
        r[5].ud[0] = sx(r[0].uw[0] + 0xfu);
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(35), call.at(0x274)))
            return;
    L_0274:
        {
            const bool c = r[2].sd[0] >= 0;
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(36))));
                goto L_02a0;
            }
        }
        r[3].ud[0] = sx(call.hi(37));
        r[4].ud[0] = sx(call.hi(38));
        st<uint32_t>(call, (r[3].uw[0] + call.lo(37)), r[0].uw[0]);
        r[2].ud[0] = sx(call.hi(40));
        st<uint32_t>(call, (r[4].uw[0] + call.lo(38)), r[0].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(40))));
        if (call.callGuest(8, call.callee(39), call.at(0x298)))
            return;
    L_0298:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_02b8;
    L_02a0:
        {
            const bool c = r[2].sd[0] <= 0;
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_02b8;
            }
        }
        r[4].ud[0] = sx(call.hi(42));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(42));
        if (call.callGuest(8, call.callee(41), call.at(0x2b4)))
            return;
    L_02b4:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_02b8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xb0u);
            return;
        }
    }
    SHARED_RESUMES(sceCdReadChain_2130, 0x38, 0x4c, 0x6c, 0x88, 0xc4, 0xcc, 0xd0, 0xe0, 0x16c, 0x170, 0x174, 0x188,
                   0x1a8, 0x1d8, 0x1dc, 0x1ec, 0x1f0, 0x1fc, 0x20c, 0x218, 0x22c, 0x274, 0x298, 0x2a0, 0x2b4, 0x2b8);
    SHARED_WAITS(sceCdReadChain_2130);

    // int sceCdStandby(void): spins the disc up (N command over RPC). It calls sceCdNcmdDiskReady, ncmd_prechk,
    // sceSifCallRpc, SignalSema.
    // From TMB 0x211d40 sceCdStandby.
    SHARED_ROUTINE(sceCdStandby_2130, SHARED_SIG(0x3196c8a6d3a70d94ull, 0xac), calls, v0, "ccgggggcggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x14)))
            return;
    L_0014:
        r[3].ud[0] = sx(r[0].uw[0] + 0x6u);
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0098;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0xau);
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // ncmd_prechk
            return;
    L_0028:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0094;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x5u);
        st<uint32_t>(call, (r[16].uw[0] + call.lo(2)), r[2].uw[0]);
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(3));
        r[17].ud[0] = sx(call.hi(4));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(4)), r[2].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(6));
        r[5].ud[0] = sx(r[0].uw[0] + 0x6u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x78)))
            return;
    L_0078:
        {
            const bool c = r[2].sd[0] >= 0;
            if (c)
            {
                r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
                goto L_0098;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + call.lo(8)), r[0].uw[0]);
        r[2].ud[0] = sx(call.hi(11));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(9)), r[0].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(11))));
        if (call.callGuest(8, call.callee(10), call.at(0x94)))
            return;
    L_0094:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0098:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(sceCdStandby_2130, 0x14, 0x28, 0x78, 0x94, 0x98);
    SHARED_WAITS(sceCdStandby_2130);

    // int sceCdStop(void): stops the disc (N command over RPC). It calls sceCdNcmdDiskReady, ncmd_prechk,
    // sceSifCallRpc, SignalSema.
    // From TMB 0x211df0 sceCdStop.
    SHARED_ROUTINE(sceCdStop_2130, SHARED_SIG(0xf1a5e362a2101865ull, 0xb0), calls, v0, "ccgggggcggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        case 0x2c: goto L_002c;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[17].ud[0] = sx(r[0].uw[0] + 0x6u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x1c)))
            return;
    L_001c:
        {
            const bool c = r[2].ud[0] == r[17].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0098;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0xbu);
        if (call.callGuest(8, call.callee(1), call.at(0x2c))) // ncmd_prechk
            return;
    L_002c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0094;
            }
        }
        r[18].ud[0] = sx(call.hi(4));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(2)), r[17].uw[0]);
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(3));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(4)), r[2].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(6));
        r[5].ud[0] = sx(r[0].uw[0] + 0x7u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x78)))
            return;
    L_0078:
        {
            const bool c = r[2].sd[0] >= 0;
            if (c)
            {
                r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
                goto L_0098;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + call.lo(8)), r[0].uw[0]);
        r[2].ud[0] = sx(call.hi(11));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(9)), r[0].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(11))));
        if (call.callGuest(8, call.callee(10), call.at(0x94)))
            return;
    L_0094:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0098:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(sceCdStop_2130, 0x1c, 0x2c, 0x78, 0x94, 0x98);
    SHARED_WAITS(sceCdStop_2130);

    // int sceCdPause(void): pauses the disc (N command over RPC). It calls sceCdNcmdDiskReady, ncmd_prechk,
    // sceSifCallRpc, SignalSema.
    // From TMB 0x211ea0 sceCdPause.
    SHARED_ROUTINE(sceCdPause_2130, SHARED_SIG(0xf1b954616912c88aull, 0xac), calls, v0, "ccgggggcggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x14)))
            return;
    L_0014:
        r[3].ud[0] = sx(r[0].uw[0] + 0x6u);
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0098;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0xcu);
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // ncmd_prechk
            return;
    L_0028:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0094;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x7u);
        st<uint32_t>(call, (r[16].uw[0] + call.lo(2)), r[2].uw[0]);
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(3));
        r[17].ud[0] = sx(call.hi(4));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(call.hi(5));
        r[11].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(4)), r[2].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(6));
        r[5].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x78)))
            return;
    L_0078:
        {
            const bool c = r[2].sd[0] >= 0;
            if (c)
            {
                r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
                goto L_0098;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + call.lo(8)), r[0].uw[0]);
        r[2].ud[0] = sx(call.hi(11));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(9)), r[0].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(11))));
        if (call.callGuest(8, call.callee(10), call.at(0x94)))
            return;
    L_0094:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0098:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(sceCdPause_2130, 0x14, 0x28, 0x78, 0x94, 0x98);
    SHARED_WAITS(sceCdPause_2130);
}
