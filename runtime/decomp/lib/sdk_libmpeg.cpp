// SPDX-License-Identifier: MIT
// Sony's libmpeg (the MPEG-1/2 decoder over the IPU: mpeg.c's API, mpc.c's bitstream, macroblock and motion
// compensation code, csc.c's colour space conversion): shared decomp routines (docs/specs/shared-decomp.md, step 3),
// written from TMB's code (SCUS_971.01): the generated code of each function, statement for statement (in TMB's
// lifter's form), every address of TMB's turned into a reference (call.ref, hi, lo, callee, tailCallRef, at). Each
// routine names the TMB function it was written from and the VP2S and DC functions whose signature it matches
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

    // void _motionComp0(sceMpeg *mp, _sceMpegCtx *ctx): the motion compensation of the current macroblock: the
    // prediction mode of the picture and the block, then every reference it needs (_getAllRefs). It calls _Error1,
    // _getAllRefs.
    // From TMB 0x209e70 _motionComp0.
    SHARED_ROUTINE(_motionComp0, SHARED_SIG(0xcf7522ec64e34457ull, 0x334), calls, none, "gggcggchgggghggggggggggggggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x60: goto L_0060;
        case 0x98: goto L_0098;
        case 0xb8: goto L_00b8;
        case 0xcc: goto L_00cc;
        case 0xd4: goto L_00d4;
        case 0xe8: goto L_00e8;
        case 0x140: goto L_0140;
        case 0x1c0: goto L_01c0;
        case 0x220: goto L_0220;
        case 0x250: goto L_0250;
        case 0x264: goto L_0264;
        case 0x2c0: goto L_02c0;
        case 0x2d8: goto L_02d8;
        case 0x2dc: goto L_02dc;
        case 0x310: goto L_0310;
        case 0x314: goto L_0314;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        bozo::div(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[3].uw[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[16].ud[0] = r[6].ud[0] + r[0].ud[0];
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                call.ctx->pc = call.at(0x34);
                call.breakpoint(0x7);
                goto L_0038;
            }
        }
    L_0038:
        r[20].ud[0] = r[16].ud[0] & 0x1ull;
        r[2].ud[0] = call.ctx->hi;
        r[18].ud[0] = call.ctx->lo;
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[18].uw[0] << 4);
        {
            const bool c = r[20].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[17].uw[0] << 4);
            if (c)
            {
                goto L_0098;
            }
        }
        r[15].ud[0] = sx(call.hi(2));
        r[25].ud[0] = sx(call.hi(25));
    L_0060:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = sx(r[3].uw[0] >> 8);
        r[3].ud[0] = r[3].ud[0] & 0x1ull;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[2].ud[0] = sx(r[15].uw[0] + call.lo(2));
        r[4].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x138u), r[0].uw[0]);
        goto L_0220;
    L_0098:
        r[2].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] < 0x3ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_00cc;
            }
        }
        r[4].ud[0] = sx(call.hi(4));
        r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0xb8))) // _Error1
            return;
    L_00b8:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(call.hi(5));
        st<uint32_t>(call, (r[3].uw[0] + call.lo(5)), r[2].uw[0]);
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0314;
    L_00cc:
        r[6].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xd4))) // _getAllRefs
            return;
    L_00d4:
        r[3].ud[0] = sx(call.hi(8));
        r[24].ud[0] = sx(call.hi(10));
        r[15].ud[0] = sx(call.hi(9));
        r[25].ud[0] = sx(call.hi(7));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(8));
    L_00e8:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] >> 8);
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xe8)))
                    return;
                goto L_00e8;
            }
        }
        r[6].ud[0] = sx(r[15].uw[0] + call.lo(9));
        r[7].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x280u)));
        r[2].ud[0] = sx(call.hi(11));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + call.lo(10))));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(11));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[7].uw[0]);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        r[4].ud[0] = sx(r[5].uw[0] + r[6].uw[0]);
        r[5].ud[0] = sx(call.hi(12));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x12cu)));
        {
            const bool c = r[13].sd[0] <= 0;
            r[12].ud[0] = r[3].ud[0] | r[5].ud[0];
            if (c)
            {
                goto L_01c0;
            }
        }
        r[14].ud[0] = sx(r[13].uw[0] + 0xffffffffu);
    L_0140:
        r[6].ud[0] = sx(r[15].uw[0] + call.lo(13));
        r[4].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x280u)));
        r[3].ud[0] = sx(r[11].uw[0] << 2);
        r[7].ud[0] = sx(call.hi(14));
        r[8].ud[0] = r[11].ud[0] ^ r[14].ud[0];
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[4].uw[0]);
        r[7].ud[0] = r[7].ud[0] | static_cast<uint64_t>(call.lo(14));
        r[5].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[10].ud[0] = sx(call.hi(15));
        r[10].ud[0] = r[10].ud[0] | static_cast<uint64_t>(call.lo(15));
        if (r[8].ud[0] == 0)
            r[5].ud[0] = r[0].ud[0];
        r[9].ud[0] = sx(r[0].uw[0] + 0x30u);
        r[5].ud[0] = r[5].ud[0] << 28;
        r[11].ud[0] = sx(r[11].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[8].ud[0] = r[11].sd[0] < r[13].sd[0] ? 1u : 0u;
        r[4].ud[0] = sx(r[6].uw[0] + r[3].uw[0]);
        r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x8u)));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[3].ud[0] = r[3].ud[0] & r[7].ud[0];
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[3].ud[0] = r[3].ud[0] << 32;
        r[3].ud[0] = r[3].ud[0] | r[10].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[9].ud[0];
        st<uint64_t>(call, r[12].uw[0], r[3].ud[0]);
        st<uint64_t>(call, (r[12].uw[0] + 0x10u), r[2].ud[0]);
        {
            const bool c = r[8].ud[0] != r[0].ud[0];
            r[12].ud[0] = sx(r[12].uw[0] + 0x20u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x140)))
                    return;
                goto L_0140;
            }
        }
    L_01c0:
        /* no caches, no pipeline to drain */
    r[9].ud[0] = sx(r[15].uw[0] + call.lo(16));
        r[2].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + 0x280u)));
        r[7].ud[0] = sx(call.hi(17));
        r[7].ud[0] = r[7].ud[0] | static_cast<uint64_t>(call.lo(17));
        r[8].ud[0] = sx(call.hi(18));
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[2].uw[0]);
        r[8].ud[0] = r[8].ud[0] | static_cast<uint64_t>(call.lo(18));
        r[5].ud[0] = sx(call.hi(19));
        r[6].ud[0] = sx(call.hi(20));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(19));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(20));
        r[10].ud[0] = sx(r[0].uw[0] + 0x105u);
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[4].uw[0] + r[9].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[9].ud[0] = sx(r[9].uw[0] + r[4].uw[0]);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + call.lo(21))));
        st<uint32_t>(call, r[8].uw[0], r[3].uw[0]);
        st<uint32_t>(call, r[5].uw[0], r[0].uw[0]);
        st<uint32_t>(call, r[6].uw[0], r[10].uw[0]);
        st<uint32_t>(call, (r[9].uw[0] + 0x138u), r[11].uw[0]);
    L_0220:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[15].uw[0] + call.lo(22));
            if (c)
            {
                goto L_0250;
            }
        }
        r[2].ud[0] = r[16].ud[0] & 0x2ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[15].uw[0] + call.lo(23));
            if (c)
            {
                goto L_0250;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x134u), r[19].uw[0]);
        goto L_0264;
    L_0250:
        r[4].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x134u), r[0].uw[0]);
    L_0264:
        r[7].ud[0] = sx(r[15].uw[0] + call.lo(24));
        r[8].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x280u)));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[25].uw[0] + call.lo(25))));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[8].uw[0]);
        r[2].ud[0] = sx(r[5].uw[0] + r[7].uw[0]);
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            st<uint32_t>(call, (r[2].uw[0] + 0x130u), r[20].uw[0]);
            if (c)
            {
                goto L_02c0;
            }
        }
        r[2].ud[0] = sx(call.hi(26));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x280u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(26))));
        r[6].ud[0] = sx(r[0].uw[0] + 0x180u);
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[8].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[4].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x10u)));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(r[5].uw[0] + r[18].uw[0]);
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[6].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x128u), r[3].uw[0]);
        goto L_0310;
    L_02c0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(call.hi(28));
                goto L_02d8;
            }
        }
        r[2].ud[0] = sx(call.hi(27));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(27))));
        goto L_02dc;
    L_02d8:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(28))));
    L_02dc:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x10u)));
        r[6].ud[0] = sx(r[15].uw[0] + call.lo(29));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x280u)));
        r[7].ud[0] = sx(r[0].uw[0] + 0x180u);
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[17].uw[0], r[4].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[4].ud[0] = sx(r[3].uw[0] + r[18].uw[0]);
        r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[7].uw[0]);
        r[8].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[5].ud[0] = sx(r[8].uw[0] + r[6].uw[0]);
        st<uint32_t>(call, (r[5].uw[0] + 0x128u), r[2].uw[0]);
    L_0310:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0314:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_motionComp0, 0x38, 0x60, 0x98, 0xb8, 0xcc, 0xd4, 0xe8, 0x140, 0x1c0, 0x220, 0x250, 0x264, 0x2c0,
                   0x2d8, 0x2dc, 0x310, 0x314);

    // int _getAllRefs(_sceMpegCtx *ctx, ...): the reference blocks of a macroblock for each motion vector (field,
    // frame, dual prime), fetched with _getRef0. It calls _getRef0, _dualPrimeVector, _Error1.
    // From TMB 0x20a1a8 _getAllRefs.
    SHARED_ROUTINE(_getAllRefs, SHARED_SIG(0x4f09529c6493dcbeull, 0x6b0), calls, v0, "gggggcgccgcgcgcgcgggggggcgggccccggggcgcggcggcggccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x84: goto L_0084;
        case 0xb0: goto L_00b0;
        case 0xdc: goto L_00dc;
        case 0x11c: goto L_011c;
        case 0x154: goto L_0154;
        case 0x15c: goto L_015c;
        case 0x180: goto L_0180;
        case 0x1b8: goto L_01b8;
        case 0x1ec: goto L_01ec;
        case 0x224: goto L_0224;
        case 0x254: goto L_0254;
        case 0x260: goto L_0260;
        case 0x268: goto L_0268;
        case 0x2cc: goto L_02cc;
        case 0x2d0: goto L_02d0;
        case 0x2e4: goto L_02e4;
        case 0x318: goto L_0318;
        case 0x36c: goto L_036c;
        case 0x39c: goto L_039c;
        case 0x3a0: goto L_03a0;
        case 0x3e0: goto L_03e0;
        case 0x40c: goto L_040c;
        case 0x44c: goto L_044c;
        case 0x47c: goto L_047c;
        case 0x484: goto L_0484;
        case 0x488: goto L_0488;
        case 0x490: goto L_0490;
        case 0x498: goto L_0498;
        case 0x4a4: goto L_04a4;
        case 0x4a8: goto L_04a8;
        case 0x4ac: goto L_04ac;
        case 0x4f4: goto L_04f4;
        case 0x530: goto L_0530;
        case 0x568: goto L_0568;
        case 0x570: goto L_0570;
        case 0x58c: goto L_058c;
        case 0x594: goto L_0594;
        case 0x5a8: goto L_05a8;
        case 0x5c4: goto L_05c4;
        case 0x5cc: goto L_05cc;
        case 0x5e8: goto L_05e8;
        case 0x5f0: goto L_05f0;
        case 0x620: goto L_0620;
        case 0x634: goto L_0634;
        case 0x63c: goto L_063c;
        case 0x66c: goto L_066c;
        case 0x674: goto L_0674;
        case 0x680: goto L_0680;
        case 0x684: goto L_0684;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff10u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0xc0u), r[23].ud[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0xb0u), r[22].ud[0]);
        r[11].ud[0] = sx(r[0].uw[0] + 0x140u);
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[21].ud[0]);
        r[22].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[20].ud[0]);
        r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[19].ud[0]);
        r[20].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[18].ud[0]);
        r[19].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[17].ud[0]);
        r[23].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x40u), r[6].uw[0]);
        r[17].ud[0] = r[8].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xe0u), r[31].ud[0]);
        r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xd0u), r[30].ud[0]);
        r[12].ud[0] = r[6].ud[0] & 0x8ull;
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[11].uw[0]);
        r[3].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[3].uw[0] + 0x12cu), r[0].uw[0]);
            if (c)
            {
                goto L_0084;
            }
        }
        r[2].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        {
            const bool c = r[3].ud[0] != r[4].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
            if (c)
            {
                goto L_04ac;
            }
        }
    L_0084:
        r[2].ud[0] = sx(call.hi(2));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        {
            const bool c = r[6].ud[0] != r[3].ud[0];
            r[2].ud[0] = sx(call.hi(18));
            if (c)
            {
                goto L_0268;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[19].ud[0] == r[2].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
                goto L_00b0;
            }
        }
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_00dc;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
    L_00b0:
        r[2].ud[0] = sx(call.hi(3));
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(3))));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x10u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        goto L_0484;
    L_00dc:
        {
            const bool c = r[19].ud[0] != r[23].ud[0];
            r[16].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_015c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(4))));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[19].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0x11c))) // _getRef0
            return;
    L_011c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x14u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x8u)));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x10u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(6))));
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[19].uw[0]);
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(7), call.at(0x154))) // _getRef0
            return;
    L_0154:
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_04a8;
    L_015c:
        {
            const bool c = r[19].ud[0] != r[6].ud[0];
            r[4].ud[0] = sx(call.hi(17));
            if (c)
            {
                goto L_0254;
            }
        }
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = r[10].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[4].ud[0] = sx(r[29].uw[0] + 0x20u);
        r[7].ud[0] = sx(static_cast<uint32_t>(r[7].sw[0] >> 1));
        r[16].ud[0] = sx(call.hi(9));
        if (call.callGuest(8, call.callee(8), call.at(0x180))) // _dualPrimeVector
            return;
    L_0180:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(9))));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(10), call.at(0x1b8))) // _getRef0
            return;
    L_01b8:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x24u)));
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(11))));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[23].uw[0]);
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(12), call.at(0x1ec))) // _getRef0
            return;
    L_01ec:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(13))));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(14), call.at(0x224))) // _getRef0
            return;
    L_0224:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x2cu)));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(15))));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x28u)));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[23].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        goto L_0488;
    L_0254:
        r[5].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(17));
        if (call.callGuest(8, call.callee(16), call.at(0x260))) // _Error1
            return;
    L_0260:
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_04a8;
    L_0268:
        r[3].ud[0] = sx(call.hi(19));
        r[5].ud[0] = sx(call.hi(20));
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(18))));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(19))));
        r[2].ud[0] = r[6].ud[0] ^ 0x2ull;
        r[4].ud[0] = sx(call.hi(21));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(20))));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(21))));
        r[23].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
        r[5].ud[0] = sx(call.hi(22));
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(22))));
        r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x30u), r[8].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x34u), r[7].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x38u), r[6].uw[0]);
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x3cu), r[3].uw[0]);
            if (c)
            {
                goto L_02cc;
            }
        }
        r[2].ud[0] = sx(call.hi(23));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(23))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[30].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_02d0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
        r[2].ud[0] = r[23].ud[0] ^ r[2].ud[0];
        r[18].ud[0] = r[0].ud[0] < r[2].ud[0] ? 1u : 0u;
    L_02cc:
        r[30].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_02d0:
        {
            const bool c = r[19].ud[0] == r[30].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
                goto L_02e4;
            }
        }
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (c)
            {
                goto L_0318;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
    L_02e4:
        r[3].ud[0] = sx(r[18].uw[0] << 3);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[29].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x30u)));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        goto L_047c;
    L_0318:
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
            if (c)
            {
                goto L_03e0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
        r[4].ud[0] = sx(r[18].uw[0] << 3);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[16].ud[0] = sx(r[29].uw[0] + 0x30u);
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[2].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(24), call.at(0x36c))) // _getRef0
            return;
    L_036c:
        r[6].ud[0] = sx(call.hi(25));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(25))));
        {
            const bool c = r[2].ud[0] != r[19].ud[0];
            r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_039c;
            }
        }
        r[2].ud[0] = sx(call.hi(26));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(26))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x8u)));
            if (c)
            {
                goto L_03a0;
            }
        }
        r[18].ud[0] = r[30].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[23].ud[0] ^ r[3].ud[0];
        if (r[2].ud[0] == 0)
            r[18].ud[0] = r[0].ud[0];
        goto L_03a0;
    L_039c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x8u)));
    L_03a0:
        r[2].ud[0] = sx(r[3].uw[0] << 2);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[18].uw[0] << 3);
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[7].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, r[29].uw[0], r[6].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        goto L_0488;
    L_03e0:
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[4].ud[0] = sx(call.hi(32));
            if (c)
            {
                goto L_0498;
            }
        }
        r[2].ud[0] = sx(call.hi(27));
        r[18].ud[0] = r[30].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(27))));
        r[5].ud[0] = r[10].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[4].ud[0] = sx(r[29].uw[0] + 0x20u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        if (r[3].ud[0] == 0)
            r[18].ud[0] = r[0].ud[0];
        if (call.callGuest(8, call.callee(28), call.at(0x40c))) // _dualPrimeVector
            return;
    L_040c:
        r[16].ud[0] = sx(r[29].uw[0] + 0x30u);
        r[2].ud[0] = sx(r[23].uw[0] << 2);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x10u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[0].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(29), call.at(0x44c))) // _getRef0
            return;
    L_044c:
        r[3].ud[0] = sx(r[18].uw[0] << 3);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x24u)));
        r[2].ud[0] = sx(r[3].uw[0] + 0x4u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[30].uw[0]);
        if (r[23].ud[0] != 0)
            r[2].ud[0] = r[3].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[4].uw[0]);
        r[16].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_047c:
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x10u);
    L_0484:
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
    L_0488:
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(30), call.at(0x490))) // _getRef0
            return;
    L_0490:
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_04a8;
    L_0498:
        r[5].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(32));
        if (call.callGuest(8, call.callee(31), call.at(0x4a4))) // _Error1
            return;
    L_04a4:
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_04a8:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
    L_04ac:
        r[2].ud[0] = r[3].ud[0] & 0x4ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(33));
            if (c)
            {
                goto L_0680;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(33))));
        {
            const bool c = r[3].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0570;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[23].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_04f4;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
        r[2].ud[0] = sx(call.hi(34));
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(34))));
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        goto L_05a8;
    L_04f4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
        r[16].ud[0] = sx(call.hi(35));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x4u)));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(35))));
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[18].uw[0]);
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(36), call.at(0x530))) // _getRef0
            return;
    L_0530:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x1cu)));
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0xcu)));
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x18u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(37))));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[18].uw[0]);
        if (call.callGuest(8, call.callee(38), call.at(0x568))) // _getRef0
            return;
    L_0568:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xe0u));
        goto L_0684;
    L_0570:
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (c)
            {
                goto L_05cc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x4u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(39));
            if (c)
            {
                goto L_058c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(39))));
        goto L_0594;
    L_058c:
        r[2].ud[0] = sx(call.hi(40));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(40))));
    L_0594:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
    L_05a8:
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[18].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(41), call.at(0x5c4))) // _getRef0
            return;
    L_05c4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xe0u));
        goto L_0684;
    L_05cc:
        {
            const bool c = r[19].ud[0] != r[2].ud[0];
            r[4].ud[0] = sx(call.hi(49));
            if (c)
            {
                goto L_0674;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x4u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(42));
            if (c)
            {
                goto L_05e8;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(42))));
        goto L_05f0;
    L_05e8:
        r[2].ud[0] = sx(call.hi(43));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(43))));
    L_05f0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[18].uw[0]);
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(44), call.at(0x620))) // _getRef0
            return;
    L_0620:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0xcu)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(45));
            if (c)
            {
                goto L_0634;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(45))));
        goto L_063c;
    L_0634:
        r[2].ud[0] = sx(call.hi(46));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(46))));
    L_063c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x1cu)));
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x18u)));
        r[10].ud[0] = r[21].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[18].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[0].uw[0]);
        r[7].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x8u);
        if (call.callGuest(8, call.callee(47), call.at(0x66c))) // _getRef0
            return;
    L_066c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xe0u));
        goto L_0684;
    L_0674:
        r[5].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(49));
        if (call.callGuest(8, call.callee(48), call.at(0x680))) // _Error1
            return;
    L_0680:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xe0u));
    L_0684:
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xd0u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xc0u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xb0u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xf0u);
            return;
        }
    }
    SHARED_RESUMES(_getAllRefs, 0x84, 0xb0, 0xdc, 0x11c, 0x154, 0x15c, 0x180, 0x1b8, 0x1ec, 0x224, 0x254, 0x260, 0x268,
                   0x2cc, 0x2d0, 0x2e4, 0x318, 0x36c, 0x39c, 0x3a0, 0x3e0, 0x40c, 0x44c, 0x47c, 0x484, 0x488, 0x490,
                   0x498, 0x4a4, 0x4a8, 0x4ac, 0x4f4, 0x530, 0x568, 0x570, 0x58c, 0x594, 0x5a8, 0x5c4, 0x5cc, 0x5e8,
                   0x5f0, 0x620, 0x634, 0x63c, 0x66c, 0x674, 0x680, 0x684);

    // void _getRef0(...): one reference block: picks the half-pel interpolation routine (_rix_*/_ri0_*) for the vector
    // and records it in the motion-compensation list. A leaf (no calls).
    // From TMB 0x20a858 _getRef0.
    SHARED_ROUTINE(_getRef0, SHARED_SIG(0x3c5e65637866e965ull, 0x420), calls, none, "gggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0x150: goto L_0150;
        case 0x184: goto L_0184;
        case 0x188: goto L_0188;
        case 0x23c: goto L_023c;
        case 0x250: goto L_0250;
        case 0x2cc: goto L_02cc;
        case 0x300: goto L_0300;
        case 0x304: goto L_0304;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff50u);
        r[12].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[22].ud[0]);
        r[3].ud[0] = sx(r[12].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[21].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x140u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[20].ud[0]);
        r[14].ud[0] = sx(r[3].uw[0] + 0x48u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[19].ud[0]);
        r[12].ud[0] = sx(r[0].uw[0] + 0x1cu);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        r[22].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[20].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[17].ud[0] = r[11].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[30].ud[0]);
        r[11].ud[0] = sx(r[3].uw[0] + 0xb8u);
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[23].ud[0]);
        r[18].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[15].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xb8u)));
        r[24].ud[0] = r[8].ud[0] + r[0].ud[0];
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x280u)));
        r[19].ud[0] = r[10].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[9].uw[0]);
        r[13].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[13].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[6].uw[0]);
        r[2].ud[0] = sx(call.hi(1));
        r[9].ud[0] = sx(static_cast<uint32_t>(r[17].sw[0] >> 1));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        r[21].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xb0u)));
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[2].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[13].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x4u)));
        r[23].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x12cu)));
        r[25].ud[0] = sx(r[9].uw[0] + r[2].uw[0]);
        r[12].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[23].uw[0], r[12].uw[0]);
        r[11].ud[0] = sx(r[12].uw[0] + r[11].uw[0]);
        r[12].ud[0] = sx(r[12].uw[0] + r[14].uw[0]);
        r[16].ud[0] = sx(r[13].uw[0] + r[11].uw[0]);
        {
            const bool c = r[15].ud[0] == r[0].ud[0];
            r[13].ud[0] = sx(r[13].uw[0] + r[12].uw[0]);
            if (c)
            {
                goto L_00b8;
            }
        }
        r[2].ud[0] = sx(static_cast<uint32_t>(r[21].sw[0] >> 1));
        r[3].ud[0] = sx(r[18].uw[0] + r[20].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 1);
        goto L_00c0;
    L_00b8:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[21].sw[0] >> 1));
        r[3].ud[0] = sx(r[18].uw[0] + r[20].uw[0]);
    L_00c0:
        r[2].ud[0] = sx(r[2].uw[0] + r[19].uw[0]);
        r[6].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x10u)));
        r[11].ud[0] = sx(static_cast<uint32_t>(r[25].sw[0] >> 4));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[14].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 4));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[11].uw[0], r[5].uw[0]);
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x8u)));
        r[4].ud[0] = sx(r[3].uw[0] + r[18].uw[0]);
        r[2].ud[0] = sx(r[14].uw[0] << 4);
        r[3].ud[0] = sx(r[11].uw[0] << 4);
        r[4].ud[0] = sx(r[4].uw[0] << 5);
        r[3].ud[0] = sx(r[25].uw[0] - r[3].uw[0]);
        r[4].ud[0] = sx(r[12].uw[0] + r[4].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0x4u), r[3].uw[0]);
        r[5].ud[0] = sx(r[5].uw[0] + r[14].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[5].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, r[13].uw[0], r[4].uw[0]);
        r[25].ud[0] = r[21].ud[0] & 0x1ull;
        {
            const bool c = r[25].ud[0] == r[0].ud[0];
            r[12].ud[0] = r[17].ud[0] & 0x1ull;
            if (c)
            {
                goto L_0150;
            }
        }
        r[2].ud[0] = sx(r[24].uw[0] << (r[15].uw[0] & 31u));
        r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[2].ud[0] = r[2].sd[0] < 16ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[13].uw[0] + 0x8u), r[24].uw[0]);
                goto L_0184;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[3].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(r[24].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0xcu), r[3].uw[0]);
        goto L_0188;
    L_0150:
        r[2].ud[0] = sx(r[24].uw[0] << (r[15].uw[0] & 31u));
        r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[2].ud[0] = r[2].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[13].uw[0] + 0x8u), r[24].uw[0]);
                goto L_0184;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[3].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        r[4].ud[0] = sx(r[24].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0xcu), r[4].uw[0]);
        goto L_0188;
    L_0184:
        st<uint32_t>(call, (r[13].uw[0] + 0xcu), r[0].uw[0]);
    L_0188:
        r[3].ud[0] = sx(call.hi(2));
        r[7].ud[0] = sx(r[0].uw[0] + 0x600u);
        r[2].ud[0] = sx(r[3].uw[0] + call.lo(2));
        r[7].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[23].uw[0], r[7].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[9].ud[0] = sx(r[6].uw[0] << 4);
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[3].uw[0]);
        r[10].ud[0] = sx(r[9].uw[0] + 0x300u);
        r[3].ud[0] = sx(r[12].uw[0] << 1);
        r[6].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[6].ud[0] = sx(r[6].uw[0] << (r[15].uw[0] & 31u));
        r[5].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xc0u)));
        r[4].ud[0] = sx(r[17].uw[0] >> 31);
        r[8].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[4].ud[0] = sx(r[17].uw[0] + r[4].uw[0]);
        r[30].ud[0] = sx(r[2].uw[0] << 2);
        r[17].ud[0] = sx(static_cast<uint32_t>(r[4].sw[0] >> 1));
        r[3].ud[0] = r[30].ud[0] | r[3].ud[0];
        r[2].ud[0] = sx(r[21].uw[0] >> 31);
        r[3].ud[0] = r[3].ud[0] | r[25].ud[0];
        r[5].ud[0] = sx(r[8].uw[0] + r[7].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0xcu), r[3].uw[0]);
        r[12].ud[0] = sx(r[21].uw[0] + r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x4u)));
        r[10].ud[0] = sx(r[5].uw[0] + r[10].uw[0]);
        r[4].ud[0] = sx(static_cast<uint32_t>(r[4].sw[0] >> 2));
        r[9].ud[0] = sx(r[5].uw[0] + r[9].uw[0]);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[3].sw[0] >> 1));
        r[21].ud[0] = sx(static_cast<uint32_t>(r[12].sw[0] >> 1));
        st<uint32_t>(call, (r[13].uw[0] + 0x10u), r[6].uw[0]);
        r[25].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        st<uint32_t>(call, (r[13].uw[0] + 0x14u), r[9].uw[0]);
        r[7].ud[0] = sx(static_cast<uint32_t>(r[18].sw[0] >> 1));
        st<uint32_t>(call, (r[13].uw[0] + 0x18u), r[10].uw[0]);
        {
            const bool c = r[15].ud[0] == r[0].ud[0];
            r[8].ud[0] = sx(static_cast<uint32_t>(r[24].sw[0] >> 1));
            if (c)
            {
                goto L_023c;
            }
        }
        r[2].ud[0] = sx(static_cast<uint32_t>(r[12].sw[0] >> 2));
        r[4].ud[0] = sx(static_cast<uint32_t>(r[19].sw[0] >> 1));
        r[2].ud[0] = sx(r[2].uw[0] << 1);
        r[3].ud[0] = sx(r[7].uw[0] + r[20].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[6].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        goto L_0250;
    L_023c:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[12].sw[0] >> 2));
        r[3].ud[0] = sx(static_cast<uint32_t>(r[19].sw[0] >> 1));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(r[7].uw[0] + r[20].uw[0]);
        r[6].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
    L_0250:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[9].ud[0] = sx(static_cast<uint32_t>(r[25].sw[0] >> 3));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x8u)));
        r[10].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 3));
        r[2].ud[0] = sx(r[4].uw[0] + r[7].uw[0]);
        r[3].ud[0] = sx(r[9].uw[0] << 3);
        r[2].ud[0] = sx(r[2].uw[0] << 4);
        r[3].ud[0] = sx(r[25].uw[0] - r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x200u);
        r[4].ud[0] = sx(r[10].uw[0] << 3);
        r[2].ud[0] = sx(r[12].uw[0] + r[2].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] - r[4].uw[0]);
        r[12].ud[0] = r[17].ud[0] & 0x1ull;
        r[25].ud[0] = r[21].ud[0] & 0x1ull;
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[3].uw[0]);
        {
            const bool c = r[25].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[16].uw[0], r[2].uw[0]);
            if (c)
            {
                goto L_02cc;
            }
        }
        r[2].ud[0] = sx(r[8].uw[0] << (r[15].uw[0] & 31u));
        r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[2].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[8].uw[0]);
                goto L_0300;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[3].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(r[8].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[3].uw[0]);
        goto L_0304;
    L_02cc:
        r[2].ud[0] = sx(r[8].uw[0] << (r[15].uw[0] & 31u));
        r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[2].ud[0] = r[2].sd[0] < 9ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[8].uw[0]);
                goto L_0300;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[3].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[15].uw[0] & 31u)));
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        r[4].ud[0] = sx(r[8].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[4].uw[0]);
        goto L_0304;
    L_0300:
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[0].uw[0]);
    L_0304:
        r[2].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[17].ud[0] = sx(call.hi(3));
        r[2].ud[0] = sx(r[2].uw[0] << (r[15].uw[0] & 31u));
        r[7].ud[0] = sx(r[17].uw[0] + call.lo(3));
        st<uint32_t>(call, (r[16].uw[0] + 0x10u), r[2].uw[0]);
        r[3].ud[0] = sx(r[10].uw[0] - r[14].uw[0]);
        r[4].ud[0] = sx(r[9].uw[0] - r[11].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x280u)));
        r[4].ud[0] = sx(r[4].uw[0] << 1);
        r[11].ud[0] = sx(r[0].uw[0] + 0x180u);
        r[4].ud[0] = sx(r[4].uw[0] + r[3].uw[0]);
        r[10].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[10].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[11].uw[0]);
        r[14].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x10u)));
        r[15].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[11].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] << 3);
        r[3].ud[0] = sx(call.hi(4));
        r[9].ud[0] = sx(r[6].uw[0] + 0x400u);
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(4));
        r[13].ud[0] = sx(ld<uint32_t>(call, r[22].uw[0]));
        r[4].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + 0x100u);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[12].uw[0] << 1);
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xcu)));
        r[2].ud[0] = r[30].ud[0] | r[2].ud[0];
        r[14].ud[0] = sx(r[5].uw[0] + r[14].uw[0]);
        r[2].ud[0] = r[2].ud[0] | r[25].ud[0];
        r[17].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[14].uw[0], r[11].uw[0]);
        r[8].ud[0] = sx(r[12].uw[0] << 2);
        r[8].ud[0] = sx(r[8].uw[0] + r[3].uw[0]);
        r[5].ud[0] = sx(call.hi(5));
        r[9].ud[0] = sx(r[4].uw[0] + r[9].uw[0]);
        r[12].ud[0] = sx(r[7].uw[0] + 0x12cu);
        r[3].ud[0] = sx(r[23].uw[0] << 2);
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(5));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[3].ud[0] = sx(r[3].uw[0] + r[10].uw[0]);
        r[12].ud[0] = sx(r[10].uw[0] + r[12].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + r[6].uw[0]);
        r[14].ud[0] = sx(r[17].uw[0] + r[13].uw[0]);
        r[6].ud[0] = sx(r[7].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x14u), r[4].uw[0]);
        r[11].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
        r[13].ud[0] = sx(r[13].uw[0] + r[15].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, r[12].uw[0]));
        r[8].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[16].uw[0] + 0x18u), r[9].uw[0]);
        r[10].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x1u);
        st<uint32_t>(call, (r[6].uw[0] + 0x8u), r[13].uw[0]);
        r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[8].uw[0] + 0x28u), r[11].uw[0]);
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        st<uint32_t>(call, (r[7].uw[0] + 0x18u), r[14].uw[0]);
        st<uint32_t>(call, (r[10].uw[0] + 0x38u), r[4].uw[0]);
        st<uint32_t>(call, r[12].uw[0], r[5].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xb0u);
            return;
        }
    }
    SHARED_RESUMES(_getRef0, 0xb8, 0xc0, 0x150, 0x184, 0x188, 0x23c, 0x250, 0x2cc, 0x300, 0x304);

    // void _doMC(_sceMpegCtx *ctx): runs the motion-compensation list built for the macroblock (each entry's
    // interpolation routine through its pointer) and adds or copies the result into the reference image. It calls
    // _Error, _copyRefImage, _copyAddRefImage, a function pointer.
    // From TMB 0x20ac78 _doMC.
    SHARED_ROUTINE(_doMC, SHARED_SIG(0x02a943115fc2a6f3ull, 0x18c), calls, none, "ggcggtgtgt")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x70: goto L_0070;
        case 0x7c: goto L_007c;
        case 0x90: goto L_0090;
        case 0xa0: goto L_00a0;
        case 0xd0: goto L_00d0;
        case 0xd8: goto L_00d8;
        case 0x11c: goto L_011c;
        case 0x154: goto L_0154;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x140u);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[20].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[20].uw[0], r[2].uw[0]);
        r[21].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[4].ud[0] = sx(r[21].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = sx(r[4].uw[0] + r[5].uw[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x138u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(r[4].uw[0] + 0x12cu);
            if (c)
            {
                goto L_00a0;
            }
        }
        r[6].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[2].sd[0] <= 0;
            r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00a0;
            }
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0x48u);
        r[3].ud[0] = sx(r[4].uw[0] + 0x38u);
        r[17].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xfffffff0u)));
    L_0070:
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        {
            const uint32_t target = r[2].uw[0];
            r[18].ud[0] = sx(r[18].uw[0] + 0x1u);
            if (call.callGuest(8, target, call.at(0x7c)))
                return;
        }
    L_007c:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[4].ud[0] = sx(r[17].uw[0] + 0x70u);
        r[16].ud[0] = sx(r[16].uw[0] + 0x4u);
        {
            const uint32_t target = r[3].uw[0];
            r[17].ud[0] = sx(r[17].uw[0] + 0x1cu);
            if (call.callGuest(8, target, call.at(0x90)))
                return;
        }
    L_0090:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[19].uw[0]));
        r[2].ud[0] = r[18].sd[0] < r[2].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xfffffff0u)));
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
    L_00a0:
        r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[5].ud[0] = sx(r[21].uw[0] + call.lo(1));
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[20].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(r[5].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x130u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
            if (c)
            {
                goto L_00d8;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x13cu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(3));
            if (c)
            {
                goto L_00d0;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(3));
        if (call.callGuest(8, call.callee(2), call.at(0xd0))) // _Error
            return;
    L_00d0:
        r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[5].ud[0] = sx(r[21].uw[0] + call.lo(4));
    L_00d8:
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[20].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(r[5].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x130u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x13cu)));
                goto L_011c;
            }
        }
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x128u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
        call.tailCallRef(5);
        return; // _copyRefImage
    L_011c:
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(r[5].uw[0] + r[4].uw[0]);
                goto L_0154;
            }
        }
        r[3].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x128u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(6))));
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
        call.tailCallRef(7);
        return; // _copyRefImage
    L_0154:
        r[6].ud[0] = sx(call.hi(8));
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(8))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x128u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
        call.tailCallRef(9);
        return; // _copyAddRefImage
        call.jumpGuest(call.at(0x18c));
        return; // falls through into the next function
    }
    SHARED_RESUMES(_doMC, 0x70, 0x7c, 0x90, 0xa0, 0xd0, 0xd8, 0x11c, 0x154);

    // void _rix_000(...): reference block fetch, full-pel (x and y), 16-wide: copies 16 rows (MMI quadwords) of luma.
    // A leaf (no calls).
    // From TMB 0x20ae08 _rix_000.
    SHARED_ROUTINE(_rix_000, SHARED_SIG(0x302963da03ca9a68ull, 0x74), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[11].ud[0] = sx(r[12].uw[0] << 1);
        r[15].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
    L_0024:
        ld128(call, r[5].uw[0], &r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        ld128(call, r[6].uw[0], &r[9]);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[10] = bozo::mmi::qfsrv(r[9], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[9] = bozo::mmi::pextub(r[0], r[10]);
        st128(call, r[14].uw[0], &r[8]);
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        st128(call, (r[14].uw[0] + 0x10u), &r[9]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[11].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x24)))
                    return;
                goto L_0024;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[15].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[15].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x24)))
                    return;
                goto L_0024;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_000, 0x24);

    // void _ri0_000(...): reference block fetch, full-pel, 8-wide chroma variant. A leaf (no calls).
    // From TMB 0x20ae80 _ri0_000.
    SHARED_ROUTINE(_ri0_000, SHARED_SIG(0xa6daab69490cb090ull, 0x94), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        default: break;
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[11].ud[0] = sx(r[12].uw[0] << 1);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[24].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0020:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[15].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0028:
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[9] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[9]);
        st128(call, r[14].uw[0], &r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[14].ud[0] = sx(r[14].uw[0] + r[11].uw[0]);
        {
            const bool c = r[7].sd[0] > 0;
            r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[15].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[15].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        {
            const bool c = r[24].ud[0] != r[0].ud[0];
            r[24].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x20)))
                    return;
                goto L_0020;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_000, 0x20, 0x28);

    // void _rix_001(...): reference block fetch, half-pel horizontally: averages neighbouring pixels
    // (pextlb/paddh/psrlh). A leaf (no calls).
    // From TMB 0x20af18 _rix_001.
    SHARED_ROUTINE(_rix_001, SHARED_SIG(0xfc1ca6508be1dc6bull, 0xb4), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0x94: goto L_0094;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        ld128(call, r[5].uw[0], &r[8]);
        r[12].ud[0] = sx(r[24].uw[0] << 1);
        ld128(call, r[6].uw[0], &r[9]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[9], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[9] = bozo::mmi::pextub(r[0], r[10]);
            if (c)
            {
                goto L_0094;
            }
        }
    L_0044:
        r[5].ud[0] = sx(r[5].uw[0] + r[24].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[24].uw[0]);
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        r[2] = bozo::mmi::paddh(r[8], r[10]);
        r[3] = bozo::mmi::paddh(r[9], r[15]);
        r[8] = bozo::mmi::por(r[10], r[0]);
        r[9] = bozo::mmi::por(r[15], r[0]);
        r[2] = bozo::mmi::paddh(r[2], r[25]);
        r[3] = bozo::mmi::paddh(r[3], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 1);
        r[3] = bozo::mmi::psrlh(r[3], 1);
        st128(call, r[14].uw[0], &r[2]);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[12].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x44)))
                    return;
                goto L_0044;
            }
        }
    L_0094:
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x44)))
                    return;
                goto L_0044;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_001, 0x44, 0x94);

    // void _ri0_001(...): reference block fetch, half-pel horizontally, chroma variant. A leaf (no calls).
    // From TMB 0x20afd0 _ri0_001.
    SHARED_ROUTINE(_ri0_001, SHARED_SIG(0x5979d0a563d6c5aeull, 0xcc), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x48: goto L_0048;
        case 0x84: goto L_0084;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[24].ud[0] = sx(r[12].uw[0] << 1);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[11].ud[0] = r[11].ud[0] | 0x8000ull;
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[15] = bozo::mmi::pextlb(r[0], r[8]);
            if (c)
            {
                goto L_0084;
            }
        }
    L_0048:
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[9] = bozo::mmi::paddh(r[10], r[15]);
        r[15] = bozo::mmi::por(r[10], r[0]);
        r[10] = bozo::mmi::paddh(r[9], r[25]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[24].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
    L_0084:
        r[10] = bozo::mmi::psrah(r[11], 15);
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[10].ud[0] = r[10].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0x7fffull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        r[10].ud[0] = r[11].ud[0] & 0x1ull;
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0xfffeull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_001, 0x28, 0x48, 0x84);

    // void _rix_010(...): reference block fetch, half-pel vertically: averages two rows. A leaf (no calls).
    // From TMB 0x20b0a0 _rix_010.
    SHARED_ROUTINE(_rix_010, SHARED_SIG(0x7a81763e489cfd40ull, 0xac), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[9].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[8].ud[0] = sx(r[9].uw[0] << 1);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_002c:
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[3] = bozo::mmi::qfsrv(r[10], r[15], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[3] = bozo::mmi::qfsrv(r[3], r[2], call.ctx->sa);
        r[2] = bozo::mmi::pextlb(r[0], r[3]);
        r[3] = bozo::mmi::pextub(r[0], r[3]);
        r[10] = bozo::mmi::paddh(r[10], r[2]);
        r[15] = bozo::mmi::paddh(r[15], r[3]);
        r[2] = bozo::mmi::paddh(r[10], r[25]);
        r[3] = bozo::mmi::paddh(r[15], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 1);
        r[3] = bozo::mmi::psrlh(r[3], 1);
        st128(call, r[14].uw[0], &r[2]);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        r[5].ud[0] = sx(r[5].uw[0] + r[9].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[9].uw[0]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[8].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x2c)))
                    return;
                goto L_002c;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[12].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x2c)))
                    return;
                goto L_002c;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_010, 0x2c);

    // void _ri0_010(...): reference block fetch, half-pel vertically, chroma variant. A leaf (no calls).
    // From TMB 0x20b150 _ri0_010.
    SHARED_ROUTINE(_ri0_010, SHARED_SIG(0xa1618257ae93b639ull, 0xb8), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[12].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[3].uw[0] << 1);
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0030:
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[3].uw[0]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[10] = bozo::mmi::paddh(r[9], r[8]);
        r[10] = bozo::mmi::paddh(r[10], r[25]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[2].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[12].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_010, 0x28, 0x30);

    // void _rix_011(...): reference block fetch, half-pel both ways: averages four pixels. A leaf (no calls).
    // From TMB 0x20b208 _rix_011.
    SHARED_ROUTINE(_rix_011, SHARED_SIG(0x00a3d3ef713158f0ull, 0xf8), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x64: goto L_0064;
        case 0xd8: goto L_00d8;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[25] = bozo::mmi::psllh(r[25], 1);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        ld128(call, r[5].uw[0], &r[8]);
        ld128(call, r[6].uw[0], &r[9]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[9], r[8], call.ctx->sa);
        r[15] = bozo::mmi::qfsrv(r[8], r[9], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[9] = bozo::mmi::pextub(r[0], r[10]);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[15] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[15]);
        r[15] = bozo::mmi::pextub(r[0], r[15]);
        r[8] = bozo::mmi::paddh(r[8], r[10]);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[9] = bozo::mmi::paddh(r[9], r[15]);
            if (c)
            {
                goto L_00d8;
            }
        }
    L_0064:
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[3] = bozo::mmi::qfsrv(r[10], r[15], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[3] = bozo::mmi::qfsrv(r[3], r[2], call.ctx->sa);
        r[2] = bozo::mmi::pextlb(r[0], r[3]);
        r[3] = bozo::mmi::pextub(r[0], r[3]);
        r[10] = bozo::mmi::paddh(r[10], r[2]);
        r[15] = bozo::mmi::paddh(r[15], r[3]);
        r[2] = bozo::mmi::paddh(r[8], r[10]);
        r[3] = bozo::mmi::paddh(r[9], r[15]);
        r[8] = bozo::mmi::por(r[10], r[0]);
        r[9] = bozo::mmi::por(r[15], r[0]);
        r[2] = bozo::mmi::paddh(r[2], r[25]);
        r[3] = bozo::mmi::paddh(r[3], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 2);
        r[3] = bozo::mmi::psrlh(r[3], 2);
        st128(call, r[14].uw[0], &r[2]);
        r[10].ud[0] = sx(r[12].uw[0] << 1);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[10].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x64)))
                    return;
                goto L_0064;
            }
        }
    L_00d8:
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x64)))
                    return;
                goto L_0064;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_011, 0x64, 0xd8);

    // void _ri0_011(...): reference block fetch, half-pel both ways, chroma variant. A leaf (no calls).
    // From TMB 0x20b300 _ri0_011.
    SHARED_ROUTINE(_ri0_011, SHARED_SIG(0x7b02717a47fede42ull, 0xfc), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x60: goto L_0060;
        case 0xb4: goto L_00b4;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[25] = bozo::mmi::psllh(r[25], 1);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[11].ud[0] = r[11].ud[0] | 0x8000ull;
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[15] = bozo::mmi::paddh(r[9], r[8]);
            if (c)
            {
                goto L_00b4;
            }
        }
    L_0060:
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[10] = bozo::mmi::paddh(r[9], r[8]);
        r[9] = bozo::mmi::paddh(r[10], r[15]);
        r[15] = bozo::mmi::por(r[10], r[0]);
        r[10] = bozo::mmi::paddh(r[9], r[25]);
        r[8].ud[0] = sx(r[12].uw[0] << 1);
        r[10] = bozo::mmi::psrlh(r[10], 2);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[8].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
    L_00b4:
        r[10] = bozo::mmi::psrah(r[11], 15);
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[10].ud[0] = r[10].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0x7fffull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        r[10].ud[0] = r[11].ud[0] & 0x1ull;
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0xfffeull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_011, 0x28, 0x60, 0xb4);

    // void _rix_100(...): reference block fetch, full-pel, the field (every other row) form. A leaf (no calls).
    // From TMB 0x20b400 _rix_100.
    SHARED_ROUTINE(_rix_100, SHARED_SIG(0xd0f0f1293c656bf9ull, 0xa4), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[9].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[8].ud[0] = sx(r[9].uw[0] << 1);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
    L_0024:
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        ld128(call, r[14].uw[0], &r[2]);
        ld128(call, (r[14].uw[0] + 0x10u), &r[3]);
        r[2] = bozo::mmi::paddh(r[2], r[10]);
        r[3] = bozo::mmi::paddh(r[3], r[15]);
        r[10] = bozo::mmi::pcgth(r[2], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[2], r[10]);
        r[2] = bozo::mmi::psrlh(r[10], 1);
        r[10] = bozo::mmi::pcgth(r[3], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[3], r[10]);
        r[3] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[2]);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[9].uw[0]);
        r[14].ud[0] = sx(r[14].uw[0] + r[8].uw[0]);
        {
            const bool c = r[7].sd[0] > 0;
            r[6].ud[0] = sx(r[6].uw[0] + r[9].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x24)))
                    return;
                goto L_0024;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[12].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x24)))
                    return;
                goto L_0024;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_100, 0x24);

    // void _ri0_100(...): reference block fetch, full-pel, field form, chroma variant. A leaf (no calls).
    // From TMB 0x20b4a8 _ri0_100.
    SHARED_ROUTINE(_ri0_100, SHARED_SIG(0xb575d7bb58a7c65eull, 0xac), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        default: break;
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[3].uw[0] << 1);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
    L_0020:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0028:
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[3].uw[0]);
        ld128(call, r[14].uw[0], &r[8]);
        r[10] = bozo::mmi::paddh(r[9], r[8]);
        r[9] = bozo::mmi::pcgth(r[10], r[0]);
        r[9] = bozo::mmi::psrlh(r[9], 15);
        r[10] = bozo::mmi::paddh(r[10], r[9]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[2].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[12].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x20)))
                    return;
                goto L_0020;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_100, 0x20, 0x28);

    // void _rix_101(...): reference block fetch, half-pel horizontally, field form. A leaf (no calls).
    // From TMB 0x20b558 _rix_101.
    SHARED_ROUTINE(_rix_101, SHARED_SIG(0x32874d3925e070cbull, 0xe4), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0xc4: goto L_00c4;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        ld128(call, r[5].uw[0], &r[8]);
        ld128(call, r[6].uw[0], &r[9]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[9], r[8], call.ctx->sa);
        r[24].ud[0] = sx(r[12].uw[0] << 1);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[9] = bozo::mmi::pextub(r[0], r[10]);
            if (c)
            {
                goto L_00c4;
            }
        }
    L_0044:
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        r[2] = bozo::mmi::paddh(r[8], r[10]);
        r[3] = bozo::mmi::paddh(r[9], r[15]);
        r[8] = bozo::mmi::por(r[10], r[0]);
        r[9] = bozo::mmi::por(r[15], r[0]);
        r[2] = bozo::mmi::paddh(r[2], r[25]);
        r[3] = bozo::mmi::paddh(r[3], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 1);
        r[3] = bozo::mmi::psrlh(r[3], 1);
        ld128(call, r[14].uw[0], &r[10]);
        ld128(call, (r[14].uw[0] + 0x10u), &r[15]);
        r[2] = bozo::mmi::paddh(r[2], r[10]);
        r[3] = bozo::mmi::paddh(r[3], r[15]);
        r[10] = bozo::mmi::pcgth(r[2], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[2], r[10]);
        r[2] = bozo::mmi::psrlh(r[10], 1);
        r[10] = bozo::mmi::pcgth(r[3], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[3], r[10]);
        r[3] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[2]);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[24].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x44)))
                    return;
                goto L_0044;
            }
        }
    L_00c4:
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x44)))
                    return;
                goto L_0044;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_101, 0x44, 0xc4);

    // void _ri0_101(...): reference block fetch, half-pel horizontally, field form, chroma variant. A leaf (no calls).
    // From TMB 0x20b640 _ri0_101.
    SHARED_ROUTINE(_ri0_101, SHARED_SIG(0xbbf86a2514537d26ull, 0xe4), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x48: goto L_0048;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[24].ud[0] = sx(r[12].uw[0] << 1);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[11].ud[0] = r[11].ud[0] | 0x8000ull;
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[15] = bozo::mmi::pextlb(r[0], r[8]);
            if (c)
            {
                goto L_009c;
            }
        }
    L_0048:
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[9] = bozo::mmi::paddh(r[10], r[15]);
        r[15] = bozo::mmi::por(r[10], r[0]);
        r[10] = bozo::mmi::paddh(r[9], r[25]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        ld128(call, r[14].uw[0], &r[8]);
        r[10] = bozo::mmi::paddh(r[10], r[8]);
        r[9] = bozo::mmi::pcgth(r[10], r[0]);
        r[9] = bozo::mmi::psrlh(r[9], 15);
        r[10] = bozo::mmi::paddh(r[10], r[9]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[24].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
    L_009c:
        r[10] = bozo::mmi::psrah(r[11], 15);
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[10].ud[0] = r[10].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0x7fffull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        r[10].ud[0] = r[11].ud[0] & 0x1ull;
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0xfffeull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_101, 0x28, 0x48, 0x9c);

    // void _rix_110(...): reference block fetch, half-pel vertically, field form. A leaf (no calls).
    // From TMB 0x20b728 _rix_110.
    SHARED_ROUTINE(_rix_110, SHARED_SIG(0x4ccc8723761ee2d8ull, 0xdc), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[9].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[8].ud[0] = sx(r[9].uw[0] << 1);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_002c:
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[3] = bozo::mmi::qfsrv(r[10], r[15], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[3] = bozo::mmi::qfsrv(r[3], r[2], call.ctx->sa);
        r[2] = bozo::mmi::pextlb(r[0], r[3]);
        r[3] = bozo::mmi::pextub(r[0], r[3]);
        r[10] = bozo::mmi::paddh(r[10], r[2]);
        r[15] = bozo::mmi::paddh(r[15], r[3]);
        r[2] = bozo::mmi::paddh(r[10], r[25]);
        r[3] = bozo::mmi::paddh(r[15], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 1);
        r[3] = bozo::mmi::psrlh(r[3], 1);
        ld128(call, r[14].uw[0], &r[10]);
        ld128(call, (r[14].uw[0] + 0x10u), &r[15]);
        r[2] = bozo::mmi::paddh(r[2], r[10]);
        r[3] = bozo::mmi::paddh(r[3], r[15]);
        r[10] = bozo::mmi::pcgth(r[2], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[2], r[10]);
        r[2] = bozo::mmi::psrlh(r[10], 1);
        r[10] = bozo::mmi::pcgth(r[3], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[3], r[10]);
        r[3] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[2]);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        r[5].ud[0] = sx(r[5].uw[0] + r[9].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[9].uw[0]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[8].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x2c)))
                    return;
                goto L_002c;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[12].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x2c)))
                    return;
                goto L_002c;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_110, 0x2c);

    // void _ri0_110(...): reference block fetch, half-pel vertically, field form, chroma variant. A leaf (no calls).
    // From TMB 0x20b808 _ri0_110.
    SHARED_ROUTINE(_ri0_110, SHARED_SIG(0x869c25da23be91ffull, 0xd0), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[12].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[3].uw[0] << 1);
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0030:
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[3].uw[0]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[10] = bozo::mmi::paddh(r[9], r[8]);
        r[10] = bozo::mmi::paddh(r[10], r[25]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        ld128(call, r[14].uw[0], &r[8]);
        r[10] = bozo::mmi::paddh(r[10], r[8]);
        r[9] = bozo::mmi::pcgth(r[10], r[0]);
        r[9] = bozo::mmi::psrlh(r[9], 15);
        r[10] = bozo::mmi::paddh(r[10], r[9]);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[2].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            r[12].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_110, 0x28, 0x30);

    // void _rix_111(...): reference block fetch, half-pel both ways, field form. A leaf (no calls).
    // From TMB 0x20b8d8 _rix_111.
    SHARED_ROUTINE(_rix_111, SHARED_SIG(0xf33260073d05b9d7ull, 0x128), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x64: goto L_0064;
        case 0x108: goto L_0108;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[25] = bozo::mmi::psllh(r[25], 1);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[24].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[12].ud[0] = sx(r[0].uw[0] + 0x1u);
        ld128(call, r[5].uw[0], &r[8]);
        ld128(call, r[6].uw[0], &r[9]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[9], r[8], call.ctx->sa);
        r[15] = bozo::mmi::qfsrv(r[8], r[9], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[9] = bozo::mmi::pextub(r[0], r[10]);
        r[11].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        call.ctx->sa = ((r[12].uw[0] ^ 0x0u) & 15u) * 8u;
        r[15] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[15]);
        r[15] = bozo::mmi::pextub(r[0], r[15]);
        r[8] = bozo::mmi::paddh(r[8], r[10]);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[9] = bozo::mmi::paddh(r[9], r[15]);
            if (c)
            {
                goto L_0108;
            }
        }
    L_0064:
        r[5].ud[0] = sx(r[5].uw[0] + r[24].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + r[24].uw[0]);
        ld128(call, r[5].uw[0], &r[10]);
        ld128(call, r[6].uw[0], &r[15]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[2] = bozo::mmi::qfsrv(r[15], r[10], call.ctx->sa);
        r[3] = bozo::mmi::qfsrv(r[10], r[15], call.ctx->sa);
        r[10] = bozo::mmi::pextlb(r[0], r[2]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[15] = bozo::mmi::pextub(r[0], r[2]);
        call.ctx->sa = ((r[12].uw[0] ^ 0x0u) & 15u) * 8u;
        r[3] = bozo::mmi::qfsrv(r[3], r[2], call.ctx->sa);
        r[2] = bozo::mmi::pextlb(r[0], r[3]);
        r[3] = bozo::mmi::pextub(r[0], r[3]);
        r[10] = bozo::mmi::paddh(r[10], r[2]);
        r[15] = bozo::mmi::paddh(r[15], r[3]);
        r[2] = bozo::mmi::paddh(r[8], r[10]);
        r[3] = bozo::mmi::paddh(r[9], r[15]);
        r[8] = bozo::mmi::por(r[10], r[0]);
        r[9] = bozo::mmi::por(r[15], r[0]);
        r[2] = bozo::mmi::paddh(r[2], r[25]);
        r[3] = bozo::mmi::paddh(r[3], r[25]);
        r[2] = bozo::mmi::psrlh(r[2], 2);
        r[3] = bozo::mmi::psrlh(r[3], 2);
        ld128(call, r[14].uw[0], &r[10]);
        ld128(call, (r[14].uw[0] + 0x10u), &r[15]);
        r[2] = bozo::mmi::paddh(r[2], r[10]);
        r[3] = bozo::mmi::paddh(r[3], r[15]);
        r[10] = bozo::mmi::pcgth(r[2], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[2], r[10]);
        r[2] = bozo::mmi::psrlh(r[10], 1);
        r[10] = bozo::mmi::pcgth(r[3], r[0]);
        r[10] = bozo::mmi::psrlh(r[10], 15);
        r[10] = bozo::mmi::paddh(r[3], r[10]);
        r[3] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[2]);
        r[10].ud[0] = sx(r[24].uw[0] << 1);
        st128(call, (r[14].uw[0] + 0x10u), &r[3]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[10].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x64)))
                    return;
                goto L_0064;
            }
        }
    L_0108:
        r[5].ud[0] = sx(r[5].uw[0] + 0x80u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x80u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[10].ud[0] = r[11].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x64)))
                    return;
                goto L_0064;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_rix_111, 0x64, 0x108);

    // void _ri0_111(...): reference block fetch, half-pel both ways, field form, chroma variant. A leaf (no calls).
    // From TMB 0x20ba00 _ri0_111.
    SHARED_ROUTINE(_ri0_111, SHARED_SIG(0x6cdabdeed77cf829ull, 0x114), calls, none, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x60: goto L_0060;
        case 0xcc: goto L_00cc;
        default: break;
        }
        r[25] = bozo::mmi::pnor(r[0], r[0]);
        r[25] = bozo::mmi::psrlh(r[25], 15);
        r[25] = bozo::mmi::psllh(r[25], 1);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        r[24].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0028:
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        r[11].ud[0] = r[11].ud[0] | 0x8000ull;
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        {
            const bool c = r[7].ud[0] == r[0].ud[0];
            r[15] = bozo::mmi::paddh(r[9], r[8]);
            if (c)
            {
                goto L_00cc;
            }
        }
    L_0060:
        r[6].ud[0] = sx(r[6].uw[0] + r[12].uw[0]);
        r[8].ud[0] = ld<uint64_t>(call, r[5].uw[0]);
        r[9].ud[0] = ld<uint64_t>(call, r[6].uw[0]);
        r[8] = bozo::mmi::pcpyld(r[9], r[8]);
        call.ctx->sa = ((r[13].uw[0] ^ 0x0u) & 15u) * 8u;
        r[8] = bozo::mmi::qfsrv(r[8], r[8], call.ctx->sa);
        r[9] = bozo::mmi::pextlb(r[0], r[8]);
        r[7].ud[0] = sx(r[7].uw[0] + 0xffffffffu);
        r[5].ud[0] = sx(r[5].uw[0] + r[12].uw[0]);
        call.ctx->sa = ((r[24].uw[0] ^ 0x0u) & 15u) * 8u;
        r[10] = bozo::mmi::qfsrv(r[0], r[8], call.ctx->sa);
        r[8] = bozo::mmi::pextlb(r[0], r[10]);
        r[10] = bozo::mmi::paddh(r[9], r[8]);
        r[9] = bozo::mmi::paddh(r[10], r[15]);
        r[15] = bozo::mmi::por(r[10], r[0]);
        r[10] = bozo::mmi::paddh(r[9], r[25]);
        r[10] = bozo::mmi::psrlh(r[10], 2);
        ld128(call, r[14].uw[0], &r[8]);
        r[10] = bozo::mmi::paddh(r[10], r[8]);
        r[9] = bozo::mmi::pcgth(r[10], r[0]);
        r[9] = bozo::mmi::psrlh(r[9], 15);
        r[10] = bozo::mmi::paddh(r[10], r[9]);
        r[8].ud[0] = sx(r[12].uw[0] << 1);
        r[10] = bozo::mmi::psrlh(r[10], 1);
        st128(call, r[14].uw[0], &r[10]);
        {
            const bool c = r[7].sd[0] > 0;
            r[14].ud[0] = sx(r[14].uw[0] + r[8].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
    L_00cc:
        r[10] = bozo::mmi::psrah(r[11], 15);
        r[5].ud[0] = sx(r[5].uw[0] + 0x140u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[6].ud[0] = sx(r[6].uw[0] + 0x140u);
        r[10].ud[0] = r[10].ud[0] & r[7].ud[0];
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0x7fffull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x14u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[14].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(r[5].uw[0] + 0x40u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x40u);
        r[14].ud[0] = sx(r[14].uw[0] + 0x80u);
        r[10].ud[0] = r[11].ud[0] & 0x1ull;
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            r[11].ud[0] = r[11].ud[0] & 0xfffeull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_ri0_111, 0x28, 0x60, 0xcc);

    // void _copyAddRefImage(...): adds the decoded residual (saturated, pminh/pmaxh, packed with ppacb) to the
    // prediction into the picture. A leaf (no calls).
    // From TMB 0x20bb18 _copyAddRefImage.
    SHARED_ROUTINE(_copyAddRefImage, SHARED_SIG(0x714ad3620d77a378ull, 0x5c), calls, none, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[12].ud[0] = sx(r[0].uw[0] + 0x18u);
        r[10].ud[0] = sx(call.hi(0));
        r[10].ud[0] = sx(r[10].uw[0] + call.lo(0));
        ld128(call, r[10].uw[0], &r[11]);
    L_0010:
        ld128(call, r[5].uw[0], &r[8]);
        r[12].ud[0] = sx(r[12].uw[0] + 0xffffffffu);
        ld128(call, r[6].uw[0], &r[13]);
        r[4].ud[0] = sx(r[4].uw[0] + 0x10u);
        ld128(call, (r[5].uw[0] + 0x10u), &r[9]);
        r[8] = bozo::mmi::paddh(r[8], r[13]);
        ld128(call, (r[6].uw[0] + 0x10u), &r[2]);
        r[8] = bozo::mmi::pminh(r[8], r[11]);
        r[9] = bozo::mmi::paddh(r[9], r[2]);
        r[8] = bozo::mmi::pmaxh(r[8], r[0]);
        r[9] = bozo::mmi::pminh(r[9], r[11]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20u);
        r[9] = bozo::mmi::pmaxh(r[9], r[0]);
        r[6].ud[0] = sx(r[6].uw[0] + 0x20u);
        r[10] = bozo::mmi::ppacb(r[9], r[8]);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            st128(call, (r[4].uw[0] + 0xfffffff0u), &r[10]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
        {
            return;
        }
    }
    SHARED_RESUMES(_copyAddRefImage, 0x10);

    // void _copyRefImage(...): copies the prediction (an intra-less block) into the picture. A leaf (no calls).
    // From TMB 0x20bb78 _copyRefImage.
    SHARED_ROUTINE(_copyRefImage, SHARED_SIG(0xab85a43fc06e417bull, 0x60), calls, none, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x48: goto L_0048;
        default: break;
        }
        r[12].ud[0] = sx(r[0].uw[0] + 0x18u);
        r[10].ud[0] = sx(call.hi(0));
        r[10].ud[0] = sx(r[10].uw[0] + call.lo(0));
        ld128(call, r[10].uw[0], &r[11]);
    L_0010:
        ld128(call, r[5].uw[0], &r[8]);
        r[12].ud[0] = sx(r[12].uw[0] + 0xffffffffu);
        r[8] = bozo::mmi::pminh(r[8], r[11]);
        ld128(call, (r[5].uw[0] + 0x10u), &r[9]);
        r[8] = bozo::mmi::pmaxh(r[8], r[0]);
        r[9] = bozo::mmi::pminh(r[9], r[11]);
        r[5].ud[0] = sx(r[5].uw[0] + 0x20u);
        r[9] = bozo::mmi::pmaxh(r[9], r[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0x10u);
        r[10] = bozo::mmi::ppacb(r[9], r[8]);
        {
            const bool c = r[12].ud[0] != r[0].ud[0];
            st128(call, (r[4].uw[0] + 0xfffffff0u), &r[10]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
    L_0048:
        {
            return;
        }
    }
    SHARED_RESUMES(_copyRefImage, 0x10, 0x48);

    // void _ipuSetMPEG1(int mpeg1): sets or clears IPU_CTRL's MPEG-1 bit. A leaf (no calls).
    // From TMB 0x20bbd8 _ipuSetMPEG1.
    SHARED_ROUTINE(_ipuSetMPEG1, SHARED_SIG(0xeabe46630451ea65ull, 0x28), calls, none, "gg")
    {
        auto &r = call.ctx->r;
        r[5].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.hi(1));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[4].ud[0] = sx(r[4].uw[0] << 23);
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[4].ud[0];
        {
            st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
            return;
        }
    }

    // int _waitBdecOut(sceMpeg *mp, _sceMpegCtx *ctx): waits for the IPU's BDEC output DMA (IPU_FROM) to drain,
    // calling the no-data callback while it waits; reports an IPU error. It calls _waitIpuIdle, _dispatchMpegCallback,
    // _Error.
    // From TMB 0x20bc00 _waitBdecOut.
    SHARED_ROUTINE(_waitBdecOut, SHARED_SIG(0x5877adddbb9772a5ull, 0x1fc), calls, v0, "cgggghgchgghhhggggggcggchggchhggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        case 0x48: goto L_0048;
        case 0x88: goto L_0088;
        case 0x8c: goto L_008c;
        case 0xb8: goto L_00b8;
        case 0xbc: goto L_00bc;
        case 0xc0: goto L_00c0;
        case 0xc4: goto L_00c4;
        case 0xfc: goto L_00fc;
        case 0x100: goto L_0100;
        case 0x108: goto L_0108;
        case 0x110: goto L_0110;
        case 0x134: goto L_0134;
        case 0x14c: goto L_014c;
        case 0x16c: goto L_016c;
        case 0x170: goto L_0170;
        case 0x1e0: goto L_01e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x1c))) // _waitIpuIdle
            return;
    L_001c:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_00b8;
            }
        }
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x4000ull;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(call.hi(16));
            if (c)
            {
                goto L_00bc;
            }
        }
        r[16].ud[0] = sx(call.hi(17));
    L_0048:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_008c;
            }
        }
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x100ull;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_008c;
            }
        }
        r[2].ud[0] = sx(call.hi(6));
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(6))));
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        if (call.callGuest(8, call.callee(7), call.at(0x88))) // _dispatchMpegCallback
            return;
    L_0088:
        r[2].ud[0] = sx(call.hi(8));
    L_008c:
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(10));
            if (c)
            {
                goto L_00c0;
            }
        }
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(10));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x4000ull;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(15));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x48)))
                    return;
                goto L_0048;
            }
        }
        goto L_00c4;
    L_00b8:
        r[17].ud[0] = sx(call.hi(11));
    L_00bc:
        r[16].ud[0] = sx(call.hi(12));
    L_00c0:
        r[2].ud[0] = sx(call.hi(13));
    L_00c4:
        r[4].ud[0] = sx(call.hi(14));
        r[4].ud[0] = ld<uint64_t>(call, (r[4].uw[0] + call.lo(14)));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(15));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[4].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(r[3].sd[0] >> 32);
        {
            const bool c = r[4].sd[0] >= 0;
            st<uint32_t>(call, (r[17].uw[0] + call.lo(16)), r[3].uw[0]);
            if (c)
            {
                goto L_0108;
            }
        }
        r[3].ud[0] = r[2].ud[0] & 0x1full;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[16].uw[0] + call.lo(17));
            if (c)
            {
                goto L_00fc;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x20u);
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        goto L_0100;
    L_00fc:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0100:
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        goto L_0110;
    L_0108:
        r[2].ud[0] = sx(r[0].uw[0] + 0x20u);
        st<uint32_t>(call, (r[16].uw[0] + call.lo(18)), r[2].uw[0]);
    L_0110:
        r[2].ud[0] = sx(call.hi(19));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(19));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x4000ull;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(21));
            if (c)
            {
                goto L_01e0;
            }
        }
        r[16].ud[0] = sx(call.hi(22));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(21));
        if (call.callGuest(8, call.callee(20), call.at(0x134))) // _Error
            return;
    L_0134:
        r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(22))));
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[2].uw[0]);
        if (call.callGuest(8, call.callee(23), call.at(0x14c))) // _dispatchMpegCallback
            return;
    L_014c:
        r[3].ud[0] = sx(call.hi(24));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[1].ud[0] = sx(call.hi(25));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(25)), r[3].uw[0]);
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(26))));
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[2].uw[0]);
        if (call.callGuest(8, call.callee(27), call.at(0x16c))) // _dispatchMpegCallback
            return;
    L_016c:
        r[3].ud[0] = sx(call.hi(28));
    L_0170:
        call.ctx->pc = call.at(0x170);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0x178), call.cop0Read(12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x170)))
                    return;
                goto L_0170;
            }
        }
        r[6].ud[0] = sx(call.hi(30));
        r[7].ud[0] = sx(call.hi(29));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(30));
        r[5].ud[0] = sx(call.hi(31));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(31));
        r[3].ud[0] = sx(call.hi(32));
        r[4].ud[0] = sx(call.hi(33));
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(32));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(33));
        st<uint32_t>(call, r[3].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        call.ctx->pc = call.at(0x1cc);
        call.setInterrupts(true);
        r[2].ud[0] = sx(call.hi(34));
        r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(34));
        st<uint32_t>(call, r[2].uw[0], r[0].uw[0]);
    L_01e0:
        r[2].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x80u);
            return;
        }
    }
    SHARED_RESUMES(_waitBdecOut, 0x1c, 0x48, 0x88, 0x8c, 0xb8, 0xbc, 0xc0, 0xc4, 0xfc, 0x100, 0x108, 0x110, 0x134,
                   0x14c, 0x16c, 0x170, 0x1e0);

    // int _dmVector(void): reads a dual-prime differential motion vector (dmvector) with VDEC. It calls _ipuVdec.
    // From TMB 0x20be00 _dmVector.
    SHARED_ROUTINE(_dmVector, SHARED_SIG(0x615ff833b0a7a442ull, 0x1c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // _ipuVdec
            return;
    L_0010:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(_dmVector, 0x10);

    // void _dualPrimeVector(...): the dual-prime motion vectors of the opposite parity, from the vector and its
    // differential. A leaf (no calls).
    // From TMB 0x20be20 _dualPrimeVector.
    SHARED_ROUTINE(_dualPrimeVector, SHARED_SIG(0xef227e1c327a4feaull, 0x188), calls, none, "ggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0x38: goto L_0038;
        case 0x54: goto L_0054;
        case 0x58: goto L_0058;
        case 0x78: goto L_0078;
        case 0x98: goto L_0098;
        case 0x9c: goto L_009c;
        case 0xac: goto L_00ac;
        case 0xbc: goto L_00bc;
        case 0xdc: goto L_00dc;
        case 0x100: goto L_0100;
        case 0x104: goto L_0104;
        case 0x11c: goto L_011c;
        case 0x124: goto L_0124;
        case 0x138: goto L_0138;
        case 0x13c: goto L_013c;
        case 0x158: goto L_0158;
        case 0x15c: goto L_015c;
        case 0x17c: goto L_017c;
        default: break;
        }
        r[8].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(0))));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0124;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(r[6].uw[0] << 1);
                goto L_00ac;
            }
        }
        {
            const bool c = r[6].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
            if (c)
            {
                goto L_0034;
            }
        }
        r[2].ud[0] = sx(r[6].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        goto L_0038;
    L_0034:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 1));
    L_0038:
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        {
            const bool c = r[7].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
            if (c)
            {
                goto L_0054;
            }
        }
        r[2].ud[0] = sx(r[7].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        goto L_0058;
    L_0054:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[7].sw[0] >> 1));
    L_0058:
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[2].ud[0] = sx(r[6].uw[0] << 1);
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        {
            const bool c = r[6].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
            if (c)
            {
                goto L_0078;
            }
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
    L_0078:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
        r[2].ud[0] = sx(r[7].uw[0] << 1);
        r[2].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        {
            const bool c = r[7].sd[0] <= 0;
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
            if (c)
            {
                goto L_0098;
            }
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
    L_0098:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
    L_009c:
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        {
            st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[2].uw[0]);
            return;
        }
    L_00ac:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        {
            const bool c = r[6].sd[0] <= 0;
            r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
            if (c)
            {
                goto L_00bc;
            }
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
    L_00bc:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(r[7].uw[0] << 1);
        r[2].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        {
            const bool c = r[7].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
            if (c)
            {
                goto L_00dc;
            }
        }
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
    L_00dc:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        {
            const bool c = r[6].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
            if (c)
            {
                goto L_0100;
            }
        }
        r[2].ud[0] = sx(r[6].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        goto L_0104;
    L_0100:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 1));
    L_0104:
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
        {
            const bool c = r[7].sd[0] <= 0;
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
            if (c)
            {
                goto L_011c;
            }
        }
        r[2].ud[0] = sx(r[7].uw[0] + 0x1u);
        if (call.checkpoint(32, call.at(0x98)))
            return;
        goto L_0098;
    L_011c:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[7].sw[0] >> 1));
        if (call.checkpoint(32, call.at(0x9c)))
            return;
        goto L_009c;
    L_0124:
        {
            const bool c = r[6].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
            if (c)
            {
                goto L_0138;
            }
        }
        r[2].ud[0] = sx(r[6].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        goto L_013c;
    L_0138:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 1));
    L_013c:
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        {
            const bool c = r[7].sd[0] <= 0;
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
            if (c)
            {
                goto L_0158;
            }
        }
        r[2].ud[0] = sx(r[7].uw[0] + 0x1u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        goto L_015c;
    L_0158:
        r[2].ud[0] = sx(static_cast<uint32_t>(r[7].sw[0] >> 1));
    L_015c:
        r[5].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(2))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[5].uw[0]);
            if (c)
            {
                goto L_017c;
            }
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0xffffffffu);
        {
            st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
            return;
        }
    L_017c:
        r[2].ud[0] = sx(r[5].uw[0] + 0x1u);
        {
            st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
            return;
        }
    }
    SHARED_RESUMES(_dualPrimeVector, 0x34, 0x38, 0x54, 0x58, 0x78, 0x98, 0x9c, 0xac, 0xbc, 0xdc, 0x100, 0x104, 0x11c,
                   0x124, 0x138, 0x13c, 0x158, 0x15c, 0x17c);

    // int _mbAddressIncrement(_sceMpegCtx *ctx): decodes macroblock_address_increment (VDEC, with escapes and
    // stuffing). It calls _ipuVdec, _peepBit, _flushBuf, _Error1.
    // From TMB 0x20bfa8 _mbAddressIncrement.
    SHARED_ROUTINE(_mbAddressIncrement, SHARED_SIG(0x18753dda64ddfc3eull, 0x110), calls, v0, "ccggccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x7c: goto L_007c;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0xc8: goto L_00c8;
        case 0xd4: goto L_00d4;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff60u);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[23].ud[0]);
        r[30].ud[0] = sx(r[0].uw[0] + 0x22u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        r[23].ud[0] = sx(r[0].uw[0] + 0x23u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[22].ud[0] = sx(call.hi(6));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = sx(call.hi(3));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = sx(r[0].uw[0] + 0xfu);
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[31].ud[0]);
        r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
    L_0050:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x58))) // _ipuVdec
            return;
    L_0058:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] == r[30].ud[0];
            r[2].ud[0] = r[16].ud[0] < 0x23ull ? 1u : 0u;
            if (c)
            {
                goto L_00b8;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_007c;
            }
        }
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0090;
            }
        }
        r[17].ud[0] = sx(r[17].uw[0] + r[16].uw[0]);
        goto L_00d4;
    L_007c:
        {
            const bool c = r[16].ud[0] != r[23].ud[0];
            if (c)
            {
                r[17].ud[0] = sx(r[17].uw[0] + r[16].uw[0]);
                goto L_00d4;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[17].ud[0] = sx(r[17].uw[0] + 0x21u);
        goto L_00d8;
    L_0090:
        r[4].ud[0] = sx(r[0].uw[0] + 0xbu);
        if (call.callGuest(8, call.callee(1), call.at(0x98))) // _peepBit
            return;
    L_0098:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(2))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[19].uw[0] + call.lo(3));
            if (c)
            {
                goto L_00c0;
            }
        }
        {
            const bool c = r[3].ud[0] != r[18].ud[0];
            if (c)
            {
                goto L_00c0;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0xbu);
        if (call.callGuest(8, call.callee(4), call.at(0xb8))) // _flushBuf
            return;
    L_00b8:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_00d8;
    L_00c0:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0xc8))) // _Error1
            return;
    L_00c8:
        st<uint32_t>(call, (r[22].uw[0] + call.lo(6)), r[21].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_00e0;
    L_00d4:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_00d8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[17].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x50)))
                    return;
                goto L_0050;
            }
        }
    L_00e0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xa0u);
            return;
        }
    }
    SHARED_RESUMES(_mbAddressIncrement, 0x50, 0x58, 0x7c, 0x90, 0x98, 0xb8, 0xc0, 0xc8, 0xd4, 0xd8, 0xe0);

    // int _pictureData0(sceMpeg *mp, _sceMpegCtx *ctx): decodes the picture's slices one after another, then the last
    // macroblock's motion compensation. It calls _slice0, _waitIpuIdle, _waitBdecOut, _doMC, _Error.
    // From TMB 0x20c0b8 _pictureData0.
    SHARED_ROUTINE(_pictureData0, SHARED_SIG(0x7c9afe2d76aef2f6ull, 0x124), calls, v0, "ggggcccggccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x68: goto L_0068;
        case 0x6c: goto L_006c;
        case 0x74: goto L_0074;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0xb0: goto L_00b0;
        case 0xe4: goto L_00e4;
        case 0xe8: goto L_00e8;
        case 0xfc: goto L_00fc;
        case 0x100: goto L_0100;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.hi(1));
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(1))));
        r[5].ud[0] = sx(call.hi(3));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[17].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[7].uw[0], r[6].uw[0]);
        r[21].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[2].ud[0] = sx(r[21].uw[0] + call.lo(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[20].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(3))));
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[19].ud[0] = sx(r[0].uw[0] + 0x3u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = r[3].ud[0] ^ 0x3ull;
        st<uint32_t>(call, (r[2].uw[0] + 0x284u), r[0].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x280u), r[0].uw[0]);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[17].sw[0] >> 1));
        if (r[3].ud[0] != 0)
            r[17].ud[0] = r[2].ud[0];
    L_0068:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
    L_006c:
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(4), call.at(0x74))) // _slice0
            return;
    L_0074:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] == r[20].ud[0];
            r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x6c)))
                    return;
                goto L_006c;
            }
        }
        {
            const bool c = r[16].ud[0] == r[19].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x68)))
                    return;
                goto L_0068;
            }
        }
        if (call.callGuest(8, call.callee(5), call.at(0x90))) // _waitIpuIdle
            return;
    L_0090:
        if (call.callGuest(8, call.callee(6), call.at(0x98))) // _waitBdecOut
            return;
    L_0098:
        r[3].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[4].ud[0] = sx(call.hi(7));
        if (r[2].ud[0] == 0)
            r[16].ud[0] = r[3].ud[0];
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(7));
        r[17].ud[0] = sx(r[16].uw[0] + 0xffffffffu);
        r[18].ud[0] = r[16].ud[0] < 0x1ull ? 1u : 0u;
    L_00b0:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] >> 8);
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb0)))
                    return;
                goto L_00b0;
            }
        }
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[17].ud[0] < 0x2ull ? 1u : 0u;
            if (c)
            {
                goto L_00e8;
            }
        }
        r[2].ud[0] = sx(r[21].uw[0] + call.lo(8));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[4].ud[0] = r[4].ud[0] < 0x1ull ? 1u : 0u;
        if (call.callGuest(8, call.callee(9), call.at(0xe4))) // _doMC
            return;
    L_00e4:
        r[2].ud[0] = r[17].ud[0] < 0x2ull ? 1u : 0u;
    L_00e8:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[18].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0100;
            }
        }
        r[4].ud[0] = sx(call.hi(11));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(11));
        if (call.callGuest(8, call.callee(10), call.at(0xfc))) // _Error
            return;
    L_00fc:
        r[2].ud[0] = r[18].ud[0] + r[0].ud[0];
    L_0100:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(_pictureData0, 0x68, 0x6c, 0x74, 0x90, 0x98, 0xb0, 0xe4, 0xe8, 0xfc, 0x100);

    // int _sliceA0(sceMpeg *mp, _sceMpegCtx *ctx): a slice header: start code, vertical position, quantiser scale,
    // extra information, the first macroblock address. It calls _nextStartCode, _peepBit, _Error1, _flushBuf, _sliceB,
    // _mbAddressIncrement, _Error.
    // From TMB 0x20c1e0 _sliceA0.
    SHARED_ROUTINE(_sliceA0, SHARED_SIG(0x4825fe4a32ab5553ull, 0x124), calls, v0, "cgccgcccgcggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x40: goto L_0040;
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x78: goto L_0078;
        case 0x80: goto L_0080;
        case 0x9c: goto L_009c;
        case 0xa4: goto L_00a4;
        case 0x100: goto L_0100;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[20].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint32_t>(call, (r[20].uw[0] + call.lo(1)), r[0].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x38))) // _nextStartCode
            return;
    L_0038:
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(2), call.at(0x40))) // _peepBit
            return;
    L_0040:
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[17].uw[0] + 0xfffffeffu);
        r[2].ud[0] = r[2].ud[0] < 0xafull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0068;
            }
        }
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0x60))) // _Error1
            return;
    L_0060:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_0100;
    L_0068:
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(5), call.at(0x70))) // _flushBuf
            return;
    L_0070:
        if (call.callGuest(8, call.callee(6), call.at(0x78))) // _sliceB
            return;
    L_0078:
        r[18].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x80))) // _mbAddressIncrement
            return;
    L_0080:
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[19].uw[0], r[7].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(8))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(10));
            if (c)
            {
                goto L_00a4;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(10));
        if (call.callGuest(8, call.callee(9), call.at(0x9c))) // _Error
            return;
    L_009c:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_0100;
    L_00a4:
        r[2].ud[0] = r[17].ud[0] & 0xffull;
        r[4].ud[0] = sx(call.hi(11));
        r[3].ud[0] = sx(r[18].uw[0] << 7);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(11))));
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0xffffffffu);
        r[6].ud[0] = sx(call.hi(12));
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[5].uw[0]);
        r[3].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[21].uw[0], r[3].uw[0]);
        st<uint32_t>(call, r[19].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[6].uw[0] + call.lo(12)), r[4].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x14u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x10u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[0].uw[0]);
        st<uint32_t>(call, r[16].uw[0], r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x1cu), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x18u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[0].uw[0]);
    L_0100:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(_sliceA0, 0x38, 0x40, 0x60, 0x68, 0x70, 0x78, 0x80, 0x9c, 0xa4, 0x100);

    // int _slice0(sceMpeg *mp, _sceMpegCtx *ctx): decodes one slice: its macroblocks (decoded or skipped), each one's
    // motion compensation. It calls _sliceA0, _waitBdecOut, _peepBit, _mbAddressIncrement, _Error, _decMB0, _skipMB0,
    // _motionComp0, _doMC.
    // From TMB 0x20c308 _slice0.
    SHARED_ROUTINE(_slice0, SHARED_SIG(0x211ef6f389c45739ull, 0x200), calls, v0, "cggccggcggcgcgccggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x58: goto L_0058;
        case 0x70: goto L_0070;
        case 0x8c: goto L_008c;
        case 0x9c: goto L_009c;
        case 0xac: goto L_00ac;
        case 0xbc: goto L_00bc;
        case 0xc8: goto L_00c8;
        case 0xd0: goto L_00d0;
        case 0xe8: goto L_00e8;
        case 0xec: goto L_00ec;
        case 0x104: goto L_0104;
        case 0x10c: goto L_010c;
        case 0x138: goto L_0138;
        case 0x14c: goto L_014c;
        case 0x160: goto L_0160;
        case 0x16c: goto L_016c;
        case 0x188: goto L_0188;
        case 0x190: goto L_0190;
        case 0x19c: goto L_019c;
        case 0x1b0: goto L_01b0;
        case 0x1b4: goto L_01b4;
        case 0x1dc: goto L_01dc;
        case 0x1e0: goto L_01e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff30u);
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[20].ud[0]);
        r[6].ud[0] = sx(r[29].uw[0] + 0x44u);
        r[20].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x40u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x44u), r[0].uw[0]);
        r[4].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[29].uw[0] + 0x40u);
        r[7].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xc0u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0xb0u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x40))) // _sliceA0
            return;
    L_0040:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xc0u));
            if (c)
            {
                goto L_01e0;
            }
        }
        r[18].ud[0] = sx(call.hi(1));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(1)), r[0].uw[0]);
        r[21].ud[0] = r[18].ud[0] + r[0].ud[0];
    L_0058:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
        r[2].ud[0] = r[2].sd[0] < r[20].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[19].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0070;
            }
        }
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_01dc;
    L_0070:
        r[4].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[3].ud[0] = sx(r[19].uw[0] + call.lo(2));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x280u)));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[4].uw[0]);
        r[2].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x13cu), r[0].uw[0]);
        if (call.callGuest(8, call.callee(3), call.at(0x8c))) // _waitBdecOut
            return;
    L_008c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x44u)));
            if (c)
            {
                goto L_009c;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_01dc;
    L_009c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
            if (c)
            {
                goto L_00ec;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x17u);
        if (call.callGuest(8, call.callee(4), call.at(0xac))) // _peepBit
            return;
    L_00ac:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(5))));
            if (c)
            {
                goto L_00bc;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_00c8;
            }
        }
    L_00bc:
        st<uint32_t>(call, (r[18].uw[0] + call.lo(6)), r[0].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        goto L_01dc;
    L_00c8:
        if (call.callGuest(8, call.callee(7), call.at(0xd0))) // _mbAddressIncrement
            return;
    L_00d0:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(8))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x44u), r[2].uw[0]);
            if (c)
            {
                goto L_00e8;
            }
        }
        st<uint32_t>(call, (r[21].uw[0] + call.lo(9)), r[0].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_01dc;
    L_00e8:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
    L_00ec:
        r[2].ud[0] = r[2].sd[0] < r[20].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x44u)));
            if (c)
            {
                goto L_010c;
            }
        }
        r[4].ud[0] = sx(call.hi(11));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(11));
        if (call.callGuest(8, call.callee(10), call.at(0x104))) // _Error
            return;
    L_0104:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_01dc;
    L_010c:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_014c;
            }
        }
        r[16].ud[0] = sx(r[29].uw[0] + 0x30u);
        r[4].ud[0] = sx(r[29].uw[0] + 0x48u);
        r[5].ud[0] = sx(r[29].uw[0] + 0x4cu);
        r[6].ud[0] = sx(r[29].uw[0] + 0x50u);
        r[7].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(12), call.at(0x138))) // _decMB0
            return;
    L_0138:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
            if (c)
            {
                goto L_016c;
            }
        }
        st<uint32_t>(call, (r[18].uw[0] + call.lo(13)), r[0].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_01dc;
    L_014c:
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[29].uw[0] + 0x4cu);
        r[6].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[7].ud[0] = sx(r[29].uw[0] + 0x48u);
        if (call.callGuest(8, call.callee(14), call.at(0x160))) // _skipMB0
            return;
    L_0160:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(r[29].uw[0] + 0x30u);
            if (c)
            {
                goto L_0190;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
    L_016c:
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x44u)));
        r[10].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x48u)));
        r[8].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x4cu)));
        if (call.callGuest(8, call.callee(15), call.at(0x188))) // _motionComp0
            return;
    L_0188:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
            if (c)
            {
                goto L_019c;
            }
        }
    L_0190:
        st<uint32_t>(call, (r[18].uw[0] + call.lo(16)), r[0].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_01dc;
    L_019c:
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[19].uw[0] + call.lo(17));
            if (c)
            {
                goto L_01b4;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[4].ud[0] = r[4].ud[0] ^ 0x1ull;
        if (call.callGuest(8, call.callee(18), call.at(0x1b0))) // _doMC
            return;
    L_01b0:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x40u)));
    L_01b4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x44u)));
        r[5].ud[0] = sx(r[19].uw[0] + call.lo(19));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x280u)));
        r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[29].uw[0] + 0x40u), r[4].uw[0]);
        r[3].ud[0] = r[3].ud[0] ^ 0x1ull;
        st<uint32_t>(call, (r[29].uw[0] + 0x44u), r[2].uw[0]);
        st<uint32_t>(call, (r[5].uw[0] + 0x280u), r[3].uw[0]);
        if (call.checkpoint(32, call.at(0x58)))
            return;
        goto L_0058;
    L_01dc:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xc0u));
    L_01e0:
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xb0u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xd0u);
            return;
        }
    }
    SHARED_RESUMES(_slice0, 0x40, 0x58, 0x70, 0x8c, 0x9c, 0xac, 0xbc, 0xc8, 0xd0, 0xe8, 0xec, 0x104, 0x10c, 0x138,
                   0x14c, 0x160, 0x16c, 0x188, 0x190, 0x19c, 0x1b0, 0x1b4, 0x1dc, 0x1e0);

    // void _skipMB0(sceMpeg *mp, _sceMpegCtx *ctx): a skipped macroblock: vectors reset or kept as the picture type
    // says, prediction copied. It calls _Error.
    // From TMB 0x20c508 _skipMB0.
    SHARED_ROUTINE(_skipMB0, SHARED_SIG(0x1168a12f86e5306bull, 0xcc), calls, none, "ggggggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x74: goto L_0074;
        case 0x88: goto L_0088;
        case 0xa4: goto L_00a4;
        case 0xac: goto L_00ac;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[8].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[11].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[12].ud[0] = sx(call.hi(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[9].ud[0] = sx(call.hi(2));
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + call.lo(1))));
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[13].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[8].uw[0]);
        st<uint32_t>(call, (r[9].uw[0] + call.lo(2)), r[11].uw[0]);
        r[7].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = sx(r[13].uw[0] + r[2].uw[0]);
        {
            const bool c = r[10].ud[0] != r[7].ud[0];
            st<uint32_t>(call, (r[3].uw[0] + 0x13cu), r[11].uw[0]);
            if (c)
            {
                goto L_0058;
            }
        }
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x14u), r[0].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x10u), r[0].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[0].uw[0]);
    L_0058:
        r[4].ud[0] = sx(call.hi(3));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(3))));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[5].uw[0], r[11].uw[0]);
                goto L_0074;
            }
        }
        st<uint32_t>(call, r[5].uw[0], r[7].uw[0]);
        goto L_0088;
    L_0074:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(4))));
        r[2].ud[0] = r[2].ud[0] ^ 0x2ull;
        r[2].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
        st<uint32_t>(call, r[6].uw[0], r[2].uw[0]);
        st<uint32_t>(call, (r[6].uw[0] + 0x4u), r[2].uw[0]);
    L_0088:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + call.lo(5))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
                goto L_00ac;
            }
        }
        r[4].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(7));
        if (call.callGuest(8, call.callee(6), call.at(0xa4))) // _Error
            return;
    L_00a4:
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
    L_00ac:
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffeu);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[2].ud[0] = r[11].ud[0] + r[0].ud[0];
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_skipMB0, 0x58, 0x74, 0x88, 0xa4, 0xac);

    // int _decMB0(sceMpeg *mp, _sceMpegCtx *ctx): decodes one macroblock: its type, motion type, quantiser, motion
    // vectors, coded block pattern, then BDEC on the IPU. It calls _ipuVdec, _Error, _nextBit, _motionVectors,
    // _motionVector, _flushBuf, _waitIpuIdle, _sendIpuCommand.
    // From TMB 0x20c5d8 _decMB0.
    SHARED_ROUTINE(_decMB0, SHARED_SIG(0x991062799b94179eull, 0x524), calls, v0, "gggccggggcggggggccgghgggcggchgggcgggcggcgghgggcghgcgghggghghggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x78: goto L_0078;
        case 0x90: goto L_0090;
        case 0x9c: goto L_009c;
        case 0xa4: goto L_00a4;
        case 0xcc: goto L_00cc;
        case 0xd4: goto L_00d4;
        case 0xdc: goto L_00dc;
        case 0x108: goto L_0108;
        case 0x10c: goto L_010c;
        case 0x13c: goto L_013c;
        case 0x150: goto L_0150;
        case 0x170: goto L_0170;
        case 0x1ac: goto L_01ac;
        case 0x1b4: goto L_01b4;
        case 0x1b8: goto L_01b8;
        case 0x1d8: goto L_01d8;
        case 0x1e4: goto L_01e4;
        case 0x204: goto L_0204;
        case 0x248: goto L_0248;
        case 0x250: goto L_0250;
        case 0x27c: goto L_027c;
        case 0x280: goto L_0280;
        case 0x2e0: goto L_02e0;
        case 0x2e8: goto L_02e8;
        case 0x314: goto L_0314;
        case 0x318: goto L_0318;
        case 0x344: goto L_0344;
        case 0x348: goto L_0348;
        case 0x34c: goto L_034c;
        case 0x3b4: goto L_03b4;
        case 0x3f8: goto L_03f8;
        case 0x400: goto L_0400;
        case 0x428: goto L_0428;
        case 0x458: goto L_0458;
        case 0x484: goto L_0484;
        case 0x488: goto L_0488;
        case 0x4d0: goto L_04d0;
        case 0x4f0: goto L_04f0;
        case 0x4f4: goto L_04f4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff40u);
        r[2].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[22].ud[0]);
        r[11].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[21].ud[0]);
        r[11].ud[0] = r[11].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xb0u), r[31].ud[0]);
        r[17].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[30].ud[0]);
        r[22].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[23].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[11].uw[0]));
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[10].ud[0] = sx(r[10].uw[0] << 24);
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[10].ud[0];
        st<uint32_t>(call, r[11].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[6].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[8].uw[0]);
        if (call.callGuest(8, call.callee(3), call.at(0x78))) // _ipuVdec
            return;
    L_0078:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            st<uint32_t>(call, r[18].uw[0], r[3].uw[0]);
            if (c)
            {
                goto L_00a4;
            }
        }
        r[4].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        if (call.callGuest(8, call.callee(4), call.at(0x90))) // _Error
            return;
    L_0090:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, (r[3].uw[0] + call.lo(6)), r[2].uw[0]);
    L_009c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_04f4;
    L_00a4:
        r[2].ud[0] = r[3].ud[0] & 0xcull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(7));
            if (c)
            {
                goto L_00dc;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(7))));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            r[2].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_00cc;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(8))));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (c)
            {
                goto L_0108;
            }
        }
    L_00cc:
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        if (call.callGuest(8, call.callee(9), call.at(0xd4))) // _nextBit
            return;
    L_00d4:
        st<uint32_t>(call, r[21].uw[0], r[2].uw[0]);
        goto L_010c;
    L_00dc:
        r[2].ud[0] = r[3].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(10));
            if (c)
            {
                goto L_010c;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(10))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[5].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_010c;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(11))));
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = r[3].ud[0] ^ 0x3ull;
        if (r[3].ud[0] == 0)
            r[2].ud[0] = r[4].ud[0];
    L_0108:
        st<uint32_t>(call, r[21].uw[0], r[2].uw[0]);
    L_010c:
        r[6].ud[0] = sx(call.hi(12));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(12))));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[5].ud[0] = sx(ld<uint32_t>(call, r[21].uw[0]));
            if (c)
            {
                goto L_013c;
            }
        }
        r[19].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = r[5].ud[0] ^ 0x1ull;
        r[4].ud[0] = r[5].ud[0] ^ 0x2ull;
        if (r[3].ud[0] == 0)
            r[19].ud[0] = r[2].ud[0];
        r[20].ud[0] = r[4].ud[0] < 0x1ull ? 1u : 0u;
        goto L_0150;
    L_013c:
        r[3].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[19].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[20].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[5].ud[0] ^ 0x2ull;
        if (r[2].ud[0] == 0)
            r[19].ud[0] = r[3].ud[0];
    L_0150:
        r[2].ud[0] = r[5].ud[0] ^ 0x3ull;
        r[23].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const bool c = r[20].ud[0] != r[0].ud[0];
            r[30].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
            if (c)
            {
                goto L_0170;
            }
        }
        r[7].ud[0] = sx(call.hi(13));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + call.lo(13))));
        r[2].ud[0] = r[2].ud[0] ^ 0x3ull;
        r[23].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
    L_0170:
        r[2].ud[0] = sx(call.hi(14));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(14))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01b4;
            }
        }
        r[2].ud[0] = sx(call.hi(15));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(15))));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01b4;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x3ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01b4;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(16), call.at(0x1ac))) // _nextBit
            return;
    L_01ac:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
        goto L_01b8;
    L_01b4:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
    L_01b8:
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[4].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[4].ud[0] & 0x8ull;
            if (c)
            {
                goto L_01e4;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x5u);
        r[16].ud[0] = sx(call.hi(18));
        if (call.callGuest(8, call.callee(17), call.at(0x1d8))) // _nextBit
            return;
    L_01d8:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(18)), r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[4].ud[0] & 0x8ull;
    L_01e4:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(21));
            if (c)
            {
                goto L_0204;
            }
        }
        r[2].ud[0] = r[4].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(19));
            if (c)
            {
                goto L_027c;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(19))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(20));
            if (c)
            {
                goto L_027c;
            }
        }
    L_0204:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(21))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(22));
            if (c)
            {
                goto L_0250;
            }
        }
        st<uint32_t>(call, r[29].uw[0], r[30].uw[0]);
        r[3].ud[0] = sx(r[2].uw[0] + call.lo(22));
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(23))));
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[10].ud[0] = sx(r[10].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[11].ud[0] = sx(r[11].uw[0] + 0xffffffffu);
        r[5].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(24), call.at(0x248))) // _motionVectors
            return;
    L_0248:
        r[30].ud[0] = sx(call.hi(29));
        goto L_0280;
    L_0250:
        r[2].ud[0] = sx(call.hi(25));
        r[3].ud[0] = sx(call.hi(26));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(25))));
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(26))));
        r[5].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[6].uw[0] + 0xffffffffu);
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(27), call.at(0x27c))) // _motionVector
            return;
    L_027c:
        r[30].ud[0] = sx(call.hi(28));
    L_0280:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(29))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_04f4;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x4ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(30));
            if (c)
            {
                goto L_0314;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(30))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(31));
            if (c)
            {
                goto L_02e8;
            }
        }
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[23].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(31));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xcu)));
        r[5].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[8].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(r[11].uw[0] + 0xffffffffu);
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[10].ud[0] = sx(r[10].uw[0] + 0xffffffffu);
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[7].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(32), call.at(0x2e0))) // _motionVectors
            return;
    L_02e0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(33))));
        goto L_0318;
    L_02e8:
        r[2].ud[0] = sx(call.hi(34));
        r[3].ud[0] = sx(call.hi(35));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(34))));
        r[5].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(35))));
        r[4].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[6].ud[0] = sx(r[6].uw[0] + 0xffffffffu);
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(36), call.at(0x314))) // _motionVector
            return;
    L_0314:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(37))));
    L_0318:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_04f4;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[4].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(38));
            if (c)
            {
                goto L_0348;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(38))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[4].ud[0] & 0x3ull;
            if (c)
            {
                goto L_034c;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(39), call.at(0x344))) // _flushBuf
            return;
    L_0344:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
    L_0348:
        r[2].ud[0] = r[4].ud[0] & 0x3ull;
    L_034c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(40));
            if (c)
            {
                goto L_0400;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(40));
        r[7].ud[0] = sx(call.hi(41));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x280u)));
        r[7].ud[0] = r[7].ud[0] | static_cast<uint64_t>(call.lo(41));
        r[10].ud[0] = sx(call.hi(42));
        r[6].ud[0] = sx(call.hi(43));
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[3].uw[0]);
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(43));
        r[9].ud[0] = sx(r[0].uw[0] + 0x30u);
        r[3].ud[0] = sx(call.hi(44));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(44));
        r[8].ud[0] = sx(r[0].uw[0] + 0x100u);
        r[16].ud[0] = sx(call.hi(49));
        r[5].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
        r[4].ud[0] = sx(call.hi(45));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(45));
        r[2].ud[0] = r[2].ud[0] & r[7].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[10].ud[0];
        st<uint32_t>(call, r[6].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[9].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[8].uw[0]);
        if (call.callGuest(8, call.callee(46), call.at(0x3b4))) // _waitIpuIdle
            return;
    L_03b4:
        r[2].ud[0] = sx(call.hi(47));
        r[4].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(47))));
        r[6].ud[0] = sx(call.hi(48));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(49))));
        r[4].ud[0] = r[4].ud[0] & 0x1ull;
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
        r[4].ud[0] = sx(r[4].uw[0] << 27);
        r[5].ud[0] = sx(r[5].uw[0] << 16);
        r[3].ud[0] = sx(r[3].uw[0] << 26);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        r[4].ud[0] = r[4].ud[0] | r[5].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        r[4].ud[0] = r[4].ud[0] | r[3].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] << 25);
        r[4].ud[0] = r[4].ud[0] | r[2].ud[0];
        if (call.callGuest(8, call.callee(50), call.at(0x3f8))) // _sendIpuCommand
            return;
    L_03f8:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(51))));
        goto L_0428;
    L_0400:
        r[3].ud[0] = sx(call.hi(52));
        r[5].ud[0] = sx(r[0].uw[0] + 0x140u);
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(52));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x280u)));
        r[16].ud[0] = sx(call.hi(53));
        r[6].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[5].uw[0]);
        r[2].ud[0] = sx(r[6].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x13cu), r[4].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[30].uw[0] + call.lo(54))));
    L_0428:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[16].uw[0] + call.lo(55)), r[0].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x9c)))
                    return;
                goto L_009c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(58));
            if (c)
            {
                goto L_0458;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + call.lo(56)), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(57));
            if (c)
            {
                goto L_0484;
            }
        }
    L_0458:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(58))));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[7].ud[0] = sx(call.hi(60));
            if (c)
            {
                goto L_0488;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x14u), r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x10u), r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[0].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x1cu), r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x18u), r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0xcu), r[0].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x8u), r[0].uw[0]);
    L_0484:
        r[7].ud[0] = sx(call.hi(59));
    L_0488:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + call.lo(60))));
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_04f4;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x9ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_04f4;
            }
        }
        st<uint32_t>(call, r[17].uw[0], r[0].uw[0]);
        r[5].ud[0] = sx(call.hi(61));
        st<uint32_t>(call, (r[17].uw[0] + 0x10u), r[0].uw[0]);
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        st<uint32_t>(call, (r[17].uw[0] + 0x14u), r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(61))));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[0].uw[0]);
            if (c)
            {
                goto L_04d0;
            }
        }
        st<uint32_t>(call, r[21].uw[0], r[4].uw[0]);
        goto L_04f0;
    L_04d0:
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[6].ud[0] = sx(call.hi(62));
        st<uint32_t>(call, r[21].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(62))));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = r[2].ud[0] ^ 0x2ull;
        r[2].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
    L_04f0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_04f4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xb0u));
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xc0u);
            return;
        }
    }
    SHARED_RESUMES(_decMB0, 0x78, 0x90, 0x9c, 0xa4, 0xcc, 0xd4, 0xdc, 0x108, 0x10c, 0x13c, 0x150, 0x170, 0x1ac, 0x1b4,
                   0x1b8, 0x1d8, 0x1e4, 0x204, 0x248, 0x250, 0x27c, 0x280, 0x2e0, 0x2e8, 0x314, 0x318, 0x344, 0x348,
                   0x34c, 0x3b4, 0x3f8, 0x400, 0x428, 0x458, 0x484, 0x488, 0x4d0, 0x4f0, 0x4f4);

    // int decode_motion_vector(int *pred, int r_size, int motion_code, int motion_residual, int full_pel): the motion
    // vector from its prediction, code and residual, wrapped to the f_code range. A leaf (no calls).
    // From TMB 0x20cb00 decode_motion_vector.
    SHARED_ROUTINE(decode_motion_vector, SHARED_SIG(0xb4051f4322c56678ull, 0x88), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x78: goto L_0078;
        case 0x7c: goto L_007c;
        default: break;
        }
        r[10].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
        r[9].ud[0] = sx(r[2].uw[0] << (r[5].uw[0] & 31u));
        r[3].ud[0] = sx(static_cast<uint32_t>(r[4].sw[0] >> 1));
        {
            const bool c = r[6].sd[0] <= 0;
            if (r[8].ud[0] != 0)
                r[4].ud[0] = r[3].ud[0];
            if (c)
            {
                goto L_0048;
            }
        }
        r[2].ud[0] = sx(r[6].uw[0] + 0xffffffffu);
        r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] << (r[5].uw[0] & 31u));
        r[2].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        r[3].ud[0] = r[4].sd[0] < r[9].sd[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[4].uw[0] << 1);
            if (c)
            {
                goto L_007c;
            }
        }
        r[2].ud[0] = sx(r[9].uw[0] << 1);
        r[4].ud[0] = sx(r[4].uw[0] - r[2].uw[0]);
        goto L_0078;
    L_0048:
        {
            const bool c = r[6].sd[0] >= 0;
            r[2].ud[0] = sx(r[4].uw[0] << 1);
            if (c)
            {
                goto L_007c;
            }
        }
        r[2].ud[0] = ~(r[0].ud[0] | r[6].ud[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0xffffffffu);
        r[2].ud[0] = sx(r[2].uw[0] << (r[5].uw[0] & 31u));
        r[3].ud[0] = sx(r[0].uw[0] - r[9].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[7].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] - r[2].uw[0]);
        r[3].ud[0] = r[4].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[9].uw[0] << 1);
            if (c)
            {
                goto L_0078;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
    L_0078:
        r[2].ud[0] = sx(r[4].uw[0] << 1);
    L_007c:
        if (r[8].ud[0] == 0)
            r[2].ud[0] = r[4].ud[0];
        {
            st<uint32_t>(call, r[10].uw[0], r[2].uw[0]);
            return;
        }
    }
    SHARED_RESUMES(decode_motion_vector, 0x48, 0x78, 0x7c);

    // void _motionVectors(_sceMpegCtx *ctx, int s, ...): the motion vectors of one direction: one or two (field)
    // vectors with their field select bits. It calls _nextBit, _motionVector.
    // From TMB 0x20cb88 _motionVectors.
    SHARED_ROUTINE(_motionVectors, SHARED_SIG(0x0841f8bec479a7c7ull, 0x17c), calls, none, "cccctc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x6c: goto L_006c;
        case 0x80: goto L_0080;
        case 0x8c: goto L_008c;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0x114: goto L_0114;
        case 0x118: goto L_0118;
        case 0x13c: goto L_013c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff60u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[23].ud[0]);
        r[30].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[22].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = r[11].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[10].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[31].ud[0]);
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xa0u)));
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[23].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0xa8u)));
            if (c)
            {
                goto L_0080;
            }
        }
        {
            const bool c = r[9].ud[0] != r[0].ud[0];
            if (c)
            {
                r[16].ud[0] = sx(r[16].uw[0] << 3);
                goto L_0118;
            }
        }
        {
            const bool c = r[18].ud[0] != r[0].ud[0];
            if (c)
            {
                r[16].ud[0] = sx(r[16].uw[0] << 3);
                goto L_0118;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(0), call.at(0x6c))) // _nextBit
            return;
    L_006c:
        r[3].ud[0] = sx(r[16].uw[0] << 2);
        r[3].ud[0] = sx(r[3].uw[0] + r[30].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
        goto L_0114;
    L_0080:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[17].ud[0] = sx(r[16].uw[0] << 3);
        if (call.callGuest(8, call.callee(1), call.at(0x8c))) // _nextBit
            return;
    L_008c:
        r[16].ud[0] = sx(r[16].uw[0] << 2);
        r[4].ud[0] = sx(r[22].uw[0] + r[17].uw[0]);
        r[16].ud[0] = sx(r[16].uw[0] + r[30].uw[0]);
        r[5].ud[0] = r[20].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[16].uw[0], r[2].uw[0]);
        r[6].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0xb8))) // _motionVector
            return;
    L_00b8:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(3), call.at(0xc0))) // _nextBit
            return;
    L_00c0:
        r[17].ud[0] = sx(r[17].uw[0] + 0x10u);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
        r[4].ud[0] = sx(r[22].uw[0] + r[17].uw[0]);
        r[5].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0xa0u);
        call.tailCallRef(4);
        return; // _motionVector
    L_0114:
        r[16].ud[0] = sx(r[16].uw[0] << 3);
    L_0118:
        r[5].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[22].uw[0] + r[16].uw[0]);
        r[6].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0x13c))) // _motionVector
            return;
    L_013c:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[16].uw[0] + 0x10u), r[2].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x14u), r[3].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xa0u);
            return;
        }
    }
    SHARED_RESUMES(_motionVectors, 0x6c, 0x80, 0x8c, 0xb8, 0xc0, 0x114, 0x118, 0x13c);

    // void _motionVector(_sceMpegCtx *ctx, ...): one motion vector: horizontal and vertical motion code (VDEC) and
    // residual, dual-prime differentials. It calls _ipuVdec, _nextBit, decode_motion_vector, _dmVector.
    // From TMB 0x20cd08 _motionVector.
    SHARED_ROUTINE(_motionVector, SHARED_SIG(0x18e5f98e01acfa35ull, 0x13c), calls, none, "cccccccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x64: goto L_0064;
        case 0x6c: goto L_006c;
        case 0x70: goto L_0070;
        case 0x84: goto L_0084;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        case 0xa0: goto L_00a0;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0xc4: goto L_00c4;
        case 0xd8: goto L_00d8;
        case 0xe8: goto L_00e8;
        case 0xfc: goto L_00fc;
        case 0x10c: goto L_010c;
        case 0x114: goto L_0114;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff70u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[23].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        r[23].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[22].ud[0] = r[8].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = r[10].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[19].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[16].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[31].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        if (call.callGuest(8, call.callee(0), call.at(0x4c))) // _ipuVdec
            return;
    L_004c:
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_006c;
            }
        }
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0070;
            }
        }
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x64))) // _nextBit
            return;
    L_0064:
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_0070;
    L_006c:
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0070:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[20].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0x84))) // decode_motion_vector
            return;
    L_0084:
        {
            const bool c = r[22].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0098;
            }
        }
        if (call.callGuest(8, call.callee(3), call.at(0x94))) // _dmVector
            return;
    L_0094:
        st<uint32_t>(call, r[23].uw[0], r[2].uw[0]);
    L_0098:
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        if (call.callGuest(8, call.callee(4), call.at(0xa0))) // _ipuVdec
            return;
    L_00a0:
        {
            const bool c = r[19].ud[0] == r[0].ud[0];
            r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00c0;
            }
        }
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00c4;
            }
        }
        r[4].ud[0] = r[19].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0xb8))) // _nextBit
            return;
    L_00b8:
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_00c4;
    L_00c0:
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_00c4:
        {
            const bool c = r[21].ud[0] == r[0].ud[0];
            r[5].ud[0] = r[19].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00d8;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        st<uint32_t>(call, (r[18].uw[0] + 0x4u), r[2].uw[0]);
    L_00d8:
        r[6].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[8].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[18].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(6), call.at(0xe8))) // decode_motion_vector
            return;
    L_00e8:
        {
            const bool c = r[21].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_00fc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[2].uw[0] << 1);
        st<uint32_t>(call, (r[18].uw[0] + 0x4u), r[2].uw[0]);
    L_00fc:
        {
            const bool c = r[22].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
            if (c)
            {
                goto L_0114;
            }
        }
        if (call.callGuest(8, call.callee(7), call.at(0x10c))) // _dmVector
            return;
    L_010c:
        st<uint32_t>(call, (r[23].uw[0] + 0x4u), r[2].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
    L_0114:
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x90u);
            return;
        }
    }
    SHARED_RESUMES(_motionVector, 0x4c, 0x64, 0x6c, 0x70, 0x84, 0x94, 0x98, 0xa0, 0xb8, 0xc0, 0xc4, 0xd8, 0xe8, 0xfc,
                   0x10c, 0x114);

    // void _sendIpuCommand(unsigned int command): writes a command to IPU_CMD, and its opcode's entry of a table to a
    // global. A leaf (no calls).
    // From TMB 0x20ce48 _sendIpuCommand.
    SHARED_ROUTINE(_sendIpuCommand, SHARED_SIG(0xa0e53f073661e774ull, 0x30), calls, none, "ggg")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[5].ud[0] = sx(r[4].uw[0] >> 28);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[3].ud[0] = sx(call.hi(1));
        st<uint32_t>(call, r[2].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(1));
        r[5].ud[0] = sx(r[5].uw[0] << 2);
        r[4].ud[0] = sx(call.hi(2));
        r[5].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        {
            st<uint32_t>(call, (r[4].uw[0] + call.lo(2)), r[2].uw[0]);
            return;
        }
    }

    // unsigned int _waitIpuIdle(void): waits while IPU_CTRL is busy (the no-data callback each round); returns
    // IPU_CTRL's low word. It calls _dispatchMpegCbNodata.
    // From TMB 0x20ce78 _waitIpuIdle.
    SHARED_ROUTINE(_waitIpuIdle, SHARED_SIG(0x9e9db67736688ccdull, 0xa4), calls, v0, "gghgghcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x60: goto L_0060;
        case 0x74: goto L_0074;
        case 0x78: goto L_0078;
        case 0x8c: goto L_008c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[4].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(2));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
            if (c)
            {
                goto L_008c;
            }
        }
        r[17].ud[0] = sx(call.hi(3));
        r[16].ud[0] = sx(call.hi(4));
        r[19].ud[0] = sx(call.hi(7));
        r[17].ud[0] = r[17].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[16].ud[0] = r[16].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[18].ud[0] = sx(call.hi(5));
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
    L_0060:
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[5].ud[0] = sx(r[5].uw[0] + 0x1u);
            if (c)
            {
                goto L_0078;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(7))));
        if (call.callGuest(8, call.callee(6), call.at(0x74))) // _dispatchMpegCbNodata
            return;
    L_0074:
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0078:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[16].ud[0];
        {
            const bool c = r[2].ud[0] == r[18].ud[0];
            r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
    L_008c:
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(_waitIpuIdle, 0x60, 0x74, 0x78, 0x8c);

    // unsigned long _waitIpuIdle64(void): waits while IPU_CMD is busy (64-bit read, the no-data callback each round);
    // returns the command's result. It calls _dispatchMpegCbNodata.
    // From TMB 0x20cf20 _waitIpuIdle64.
    SHARED_ROUTINE(_waitIpuIdle64, SHARED_SIG(0xaff8c30f666247a7ull, 0xb0), calls, v0, "ggggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x60: goto L_0060;
        case 0x74: goto L_0074;
        case 0x78: goto L_0078;
        case 0x98: goto L_0098;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[4].ud[0] = ld<uint64_t>(call, r[2].uw[0]);
        {
            const bool c = r[4].sd[0] >= 0;
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
            if (c)
            {
                goto L_0098;
            }
        }
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x4000ull;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_009c;
            }
        }
        r[17].ud[0] = sx(call.hi(2));
        r[16].ud[0] = sx(call.hi(3));
        r[18].ud[0] = sx(call.hi(5));
        r[17].ud[0] = r[17].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[16].ud[0] = r[16].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
    L_0060:
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[5].ud[0] = sx(r[5].uw[0] + 0x1u);
            if (c)
            {
                goto L_0078;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(5))));
        if (call.callGuest(8, call.callee(4), call.at(0x74))) // _dispatchMpegCbNodata
            return;
    L_0074:
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0078:
        r[4].ud[0] = ld<uint64_t>(call, r[17].uw[0]);
        {
            const bool c = r[4].sd[0] >= 0;
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
            if (c)
            {
                goto L_0098;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x4000ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
    L_0098:
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
    L_009c:
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_waitIpuIdle64, 0x60, 0x74, 0x78, 0x98, 0x9c);

    // int _ipuVdec(int table): VDEC: decodes one variable-length code with the given table on the IPU and returns it.
    // It calls _dispatchMpegCbNodata.
    // From TMB 0x20cfd0 _ipuVdec.
    SHARED_ROUTINE(_ipuVdec, SHARED_SIG(0xc0bc06b9bda86ddaull, 0x1b4), calls, v0, "gghcggghhhhhhhhhgggggcggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x68: goto L_0068;
        case 0x84: goto L_0084;
        case 0x88: goto L_0088;
        case 0xb4: goto L_00b4;
        case 0xd0: goto L_00d0;
        case 0x110: goto L_0110;
        case 0x128: goto L_0128;
        case 0x134: goto L_0134;
        case 0x168: goto L_0168;
        case 0x16c: goto L_016c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[5].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(2));
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[16].ud[0] = sx(r[4].uw[0] << 26);
            if (c)
            {
                goto L_00b4;
            }
        }
        r[19].ud[0] = sx(call.hi(18));
        r[18].ud[0] = sx(call.hi(17));
        r[21].ud[0] = sx(call.hi(24));
        r[20].ud[0] = sx(call.hi(25));
        r[22].ud[0] = sx(call.hi(26));
    L_0068:
        r[2].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0088;
            }
        }
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(4))));
        if (call.callGuest(8, call.callee(3), call.at(0x84))) // _dispatchMpegCbNodata
            return;
    L_0084:
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0088:
        r[3].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(call.hi(6));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[5].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        {
            const bool c = r[2].ud[0] == r[5].ud[0];
            r[3].ud[0] = sx(call.hi(8));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x68)))
                    return;
                goto L_0068;
            }
        }
        r[4].ud[0] = sx(call.hi(16));
        goto L_00d0;
    L_00b4:
        r[19].ud[0] = sx(call.hi(9));
        r[18].ud[0] = sx(call.hi(10));
        r[21].ud[0] = sx(call.hi(11));
        r[20].ud[0] = sx(call.hi(12));
        r[22].ud[0] = sx(call.hi(13));
        r[3].ud[0] = sx(call.hi(14));
        r[4].ud[0] = sx(call.hi(15));
    L_00d0:
        r[3].ud[0] = r[16].ud[0] | r[3].ud[0];
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(16));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[3].sw[0] >> 28));
        st<uint32_t>(call, r[4].uw[0], r[3].uw[0]);
        r[5].ud[0] = sx(r[18].uw[0] + call.lo(17));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[6].ud[0] = ld<uint64_t>(call, r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[6].sd[0] >= 0;
            st<uint32_t>(call, (r[19].uw[0] + call.lo(18)), r[3].uw[0]);
            if (c)
            {
                goto L_0134;
            }
        }
        r[16].ud[0] = sx(call.hi(19));
        r[18].ud[0] = sx(call.hi(20));
        r[16].ud[0] = r[16].ud[0] | static_cast<uint64_t>(call.lo(19));
        r[2].ud[0] = r[17].ud[0] + r[0].ud[0];
    L_0110:
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[17].uw[0] + 0x1u);
            if (c)
            {
                goto L_0128;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(20))));
        r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(21), call.at(0x128))) // _dispatchMpegCbNodata
            return;
    L_0128:
        r[6].ud[0] = ld<uint64_t>(call, r[16].uw[0]);
        {
            const bool c = r[6].sd[0] < 0;
            r[2].ud[0] = r[17].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x110)))
                    return;
                goto L_0110;
            }
        }
    L_0134:
        r[2].ud[0] = sx(call.hi(23));
        r[4].ud[0] = sx(call.hi(22));
        r[4].ud[0] = ld<uint64_t>(call, (r[4].uw[0] + call.lo(22)));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(23));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[4].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(r[3].sd[0] >> 32);
        {
            const bool c = r[4].sd[0] >= 0;
            st<uint32_t>(call, (r[21].uw[0] + call.lo(24)), r[3].uw[0]);
            if (c)
            {
                goto L_0168;
            }
        }
        r[2].ud[0] = r[2].ud[0] & 0x1full;
        r[2].ud[0] = sx(r[0].uw[0] - r[2].uw[0]);
        r[2].ud[0] = r[2].ud[0] & 0x1full;
        goto L_016c;
    L_0168:
        r[2].ud[0] = sx(r[0].uw[0] + 0x20u);
    L_016c:
        st<uint32_t>(call, (r[20].uw[0] + call.lo(25)), r[2].uw[0]);
        r[3].ud[0] = r[6].ud[0] << 32;
        r[3].ud[0] = static_cast<uint64_t>(r[3].sd[0] >> 32);
        r[2].ud[0] = r[6].ud[0] & 0xffffull;
        r[3].ud[0] = r[3].ud[0] < 0x1ull ? 1u : 0u;
        r[2].ud[0] = sx(r[2].uw[0] << 16);
        st<uint32_t>(call, (r[22].uw[0] + call.lo(26)), r[3].uw[0]);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 16));
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x80u);
            return;
        }
    }
    SHARED_RESUMES(_ipuVdec, 0x68, 0x84, 0x88, 0xb4, 0xd0, 0x110, 0x128, 0x134, 0x168, 0x16c);

    // unsigned int _peepBit(void): the next 32 bits of the stream without consuming them (IPU_TOP, after the IPU is
    // idle). It calls _dispatchMpegCbNodata, _waitIpuIdle64.
    // From TMB 0x20d188 _peepBit.
    SHARED_ROUTINE(_peepBit, SHARED_SIG(0x7cd06e7279858533ull, 0x134), calls, v0, "gghhgghcggghhhhhhggcggghg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x50: goto L_0050;
        case 0x78: goto L_0078;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        case 0xc4: goto L_00c4;
        case 0xd4: goto L_00d4;
        case 0xec: goto L_00ec;
        case 0x104: goto L_0104;
        case 0x108: goto L_0108;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[20].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(0))));
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0048;
            }
        }
        r[19].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(1))));
        r[2].ud[0] = r[2].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0104;
            }
        }
        goto L_0050;
    L_0048:
        r[19].ud[0] = sx(call.hi(2));
        r[2].ud[0] = sx(call.hi(3));
    L_0050:
        r[4].ud[0] = sx(call.hi(5));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(6));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00c4;
            }
        }
        r[16].ud[0] = sx(call.hi(18));
        r[18].ud[0] = sx(call.hi(22));
    L_0078:
        r[2].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0098;
            }
        }
        r[2].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(8))));
        if (call.callGuest(8, call.callee(7), call.at(0x94))) // _dispatchMpegCbNodata
            return;
    L_0094:
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0098:
        r[3].ud[0] = sx(call.hi(9));
        r[4].ud[0] = sx(call.hi(10));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(10));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[5].ud[0] = sx(call.hi(11));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        {
            const bool c = r[2].ud[0] == r[5].ud[0];
            r[2].ud[0] = sx(call.hi(17));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x78)))
                    return;
                goto L_0078;
            }
        }
        r[5].ud[0] = sx(call.hi(12));
        goto L_00d4;
    L_00c4:
        r[16].ud[0] = sx(call.hi(13));
        r[18].ud[0] = sx(call.hi(14));
        r[2].ud[0] = sx(call.hi(15));
        r[5].ud[0] = sx(call.hi(16));
    L_00d4:
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(17));
        r[4].ud[0] = sx(r[16].uw[0] + call.lo(18));
        st<uint32_t>(call, r[2].uw[0], r[5].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        st<uint32_t>(call, (r[20].uw[0] + call.lo(20)), r[3].uw[0]);
        if (call.callGuest(8, call.callee(19), call.at(0xec))) // _waitIpuIdle64
            return;
    L_00ec:
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[3].ud[0] = sx(r[0].uw[0] + 0x20u);
        st<uint32_t>(call, (r[19].uw[0] + call.lo(21)), r[3].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + call.lo(22)), r[2].uw[0]);
        goto L_0108;
    L_0104:
        r[18].ud[0] = sx(call.hi(23));
    L_0108:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(24))));
        r[2].ud[0] = sx(r[0].uw[0] - r[17].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[2].ud[0] = sx(r[3].uw[0] >> (r[2].uw[0] & 31u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_peepBit, 0x48, 0x50, 0x78, 0x94, 0x98, 0xc4, 0xd4, 0xec, 0x104, 0x108);

    // void _flushBuf(int bits): FDEC/BCLR: drops the given number of bits from the IPU's input. It calls
    // _dispatchMpegCbNodata, _waitIpuIdle64.
    // From TMB 0x20d2c0 _flushBuf.
    SHARED_ROUTINE(_flushBuf, SHARED_SIG(0x2219035d590fa055ull, 0x114), calls, none, "gghcggghhhhhhhggcggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x74: goto L_0074;
        case 0x78: goto L_0078;
        case 0xa4: goto L_00a4;
        case 0xb8: goto L_00b8;
        case 0xe0: goto L_00e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[5].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(2));
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(call.hi(17));
            if (c)
            {
                goto L_00a4;
            }
        }
        r[16].ud[0] = sx(call.hi(15));
        r[20].ud[0] = sx(call.hi(18));
        r[18].ud[0] = sx(call.hi(19));
    L_0058:
        r[2].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0078;
            }
        }
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(4))));
        if (call.callGuest(8, call.callee(3), call.at(0x74))) // _dispatchMpegCbNodata
            return;
    L_0074:
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0078:
        r[3].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(call.hi(6));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[5].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        {
            const bool c = r[2].ud[0] == r[5].ud[0];
            r[3].ud[0] = sx(call.hi(8));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x58)))
                    return;
                goto L_0058;
            }
        }
        r[4].ud[0] = sx(call.hi(14));
        goto L_00b8;
    L_00a4:
        r[16].ud[0] = sx(call.hi(9));
        r[20].ud[0] = sx(call.hi(10));
        r[18].ud[0] = sx(call.hi(11));
        r[3].ud[0] = sx(call.hi(12));
        r[4].ud[0] = sx(call.hi(13));
    L_00b8:
        r[3].ud[0] = r[17].ud[0] | r[3].ud[0];
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(14));
        st<uint32_t>(call, r[4].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(r[3].uw[0] >> 28);
        r[3].ud[0] = sx(r[16].uw[0] + call.lo(15));
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        st<uint32_t>(call, (r[19].uw[0] + call.lo(17)), r[4].uw[0]);
        if (call.callGuest(8, call.callee(16), call.at(0xe0))) // _waitIpuIdle64
            return;
    L_00e0:
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[3].ud[0] = sx(r[0].uw[0] + 0x20u);
        st<uint32_t>(call, (r[20].uw[0] + call.lo(18)), r[2].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + call.lo(19)), r[3].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_flushBuf, 0x58, 0x74, 0x78, 0xa4, 0xb8, 0xe0);

    // unsigned int _nextBit(int bits): reads and consumes the given number of bits (FDEC). It calls
    // _dispatchMpegCbNodata, _waitIpuIdle64.
    // From TMB 0x20d3d8 _nextBit.
    SHARED_ROUTINE(_nextBit, SHARED_SIG(0x94c81cc3750b556dull, 0x168), calls, v0, "gghcggghghhhgghhggcgghggggcgg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x74: goto L_0074;
        case 0x78: goto L_0078;
        case 0xa4: goto L_00a4;
        case 0xb4: goto L_00b4;
        case 0xcc: goto L_00cc;
        case 0xe8: goto L_00e8;
        case 0xf4: goto L_00f4;
        case 0x138: goto L_0138;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[5].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(2));
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[19].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_00a4;
            }
        }
        r[16].ud[0] = sx(call.hi(13));
        r[20].ud[0] = sx(call.hi(17));
        r[18].ud[0] = sx(call.hi(20));
    L_0058:
        r[2].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].sd[0] < 5001ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0078;
            }
        }
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(4))));
        if (call.callGuest(8, call.callee(3), call.at(0x74))) // _dispatchMpegCbNodata
            return;
    L_0074:
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0078:
        r[3].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(call.hi(6));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[5].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        {
            const bool c = r[2].ud[0] == r[5].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(8))));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x58)))
                    return;
                goto L_0058;
            }
        }
        goto L_00b4;
    L_00a4:
        r[16].ud[0] = sx(call.hi(9));
        r[20].ud[0] = sx(call.hi(10));
        r[18].ud[0] = sx(call.hi(11));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(12))));
    L_00b4:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(16));
            if (c)
            {
                goto L_00cc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(13))));
        r[2].ud[0] = r[2].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(14));
            if (c)
            {
                goto L_00f4;
            }
        }
    L_00cc:
        r[5].ud[0] = sx(call.hi(15));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(16));
        r[4].ud[0] = sx(r[20].uw[0] + call.lo(17));
        st<uint32_t>(call, r[2].uw[0], r[5].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        st<uint32_t>(call, (r[19].uw[0] + call.lo(19)), r[3].uw[0]);
        if (call.callGuest(8, call.callee(18), call.at(0xe8))) // _waitIpuIdle64
            return;
    L_00e8:
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        st<uint32_t>(call, (r[18].uw[0] + call.lo(20)), r[2].uw[0]);
    L_00f4:
        r[5].ud[0] = sx(r[0].uw[0] + 0x20u);
        r[4].ud[0] = sx(call.hi(21));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(22)), r[5].uw[0]);
        r[2].ud[0] = sx(call.hi(24));
        r[4].ud[0] = r[17].ud[0] | r[4].ud[0];
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(23))));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(24));
        r[3].ud[0] = sx(r[4].uw[0] >> 28);
        st<uint32_t>(call, r[2].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] << 2);
        r[2].ud[0] = sx(r[20].uw[0] + call.lo(25));
        r[5].ud[0] = sx(r[5].uw[0] - r[17].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[16].ud[0] = sx(r[16].uw[0] >> (r[5].uw[0] & 31u));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        st<uint32_t>(call, (r[19].uw[0] + call.lo(27)), r[2].uw[0]);
        if (call.callGuest(8, call.callee(26), call.at(0x138))) // _waitIpuIdle64
            return;
    L_0138:
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(28)), r[2].uw[0]);
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_nextBit, 0x58, 0x74, 0x78, 0xa4, 0xb4, 0xcc, 0xe8, 0xf4, 0x138);

    // int _nextStartCode(void): aligns to a byte and skips to the next start code (0x000001xx). It calls _waitIpuIdle,
    // _flushBuf, _peepBit.
    // From TMB 0x20d540 _nextStartCode.
    SHARED_ROUTINE(_nextStartCode, SHARED_SIG(0x84f2c5d84dfebe3aull, 0x68), calls, v0, "cgccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x38: goto L_0038;
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        case 0x50: goto L_0050;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // _waitIpuIdle
            return;
    L_0010:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x7ull;
        r[3].ud[0] = sx(r[0].uw[0] - r[3].uw[0]);
        r[4].ud[0] = r[3].ud[0] & 0x7ull;
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0048;
            }
        }
        if (call.callGuest(8, call.callee(2), call.at(0x38))) // _flushBuf
            return;
    L_0038:
        goto L_0048;
    L_0040:
        if (call.callGuest(8, call.callee(3), call.at(0x48))) // _flushBuf
            return;
    L_0048:
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(4), call.at(0x50))) // _peepBit
            return;
    L_0050:
        {
            const bool c = r[2].ud[0] != r[16].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x40)))
                    return;
                goto L_0040;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_nextStartCode, 0x10, 0x38, 0x40, 0x48, 0x50);

    // void _sliceB(_sceMpegCtx *ctx): the rest of the slice header: quantiser scale code, intra_slice and
    // extra_bit_slice. It calls _nextBit, _flushBuf, _extrainfo.
    // From TMB 0x20d5a8 _sliceB.
    SHARED_ROUTINE(_sliceB, SHARED_SIG(0x3732759615dd469cull, 0x6c), calls, none, "cgccgccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x24: goto L_0024;
        case 0x34: goto L_0034;
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        case 0x50: goto L_0050;
        case 0x5c: goto L_005c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[4].ud[0] = sx(r[0].uw[0] + 0x5u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // _nextBit
            return;
    L_0018:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(1)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(2), call.at(0x24))) // _nextBit
            return;
    L_0024:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0050;
            }
        }
        r[16].ud[0] = sx(call.hi(4));
        if (call.callGuest(8, call.callee(3), call.at(0x34))) // _nextBit
            return;
    L_0034:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(4)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x7u);
        if (call.callGuest(8, call.callee(5), call.at(0x40))) // _flushBuf
            return;
    L_0040:
        if (call.callGuest(8, call.callee(6), call.at(0x48))) // _extrainfo
            return;
    L_0048:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        goto L_005c;
    L_0050:
        r[2].ud[0] = sx(call.hi(7));
        st<uint32_t>(call, (r[2].uw[0] + call.lo(7)), r[0].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
    L_005c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_sliceB, 0x18, 0x24, 0x34, 0x40, 0x48, 0x50, 0x5c);

    // int _nextHeader(sceMpeg *mp, _sceMpegCtx *ctx): parses headers up to the next picture: sequence, GOP and picture
    // headers (sequence end callback). It calls _nextStartCode, _nextBit, _sequenceHeader, _groupOfPicturesHeader,
    // _pictureHeader, _dispatchMpegCallback.
    // From TMB 0x20d618 _nextHeader.
    SHARED_ROUTINE(_nextHeader, SHARED_SIG(0x4a7a0db30370db5aull, 0x124), calls, v0, "cccccgcggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x60: goto L_0060;
        case 0x84: goto L_0084;
        case 0x9c: goto L_009c;
        case 0xa4: goto L_00a4;
        case 0xac: goto L_00ac;
        case 0xb4: goto L_00b4;
        case 0xbc: goto L_00bc;
        case 0xc4: goto L_00c4;
        case 0xdc: goto L_00dc;
        case 0xf4: goto L_00f4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff40u);
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[23].ud[0]);
        r[30].ud[0] = sx(call.hi(8));
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[22].ud[0]);
        r[23].ud[0] = sx(call.hi(7));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[21].ud[0]);
        r[22].ud[0] = sx(r[0].uw[0] + 0x1b3u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[20].ud[0]);
        r[21].ud[0] = sx(r[0].uw[0] + 0x5u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[19].ud[0]);
        r[20].ud[0] = sx(r[0].uw[0] + 0x100u);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        r[19].ud[0] = sx(r[0].uw[0] + 0x1b7u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[18].ud[0] = sx(r[0].uw[0] + 0x1b8u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[17].ud[0] = sx(call.hi(5));
        st<uint64_t>(call, (r[29].uw[0] + 0xb0u), r[31].ud[0]);
        r[16].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0050:
        if (call.callGuest(8, call.callee(0), call.at(0x58))) // _nextStartCode
            return;
    L_0058:
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(1), call.at(0x60))) // _nextBit
            return;
    L_0060:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[3].ud[0] == r[22].ud[0];
            r[2].ud[0] = r[3].ud[0] < 0x1b4ull ? 1u : 0u;
            if (c)
            {
                goto L_009c;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0084;
            }
        }
        {
            const bool c = r[3].ud[0] == r[20].ud[0];
            if (c)
            {
                goto L_00bc;
            }
        }
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_0084:
        {
            const bool c = r[3].ud[0] == r[19].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00f4;
            }
        }
        {
            const bool c = r[3].ud[0] == r[18].ud[0];
            if (c)
            {
                goto L_00ac;
            }
        }
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_009c:
        if (call.callGuest(8, call.callee(2), call.at(0xa4))) // _sequenceHeader
            return;
    L_00a4:
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_00ac:
        if (call.callGuest(8, call.callee(3), call.at(0xb4))) // _groupOfPicturesHeader
            return;
    L_00b4:
        if (call.checkpoint(32, call.at(0x50)))
            return;
        goto L_0050;
    L_00bc:
        if (call.callGuest(8, call.callee(4), call.at(0xc4))) // _pictureHeader
            return;
    L_00c4:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(5))));
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[21].uw[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(6), call.at(0xdc))) // _dispatchMpegCallback
            return;
    L_00dc:
        r[3].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x8u));
        r[2].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        st<uint64_t>(call, (r[23].uw[0] + call.lo(7)), r[3].ud[0]);
        st<uint64_t>(call, (r[30].uw[0] + call.lo(8)), r[2].ud[0]);
        r[3].ud[0] = sx(call.hi(9));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(9))));
    L_00f4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xb0u));
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xc0u);
            return;
        }
    }
    SHARED_RESUMES(_nextHeader, 0x50, 0x58, 0x60, 0x84, 0x9c, 0xa4, 0xac, 0xb4, 0xbc, 0xc4, 0xdc, 0xf4);

    // int _pictureHeader(sceMpeg *mp, _sceMpegCtx *ctx): the picture header: temporal reference, coding type, VBV
    // delay, MPEG-1 vectors, then its extensions. It calls _nextBit, _extrainfo, _extensionAndUserData,
    // _updateTempTackData.
    // From TMB 0x20d740 _pictureHeader.
    SHARED_ROUTINE(_pictureHeader, SHARED_SIG(0x36f16f2c91793aabull, 0xcc), calls, v0, "cgcgcggcgcggcgcgcct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x64: goto L_0064;
        case 0x74: goto L_0074;
        case 0x80: goto L_0080;
        case 0x90: goto L_0090;
        case 0xa0: goto L_00a0;
        case 0xa4: goto L_00a4;
        case 0xac: goto L_00ac;
        case 0xb4: goto L_00b4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[4].ud[0] = sx(r[0].uw[0] + 0xau);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[18].ud[0] = sx(call.hi(3));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // _nextBit
            return;
    L_0024:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(1)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(2), call.at(0x30))) // _nextBit
            return;
    L_0030:
        r[16].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(3)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(4), call.at(0x40))) // _nextBit
            return;
    L_0040:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(5))));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(6)), r[2].uw[0]);
        r[2].ud[0] = sx(r[3].uw[0] + 0xfffffffeu);
        r[2].ud[0] = r[2].ud[0] < 0x2ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
            if (c)
            {
                goto L_0080;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[16].ud[0] = sx(call.hi(8));
        if (call.callGuest(8, call.callee(7), call.at(0x64))) // _nextBit
            return;
    L_0064:
        r[17].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(8)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(9), call.at(0x74))) // _nextBit
            return;
    L_0074:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(10)), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(11))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
    L_0080:
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_00a4;
            }
        }
        r[16].ud[0] = sx(call.hi(13));
        if (call.callGuest(8, call.callee(12), call.at(0x90))) // _nextBit
            return;
    L_0090:
        r[17].ud[0] = sx(call.hi(15));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(13)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(14), call.at(0xa0))) // _nextBit
            return;
    L_00a0:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(15)), r[2].uw[0]);
    L_00a4:
        if (call.callGuest(8, call.callee(16), call.at(0xac))) // _extrainfo
            return;
    L_00ac:
        if (call.callGuest(8, call.callee(17), call.at(0xb4))) // _extensionAndUserData
            return;
    L_00b4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
        call.tailCallRef(18);
        return; // _updateTempTackData
        call.jumpGuest(call.at(0xcc));
        return; // falls through into the next function
    }
    SHARED_RESUMES(_pictureHeader, 0x24, 0x30, 0x40, 0x64, 0x74, 0x80, 0x90, 0xa0, 0xa4, 0xac, 0xb4);

    // void _extensionAndUserData(sceMpeg *mp, _sceMpegCtx *ctx, int i): the extension and user data after a header:
    // each extension's parser through its table, user data to the callback. It calls _nextStartCode, _flushBuf,
    // _nextBit, _peepBit, a function pointer.
    // From TMB 0x20d810 _extensionAndUserData.
    SHARED_ROUTINE(_extensionAndUserData, SHARED_SIG(0x3bfab67c8e3c2a84ull, 0xb0), calls, none, "cccgcccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        case 0x38: goto L_0038;
        case 0x5c: goto L_005c;
        case 0x64: goto L_0064;
        case 0x6c: goto L_006c;
        case 0x74: goto L_0074;
        case 0x7c: goto L_007c;
        case 0x84: goto L_0084;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(3));
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // _nextStartCode
            return;
    L_0014:
        goto L_007c;
    L_0020:
        {
            const bool c = r[3].ud[0] != r[6].ud[0];
            if (c)
            {
                goto L_006c;
            }
        }
    L_0028:
        if (call.callGuest(8, call.callee(1), call.at(0x30))) // _flushBuf
            return;
    L_0030:
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(2), call.at(0x38))) // _nextBit
            return;
    L_0038:
        r[3].ud[0] = sx(r[0].uw[0] + 0xau);
        r[4].ud[0] = sx(r[16].uw[0] + call.lo(3));
        r[3].ud[0] = r[3].ud[0] < r[2].ud[0] ? 1u : 0u;
        if (r[3].ud[0] != 0)
            r[2].ud[0] = r[0].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const uint32_t target = r[3].uw[0];
            if (call.callGuest(8, target, call.at(0x5c)))
                return;
        }
    L_005c:
        if (call.callGuest(8, call.callee(4), call.at(0x64))) // _nextStartCode
            return;
    L_0064:
        goto L_007c;
    L_006c:
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(5), call.at(0x74))) // _flushBuf
            return;
    L_0074:
        if (call.callGuest(8, call.callee(6), call.at(0x7c))) // _nextStartCode
            return;
    L_007c:
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(7), call.at(0x84))) // _peepBit
            return;
    L_0084:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[0].uw[0] + 0x20u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1b5u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1b5u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[5].ud[0] = sx(r[0].uw[0] + 0x1b2u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        {
            const bool c = r[3].ud[0] == r[5].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x20)))
                    return;
                goto L_0020;
            }
        }
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_extensionAndUserData, 0x14, 0x20, 0x28, 0x30, 0x38, 0x5c, 0x64, 0x6c, 0x74, 0x7c, 0x84);

    // void _pictureCodingExtension(_sceMpegCtx *ctx): the picture coding extension: f_codes, DC precision, picture
    // structure and the flags of an MPEG-2 picture. It calls _nextBit.
    // From TMB 0x20d8c0 _pictureCodingExtension.
    SHARED_ROUTINE(_pictureCodingExtension, SHARED_SIG(0x43fb86f926dd77e7ull, 0x22c), calls, none, "gcgcgcccgggcgcgcgcgcggggcggggcggggcgcgcgcgcgcgcgcgcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0x48: goto L_0048;
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0x6c: goto L_006c;
        case 0x9c: goto L_009c;
        case 0xb0: goto L_00b0;
        case 0xbc: goto L_00bc;
        case 0xcc: goto L_00cc;
        case 0xdc: goto L_00dc;
        case 0xec: goto L_00ec;
        case 0x124: goto L_0124;
        case 0x15c: goto L_015c;
        case 0x18c: goto L_018c;
        case 0x198: goto L_0198;
        case 0x1a8: goto L_01a8;
        case 0x1b8: goto L_01b8;
        case 0x1cc: goto L_01cc;
        case 0x1dc: goto L_01dc;
        case 0x1ec: goto L_01ec;
        case 0x1fc: goto L_01fc;
        case 0x20c: goto L_020c;
        case 0x210: goto L_0210;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = sx(call.hi(12));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx(call.hi(8));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x40u)));
        if (call.callGuest(8, call.callee(1), call.at(0x34))) // _nextBit
            return;
    L_0034:
        r[16].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, (r[16].uw[0] + call.lo(2)), r[2].uw[0]);
        r[16].ud[0] = sx(r[16].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0x48))) // _nextBit
            return;
    L_0048:
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(5), call.at(0x54))) // _nextBit
            return;
    L_0054:
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(6), call.at(0x60))) // _nextBit
            return;
    L_0060:
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        if (call.callGuest(8, call.callee(7), call.at(0x6c))) // _nextBit
            return;
    L_006c:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(8)), r[2].uw[0]);
        r[6].ud[0] = sx(call.hi(9));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[5].ud[0] = sx(call.hi(10));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(10));
        r[2].ud[0] = sx(r[2].uw[0] << 16);
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[2].ud[0];
        st<uint32_t>(call, r[6].uw[0], r[3].uw[0]);
        if (call.callGuest(8, call.callee(11), call.at(0x9c))) // _nextBit
            return;
    L_009c:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0xd4u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[18].uw[0] + call.lo(12)), r[3].uw[0]);
            if (c)
            {
                goto L_00b0;
            }
        }
        st<uint32_t>(call, (r[19].uw[0] + 0xd4u), r[3].uw[0]);
    L_00b0:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[16].ud[0] = sx(call.hi(14));
        if (call.callGuest(8, call.callee(13), call.at(0xbc))) // _nextBit
            return;
    L_00bc:
        r[17].ud[0] = sx(call.hi(16));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(14)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(15), call.at(0xcc))) // _nextBit
            return;
    L_00cc:
        r[16].ud[0] = sx(call.hi(18));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(16)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(17), call.at(0xdc))) // _nextBit
            return;
    L_00dc:
        r[17].ud[0] = sx(call.hi(22));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(18)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(19), call.at(0xec))) // _nextBit
            return;
    L_00ec:
        r[16].ud[0] = sx(call.hi(27));
        r[5].ud[0] = sx(call.hi(20));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(20))));
        r[3].ud[0] = sx(call.hi(21));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(21));
        r[4].ud[0] = sx(r[2].uw[0] << 22);
        r[5].ud[0] = r[5].ud[0] & r[3].ud[0];
        st<uint32_t>(call, (r[17].uw[0] + call.lo(22)), r[2].uw[0]);
        r[5].ud[0] = r[5].ud[0] | r[4].ud[0];
        r[18].ud[0] = sx(call.hi(32));
        r[1].ud[0] = sx(call.hi(23));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(23)), r[5].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(24), call.at(0x124))) // _nextBit
            return;
    L_0124:
        r[17].ud[0] = sx(call.hi(35));
        r[5].ud[0] = sx(call.hi(25));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(25))));
        r[3].ud[0] = sx(call.hi(26));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(26));
        r[4].ud[0] = sx(r[2].uw[0] << 21);
        r[5].ud[0] = r[5].ud[0] & r[3].ud[0];
        st<uint32_t>(call, (r[16].uw[0] + call.lo(27)), r[2].uw[0]);
        r[5].ud[0] = r[5].ud[0] | r[4].ud[0];
        r[16].ud[0] = sx(call.hi(37));
        r[1].ud[0] = sx(call.hi(28));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(28)), r[5].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(29), call.at(0x15c))) // _nextBit
            return;
    L_015c:
        r[5].ud[0] = sx(call.hi(30));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(30))));
        r[3].ud[0] = sx(call.hi(31));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(31));
        r[4].ud[0] = sx(r[2].uw[0] << 20);
        r[5].ud[0] = r[5].ud[0] & r[3].ud[0];
        st<uint32_t>(call, (r[18].uw[0] + call.lo(32)), r[2].uw[0]);
        r[5].ud[0] = r[5].ud[0] | r[4].ud[0];
        r[1].ud[0] = sx(call.hi(33));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(33)), r[5].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(34), call.at(0x18c))) // _nextBit
            return;
    L_018c:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(35)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(36), call.at(0x198))) // _nextBit
            return;
    L_0198:
        r[17].ud[0] = sx(call.hi(39));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(37)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(38), call.at(0x1a8))) // _nextBit
            return;
    L_01a8:
        r[16].ud[0] = sx(call.hi(41));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(39)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(40), call.at(0x1b8))) // _nextBit
            return;
    L_01b8:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[16].uw[0] + call.lo(41)), r[2].uw[0]);
            if (c)
            {
                goto L_0210;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[16].ud[0] = sx(call.hi(43));
        if (call.callGuest(8, call.callee(42), call.at(0x1cc))) // _nextBit
            return;
    L_01cc:
        r[17].ud[0] = sx(call.hi(45));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(43)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(44), call.at(0x1dc))) // _nextBit
            return;
    L_01dc:
        r[16].ud[0] = sx(call.hi(47));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(45)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(46), call.at(0x1ec))) // _nextBit
            return;
    L_01ec:
        r[17].ud[0] = sx(call.hi(49));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(47)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x7u);
        if (call.callGuest(8, call.callee(48), call.at(0x1fc))) // _nextBit
            return;
    L_01fc:
        r[16].ud[0] = sx(call.hi(51));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(49)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x8u);
        if (call.callGuest(8, call.callee(50), call.at(0x20c))) // _nextBit
            return;
    L_020c:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(51)), r[2].uw[0]);
    L_0210:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(_pictureCodingExtension, 0x34, 0x48, 0x54, 0x60, 0x6c, 0x9c, 0xb0, 0xbc, 0xcc, 0xdc, 0xec, 0x124,
                   0x15c, 0x18c, 0x198, 0x1a8, 0x1b8, 0x1cc, 0x1dc, 0x1ec, 0x1fc, 0x20c, 0x210);

    // void _extrainfo(void): skips extra_information bytes (each behind a 1 bit). It calls _flushBuf, _nextBit.
    // From TMB 0x20daf0 _extrainfo.
    SHARED_ROUTINE(_extrainfo, SHARED_SIG(0x6f1b36c569fe43aaull, 0x34), calls, none, "cc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x18: goto L_0018;
        case 0x20: goto L_0020;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        goto L_0018;
    L_0010:
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // _flushBuf
            return;
    L_0018:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // _nextBit
            return;
    L_0020:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(_extrainfo, 0x10, 0x18, 0x20);

    // void _updateTempTackData(sceMpeg *mp, _sceMpegCtx *ctx): the temporal reference bookkeeping of the decoded
    // pictures (the frame count since the GOP). A leaf (no calls).
    // From TMB 0x20db28 _updateTempTackData.
    SHARED_ROUTINE(_updateTempTackData, SHARED_SIG(0xe607a3a2011f53edull, 0xe0), calls, none, "ggggggghgggggghhggggggghggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x54: goto L_0054;
        case 0x74: goto L_0074;
        case 0x78: goto L_0078;
        case 0x84: goto L_0084;
        case 0x8c: goto L_008c;
        case 0xc4: goto L_00c4;
        case 0xc8: goto L_00c8;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        {
            const bool c = r[3].ud[0] == r[4].ud[0];
            r[5].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0084;
            }
        }
        r[7].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(1))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + call.lo(2))));
        {
            const bool c = r[4].ud[0] == r[3].ud[0];
            r[9].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0084;
            }
        }
        r[8].ud[0] = sx(call.hi(3));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(3))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[6].ud[0] = r[8].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0050;
            }
        }
        r[10].ud[0] = sx(call.hi(5));
        st<uint32_t>(call, (r[8].uw[0] + call.lo(4)), r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + call.lo(5))));
        r[2].ud[0] = sx(r[2].uw[0] + 0x400u);
        st<uint32_t>(call, (r[10].uw[0] + call.lo(6)), r[2].uw[0]);
        goto L_0054;
    L_0050:
        r[10].ud[0] = sx(call.hi(7));
    L_0054:
        r[2].ud[0] = r[4].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_0074;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(8))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + call.lo(9))));
            if (c)
            {
                goto L_0078;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[6].uw[0] + call.lo(10)), r[2].uw[0]);
    L_0074:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + call.lo(11))));
    L_0078:
        st<uint32_t>(call, (r[3].uw[0] + call.lo(12)), r[0].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + call.lo(13)), r[2].uw[0]);
        goto L_008c;
    L_0084:
        r[8].ud[0] = sx(call.hi(14));
        r[10].ud[0] = sx(call.hi(15));
    L_008c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + call.lo(16))));
        r[6].ud[0] = sx(call.hi(19));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(17))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(18))));
        r[5].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[6].uw[0] + call.lo(19)), r[5].uw[0]);
            if (c)
            {
                goto L_00c4;
            }
        }
        r[3].ud[0] = sx(call.hi(20));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(20))));
        r[2].ud[0] = r[2].sd[0] < r[4].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(call.hi(21));
                goto L_00c8;
            }
        }
        r[2].ud[0] = sx(r[5].uw[0] + call.lo(21));
        st<uint32_t>(call, (r[6].uw[0] + call.lo(22)), r[2].uw[0]);
    L_00c4:
        r[5].ud[0] = sx(call.hi(23));
    L_00c8:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(24))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(25))));
        r[3].ud[0] = r[2].sd[0] < r[4].sd[0] ? 1u : 0u;
        if (r[3].ud[0] != 0)
            r[2].ud[0] = r[4].ud[0];
        {
            st<uint32_t>(call, (r[5].uw[0] + call.lo(26)), r[2].uw[0]);
            return;
        }
    }
    SHARED_RESUMES(_updateTempTackData, 0x50, 0x54, 0x74, 0x78, 0x84, 0x8c, 0xc4, 0xc8);

    // void _groupOfPicturesHeader(sceMpeg *mp, _sceMpegCtx *ctx): the GOP header: time code, closed_gop, broken_link,
    // then its extensions. It calls _nextBit, _extensionAndUserData.
    // From TMB 0x20dc08 _groupOfPicturesHeader.
    SHARED_ROUTINE(_groupOfPicturesHeader, SHARED_SIG(0x20e9b76d11c88433ull, 0xe4), calls, none, "gggcggcgcgccgcgcgcgt")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x68: goto L_0068;
        case 0x74: goto L_0074;
        case 0x84: goto L_0084;
        case 0x94: goto L_0094;
        case 0x9c: goto L_009c;
        case 0xa8: goto L_00a8;
        case 0xb4: goto L_00b4;
        case 0xc0: goto L_00c0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        r[3].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[6].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[7].ud[0] = sx(call.hi(4));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = sx(call.hi(9));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx(call.hi(7));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(1))));
        r[20].ud[0] = sx(call.hi(12));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[19].ud[0] = sx(call.hi(14));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[3].uw[0] + 0xe8u), r[0].uw[0]);
        st<uint32_t>(call, (r[6].uw[0] + call.lo(2)), r[2].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + call.lo(4)), r[5].uw[0]);
        if (call.callGuest(8, call.callee(3), call.at(0x68))) // _nextBit
            return;
    L_0068:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(5)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x5u);
        if (call.callGuest(8, call.callee(6), call.at(0x74))) // _nextBit
            return;
    L_0074:
        r[16].ud[0] = sx(call.hi(18));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(7)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x6u);
        if (call.callGuest(8, call.callee(8), call.at(0x84))) // _nextBit
            return;
    L_0084:
        r[17].ud[0] = sx(call.hi(16));
        st<uint32_t>(call, (r[18].uw[0] + call.lo(9)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(10), call.at(0x94))) // _nextBit
            return;
    L_0094:
        r[4].ud[0] = sx(r[0].uw[0] + 0x6u);
        if (call.callGuest(8, call.callee(11), call.at(0x9c))) // _nextBit
            return;
    L_009c:
        st<uint32_t>(call, (r[20].uw[0] + call.lo(12)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x6u);
        if (call.callGuest(8, call.callee(13), call.at(0xa8))) // _nextBit
            return;
    L_00a8:
        st<uint32_t>(call, (r[19].uw[0] + call.lo(14)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(15), call.at(0xb4))) // _nextBit
            return;
    L_00b4:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(16)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(17), call.at(0xc0))) // _nextBit
            return;
    L_00c0:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(18)), r[2].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
        call.tailCallRef(19);
        return; // _extensionAndUserData
        call.jumpGuest(call.at(0xe4));
        return; // falls through into the next function
    }
    SHARED_RESUMES(_groupOfPicturesHeader, 0x68, 0x74, 0x84, 0x94, 0x9c, 0xa8, 0xb4, 0xc0);

    // void _quantMatrixExtension(_sceMpegCtx *ctx): the quant matrix extension: loads the intra and non-intra matrices
    // into the IPU (SETIQ). It calls _nextBit, _waitIpuIdle, _sendIpuCommand, _Error.
    // From TMB 0x20dcf0 _quantMatrixExtension.
    SHARED_ROUTINE(_quantMatrixExtension, SHARED_SIG(0x5d49cd23ba9f8485ull, 0xac), calls, none, "cgcchccgcchcccgcgt")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        case 0x38: goto L_0038;
        case 0x44: goto L_0044;
        case 0x54: goto L_0054;
        case 0x5c: goto L_005c;
        case 0x64: goto L_0064;
        case 0x6c: goto L_006c;
        case 0x7c: goto L_007c;
        case 0x84: goto L_0084;
        case 0xa0: goto L_00a0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // _nextBit
            return;
    L_0018:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[16].uw[0] + call.lo(1)), r[2].uw[0]);
            if (c)
            {
                goto L_0038;
            }
        }
        if (call.callGuest(8, call.callee(2), call.at(0x28))) // _waitIpuIdle
            return;
    L_0028:
        r[4].ud[0] = sx(call.hi(4));
        if (call.callGuest(8, call.callee(3), call.at(0x30))) // _sendIpuCommand
            return;
    L_0030:
        if (call.callGuest(8, call.callee(5), call.at(0x38))) // _waitIpuIdle
            return;
    L_0038:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[16].ud[0] = sx(call.hi(7));
        if (call.callGuest(8, call.callee(6), call.at(0x44))) // _nextBit
            return;
    L_0044:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[16].uw[0] + call.lo(7)), r[2].uw[0]);
            if (c)
            {
                goto L_0064;
            }
        }
        if (call.callGuest(8, call.callee(8), call.at(0x54))) // _waitIpuIdle
            return;
    L_0054:
        r[4].ud[0] = sx(call.hi(10));
        if (call.callGuest(8, call.callee(9), call.at(0x5c))) // _sendIpuCommand
            return;
    L_005c:
        if (call.callGuest(8, call.callee(11), call.at(0x64))) // _waitIpuIdle
            return;
    L_0064:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(12), call.at(0x6c))) // _nextBit
            return;
    L_006c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(14));
            if (c)
            {
                goto L_007c;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(14));
        if (call.callGuest(8, call.callee(13), call.at(0x7c))) // _Error
            return;
    L_007c:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(15), call.at(0x84))) // _nextBit
            return;
    L_0084:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
            if (c)
            {
                goto L_00a0;
            }
        }
        r[4].ud[0] = sx(call.hi(16));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(16));
        r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
        call.tailCallRef(17);
        return; // _Error
    L_00a0:
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_quantMatrixExtension, 0x18, 0x28, 0x30, 0x38, 0x44, 0x54, 0x5c, 0x64, 0x6c, 0x7c, 0x84, 0xa0);

    // void _pictureDisplayExtension(_sceMpegCtx *ctx): the picture display extension: the frame centre offsets. It
    // calls _nextBit.
    // From TMB 0x20dda0 _pictureDisplayExtension.
    SHARED_ROUTINE(_pictureDisplayExtension, SHARED_SIG(0xc4608a197336e524ull, 0xf0), calls, none, "gggggcgccgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x74: goto L_0074;
        case 0x88: goto L_0088;
        case 0x90: goto L_0090;
        case 0xa8: goto L_00a8;
        case 0xb0: goto L_00b0;
        case 0xc4: goto L_00c4;
        case 0xd0: goto L_00d0;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_004c;
            }
        }
        r[2].ud[0] = sx(call.hi(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0060;
            }
        }
        r[18].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (r[4].ud[0] != 0)
            r[18].ud[0] = r[3].ud[0];
        goto L_0074;
    L_004c:
        r[2].ud[0] = sx(call.hi(3));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(3))));
        {
            const bool c = r[4].ud[0] == r[3].ud[0];
            r[3].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0068;
            }
        }
    L_0060:
        r[18].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_0074;
    L_0068:
        r[18].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(4))));
        if (r[2].ud[0] != 0)
            r[18].ud[0] = r[4].ud[0];
    L_0074:
        {
            const bool c = r[18].sd[0] <= 0;
            r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00d0;
            }
        }
        r[20].ud[0] = sx(call.hi(6));
        r[19].ud[0] = sx(call.hi(9));
        r[4].ud[0] = sx(r[0].uw[0] + 0x10u);
    L_0088:
        r[16].ud[0] = sx(r[17].uw[0] << 2);
        if (call.callGuest(8, call.callee(5), call.at(0x90))) // _nextBit
            return;
    L_0090:
        r[17].ud[0] = sx(r[17].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[20].uw[0] + call.lo(6));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[16].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
        if (call.callGuest(8, call.callee(7), call.at(0xa8))) // _nextBit
            return;
    L_00a8:
        r[4].ud[0] = sx(r[0].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(8), call.at(0xb0))) // _nextBit
            return;
    L_00b0:
        r[3].ud[0] = sx(r[19].uw[0] + call.lo(9));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[16].ud[0] = sx(r[16].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, r[16].uw[0], r[2].uw[0]);
        if (call.callGuest(8, call.callee(10), call.at(0xc4))) // _nextBit
            return;
    L_00c4:
        r[3].ud[0] = r[17].sd[0] < r[18].sd[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x10u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x88)))
                    return;
                goto L_0088;
            }
        }
    L_00d0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_pictureDisplayExtension, 0x4c, 0x60, 0x68, 0x74, 0x88, 0x90, 0xa8, 0xb0, 0xc4, 0xd0);

    // void _copyrightExtension(_sceMpegCtx *ctx): the copyright extension: its flag, identifier and number. It calls
    // _nextBit.
    // From TMB 0x20de90 _copyrightExtension.
    SHARED_ROUTINE(_copyrightExtension, SHARED_SIG(0xc3f9851dac575129ull, 0xac), calls, none, "cgcgcgcccgccgccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x34: goto L_0034;
        case 0x44: goto L_0044;
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x74: goto L_0074;
        case 0x7c: goto L_007c;
        case 0x88: goto L_0088;
        case 0x90: goto L_0090;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = sx(call.hi(15));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx(call.hi(3));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[16].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // _nextBit
            return;
    L_0028:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(1)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x8u);
        if (call.callGuest(8, call.callee(2), call.at(0x34))) // _nextBit
            return;
    L_0034:
        r[16].ud[0] = sx(call.hi(5));
        st<uint32_t>(call, (r[17].uw[0] + call.lo(3)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(4), call.at(0x44))) // _nextBit
            return;
    L_0044:
        r[17].ud[0] = sx(call.hi(9));
        st<uint32_t>(call, (r[16].uw[0] + call.lo(5)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x7u);
        if (call.callGuest(8, call.callee(6), call.at(0x54))) // _nextBit
            return;
    L_0054:
        r[16].ud[0] = sx(call.hi(12));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(7), call.at(0x60))) // _nextBit
            return;
    L_0060:
        r[4].ud[0] = sx(r[0].uw[0] + 0x14u);
        if (call.callGuest(8, call.callee(8), call.at(0x68))) // _nextBit
            return;
    L_0068:
        st<uint32_t>(call, (r[17].uw[0] + call.lo(9)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(10), call.at(0x74))) // _nextBit
            return;
    L_0074:
        r[4].ud[0] = sx(r[0].uw[0] + 0x16u);
        if (call.callGuest(8, call.callee(11), call.at(0x7c))) // _nextBit
            return;
    L_007c:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(12)), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(13), call.at(0x88))) // _nextBit
            return;
    L_0088:
        r[4].ud[0] = sx(r[0].uw[0] + 0x16u);
        if (call.callGuest(8, call.callee(14), call.at(0x90))) // _nextBit
            return;
    L_0090:
        st<uint32_t>(call, (r[18].uw[0] + call.lo(15)), r[2].uw[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_copyrightExtension, 0x28, 0x34, 0x44, 0x54, 0x60, 0x68, 0x74, 0x7c, 0x88, 0x90);

    // int _decPicture(sceMpeg *mp, _sceMpegCtx *ctx): decodes one picture (frame or field) into the current reference
    // image. It calls _Error, _pictureData0.
    // From TMB 0x20df40 _decPicture.
    SHARED_ROUTINE(_decPicture, SHARED_SIG(0x03cca2c8266164edull, 0xe0), calls, v0, "gggcgggggghgcgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0x48: goto L_0048;
        case 0x4c: goto L_004c;
        case 0x70: goto L_0070;
        case 0x84: goto L_0084;
        case 0x90: goto L_0090;
        case 0x9c: goto L_009c;
        case 0xa0: goto L_00a0;
        case 0xac: goto L_00ac;
        case 0xb4: goto L_00b4;
        case 0xc4: goto L_00c4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[17].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(0))));
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0048;
            }
        }
        r[16].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(1))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(2))));
            if (c)
            {
                goto L_004c;
            }
        }
        r[4].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0x44))) // _Error
            return;
    L_0044:
        st<uint32_t>(call, (r[16].uw[0] + call.lo(5)), r[0].uw[0]);
    L_0048:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(6))));
    L_004c:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[3].sd[0] < 3ll ? 1u : 0u;
            if (c)
            {
                goto L_0090;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0070;
            }
        }
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_0084;
            }
        }
        r[4].ud[0] = sx(call.hi(13));
        goto L_00a0;
    L_0070:
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(call.hi(7));
            if (c)
            {
                goto L_009c;
            }
        }
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(7))));
        goto L_00ac;
    L_0084:
        r[2].ud[0] = sx(call.hi(8));
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(8))));
        goto L_00ac;
    L_0090:
        r[2].ud[0] = sx(call.hi(9));
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(9))));
        goto L_00ac;
    L_009c:
        r[4].ud[0] = sx(call.hi(10));
    L_00a0:
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(11))));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(13));
        if (call.callGuest(8, call.callee(12), call.at(0xac))) // _Error
            return;
    L_00ac:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(14), call.at(0xb4))) // _pictureData0
            return;
    L_00b4:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_00c4;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + 0x28u), r[2].uw[0]);
    L_00c4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_decPicture, 0x44, 0x48, 0x4c, 0x70, 0x84, 0x90, 0x9c, 0xa0, 0xac, 0xb4, 0xc4);

    // int _outputFrame(sceMpeg *mp, _sceMpegCtx *ctx, ...): outputs the picture to show (the frame or its fields)
    // through _dispRefImage. It calls _dispRefImage, _dispRefImageField.
    // From TMB 0x20e020 _outputFrame.
    SHARED_ROUTINE(_outputFrame, SHARED_SIG(0xd948eeb6ac5286c1ull, 0xb8), calls, v0, "gggggcgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x60: goto L_0060;
        case 0x80: goto L_0080;
        case 0x8c: goto L_008c;
        case 0x94: goto L_0094;
        case 0x98: goto L_0098;
        case 0xac: goto L_00ac;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[3].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x40u)));
            if (c)
            {
                goto L_0094;
            }
        }
        r[3].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(1))));
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0060;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        {
            const bool c = r[3].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_004c;
            }
        }
        r[2].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(3))));
        goto L_0050;
    L_004c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(4))));
    L_0050:
        r[5].ud[0] = sx(r[6].uw[0] + 0xffffffffu);
        if (call.callGuest(8, call.callee(5), call.at(0x58))) // _dispRefImage
            return;
    L_0058:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xf8u)));
        goto L_0098;
    L_0060:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(6))));
        {
            const bool c = r[3].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(call.hi(9));
            if (c)
            {
                goto L_0080;
            }
        }
        r[2].ud[0] = sx(call.hi(7));
        r[3].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(7))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(8))));
        goto L_008c;
    L_0080:
        r[3].ud[0] = sx(call.hi(10));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(9))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(10))));
    L_008c:
        r[6].ud[0] = sx(r[6].uw[0] + 0xffffffffu);
        if (call.callGuest(8, call.callee(11), call.at(0x94))) // _dispRefImageField
            return;
    L_0094:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xf8u)));
    L_0098:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
            if (c)
            {
                goto L_00ac;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint32_t>(call, (r[16].uw[0] + 0xf8u), r[2].uw[0]);
    L_00ac:
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(_outputFrame, 0x4c, 0x50, 0x58, 0x60, 0x80, 0x8c, 0x94, 0x98, 0xac);

    // void _updateRefImage(_sceMpegCtx *ctx): rotates the reference images (forward, backward, current) for the
    // picture type. A leaf (no calls).
    // From TMB 0x20e0d8 _updateRefImage.
    SHARED_ROUTINE(_updateRefImage, SHARED_SIG(0xb13df21d952d3f14ull, 0x3dc), calls, none, "ggggggggggghghgggggggggggghggggggggggggggggghhggggggggghgggggghgghhgggggggggggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0xb8: goto L_00b8;
        case 0xbc: goto L_00bc;
        case 0xd4: goto L_00d4;
        case 0x104: goto L_0104;
        case 0x108: goto L_0108;
        case 0x13c: goto L_013c;
        case 0x158: goto L_0158;
        case 0x184: goto L_0184;
        case 0x190: goto L_0190;
        case 0x1c4: goto L_01c4;
        case 0x214: goto L_0214;
        case 0x21c: goto L_021c;
        case 0x26c: goto L_026c;
        case 0x298: goto L_0298;
        case 0x2bc: goto L_02bc;
        case 0x2c0: goto L_02c0;
        case 0x2c4: goto L_02c4;
        case 0x2e8: goto L_02e8;
        case 0x2fc: goto L_02fc;
        case 0x304: goto L_0304;
        case 0x308: goto L_0308;
        case 0x30c: goto L_030c;
        case 0x310: goto L_0310;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[2].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[11].ud[0] = sx(r[0].uw[0] + 0x4u);
        r[18].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(0))));
        r[19].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[14].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        r[15].ud[0] = r[10].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[2].ud[0] = r[10].ud[0] ^ 0x3ull;
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(2))));
        if (r[2].ud[0] == 0)
            r[11].ud[0] = r[17].ud[0];
        r[9].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x40u)));
        r[24].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[13].ud[0] != r[16].ud[0];
            r[25].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01c4;
            }
        }
        r[4].ud[0] = sx(call.hi(3));
        r[8].ud[0] = sx(call.hi(4));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(3))));
        r[6].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + 0xa0u)));
        r[20].ud[0] = sx(call.hi(6));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + 0xa4u)));
        r[12].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(4))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(5))));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[8].ud[0] = sx(call.hi(8));
        r[2].ud[0] = r[2].sd[0] < r[11].sd[0] ? 1u : 0u;
        st<uint32_t>(call, (r[20].uw[0] + call.lo(6)), r[7].uw[0]);
        st<uint32_t>(call, (r[12].uw[0] + call.lo(7)), r[5].uw[0]);
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[8].uw[0] + call.lo(8)), r[4].uw[0]);
            if (c)
            {
                goto L_00b8;
            }
        }
        st<uint32_t>(call, (r[9].uw[0] + 0xe8u), r[0].uw[0]);
        r[7].ud[0] = sx(call.hi(9));
        r[2].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, (r[7].uw[0] + call.lo(9)), r[0].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + call.lo(10)), r[0].uw[0]);
        goto L_00bc;
    L_00b8:
        r[7].ud[0] = sx(call.hi(11));
    L_00bc:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + 0xe8u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(14));
            if (c)
            {
                goto L_00d4;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + call.lo(12))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(13));
            if (c)
            {
                goto L_0104;
            }
        }
    L_00d4:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(14))));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[9].uw[0] + 0xe8u), r[0].uw[0]);
                goto L_0108;
            }
        }
        r[2].ud[0] = sx(call.hi(15));
        r[3].ud[0] = sx(call.hi(16));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(15))));
        r[5].ud[0] = sx(call.hi(17));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(16))));
        st<uint32_t>(call, (r[4].uw[0] + 0x28u), r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(17))));
        st<uint32_t>(call, (r[6].uw[0] + 0x28u), r[0].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
    L_0104:
        st<uint32_t>(call, (r[9].uw[0] + 0xe8u), r[0].uw[0]);
    L_0108:
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(18))));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            st<uint32_t>(call, (r[7].uw[0] + call.lo(19)), r[0].uw[0]);
            if (c)
            {
                goto L_0158;
            }
        }
        r[2].ud[0] = sx(call.hi(20));
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(20))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            r[2].ud[0] = sx(call.hi(21));
            if (c)
            {
                goto L_013c;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(21))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(22))));
            if (c)
            {
                goto L_02c4;
            }
        }
    L_013c:
        r[4].ud[0] = sx(call.hi(23));
        r[25].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(23))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        r[2].ud[0] = r[2].ud[0] ^ 0x1ull;
        if (r[2].ud[0] != 0)
            r[25].ud[0] = r[0].ud[0];
        goto L_02c0;
    L_0158:
        r[2].ud[0] = sx(call.hi(24));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(24))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[5].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(call.hi(27));
            if (c)
            {
                goto L_0184;
            }
        }
        r[2].ud[0] = sx(call.hi(25));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(25))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            r[2].ud[0] = sx(call.hi(26));
            if (c)
            {
                goto L_0190;
            }
        }
    L_0184:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(27))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(28))));
            if (c)
            {
                goto L_02c4;
            }
        }
    L_0190:
        r[2].ud[0] = sx(call.hi(29));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(29))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[5].ud[0] != r[4].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(30))));
            if (c)
            {
                goto L_02c4;
            }
        }
        r[2].ud[0] = sx(call.hi(31));
        r[25].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(31))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x28u)));
        r[3].ud[0] = r[3].ud[0] ^ 0x1ull;
        if (r[3].ud[0] != 0)
            r[25].ud[0] = r[0].ud[0];
        goto L_02c0;
    L_01c4:
        {
            const bool c = r[14].ud[0] != r[0].ud[0];
            r[12].ud[0] = sx(call.hi(33));
            if (c)
            {
                goto L_0214;
            }
        }
        r[6].ud[0] = sx(call.hi(32));
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(32))));
        r[5].ud[0] = sx(call.hi(35));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + call.lo(33))));
        r[11].ud[0] = sx(call.hi(36));
        st<uint32_t>(call, (r[12].uw[0] + call.lo(34)), r[8].uw[0]);
        r[4].ud[0] = sx(call.hi(38));
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(35))));
        r[9].ud[0] = sx(call.hi(39));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[11].uw[0] + call.lo(36))));
        st<uint32_t>(call, (r[11].uw[0] + call.lo(37)), r[8].uw[0]);
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(38))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + call.lo(39))));
        st<uint32_t>(call, (r[6].uw[0] + call.lo(40)), r[7].uw[0]);
        st<uint32_t>(call, (r[5].uw[0] + call.lo(41)), r[3].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + call.lo(42)), r[2].uw[0]);
        st<uint32_t>(call, (r[9].uw[0] + call.lo(43)), r[8].uw[0]);
        goto L_021c;
    L_0214:
        r[11].ud[0] = sx(call.hi(44));
        r[9].ud[0] = sx(call.hi(45));
    L_021c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + call.lo(46))));
        r[20].ud[0] = sx(call.hi(49));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[11].uw[0] + call.lo(47))));
        r[12].ud[0] = sx(call.hi(50));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + call.lo(48))));
        r[8].ud[0] = sx(call.hi(51));
        st<uint32_t>(call, (r[20].uw[0] + call.lo(49)), r[2].uw[0]);
        st<uint32_t>(call, (r[12].uw[0] + call.lo(50)), r[5].uw[0]);
        {
            const bool c = r[15].ud[0] != r[16].ud[0];
            st<uint32_t>(call, (r[8].uw[0] + call.lo(51)), r[4].uw[0]);
            if (c)
            {
                goto L_026c;
            }
        }
        {
            const bool c = r[13].ud[0] != r[17].ud[0];
            if (c)
            {
                r[25].ud[0] = sx(r[0].uw[0] + 0x1u);
                goto L_02c0;
            }
        }
        r[4].ud[0] = sx(call.hi(52));
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(52))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x28u)));
        {
            const bool c = r[3].ud[0] != r[5].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(53))));
            if (c)
            {
                goto L_02c4;
            }
        }
        r[25].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_02c4;
    L_026c:
        r[2].ud[0] = r[10].ud[0] ^ 0x1ull;
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(54))));
        if (r[2].ud[0] != 0)
            r[4].ud[0] = r[5].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_02bc;
            }
        }
        {
            const bool c = r[14].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(56));
            if (c)
            {
                goto L_0298;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x28u)));
        {
            const bool c = r[2].ud[0] == r[6].ud[0];
            r[2].ud[0] = sx(call.hi(55));
            if (c)
            {
                goto L_02bc;
            }
        }
    L_0298:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(56))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[5].ud[0] != r[6].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(57))));
            if (c)
            {
                goto L_02c4;
            }
        }
        r[2].ud[0] = sx(call.hi(58));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(58))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x28u)));
        {
            const bool c = r[4].ud[0] != r[5].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(59))));
            if (c)
            {
                goto L_02c4;
            }
        }
    L_02bc:
        r[25].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_02c0:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(60))));
    L_02c4:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[3].sd[0] < 3ll ? 1u : 0u;
            if (c)
            {
                goto L_0304;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_02e8;
            }
        }
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[3].ud[0] = sx(call.hi(67));
            if (c)
            {
                goto L_02fc;
            }
        }
        r[2].ud[0] = sx(call.hi(71));
        goto L_0310;
    L_02e8:
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                r[24].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(61))));
                goto L_0308;
            }
        }
        r[3].ud[0] = sx(call.hi(62));
        goto L_030c;
    L_02fc:
        r[24].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + call.lo(63))));
        goto L_0308;
    L_0304:
        r[24].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(64))));
    L_0308:
        r[3].ud[0] = sx(call.hi(65));
    L_030c:
        r[2].ud[0] = sx(call.hi(66));
    L_0310:
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(67))));
        r[4].ud[0] = sx(call.hi(72));
        r[5].ud[0] = sx(call.hi(69));
        r[12].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(68))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(69))));
        r[6].ud[0] = sx(call.hi(73));
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(70))));
        r[7].ud[0] = sx(call.hi(74));
        r[11].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(71))));
        r[9].ud[0] = sx(call.hi(75));
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(72))));
        r[5].ud[0] = sx(call.hi(79));
        r[14].ud[0] = ld<uint64_t>(call, (r[6].uw[0] + call.lo(73)));
        r[4].ud[0] = sx(call.hi(77));
        r[15].ud[0] = ld<uint64_t>(call, (r[7].uw[0] + call.lo(74)));
        r[16].ud[0] = sx(r[9].uw[0] + call.lo(75));
        st<uint32_t>(call, (r[24].uw[0] + 0x2cu), r[12].uw[0]);
        r[17].ud[0] = sx(call.hi(76));
        st<uint32_t>(call, (r[24].uw[0] + 0x30u), r[13].uw[0]);
        r[18].ud[0] = sx(r[17].uw[0] + call.lo(76));
        st<uint32_t>(call, (r[24].uw[0] + 0x34u), r[11].uw[0]);
        r[2].ud[0] = r[25].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[24].uw[0] + 0x38u), r[10].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x3cu), r[8].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x40u), r[3].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x28u), r[0].uw[0]);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(77))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[9].uw[0] + call.lo(78))));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(79))));
        st<uint32_t>(call, (r[24].uw[0] + 0x44u), r[3].uw[0]);
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        st<uint32_t>(call, (r[24].uw[0] + 0x48u), r[4].uw[0]);
        st<uint64_t>(call, (r[24].uw[0] + 0x18u), r[14].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x4cu), r[3].uw[0]);
        st<uint64_t>(call, (r[24].uw[0] + 0x20u), r[15].ud[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(80))));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        st<uint32_t>(call, (r[24].uw[0] + 0x50u), r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[24].uw[0] + 0x54u), r[3].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x8u)));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        st<uint32_t>(call, (r[24].uw[0] + 0x60u), r[6].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x58u), r[4].uw[0]);
        st<uint32_t>(call, (r[24].uw[0] + 0x5cu), r[7].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(_updateRefImage, 0xb8, 0xbc, 0xd4, 0x104, 0x108, 0x13c, 0x158, 0x184, 0x190, 0x1c4, 0x214, 0x21c,
                   0x26c, 0x298, 0x2bc, 0x2c0, 0x2c4, 0x2e8, 0x2fc, 0x304, 0x308, 0x30c, 0x310);

    // int _isOutSizeOK(sceMpeg *mp, int size): whether the output buffer can hold the picture; reports an error naming
    // the size it needs. It calls sprintf, _Error.
    // From TMB 0x20e4b8 _isOutSizeOK.
    SHARED_ROUTINE(_isOutSizeOK, SHARED_SIG(0xebf209c5d7aafa87ull, 0x9c), calls, v0, "ggcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x60: goto L_0060;
        case 0x80: goto L_0080;
        case 0x88: goto L_0088;
        case 0x8c: goto L_008c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffee0u);
        r[3].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x110u), r[31].ud[0]);
        r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x100u), r[16].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x40u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xe0u)));
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0xcu)));
                goto L_004c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xdcu)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x4u)));
        r[2].ud[0] = r[2].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0060;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x8u)));
        r[2].ud[0] = r[4].sd[0] < r[2].sd[0] ? 1u : 0u;
        r[16].ud[0] = r[2].ud[0] ^ 0x1ull;
        goto L_0060;
    L_004c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x10u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xe4u)));
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[4].uw[0]);
        r[2].ud[0] = r[2].sd[0] < r[3].sd[0] ? 1u : 0u;
        r[16].ud[0] = r[2].ud[0] ^ 0x1ull;
    L_0060:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_008c;
            }
        }
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x8u)));
        r[5].ud[0] = sx(call.hi(1));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x4u)));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(1));
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0x80)))
            return;
    L_0080:
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x88))) // _Error
            return;
    L_0088:
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
    L_008c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x110u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x100u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x120u);
            return;
        }
    }
    SHARED_RESUMES(_isOutSizeOK, 0x4c, 0x60, 0x80, 0x88, 0x8c);

    // void _cpr8(...): copies the decoded picture out as 8-bit RAW (luma and chroma planes). A leaf (no calls).
    // From TMB 0x20e558 _cpr8.
    SHARED_ROUTINE(_cpr8, SHARED_SIG(0xac451c7650af8446ull, 0x1ec), calls, none, "gggggggggggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x54: goto L_0054;
        case 0x70: goto L_0070;
        case 0x74: goto L_0074;
        case 0x7c: goto L_007c;
        case 0xa0: goto L_00a0;
        case 0xb0: goto L_00b0;
        case 0xc0: goto L_00c0;
        case 0x108: goto L_0108;
        case 0x168: goto L_0168;
        case 0x190: goto L_0190;
        case 0x1c4: goto L_01c4;
        case 0x1cc: goto L_01cc;
        case 0x1e4: goto L_01e4;
        default: break;
        }
        r[3].ud[0] = sx(call.hi(0));
        r[12].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        r[2].ud[0] = sx(call.hi(1));
        r[3].ud[0] = sx(call.hi(2));
        r[5].ud[0] = sx(ld<uint32_t>(call, r[12].uw[0]));
        r[24].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(2))));
        r[9].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + 0xd8u)));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[6].ud[0] == r[4].ud[0];
            r[15].ud[0] = r[3].ud[0] & r[2].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + 0xe0u)));
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            r[3].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_007c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + 0x10u)));
        goto L_0054;
    L_004c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + 0xe0u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + 0x10u)));
    L_0054:
        r[4].ud[0] = sx(r[0].uw[0] + 0x180u);
        r[11].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[4].uw[0]);
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[10].ud[0] = sx(static_cast<uint32_t>(r[11].sw[0] >> 4));
            if (c)
            {
                goto L_0070;
            }
        }
        r[2].ud[0] = sx(static_cast<uint32_t>(r[3].sw[0] >> 4));
        r[14].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[4].uw[0]);
        goto L_0074;
    L_0070:
        r[14].ud[0] = r[11].ud[0] + r[0].ud[0];
    L_0074:
        r[25].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_00a0;
    L_007c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + 0x10u)));
        r[5].ud[0] = sx(r[0].uw[0] + 0x180u);
        r[4].ud[0] = sx(static_cast<uint32_t>(r[4].sw[0] >> 4));
        r[3].ud[0] = sx(r[0].uw[0] + 0xc0u);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[14].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[4].uw[0], r[3].uw[0]);
        r[11].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[2].uw[0], r[5].uw[0]);
        r[25].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[10].ud[0] = sx(static_cast<uint32_t>(r[11].sw[0] >> 4));
    L_00a0:
        {
            const bool c = r[25].ud[0] == r[0].ud[0];
            r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01e4;
            }
        }
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + 0xcu)));
    L_00b0:
        r[8].ud[0] = r[15].ud[0] + r[0].ud[0];
        {
            const bool c = r[7].sd[0] <= 0;
            r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01c4;
            }
        }
        r[13].ud[0] = sx(r[5].uw[0] + 0x1u);
    L_00c0:
        r[2].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(call.hi(4));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(4));
        st<uint32_t>(call, r[2].uw[0], r[0].uw[0]);
        r[3].ud[0] = sx(call.hi(5));
        st<uint32_t>(call, r[4].uw[0], r[9].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[4].ud[0] = sx(call.hi(6));
        st<uint32_t>(call, r[3].uw[0], r[10].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[2].ud[0] = sx(r[0].uw[0] + 0x101u);
        r[3].ud[0] = sx(call.hi(7));
        r[5].ud[0] = sx(r[9].uw[0] + r[11].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
        r[9].ud[0] = sx(r[8].uw[0] + r[14].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(7));
    L_0108:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x100ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x108)))
                    return;
                goto L_0108;
            }
        }
        r[2].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(call.hi(9));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(8));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(9));
        st<uint32_t>(call, r[2].uw[0], r[0].uw[0]);
        r[3].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, r[4].uw[0], r[8].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(10));
        r[4].ud[0] = sx(call.hi(11));
        st<uint32_t>(call, r[3].uw[0], r[10].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(11));
        r[2].ud[0] = sx(r[0].uw[0] + 0x100u);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(call.hi(12));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(12));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[12].uw[0] + 0xcu)));
    L_0168:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x100ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x168)))
                    return;
                goto L_0168;
            }
        }
        r[3].ud[0] = sx(call.hi(13));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(13));
    L_0190:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x190)))
                    return;
                goto L_0190;
            }
        }
        r[8].ud[0] = r[9].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[6].sd[0] < r[7].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[9].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xc0)))
                    return;
                goto L_00c0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + 0xe4u)));
        goto L_01cc;
    L_01c4:
        r[13].ud[0] = sx(r[5].uw[0] + 0x1u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[24].uw[0] + 0xe4u)));
    L_01cc:
        r[3].ud[0] = sx(r[0].uw[0] + 0xc0u);
        r[5].ud[0] = r[13].ud[0] + r[0].ud[0];
        r[6].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[3].uw[0]);
        r[4].ud[0] = r[5].sd[0] < r[25].sd[0] ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            r[15].ud[0] = sx(r[6].uw[0] + r[15].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb0)))
                    return;
                goto L_00b0;
            }
        }
    L_01e4:
        {
            return;
        }
    }
    SHARED_RESUMES(_cpr8, 0x4c, 0x54, 0x70, 0x74, 0x7c, 0xa0, 0xb0, 0xc0, 0x108, 0x168, 0x190, 0x1c4, 0x1cc, 0x1e4);

    // int _getPtsDtsFlags(sceMpeg *mp, _sceMpegCtx *ctx): the presentation and decoding time stamps of the picture
    // (from the stream's, or extrapolated by the frame rate). It calls __muldi3.
    // From TMB 0x20e780 _getPtsDtsFlags.
    SHARED_ROUTINE(_getPtsDtsFlags, SHARED_SIG(0xa7d23df77af9d938ull, 0x194), calls, v0, "gcccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x88: goto L_0088;
        case 0x98: goto L_0098;
        case 0xac: goto L_00ac;
        case 0xd0: goto L_00d0;
        case 0xe0: goto L_00e0;
        case 0xe8: goto L_00e8;
        case 0x118: goto L_0118;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff50u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[21].ud[0]);
        r[30].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[23].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        st<uint32_t>(call, r[29].uw[0], r[7].uw[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x40u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x70u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00e0;
            }
        }
        r[2].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0x18u));
        {
            const bool c = r[2].sd[0] >= 0;
            if (c)
            {
                st<uint64_t>(call, r[21].uw[0], r[2].ud[0]);
                goto L_00e8;
            }
        }
        r[23].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x80u)));
        {
            const bool c = r[23].sd[0] < 0;
            if (c)
            {
                st<uint64_t>(call, r[21].uw[0], r[2].ud[0]);
                goto L_00e8;
            }
        }
        r[16].ud[0] = ld<uint64_t>(call, (r[19].uw[0] + 0x88u));
        r[5].ud[0] = ld<uint64_t>(call, (r[19].uw[0] + 0x78u));
        r[16].ud[0] = r[16].ud[0] << 32;
        r[16].ud[0] = static_cast<uint64_t>(r[16].sd[0] >> 32);
        r[18].ud[0] = r[16].ud[0] & 0x1ull;
        r[5].ud[0] = r[5].ud[0] & 0x1ull;
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x88))) // __muldi3
            return;
    L_0088:
        r[22].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x90u)));
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[22].ud[0] & 0x1ull;
        if (call.callGuest(8, call.callee(2), call.at(0x98))) // __muldi3
            return;
    L_0098:
        r[4].ud[0] = ld<uint64_t>(call, (r[19].uw[0] + 0x78u));
        r[17].ud[0] = r[2].ud[0] << 32;
        r[17].ud[0] = static_cast<uint64_t>(r[17].sd[0] >> 32);
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0xac))) // __muldi3
            return;
    L_00ac:
        r[2].ud[0] = r[2].ud[0] << 31;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[17].uw[0]);
        r[2].ud[0] = sx(r[23].uw[0] + r[2].uw[0]);
        st<uint64_t>(call, r[21].uw[0], r[2].ud[0]);
        r[5].ud[0] = ld<uint64_t>(call, (r[19].uw[0] + 0x78u));
        r[5].ud[0] = r[5].ud[0] & 0x1ull;
        if (call.callGuest(8, call.callee(4), call.at(0xd0))) // __muldi3
            return;
    L_00d0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[22].uw[0] + 0x1u);
            if (c)
            {
                goto L_00e8;
            }
        }
        st<uint32_t>(call, (r[19].uw[0] + 0x90u), r[2].uw[0]);
        goto L_00e8;
    L_00e0:
        r[2].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0x18u));
        st<uint64_t>(call, r[21].uw[0], r[2].ud[0]);
    L_00e8:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0xf8u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x40u)));
                goto L_0118;
            }
        }
        r[2].ud[0] = ld<uint64_t>(call, (r[19].uw[0] + 0xf0u));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x40u)));
                goto L_0118;
            }
        }
        st<uint64_t>(call, r[21].uw[0], r[2].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[19].uw[0] + 0xf8u), r[0].uw[0]);
        st<uint64_t>(call, (r[19].uw[0] + 0xf0u), r[2].ud[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x40u)));
    L_0118:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x3cu)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x34u)));
        r[5].ud[0] = r[5].ud[0] << 5;
        r[4].ud[0] = r[4].ud[0] << 6;
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x30u)));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x2cu)));
        r[5].ud[0] = r[5].ud[0] | r[4].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x38u)));
        r[2].ud[0] = r[2].ud[0] << 8;
        r[4].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0x20u));
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        r[6].ud[0] = r[6].ud[0] << 3;
        r[3].ud[0] = r[3].ud[0] << 7;
        st<uint64_t>(call, r[30].uw[0], r[4].ud[0]);
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0xa0u));
        r[2].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x90u));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        st<uint64_t>(call, r[3].uw[0], r[2].ud[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xb0u);
            return;
        }
    }
    SHARED_RESUMES(_getPtsDtsFlags, 0x88, 0x98, 0xac, 0xd0, 0xe0, 0xe8, 0x118);

    // int _dispRefImage(sceMpeg *mp, _sceMpegCtx *ctx): converts a frame for output: CSC into the caller's buffer, or
    // RAW8, with its time stamps. It calls _getPtsDtsFlags, _isOutSizeOK, _csc_storeRefImage, _cpr8, _markOutput.
    // From TMB 0x20e918 _dispRefImage.
    SHARED_ROUTINE(_dispRefImage, SHARED_SIG(0xfc6233de6d200426ull, 0x118), calls, v0, "gcggccct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0xb0: goto L_00b0;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        case 0xe8: goto L_00e8;
        case 0xec: goto L_00ec;
        case 0x100: goto L_0100;
        case 0x104: goto L_0104;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[16].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(0))));
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[7].ud[0] = sx(r[6].uw[0] + 0x20u);
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x40u)));
        r[5].ud[0] = sx(r[6].uw[0] + 0x10u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(1), call.at(0x34))) // _getPtsDtsFlags
            return;
    L_0034:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(2))));
        r[5].ud[0] = sx(call.hi(3));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(3));
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = ld<uint64_t>(call, (r[6].uw[0] + 0x20u));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x10u)));
        r[2].ud[0] = r[2].ud[0] << 27;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        st<uint32_t>(call, (r[17].uw[0] + 0x80u), r[3].uw[0]);
        r[2].ud[0] = r[2].ud[0] & 0xfull;
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x5cu)));
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[5].ud[0] = ld<uint32_t>(call, r[2].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0xccu), r[3].uw[0]);
        st<uint64_t>(call, (r[17].uw[0] + 0x88u), r[5].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x60u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xd0u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x44u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xb4u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x48u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xb8u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4cu)));
        st<uint32_t>(call, (r[17].uw[0] + 0xbcu), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x50u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xc0u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x54u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xc4u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x58u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xc8u), r[2].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0xb0))) // _isOutSizeOK
            return;
    L_00b0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0100;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x28u)));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
            if (c)
            {
                goto L_0104;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xb0u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_00e0;
            }
        }
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0xd8))) // _csc_storeRefImage
            return;
    L_00d8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        goto L_00ec;
    L_00e0:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xe8))) // _cpr8
            return;
    L_00e8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
    L_00ec:
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
        call.tailCallRef(7);
        return; // _markOutput
    L_0100:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
    L_0104:
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_dispRefImage, 0x34, 0xb0, 0xd8, 0xe0, 0xe8, 0xec, 0x100, 0x104);

    // int _dispRefImageField(sceMpeg *mp, _sceMpegCtx *ctx): the same for a field picture (two fields interleaved). It
    // calls _getPtsDtsFlags, _isOutSizeOK, _csc_storeRefImage, _cpr8, _markOutput.
    // From TMB 0x20ea30 _dispRefImageField.
    SHARED_ROUTINE(_dispRefImageField, SHARED_SIG(0xd91f2ca32727bd53ull, 0x1c0), calls, v0, "gggcgcgccct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x84: goto L_0084;
        case 0xa8: goto L_00a8;
        case 0x10c: goto L_010c;
        case 0x14c: goto L_014c;
        case 0x154: goto L_0154;
        case 0x15c: goto L_015c;
        case 0x160: goto L_0160;
        case 0x194: goto L_0194;
        case 0x198: goto L_0198;
        case 0x19c: goto L_019c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff70u);
        r[2].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[21].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[23].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        r[23].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[31].ud[0]);
        r[22].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(0))));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            r[17].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x40u)));
            if (c)
            {
                goto L_0060;
            }
        }
        r[19].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[20].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[23].ud[0] = sx(r[0].uw[0] + 0x40u);
        goto L_0068;
    L_0060:
        r[19].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[20].ud[0] = r[18].ud[0] + r[0].ud[0];
    L_0068:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(2))));
        r[4].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[6].uw[0] + 0x20u);
        r[5].ud[0] = sx(r[6].uw[0] + 0x10u);
        r[6].ud[0] = sx(r[6].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(3), call.at(0x84))) // _getPtsDtsFlags
            return;
    L_0084:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(4))));
        r[4].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x10u)));
        r[7].ud[0] = sx(r[6].uw[0] + 0x38u);
        r[5].ud[0] = sx(r[6].uw[0] + 0x28u);
        st<uint64_t>(call, (r[17].uw[0] + 0x88u), r[16].ud[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x80u), r[2].uw[0]);
        r[6].ud[0] = sx(r[6].uw[0] + 0x30u);
        if (call.callGuest(8, call.callee(5), call.at(0xa8))) // _getPtsDtsFlags
            return;
    L_00a8:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(6))));
        r[7].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + 0x28u)));
        st<uint64_t>(call, (r[17].uw[0] + 0x88u), r[16].ud[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x80u), r[3].uw[0]);
        r[2].ud[0] = ld<uint64_t>(call, (r[6].uw[0] + 0x20u));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x5cu)));
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        r[3].ud[0] = ld<uint64_t>(call, (r[6].uw[0] + 0x38u));
        st<uint32_t>(call, (r[17].uw[0] + 0xccu), r[5].uw[0]);
        st<uint64_t>(call, (r[6].uw[0] + 0x20u), r[2].ud[0]);
        r[3].ud[0] = r[3].ud[0] | r[7].ud[0];
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x60u)));
        st<uint64_t>(call, (r[6].uw[0] + 0x38u), r[3].ud[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0xd0u), r[5].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x44u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xb4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x48u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xb8u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x50u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xc0u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x54u)));
        st<uint32_t>(call, (r[17].uw[0] + 0xc4u), r[3].uw[0]);
        if (call.callGuest(8, call.callee(7), call.at(0x10c))) // _isOutSizeOK
            return;
    L_010c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0194;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x28u)));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
            if (c)
            {
                goto L_0198;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + 0x28u)));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
            if (c)
            {
                goto L_019c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x10u)));
        r[2].ud[0] = sx(r[2].uw[0] << 1);
        st<uint32_t>(call, (r[18].uw[0] + 0x10u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xb0u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0154;
            }
        }
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(8), call.at(0x14c))) // _csc_storeRefImage
            return;
    L_014c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x10u)));
        goto L_0160;
    L_0154:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(9), call.at(0x15c))) // _cpr8
            return;
    L_015c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x10u)));
    L_0160:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 1));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        st<uint32_t>(call, (r[18].uw[0] + 0x10u), r[2].uw[0]);
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x90u);
        call.tailCallRef(10);
        return; // _markOutput
    L_0194:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
    L_0198:
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
    L_019c:
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x90u);
            return;
        }
    }
    SHARED_RESUMES(_dispRefImageField, 0x60, 0x68, 0x84, 0xa8, 0x10c, 0x14c, 0x154, 0x15c, 0x160, 0x194, 0x198, 0x19c);

    // int sceMpegGetPictureRAW8(sceMpeg *mp, sceIpuRAW8 *outbuf, int count): decodes the next picture as 8-bit RAW
    // (_getpic, RAW8 mode). It calls _getpic.
    // From TMB 0x208a28 sceMpegGetPictureRAW8.
    SHARED_ROUTINE(sceMpegGetPictureRAW8, SHARED_SIG(0xa9b0d42e8b4ba226ull, 0x44), calls, v0, "ghc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[5].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(call.hi(1));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[5].ud[0] = r[5].ud[0] | r[3].ud[0];
        st<uint32_t>(call, (r[7].uw[0] + 0xe4u), r[6].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0xd8u), r[5].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0xdcu), r[0].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0xb0u), r[0].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0xe0u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(2), call.at(0x38))) // _getpic
            return;
    L_0038:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(sceMpegGetPictureRAW8, 0x38);

    // int sceMpegGetPictureRAW8xy(sceMpeg *mp, sceIpuRAW8 *outbuf, int count, int x, int y): the same at an offset in
    // the output. It calls _getpic.
    // From TMB 0x208a70 sceMpegGetPictureRAW8xy.
    SHARED_ROUTINE(sceMpegGetPictureRAW8xy, SHARED_SIG(0xa20e4b316714f8b3ull, 0x50), calls, v0, "ghc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[8].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[7].uw[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[6].ud[0] = sx(r[6].uw[0] << 4);
        r[5].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[2].ud[0] = sx(call.hi(1));
        r[7].ud[0] = sx(r[7].uw[0] << 4);
        r[5].ud[0] = r[5].ud[0] | r[2].ud[0];
        st<uint32_t>(call, (r[3].uw[0] + 0xe0u), r[7].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0xd8u), r[5].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0xe4u), r[8].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0xdcu), r[6].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0xb0u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(2), call.at(0x44))) // _getpic
            return;
    L_0044:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(sceMpegGetPictureRAW8xy, 0x44);

    // void sceMpegGetDecodeMode(sceMpeg *mp, int *ni, int *np, int *nb): the decode modes of I, P and B pictures. A
    // leaf (no calls).
    // From TMB 0x208ad8 sceMpegGetDecodeMode.
    SHARED_ROUTINE(sceMpegGetDecodeMode, SHARED_SIG(0xcb6f6c0b1b2cce9full, 0x20), calls, none, "")
    {
        auto &r = call.ctx->r;
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x94u)));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x98u)));
        st<uint32_t>(call, r[6].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x9cu)));
        {
            st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
            return;
        }
    }

    // int sceMpegIsRefBuffEmpty(sceMpeg *mp): whether no reference picture is waiting to be output. A leaf (no calls).
    // From TMB 0x208b08 sceMpegIsRefBuffEmpty.
    SHARED_ROUTINE(sceMpegIsRefBuffEmpty, SHARED_SIG(0x645b763b6a01eeeeull, 0x10), calls, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            r[2].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
            return;
        }
    }

    // int sceMpegClearRefBuff(sceMpeg *mp): forgets the reference pictures (after a seek). A leaf (no calls).
    // From TMB 0x208b58 sceMpegClearRefBuff.
    SHARED_ROUTINE(sceMpegClearRefBuff, SHARED_SIG(0xe88a62cd321849abull, 0x68), calls, v0, "gggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x50: goto L_0050;
        case 0x60: goto L_0060;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0010;
            }
        }
    L_0010:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(1))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0020;
            }
        }
    L_0020:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0030;
            }
        }
    L_0030:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(3))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0040;
            }
        }
    L_0040:
        r[2].ud[0] = sx(call.hi(4));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(4))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0050;
            }
        }
    L_0050:
        r[2].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(5))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x28u), r[0].uw[0]);
                goto L_0060;
            }
        }
    L_0060:
        {
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            return;
        }
    }
    SHARED_RESUMES(sceMpegClearRefBuff, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60);

    // int _dispatchMpegCallback(sceMpeg *mp, sceMpegCbType type, ...): calls the callback registered for an event, if
    // any, with its data. It calls a function pointer.
    // From TMB 0x208be8 _dispatchMpegCallback.
    SHARED_ROUTINE(_dispatchMpegCallback, SHARED_SIG(0xb62c07dfe8173e6bull, 0x50), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x40: goto L_0040;
        case 0x44: goto L_0044;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[7].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
            if (c)
            {
                goto L_0040;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
            if (c)
            {
                goto L_0044;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] << 3);
        r[3].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
            if (c)
            {
                goto L_0044;
            }
        }
        {
            const uint32_t target = r[3].uw[0];
            r[6].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x10u)));
            if (call.callGuest(8, target, call.at(0x3c)))
                return;
        }
    L_003c:
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0040:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
    L_0044:
        r[2].ud[0] = r[7].ud[0] + r[0].ud[0];
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(_dispatchMpegCallback, 0x3c, 0x40, 0x44);

    // int _dispatchMpegCbNodata(sceMpeg *mp): the no-data callback (the IPU needs more input). It calls
    // _dispatchMpegCallback.
    // From TMB 0x208c38 _dispatchMpegCbNodata.
    SHARED_ROUTINE(_dispatchMpegCbNodata, SHARED_SIG(0x982e9db734158ac1ull, 0x24), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x18))) // _dispatchMpegCallback
            return;
    L_0018:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(_dispatchMpegCbNodata, 0x18);

    // void sceMpegSetDefaultPtsGap(sceMpeg *mp, int top, int bottom): sets the default time stamp gaps between fields.
    // A leaf (no calls).
    // From TMB 0x208c60 sceMpegSetDefaultPtsGap.
    SHARED_ROUTINE(sceMpegSetDefaultPtsGap, SHARED_SIG(0xe909a14e5f846526ull, 0x14), calls, none, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[2].uw[0] + 0x78u), r[5].ud[0]);
        {
            st<uint32_t>(call, (r[2].uw[0] + 0x70u), r[3].uw[0]);
            return;
        }
    }

    // void sceMpegResetDefaultPtsGap(sceMpeg *mp): resets them. A leaf (no calls).
    // From TMB 0x208c78 sceMpegResetDefaultPtsGap.
    SHARED_ROUTINE(sceMpegResetDefaultPtsGap, SHARED_SIG(0xce5c7d48c95ee026ull, 0x10), calls, none, "")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        st<uint64_t>(call, (r[2].uw[0] + 0x78u), r[0].ud[0]);
        {
            st<uint32_t>(call, (r[2].uw[0] + 0x70u), r[0].uw[0]);
            return;
        }
    }

    // void sceSetPtm(sceMpeg *mp, int ptm): sets the picture time mode. A leaf (no calls).
    // From TMB 0x208cf0 sceSetPtm.
    SHARED_ROUTINE(sceSetPtm, SHARED_SIG(0xcda2340153dd5453ull, 0x14), calls, none, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[3].uw[0] + 0xf8u), r[2].uw[0]);
        {
            st<uint64_t>(call, (r[3].uw[0] + 0xf0u), r[5].ud[0]);
            return;
        }
    }

    // void *_alalcAlloc(_alalc *a, int size, int align): an aligned allocation from the decoder's work area; reports
    // an error when it is too small. It calls _Error.
    // From TMB 0x208d40 _alalcAlloc.
    SHARED_ROUTINE(_alalcAlloc, SHARED_SIG(0x10219b2c73b0bed4ull, 0x68), calls, v0, "cg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x5c: goto L_005c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[7].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            if (c)
            {
                call.ctx->pc = call.at(0x10);
                call.breakpoint(0x7);
                goto L_0014;
            }
        }
    L_0014:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        bozo::divu(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[6].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        r[2].ud[0] = call.ctx->lo;
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[6].uw[0]);
        r[4].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[3].ud[0] = r[3].ud[0] < r[4].ud[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(call.hi(1));
                goto L_0050;
            }
        }
        st<uint32_t>(call, (r[7].uw[0] + 0x8u), r[4].uw[0]);
        goto L_005c;
    L_0050:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x58))) // _Error
            return;
    L_0058:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_005c:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(_alalcAlloc, 0x14, 0x50, 0x58, 0x5c);

    // int _getpic(sceMpeg *mp, void *outbuf, int count, ...): the decoding loop: headers, then decode or skip each
    // picture until one is output. It calls _Error1, _nextHeader, _sceMpegFlush, _decodeOrSkip.
    // From TMB 0x208dc0 _getpic.
    SHARED_ROUTINE(_getpic, SHARED_SIG(0x0346d11eab12d357ull, 0x170), calls, v0, "cggcggccccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0x70: goto L_0070;
        case 0x78: goto L_0078;
        case 0x90: goto L_0090;
        case 0x94: goto L_0094;
        case 0xb4: goto L_00b4;
        case 0xbc: goto L_00bc;
        case 0xc8: goto L_00c8;
        case 0xe4: goto L_00e4;
        case 0xf8: goto L_00f8;
        case 0x108: goto L_0108;
        case 0x11c: goto L_011c;
        case 0x12c: goto L_012c;
        case 0x13c: goto L_013c;
        case 0x14c: goto L_014c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x40u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xd8u)));
        r[2].ud[0] = r[5].ud[0] & 0x3full;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[16].uw[0], r[0].uw[0]);
            if (c)
            {
                goto L_0054;
            }
        }
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x4c))) // _Error1
            return;
    L_004c:
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        goto L_014c;
    L_0054:
        r[21].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[21].uw[0] + call.lo(2)), r[0].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
    L_0060:
        {
            const bool c = r[19].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[20].ud[0] < 0x5ull ? 1u : 0u;
            if (c)
            {
                goto L_0094;
            }
        }
        r[17].ud[0] = sx(call.hi(4));
    L_0070:
        if (call.callGuest(8, call.callee(3), call.at(0x78))) // _nextHeader
            return;
    L_0078:
        r[20].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[20].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + call.lo(4))));
            if (c)
            {
                goto L_0090;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xd4u)));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
    L_0090:
        r[2].ud[0] = r[20].ud[0] < 0x5ull ? 1u : 0u;
    L_0094:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_013c;
            }
        }
        r[3].ud[0] = sx(r[20].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(5));
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const uint32_t target = r[4].uw[0];
            switch (target - call.entry()) /* a jump table */
            {
            case 0xb4: goto L_00b4;
            case 0xc8: goto L_00c8;
            case 0xf8: goto L_00f8;
            case 0x11c: goto L_011c;
            default: break;
            }
            call.jumpGuest(target);
            return;
        }
    L_00b4:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xbc))) // _sceMpegFlush
            return;
    L_00bc:
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
        goto L_013c;
    L_00c8:
        st<uint32_t>(call, (r[16].uw[0] + 0xa8u), r[0].uw[0]);
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[16].uw[0] + 0xa4u), r[0].uw[0]);
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[16].uw[0] + 0xa0u), r[0].uw[0]);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x94u)));
        if (call.callGuest(8, call.callee(7), call.at(0xe4))) // _decodeOrSkip
            return;
    L_00e4:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xa0u)));
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0xa0u), r[3].uw[0]);
        goto L_013c;
    L_00f8:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xa4u)));
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x98u)));
        if (call.callGuest(8, call.callee(8), call.at(0x108))) // _decodeOrSkip
            return;
    L_0108:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xa4u)));
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0xa4u), r[3].uw[0]);
        goto L_013c;
    L_011c:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xa8u)));
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x9cu)));
        if (call.callGuest(8, call.callee(9), call.at(0x12c))) // _decodeOrSkip
            return;
    L_012c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xa8u)));
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0xa8u), r[3].uw[0]);
    L_013c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[21].uw[0] + call.lo(10))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x60)))
                    return;
                goto L_0060;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_014c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(_getpic, 0x4c, 0x54, 0x60, 0x70, 0x78, 0x90, 0x94, 0xb4, 0xbc, 0xc8, 0xe4, 0xf8, 0x108, 0x11c, 0x12c,
                   0x13c, 0x14c);

    // int _decodeOrSkipFrame(sceMpeg *mp, _sceMpegCtx *ctx): decodes a frame picture or skips it as the decode mode
    // says, then outputs the picture due. It calls _updateRefImage, _decPicture, _dispatchMpegCbNodata, _outputFrame.
    // From TMB 0x208f30 _decodeOrSkipFrame.
    SHARED_ROUTINE(_decodeOrSkipFrame, SHARED_SIG(0x1178d39a7241ac2dull, 0x124), calls, v0, "ccghchcgcggggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x70: goto L_0070;
        case 0x78: goto L_0078;
        case 0x7c: goto L_007c;
        case 0x84: goto L_0084;
        case 0x8c: goto L_008c;
        case 0x9c: goto L_009c;
        case 0xa8: goto L_00a8;
        case 0xd4: goto L_00d4;
        case 0xd8: goto L_00d8;
        case 0x100: goto L_0100;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[20].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        {
            const bool c = r[6].ud[0] == r[2].ud[0];
            r[16].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x40u)));
            if (c)
            {
                goto L_003c;
            }
        }
        r[2].ud[0] = r[5].sd[0] < r[6].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0084;
            }
        }
    L_003c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0050;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
    L_0050:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x58))) // _updateRefImage
            return;
    L_0058:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0078;
            }
        }
        r[19].ud[0] = sx(call.hi(2));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(2))));
        if (call.callGuest(8, call.callee(1), call.at(0x70))) // _decPicture
            return;
    L_0070:
        r[3].ud[0] = r[0].ud[0] < r[2].ud[0] ? 1u : 0u;
        goto L_007c;
    L_0078:
        r[19].ud[0] = sx(call.hi(3));
    L_007c:
        r[18].ud[0] = r[3].ud[0] + r[0].ud[0];
        goto L_009c;
    L_0084:
        r[20].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(4), call.at(0x8c))) // _updateRefImage
            return;
    L_008c:
        r[19].ud[0] = sx(call.hi(5));
        r[18].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x9c))) // _dispatchMpegCbNodata
            return;
    L_009c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(7))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        if (call.callGuest(8, call.callee(8), call.at(0xa8))) // _outputFrame
            return;
    L_00a8:
        r[2].ud[0] = sx(call.hi(9));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(9))));
        {
            const bool c = r[3].ud[0] == r[4].ud[0];
            r[3].ud[0] = sx(call.hi(14));
            if (c)
            {
                goto L_00d4;
            }
        }
        {
            const bool c = r[20].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(10))));
            if (c)
            {
                goto L_00d8;
            }
        }
        r[3].ud[0] = sx(call.hi(11));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(11))));
        r[2].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
        st<uint32_t>(call, (r[3].uw[0] + call.lo(12)), r[2].uw[0]);
    L_00d4:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(13))));
    L_00d8:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xacu)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(14))));
        r[2].ud[0] = sx(r[4].uw[0] - r[2].uw[0]);
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[17].uw[0] + 0x8u), r[2].uw[0]);
            if (c)
            {
                goto L_0100;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[3].ud[0] = sx(r[4].uw[0] + 0x1u);
        st<uint32_t>(call, (r[19].uw[0] + call.lo(15)), r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[2].uw[0]);
    L_0100:
        r[2].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(_decodeOrSkipFrame, 0x3c, 0x50, 0x58, 0x70, 0x78, 0x7c, 0x84, 0x8c, 0x9c, 0xa8, 0xd4, 0xd8, 0x100);

    // int _decodeOrSkip(sceMpeg *mp, _sceMpegCtx *ctx): a frame picture or a field pair. It calls _decodeOrSkipField,
    // _decodeOrSkipFrame.
    // From TMB 0x209058 _decodeOrSkip.
    SHARED_ROUTINE(_decodeOrSkip, SHARED_SIG(0x5fe5a5d349e678f4ull, 0x3c), calls, v0, "gcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        case 0x34: goto L_0034;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
            if (c)
            {
                goto L_0028;
            }
        }
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // _decodeOrSkipField
            return;
    L_0020:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        goto L_0034;
    L_0028:
        if (call.callGuest(8, call.callee(2), call.at(0x30))) // _decodeOrSkipFrame
            return;
    L_0030:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
    L_0034:
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(_decodeOrSkip, 0x20, 0x28, 0x30, 0x34);

    // int _decodeOrSkipField(sceMpeg *mp, _sceMpegCtx *ctx): decodes or skips the two fields of a field picture. It
    // calls _updateRefImage, _decPicture, _nextHeader, _sceMpegFlush, _outputFrame, _dispatchMpegCbNodata.
    // From TMB 0x209098 _decodeOrSkipField.
    SHARED_ROUTINE(_decodeOrSkipField, SHARED_SIG(0x62096978545006ebull, 0x170), calls, v0, "gccgcgcgcgcggcgggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x54: goto L_0054;
        case 0x64: goto L_0064;
        case 0x6c: goto L_006c;
        case 0x8c: goto L_008c;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0xa8: goto L_00a8;
        case 0xb4: goto L_00b4;
        case 0xdc: goto L_00dc;
        case 0x100: goto L_0100;
        case 0x104: goto L_0104;
        case 0x108: goto L_0108;
        case 0x110: goto L_0110;
        case 0x144: goto L_0144;
        case 0x148: goto L_0148;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[21].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x40u)));
        {
            const bool c = r[6].ud[0] == r[2].ud[0];
            st<uint32_t>(call, (r[21].uw[0] + call.lo(0)), r[0].uw[0]);
            if (c)
            {
                goto L_004c;
            }
        }
        r[2].ud[0] = r[5].sd[0] < r[6].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
                goto L_0054;
            }
        }
    L_004c:
        r[19].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
    L_0054:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0064;
            }
        }
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
    L_0064:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x6c))) // _updateRefImage
            return;
    L_006c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[17].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0090;
            }
        }
        {
            const bool c = r[19].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0090;
            }
        }
        r[20].ud[0] = sx(call.hi(3));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(3))));
        if (call.callGuest(8, call.callee(2), call.at(0x8c))) // _decPicture
            return;
    L_008c:
        r[17].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0090:
        st<uint32_t>(call, (r[21].uw[0] + call.lo(5)), r[17].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0x98))) // _nextHeader
            return;
    L_0098:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xd4u)));
                goto L_00b4;
            }
        }
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xa8))) // _sceMpegFlush
            return;
    L_00a8:
        st<uint32_t>(call, r[16].uw[0], r[17].uw[0]);
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0148;
    L_00b4:
        r[3].ud[0] = sx(call.hi(7));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(7))));
        r[4].ud[0] = r[4].ud[0] ^ 0x1ull;
        if (r[4].ud[0] != 0)
            r[2].ud[0] = r[17].ud[0];
        {
            const bool c = r[5].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
            if (c)
            {
                goto L_0148;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[22].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(8), call.at(0xdc))) // _updateRefImage
            return;
    L_00dc:
        r[3].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (r[2].ud[0] != 0)
            r[3].ud[0] = r[17].ud[0];
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(call.hi(9));
            if (c)
            {
                goto L_0104;
            }
        }
        {
            const bool c = r[19].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(9))));
            if (c)
            {
                goto L_0108;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(11))));
        if (call.callGuest(8, call.callee(10), call.at(0x100))) // _decPicture
            return;
    L_0100:
        if (r[2].ud[0] != 0)
            r[22].ud[0] = r[17].ud[0];
    L_0104:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(12))));
    L_0108:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        if (call.callGuest(8, call.callee(13), call.at(0x110))) // _outputFrame
            return;
    L_0110:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(14))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xacu)));
        r[4].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[21].uw[0] + call.lo(15)), r[0].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[20].uw[0] + call.lo(16)), r[4].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[2].uw[0]);
            if (c)
            {
                goto L_0144;
            }
        }
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(17), call.at(0x144))) // _dispatchMpegCbNodata
            return;
    L_0144:
        r[2].ud[0] = r[22].ud[0] + r[0].ud[0];
    L_0148:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x80u);
            return;
        }
    }
    SHARED_RESUMES(_decodeOrSkipField, 0x4c, 0x54, 0x64, 0x6c, 0x8c, 0x90, 0x98, 0xa8, 0xb4, 0xdc, 0x100, 0x104, 0x108,
                   0x110, 0x144, 0x148);

    // int _sceMpegFlush(sceMpeg *mp, _sceMpegCtx *ctx): at the end of the sequence: outputs the last reference
    // picture. It calls _lastFrame.
    // From TMB 0x209208 _sceMpegFlush.
    SHARED_ROUTINE(_sceMpegFlush, SHARED_SIG(0x8cc0e4d5e0b5ebeeull, 0x70), calls, v0, "cgg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x54: goto L_0054;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x40u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0054;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0054;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(1))));
        if (call.callGuest(8, call.callee(0), call.at(0x3c))) // _lastFrame
            return;
    L_003c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(2))));
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xacu)));
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[2].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[0].uw[0]);
    L_0054:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_sceMpegFlush, 0x3c, 0x54);

    // void _doCSC(...): one CSC command to the IPU (macroblocks to RGB) with its output DMA (IPU_FROM). It calls
    // _sendIpuCommand, _dispatchMpegCallback.
    // From TMB 0x20ebf0 _doCSC.
    SHARED_ROUTINE(_doCSC, SHARED_SIG(0xbc8bac99b322284cull, 0xe8), calls, none, "ggggghcgcgg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x74: goto L_0074;
        case 0x8c: goto L_008c;
        case 0x98: goto L_0098;
        case 0xc0: goto L_00c0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        r[3].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[7].ud[0] = sx(r[5].uw[0] << 6);
        r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(0));
    L_0018:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x18)))
                    return;
                goto L_0018;
            }
        }
        r[2].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[2].ud[0] = r[6].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(call.hi(3));
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(3));
        st<uint32_t>(call, r[3].uw[0], r[7].uw[0]);
        r[2].ud[0] = sx(call.hi(4));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[3].ud[0] = sx(r[0].uw[0] + 0x100u);
        r[4].ud[0] = sx(call.hi(5));
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
        r[4].ud[0] = r[5].ud[0] | r[4].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x74))) // _sendIpuCommand
            return;
    L_0074:
        r[2].ud[0] = sx(call.hi(7));
        r[3].ud[0] = sx(r[0].uw[0] + 0x4u);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(7))));
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        if (call.callGuest(8, call.callee(8), call.at(0x8c))) // _dispatchMpegCallback
            return;
    L_008c:
        r[3].ud[0] = sx(call.hi(9));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(9));
    L_0098:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] >> 8);
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x98)))
                    return;
                goto L_0098;
            }
        }
        r[3].ud[0] = sx(call.hi(10));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(10));
    L_00c0:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0xc0)))
                    return;
                goto L_00c0;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(_doCSC, 0x18, 0x74, 0x8c, 0x98, 0xc0);

    // int _ch3dmaCSC(int ch): the DMAC handler for IPU_FROM (channel 3): starts the next chunk of a two-part CSC. A
    // leaf (no calls).
    // From TMB 0x20ecd8 _ch3dmaCSC.
    SHARED_ROUTINE(_ch3dmaCSC, SHARED_SIG(0xd17fa344f726e06aull, 0xb8), calls, v0, "ggggggghggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x4c: goto L_004c;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[3].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[2].ud[0] = sx(call.hi(1));
        st<uint32_t>(call, r[3].uw[0], r[4].uw[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_003c;
            }
        }
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x100ull;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_004c;
            }
        }
    L_003c:
        r[3].ud[0] = sx(call.hi(3));
        st<uint32_t>(call, (r[3].uw[0] + call.lo(3)), r[2].uw[0]);
        {
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            return;
        }
    L_004c:
        r[8].ud[0] = sx(call.hi(4));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(4))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[7].ud[0] = sx(r[8].uw[0] + call.lo(5));
            if (c)
            {
                goto L_009c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(call.hi(6));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[6].ud[0] = sx(r[0].uw[0] + 0x100u);
        st<uint32_t>(call, r[2].uw[0], r[4].uw[0]);
        r[3].ud[0] = sx(call.hi(8));
        r[5].ud[0] = sx(call.hi(7));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(8));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
        r[1].ud[0] = sx(call.hi(9));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(9)), r[4].uw[0]);
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        r[1].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(10)), r[6].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
    L_009c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + call.lo(11))));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[8].uw[0] + call.lo(12)), r[2].uw[0]);
        /* no caches, no pipeline to drain */
    call.ctx->pc = call.at(0xac);
        call.setInterrupts(true);
        {
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            return;
        }
    }
    SHARED_RESUMES(_ch3dmaCSC, 0x3c, 0x4c, 0x9c);

    // void _doCSC2(...): CSC of a picture whose output wraps: two DMA transfers, chained by the channel 3 handler
    // (DI/EI around the DMAC setup). It calls AddDmacHandler, EnableDmac, _dispatchMpegCallback, _Error, DisableDmac,
    // RemoveDmacHandler.
    // From TMB 0x20ed90 _doCSC2.
    SHARED_ROUTINE(_doCSC2, SHARED_SIG(0xd1aeabe713466abcull, 0x1b0), calls, none, "ggggggcgcgggghgcgggcghgcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x70: goto L_0070;
        case 0xa0: goto L_00a0;
        case 0xbc: goto L_00bc;
        case 0x11c: goto L_011c;
        case 0x120: goto L_0120;
        case 0x154: goto L_0154;
        case 0x158: goto L_0158;
        case 0x160: goto L_0160;
        case 0x184: goto L_0184;
        case 0x190: goto L_0190;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[5].uw[0] + 0xfffffc01u);
        r[6].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[16].uw[0] << 10);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[20].ud[0]);
        r[4].ud[0] = sx(r[17].uw[0] + r[4].uw[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        r[4].ud[0] = r[4].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(r[6].uw[0] + call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x3ffu);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[19].ud[0]);
        r[5].ud[0] = r[0].ud[0] | 0xffc0ull;
        st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[2].uw[0]);
        r[20].ud[0] = sx(call.hi(4));
        st<uint32_t>(call, (r[6].uw[0] + call.lo(2)), r[0].uw[0]);
        r[18].ud[0] = sx(r[16].uw[0] << 6);
        st<uint32_t>(call, (r[3].uw[0] + 0x4u), r[4].uw[0]);
        r[6].ud[0] = sx(call.hi(3));
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[5].uw[0]);
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(3));
        st<uint32_t>(call, (r[20].uw[0] + call.lo(4)), r[0].uw[0]);
    L_0070:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
        r[5].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(5));
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xa0)))
            return;
    L_00a0:
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[2].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(7));
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
        if (call.callGuest(8, call.callee(8), call.at(0xbc)))
            return;
    L_00bc:
        r[3].ud[0] = sx(call.hi(9));
        r[4].ud[0] = sx(call.hi(10));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(10));
        r[3].ud[0] = r[17].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(call.hi(11));
        st<uint32_t>(call, r[4].uw[0], r[3].uw[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(11));
        st<uint32_t>(call, r[2].uw[0], r[18].uw[0]);
        r[3].ud[0] = sx(call.hi(12));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(12));
        r[5].ud[0] = sx(r[0].uw[0] + 0x100u);
        r[4].ud[0] = sx(call.hi(14));
        r[2].ud[0] = sx(call.hi(13));
        st<uint32_t>(call, r[3].uw[0], r[5].uw[0]);
        r[2].ud[0] = r[16].ud[0] | r[2].ud[0];
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(14));
        r[3].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(call.hi(16));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(16))));
        if (call.callGuest(8, call.callee(15), call.at(0x11c))) // _dispatchMpegCallback
            return;
    L_011c:
        r[3].ud[0] = sx(call.hi(17));
    L_0120:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(17))));
        r[2].ud[0] = r[2].sd[0] < 2ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x120)))
                    return;
                goto L_0120;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(18))));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(call.hi(22));
            if (c)
            {
                goto L_0158;
            }
        }
        r[4].ud[0] = sx(call.hi(20));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(20));
        if (call.callGuest(8, call.callee(19), call.at(0x154))) // _Error
            return;
    L_0154:
        r[3].ud[0] = sx(call.hi(21));
    L_0158:
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(22));
    L_0160:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x160)))
                    return;
                goto L_0160;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(23), call.at(0x184)))
            return;
    L_0184:
        r[5].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[0].uw[0] + 0x3u);
        if (call.callGuest(8, call.callee(24), call.at(0x190)))
            return;
    L_0190:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x80u);
            return;
        }
    }
    SHARED_RESUMES(_doCSC2, 0x70, 0xa0, 0xbc, 0x11c, 0x120, 0x154, 0x158, 0x160, 0x184, 0x190);

    // void _csc_storeRefImage(sceMpeg *mp, ...): sends a reference picture through the IPU's CSC to the output buffer
    // (one or two transfers). It calls _dispatchMpegCallback, _sendIpuCommand, _doCSC, _doCSC2.
    // From TMB 0x20ef40 _csc_storeRefImage.
    SHARED_ROUTINE(_csc_storeRefImage, SHARED_SIG(0x1b1cf44256581a36ull, 0x154), calls, none, "gcghggcgggggcgcgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x68: goto L_0068;
        case 0x78: goto L_0078;
        case 0x9c: goto L_009c;
        case 0xa8: goto L_00a8;
        case 0x110: goto L_0110;
        case 0x118: goto L_0118;
        case 0x120: goto L_0120;
        case 0x124: goto L_0124;
        case 0x134: goto L_0134;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        r[3].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[20].ud[0]);
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[20].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(0))));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xcu)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x10u)));
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x40u)));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        r[17].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[6].uw[0], r[2].uw[0]);
        if (call.callGuest(8, call.callee(1), call.at(0x48))) // _dispatchMpegCallback
            return;
    L_0048:
        r[3].ud[0] = sx(call.hi(2));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0x4000ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(3));
            if (c)
            {
                goto L_0068;
            }
        }
        r[1].ud[0] = sx(call.hi(4));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(4)), r[2].uw[0]);
    L_0068:
        r[3].ud[0] = sx(call.hi(5));
        r[18].ud[0] = r[17].sd[0] < 1024ll ? 1u : 0u;
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(5));
    L_0078:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x78)))
                    return;
                goto L_0078;
            }
        }
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x9c))) // _sendIpuCommand
            return;
    L_009c:
        r[3].ud[0] = sx(call.hi(7));
        r[6].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(7));
    L_00a8:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0xa8)))
                    return;
                goto L_00a8;
            }
        }
        r[5].ud[0] = sx(r[0].uw[0] + 0x18u);
        r[4].ud[0] = sx(call.hi(8));
        r[5].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[17].uw[0], r[5].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(8));
        r[2].ud[0] = sx(call.hi(9));
        r[4].ud[0] = r[6].ud[0] & r[4].ud[0];
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[3].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, r[2].uw[0], r[4].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(10));
        st<uint32_t>(call, r[3].uw[0], r[5].uw[0]);
        r[2].ud[0] = sx(call.hi(11));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(11));
        r[3].ud[0] = sx(r[0].uw[0] + 0x101u);
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
        {
            const bool c = r[18].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0xd8u)));
            if (c)
            {
                goto L_0118;
            }
        }
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(12), call.at(0x110))) // _doCSC
            return;
    L_0110:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(13))));
        goto L_0124;
    L_0118:
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(14), call.at(0x120))) // _doCSC2
            return;
    L_0120:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(15))));
    L_0124:
        r[2].ud[0] = sx(r[0].uw[0] + 0x3u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(16), call.at(0x134))) // _dispatchMpegCallback
            return;
    L_0134:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x80u);
            return;
        }
    }
    SHARED_RESUMES(_csc_storeRefImage, 0x48, 0x68, 0x78, 0x9c, 0xa8, 0x110, 0x118, 0x120, 0x124, 0x134);
}
