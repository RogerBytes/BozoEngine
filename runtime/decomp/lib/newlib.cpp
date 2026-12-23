// SPDX-License-Identifier: MIT
// newlib as TMB links it: libm's powf (fdlibm's e_powf.c, w_powf.c), rint (s_rint.c), and stdio's _vfprintf_r: shared
// decomp routines (docs/specs/shared-decomp.md, step 3), written from TMB's code (SCUS_971.01): the generated code of
// each function, statement for statement (in TMB's lifter's form), every address of TMB's turned into a reference
// (call.ref, hi, lo, callee, tailCallRef, at). Each routine names the TMB function it was written from and the VP2S
// and DC functions whose signature it matches (docs/shared-decomp-matches.md).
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

    // float __ieee754_powf(float x, float y): x to the power y (fdlibm's e_powf.c). It calls __ieee754_sqrtf, fabsf,
    // scalbnf.
    // From TMB 0x2149d8 __ieee754_powf.
    SHARED_ROUTINE(__ieee754_powf, SHARED_SIG(0x635d79ab9c2893b3ull, 0x88c), calls, f0, "ghhgghhhhhhcchhhhhggghhhghggggghgghghghhgggggghggggghhghggghghhhghghgggggggggghhc")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        switch (call.fromOffset())
        {
        case 0x60: goto L_0060;
        case 0x84: goto L_0084;
        case 0xa8: goto L_00a8;
        case 0xdc: goto L_00dc;
        case 0xe0: goto L_00e0;
        case 0xf8: goto L_00f8;
        case 0x114: goto L_0114;
        case 0x128: goto L_0128;
        case 0x154: goto L_0154;
        case 0x164: goto L_0164;
        case 0x17c: goto L_017c;
        case 0x184: goto L_0184;
        case 0x18c: goto L_018c;
        case 0x1ac: goto L_01ac;
        case 0x1c8: goto L_01c8;
        case 0x1fc: goto L_01fc;
        case 0x204: goto L_0204;
        case 0x20c: goto L_020c;
        case 0x234: goto L_0234;
        case 0x258: goto L_0258;
        case 0x260: goto L_0260;
        case 0x278: goto L_0278;
        case 0x284: goto L_0284;
        case 0x320: goto L_0320;
        case 0x348: goto L_0348;
        case 0x374: goto L_0374;
        case 0x398: goto L_0398;
        case 0x590: goto L_0590;
        case 0x5b4: goto L_05b4;
        case 0x618: goto L_0618;
        case 0x658: goto L_0658;
        case 0x690: goto L_0690;
        case 0x6a0: goto L_06a0;
        case 0x6a8: goto L_06a8;
        case 0x6ac: goto L_06ac;
        case 0x728: goto L_0728;
        case 0x84c: goto L_084c;
        case 0x858: goto L_0858;
        case 0x860: goto L_0860;
        case 0x864: goto L_0864;
        case 0x868: goto L_0868;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint32_t>(call, (r[29].uw[0] + 0x68u), f[21]);
        st<uint32_t>(call, (r[29].uw[0] + 0x60u), f[20]);
        f[21] = f[13];
        f[20] = f[12];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[2].ud[0] = sx(f[20]);
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(f[21]);
        r[18].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[17].ud[0] = r[18].ud[0] & r[2].ud[0];
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            r[16].ud[0] = r[19].ud[0] & r[2].ud[0];
            if (c)
            {
                goto L_0060;
            }
        }
        r[1].ud[0] = sx(call.hi(1));
        f[0] = r[1].uw[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0060:
        r[3].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[3].sd[0] < r[16].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                f[0] = bozo::fadd(call.ctx, f[20], f[21]);
                goto L_0864;
            }
        }
        r[2].ud[0] = r[3].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0084;
            }
        }
        f[0] = bozo::fadd(call.ctx, f[20], f[21]);
        goto L_0864;
    L_0084:
        {
            const bool c = r[19].sd[0] >= 0;
            r[20].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00dc;
            }
        }
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[2].ud[0] = r[2].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_00a8;
            }
        }
        r[20].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_00dc;
    L_00a8:
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[2].ud[0] = r[2].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(static_cast<uint32_t>(r[17].sw[0] >> 23));
            if (c)
            {
                goto L_00dc;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x96u);
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        r[5].ud[0] = sx(static_cast<uint32_t>(r[17].sw[0] >> (r[2].uw[0] & 31u)));
        r[2].ud[0] = sx(r[5].uw[0] << (r[2].uw[0] & 31u));
        {
            const bool c = r[2].ud[0] != r[17].ud[0];
            r[2].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_00e0;
            }
        }
        r[3].ud[0] = r[5].ud[0] & 0x1ull;
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[20].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
    L_00dc:
        r[2].ud[0] = sx(call.hi(6));
    L_00e0:
        {
            const bool c = r[17].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(call.hi(7));
            if (c)
            {
                goto L_0128;
            }
        }
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            r[2].ud[0] = r[2].sd[0] < r[16].sd[0] ? 1u : 0u;
            if (c)
            {
                goto L_00f8;
            }
        }
        f[0] = bozo::fsub(call.ctx, f[21], f[21]);
        goto L_0864;
    L_00f8:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0114;
            }
        }
        f[0] = r[0].uw[0];
        {
            const bool c = r[18].sd[0] >= 0;
            if (c)
            {
                f[0] = f[21];
                goto L_0864;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0114:
        f[0] = r[0].uw[0];
        {
            const bool c = r[18].sd[0] < 0;
            if (c)
            {
                f[0] = f[21] ^ 0x80000000u;
                goto L_0864;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0128:
        {
            const bool c = r[17].ud[0] != r[2].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(call.hi(8));
                goto L_0154;
            }
        }
        {
            const bool c = r[18].sd[0] >= 0;
            f[0] = f[20];
            if (c)
            {
                goto L_0864;
            }
        }
        r[1].ud[0] = sx(call.hi(9));
        f[0] = r[1].uw[0];
        f[0] = bozo::fdiv(call.ctx, f[0], f[20]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0154:
        {
            const bool c = r[18].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(call.hi(10));
            if (c)
            {
                goto L_0164;
            }
        }
        f[0] = bozo::fmul(call.ctx, f[20], f[20]);
        goto L_0864;
    L_0164:
        {
            const bool c = r[18].ud[0] != r[2].ud[0];
            if (c)
            {
                goto L_0184;
            }
        }
        {
            const bool c = r[19].sd[0] < 0;
            if (c)
            {
                goto L_0184;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(11), call.at(0x17c))) // __ieee754_sqrtf
            return;
    L_017c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0184:
        f[12] = f[20];
        if (call.callGuest(8, call.callee(12), call.at(0x18c))) // fabsf
            return;
    L_018c:
        r[2].ud[0] = sx(call.hi(13));
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            f[12] = f[0];
            if (c)
            {
                goto L_01ac;
            }
        }
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_01ac;
            }
        }
        r[6].ud[0] = sx(call.hi(14));
        {
            const bool c = r[16].ud[0] != r[6].ud[0];
            r[10].ud[0] = sx(r[19].uw[0] >> 31);
            if (c)
            {
                goto L_020c;
            }
        }
    L_01ac:
        {
            const bool c = r[18].sd[0] >= 0;
            f[13] = f[12];
            if (c)
            {
                goto L_01c8;
            }
        }
        r[1].ud[0] = sx(call.hi(15));
        f[0] = r[1].uw[0];
        f[13] = bozo::fdiv(call.ctx, f[0], f[13]);
    L_01c8:
        {
            const bool c = r[19].sd[0] >= 0;
            f[0] = f[13];
            if (c)
            {
                goto L_0864;
            }
        }
        r[2].ud[0] = sx(call.hi(16));
        r[2].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[2].ud[0] = r[2].ud[0] | r[20].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_01fc;
            }
        }
        f[0] = bozo::fsub(call.ctx, f[13], f[13]);
        f[13] = bozo::fdiv(call.ctx, f[0], f[0]);
        f[0] = f[13];
        goto L_0864;
    L_01fc:
        {
            const bool c = r[20].ud[0] == r[2].ud[0];
            if (c)
            {
                f[13] = f[13] ^ 0x80000000u;
                goto L_0204;
            }
        }
    L_0204:
        f[0] = f[13];
        goto L_0864;
    L_020c:
        r[2].ud[0] = sx(r[10].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] | r[20].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(17));
            if (c)
            {
                goto L_0234;
            }
        }
        f[0] = bozo::fsub(call.ctx, f[20], f[20]);
        f[0] = bozo::fdiv(call.ctx, f[0], f[0]);
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0234:
        r[2].ud[0] = r[2].sd[0] < r[17].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(18));
            if (c)
            {
                goto L_0320;
            }
        }
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(18));
        r[2].ud[0] = r[2].sd[0] < r[16].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(20));
            if (c)
            {
                goto L_0260;
            }
        }
        {
            const bool c = r[18].sd[0] >= 0;
            r[2].ud[0] = sx(call.hi(19));
            if (c)
            {
                goto L_0278;
            }
        }
    L_0258:
        f[0] = ld<uint32_t>(call, (r[2].uw[0] + call.lo(19)));
        goto L_0864;
    L_0260:
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(20));
        r[2].ud[0] = r[2].sd[0] < r[16].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0284;
            }
        }
        {
            const bool c = r[18].sd[0] > 0;
            r[2].ud[0] = sx(call.hi(21));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x258)))
                    return;
                goto L_0258;
            }
        }
    L_0278:
        f[0] = r[0].uw[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_0868;
    L_0284:
        r[1].ud[0] = sx(call.hi(22));
        f[1] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(23));
        f[2] = r[1].uw[0];
        f[12] = bozo::fsub(call.ctx, f[20], f[1]);
        r[1].ud[0] = sx(call.hi(24));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(24));
        f[0] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(25));
        f[3] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(26));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(26));
        f[4] = r[1].uw[0];
        f[2] = bozo::fmul(call.ctx, f[12], f[2]);
        r[1].ud[0] = sx(call.hi(27));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(27));
        f[1] = r[1].uw[0];
        f[6] = bozo::fmul(call.ctx, f[12], f[12]);
        r[1].ud[0] = sx(call.hi(28));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(28));
        f[5] = r[1].uw[0];
        f[4] = bozo::fmul(call.ctx, f[12], f[4]);
        f[0] = bozo::fsub(call.ctx, f[0], f[2]);
        f[15] = bozo::fmul(call.ctx, f[12], f[5]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[3] = bozo::fsub(call.ctx, f[3], f[0]);
        f[9] = bozo::fmul(call.ctx, f[6], f[3]);
        f[1] = bozo::fmul(call.ctx, f[9], f[1]);
        f[14] = bozo::fsub(call.ctx, f[4], f[1]);
        f[0] = bozo::fadd(call.ctx, f[15], f[14]);
        r[3].ud[0] = sx(f[0]);
        r[2].ud[0] = sx(call.hi(29));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(29));
        r[4].ud[0] = r[3].ud[0] & r[2].ud[0];
        f[1] = r[4].uw[0];
        f[0] = bozo::fsub(call.ctx, f[1], f[15]);
        f[1] = bozo::fsub(call.ctx, f[14], f[0]);
        goto L_0590;
    L_0320:
        r[3].ud[0] = sx(call.hi(30));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(30));
        r[2].ud[0] = r[3].sd[0] < r[16].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0348;
            }
        }
        r[1].ud[0] = sx(call.hi(31));
        f[0] = r[1].uw[0];
        r[9].ud[0] = sx(r[0].uw[0] + 0xffffffe8u);
        f[12] = bozo::fmul(call.ctx, f[12], f[0]);
        r[16].ud[0] = sx(f[12]);
    L_0348:
        r[5].ud[0] = r[16].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(call.hi(32));
        r[3].ud[0] = sx(static_cast<uint32_t>(r[16].sw[0] >> 23));
        r[4].ud[0] = sx(r[9].uw[0] + 0xffffff81u);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(32));
        r[9].ud[0] = sx(r[4].uw[0] + r[3].uw[0]);
        r[2].ud[0] = r[2].sd[0] < r[5].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[16].ud[0] = r[5].ud[0] | r[6].ud[0];
            if (c)
            {
                goto L_0374;
            }
        }
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0398;
    L_0374:
        r[2].ud[0] = sx(call.hi(33));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(33));
        r[2].ud[0] = r[2].sd[0] < r[5].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[8].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0398;
            }
        }
        r[2].ud[0] = sx(call.hi(34));
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        r[9].ud[0] = sx(r[9].uw[0] + 0x1u);
    L_0398:
        f[12] = r[16].uw[0];
        r[2].ud[0] = sx(call.hi(35));
        r[7].ud[0] = sx(r[8].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(35));
        r[2].ud[0] = sx(r[7].uw[0] + r[2].uw[0]);
        r[1].ud[0] = sx(call.hi(36));
        f[1] = r[1].uw[0];
        f[2] = ld<uint32_t>(call, r[2].uw[0]);
        f[0] = bozo::fadd(call.ctx, f[12], f[2]);
        f[15] = bozo::fsub(call.ctx, f[12], f[2]);
        f[14] = bozo::fdiv(call.ctx, f[1], f[0]);
        f[20] = bozo::fmul(call.ctx, f[15], f[14]);
        r[2].ud[0] = sx(f[20]);
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(call.hi(37));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(37));
        r[3].ud[0] = r[3].ud[0] & r[6].ud[0];
        f[5] = r[3].uw[0];
        r[3].ud[0] = sx(static_cast<uint32_t>(r[16].sw[0] >> 1));
        r[2].ud[0] = sx(r[8].uw[0] << 21);
        r[4].ud[0] = sx(call.hi(38));
        r[5].ud[0] = sx(call.hi(39));
        r[3].ud[0] = r[3].ud[0] | r[4].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        f[0] = r[3].uw[0];
        f[2] = bozo::fsub(call.ctx, f[0], f[2]);
        r[1].ud[0] = sx(call.hi(40));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(40));
        f[0] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(41));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(41));
        f[3] = r[1].uw[0];
        f[11] = bozo::fmul(call.ctx, f[20], f[20]);
        r[1].ud[0] = sx(call.hi(42));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(42));
        f[7] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(43));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(43));
        f[9] = r[1].uw[0];
        f[2] = bozo::fsub(call.ctx, f[12], f[2]);
        f[4] = r[3].uw[0];
        f[0] = bozo::fmul(call.ctx, f[11], f[0]);
        r[1].ud[0] = sx(call.hi(44));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(44));
        f[8] = r[1].uw[0];
        f[1] = bozo::fmul(call.ctx, f[5], f[4]);
        r[1].ud[0] = sx(call.hi(45));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(45));
        f[10] = r[1].uw[0];
        f[2] = bozo::fmul(call.ctx, f[5], f[2]);
        r[1].ud[0] = sx(call.hi(46));
        f[4] = r[1].uw[0];
        f[0] = bozo::fadd(call.ctx, f[0], f[3]);
        f[1] = bozo::fsub(call.ctx, f[15], f[1]);
        f[6] = bozo::fmul(call.ctx, f[11], f[11]);
        f[0] = bozo::fmul(call.ctx, f[11], f[0]);
        f[1] = bozo::fsub(call.ctx, f[1], f[2]);
        f[3] = bozo::fadd(call.ctx, f[5], f[20]);
        f[0] = bozo::fadd(call.ctx, f[0], f[7]);
        f[1] = bozo::fmul(call.ctx, f[14], f[1]);
        f[0] = bozo::fmul(call.ctx, f[11], f[0]);
        f[3] = bozo::fmul(call.ctx, f[1], f[3]);
        f[0] = bozo::fadd(call.ctx, f[0], f[9]);
        f[0] = bozo::fmul(call.ctx, f[11], f[0]);
        f[0] = bozo::fadd(call.ctx, f[0], f[8]);
        f[0] = bozo::fmul(call.ctx, f[11], f[0]);
        f[11] = bozo::fmul(call.ctx, f[5], f[5]);
        f[0] = bozo::fadd(call.ctx, f[0], f[10]);
        f[2] = bozo::fadd(call.ctx, f[11], f[4]);
        f[0] = bozo::fmul(call.ctx, f[6], f[0]);
        f[0] = bozo::fadd(call.ctx, f[0], f[3]);
        f[2] = bozo::fadd(call.ctx, f[2], f[0]);
        r[3].ud[0] = sx(f[2]);
        r[3].ud[0] = r[3].ud[0] & r[6].ud[0];
        f[2] = r[3].uw[0];
        f[4] = bozo::fsub(call.ctx, f[2], f[4]);
        f[4] = bozo::fsub(call.ctx, f[4], f[11]);
        f[1] = bozo::fmul(call.ctx, f[1], f[2]);
        f[15] = bozo::fmul(call.ctx, f[5], f[2]);
        f[2] = bozo::fsub(call.ctx, f[0], f[4]);
        f[0] = bozo::fmul(call.ctx, f[2], f[20]);
        f[14] = bozo::fadd(call.ctx, f[1], f[0]);
        f[3] = bozo::fadd(call.ctx, f[15], f[14]);
        r[3].ud[0] = sx(f[3]);
        r[3].ud[0] = r[3].ud[0] & r[6].ud[0];
        f[7] = r[3].uw[0];
        f[2] = bozo::fsub(call.ctx, f[7], f[15]);
        r[1].ud[0] = sx(call.hi(47));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(47));
        f[1] = r[1].uw[0];
        r[2].ud[0] = sx(call.hi(49));
        r[1].ud[0] = sx(call.hi(48));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(48));
        f[0] = r[1].uw[0];
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(49));
        f[6] = bozo::fsub(call.ctx, f[14], f[2]);
        r[2].ud[0] = sx(r[7].uw[0] + r[2].uw[0]);
        f[1] = bozo::fmul(call.ctx, f[7], f[1]);
        f[4] = ld<uint32_t>(call, r[2].uw[0]);
        r[1].ud[0] = sx(call.hi(50));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(50));
        f[2] = r[1].uw[0];
        r[2].ud[0] = sx(call.hi(51));
        f[0] = bozo::fmul(call.ctx, f[6], f[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(51));
        f[2] = bozo::fmul(call.ctx, f[7], f[2]);
        r[7].ud[0] = sx(r[7].uw[0] + r[2].uw[0]);
        f[3] = ld<uint32_t>(call, r[7].uw[0]);
        f[12] = r[9].uw[0];
        f[12] = bozo::ps2f::fromInt(f[12]);
        f[1] = bozo::fadd(call.ctx, f[1], f[0]);
        f[1] = bozo::fadd(call.ctx, f[1], f[4]);
        f[0] = bozo::fadd(call.ctx, f[2], f[1]);
        f[0] = bozo::fadd(call.ctx, f[0], f[3]);
        f[0] = bozo::fadd(call.ctx, f[0], f[12]);
        r[3].ud[0] = sx(f[0]);
        r[4].ud[0] = r[3].ud[0] & r[6].ud[0];
        f[4] = r[4].uw[0];
        f[0] = bozo::fsub(call.ctx, f[4], f[12]);
        f[0] = bozo::fsub(call.ctx, f[0], f[3]);
        f[0] = bozo::fsub(call.ctx, f[0], f[2]);
        f[1] = bozo::fsub(call.ctx, f[1], f[0]);
    L_0590:
        r[2].ud[0] = sx(r[10].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(r[20].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[1].ud[0] = sx(call.hi(52));
        f[20] = r[1].uw[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_05b4;
            }
        }
        r[1].ud[0] = sx(call.hi(53));
        f[20] = r[1].uw[0];
    L_05b4:
        r[2].ud[0] = sx(f[21]);
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(call.hi(54));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(54));
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        f[2] = r[3].uw[0];
        f[0] = bozo::fsub(call.ctx, f[21], f[2]);
        f[3] = r[4].uw[0];
        f[1] = bozo::fmul(call.ctx, f[21], f[1]);
        f[0] = bozo::fmul(call.ctx, f[0], f[3]);
        f[7] = bozo::fmul(call.ctx, f[2], f[3]);
        f[6] = bozo::fadd(call.ctx, f[0], f[1]);
        f[13] = bozo::fadd(call.ctx, f[6], f[7]);
        r[7].ud[0] = sx(f[13]);
        r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(call.hi(55));
        r[2].ud[0] = r[3].sd[0] < r[5].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0618;
            }
        }
        r[1].ud[0] = sx(call.hi(56));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(56));
        f[1] = r[1].uw[0];
        f[0] = bozo::fmul(call.ctx, f[20], f[1]);
        goto L_06a0;
    L_0618:
        {
            const bool c = r[5].ud[0] != r[3].ud[0];
            r[2].ud[0] = sx(call.hi(60));
            if (c)
            {
                goto L_0658;
            }
        }
        r[1].ud[0] = sx(call.hi(57));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(57));
        f[0] = r[1].uw[0];
        f[1] = bozo::fsub(call.ctx, f[13], f[7]);
        f[0] = bozo::fadd(call.ctx, f[6], f[0]);
        bozo::fcompare(call.ctx, bozo::ps2f::lt(f[1], f[0]));
        {
            const bool c = !bozo::fcond(call.ctx);
            r[6].ud[0] = sx(call.hi(66));
            if (c)
            {
                goto L_06a8;
            }
        }
        r[1].ud[0] = sx(call.hi(58));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(58));
        f[1] = r[1].uw[0];
        f[0] = bozo::fmul(call.ctx, f[20], f[1]);
        goto L_06a0;
    L_0658:
        r[3].ud[0] = sx(call.hi(59));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(60));
        r[2].ud[0] = r[5].ud[0] & r[2].ud[0];
        r[3].ud[0] = r[3].sd[0] < r[2].sd[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_0690;
            }
        }
        r[2].ud[0] = sx(call.hi(61));
        {
            const bool c = r[5].ud[0] != r[2].ud[0];
            r[6].ud[0] = sx(call.hi(62));
            if (c)
            {
                goto L_06a8;
            }
        }
        f[0] = bozo::fsub(call.ctx, f[13], f[7]);
        bozo::fcompare(call.ctx, bozo::ps2f::le(f[6], f[0]));
        {
            const bool c = !bozo::fcond(call.ctx);
            r[3].ud[0] = sx(call.hi(63));
            if (c)
            {
                goto L_06ac;
            }
        }
    L_0690:
        r[1].ud[0] = sx(call.hi(64));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(64));
        f[1] = r[1].uw[0];
        f[0] = bozo::fmul(call.ctx, f[20], f[1]);
    L_06a0:
        f[0] = bozo::fmul(call.ctx, f[0], f[1]);
        goto L_0864;
    L_06a8:
        r[3].ud[0] = sx(call.hi(65));
    L_06ac:
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(66));
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[5].ud[0] & r[6].ud[0];
        r[3].ud[0] = r[3].sd[0] < r[2].sd[0] ? 1u : 0u;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 23));
            if (c)
            {
                goto L_0728;
            }
        }
        r[3].ud[0] = sx(r[4].uw[0] + 0xffffff82u);
        r[4].ud[0] = sx(call.hi(67));
        r[3].ud[0] = sx(static_cast<uint32_t>(r[4].sw[0] >> (r[3].uw[0] & 31u)));
        r[9].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[2].ud[0] = r[9].ud[0] & r[6].ud[0];
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 23));
        r[8].ud[0] = sx(r[2].uw[0] + 0xffffff81u);
        r[3].ud[0] = sx(call.hi(68));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(68));
        r[2].ud[0] = sx(static_cast<uint32_t>(r[3].sw[0] >> (r[8].uw[0] & 31u)));
        r[2].ud[0] = ~(r[0].ud[0] | r[2].ud[0]);
        r[2].ud[0] = r[9].ud[0] & r[2].ud[0];
        f[12] = r[2].uw[0];
        r[3].ud[0] = r[9].ud[0] & r[3].ud[0];
        f[7] = bozo::fsub(call.ctx, f[7], f[12]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x17u);
        r[3].ud[0] = r[3].ud[0] | r[4].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] - r[8].uw[0]);
        r[9].ud[0] = sx(static_cast<uint32_t>(r[3].sw[0] >> (r[2].uw[0] & 31u)));
        r[4].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        f[4] = bozo::fadd(call.ctx, f[6], f[7]);
        r[4].ud[0] = r[4].sd[0] < r[5].sd[0] ? 1u : 0u;
        r[2].ud[0] = sx(r[0].uw[0] - r[9].uw[0]);
        if (r[4].ud[0] == 0)
            r[9].ud[0] = r[2].ud[0];
        r[7].ud[0] = sx(f[4]);
    L_0728:
        r[3].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(call.hi(69));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(69));
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        f[12] = r[3].uw[0];
        r[1].ud[0] = sx(call.hi(70));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(70));
        f[3] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(71));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(71));
        f[4] = r[1].uw[0];
        f[1] = bozo::fsub(call.ctx, f[12], f[7]);
        r[1].ud[0] = sx(call.hi(72));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(72));
        f[2] = r[1].uw[0];
        f[15] = bozo::fmul(call.ctx, f[12], f[3]);
        r[1].ud[0] = sx(call.hi(73));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(73));
        f[0] = r[1].uw[0];
        f[2] = bozo::fmul(call.ctx, f[12], f[2]);
        r[1].ud[0] = sx(call.hi(74));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(74));
        f[5] = r[1].uw[0];
        f[1] = bozo::fsub(call.ctx, f[6], f[1]);
        r[1].ud[0] = sx(call.hi(75));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(75));
        f[7] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(76));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(76));
        f[6] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(77));
        r[1].ud[0] = r[1].ud[0] | static_cast<uint64_t>(call.lo(77));
        f[8] = r[1].uw[0];
        f[1] = bozo::fmul(call.ctx, f[1], f[4]);
        r[1].ud[0] = sx(call.hi(78));
        f[3] = r[1].uw[0];
        r[1].ud[0] = sx(call.hi(79));
        f[4] = r[1].uw[0];
        f[14] = bozo::fadd(call.ctx, f[1], f[2]);
        f[13] = bozo::fadd(call.ctx, f[15], f[14]);
        f[12] = bozo::fmul(call.ctx, f[13], f[13]);
        f[1] = bozo::fsub(call.ctx, f[13], f[15]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[9] = bozo::fsub(call.ctx, f[14], f[1]);
        f[0] = bozo::fadd(call.ctx, f[0], f[5]);
        f[2] = bozo::fmul(call.ctx, f[13], f[9]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[2] = bozo::fadd(call.ctx, f[9], f[2]);
        f[0] = bozo::fadd(call.ctx, f[0], f[6]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[0] = bozo::fadd(call.ctx, f[0], f[7]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[0] = bozo::fadd(call.ctx, f[0], f[8]);
        f[0] = bozo::fmul(call.ctx, f[12], f[0]);
        f[0] = bozo::fsub(call.ctx, f[13], f[0]);
        r[4].ud[0] = sx(f[0]);
        f[3] = bozo::fsub(call.ctx, f[0], f[3]);
        f[0] = bozo::fmul(call.ctx, f[13], f[0]);
        f[0] = bozo::fdiv(call.ctx, f[0], f[3]);
        f[0] = bozo::fsub(call.ctx, f[0], f[2]);
        f[1] = bozo::fsub(call.ctx, f[0], f[13]);
        f[13] = bozo::fsub(call.ctx, f[4], f[1]);
        r[2].ud[0] = sx(f[13]);
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[9].uw[0] << 23);
        r[5].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        r[3].ud[0] = sx(static_cast<uint32_t>(r[5].sw[0] >> 23));
        {
            const bool c = r[3].sd[0] > 0;
            f[12] = f[13];
            if (c)
            {
                goto L_0858;
            }
        }
        r[4].ud[0] = r[9].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(80), call.at(0x84c))) // scalbnf
            return;
    L_084c:
        f[13] = f[0];
        goto L_0860;
    L_0858:
        f[13] = r[5].uw[0];
    L_0860:
        f[0] = bozo::fmul(call.ctx, f[20], f[13]);
    L_0864:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
    L_0868:
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        f[21] = ld<uint32_t>(call, (r[29].uw[0] + 0x68u));
        f[20] = ld<uint32_t>(call, (r[29].uw[0] + 0x60u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(__ieee754_powf, 0x60, 0x84, 0xa8, 0xdc, 0xe0, 0xf8, 0x114, 0x128, 0x154, 0x164, 0x17c, 0x184, 0x18c,
                   0x1ac, 0x1c8, 0x1fc, 0x204, 0x20c, 0x234, 0x258, 0x260, 0x278, 0x284, 0x320, 0x348, 0x374, 0x398,
                   0x590, 0x5b4, 0x618, 0x658, 0x690, 0x6a0, 0x6a8, 0x6ac, 0x728, 0x84c, 0x858, 0x860, 0x864, 0x868);

    // float powf(float x, float y): the wrapper: __ieee754_powf, then the error cases through matherr (fdlibm's
    // w_powf.c). It calls __ieee754_powf, isnanf, fptodp, matherr, __errno, finitef, dpsub, dpmul, dptofp, dpcmp,
    // rint.
    // From TMB 0x213dc8 powf. Matches VP2S 0x12e6c0 fn_12e6c0.
    SHARED_ROUTINE(powf, SHARED_SIG(0x6b69a75f3f116a10ull, 0x508), calls, f0, "cgccgcccccgcccccgcccggccccccgccggccgccgcccccgccccgggcccccgcccccgccgccgcccc")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        switch (call.fromOffset())
        {
        case 0x38: goto L_0038;
        case 0x50: goto L_0050;
        case 0x60: goto L_0060;
        case 0x98: goto L_0098;
        case 0xa4: goto L_00a4;
        case 0xb0: goto L_00b0;
        case 0xc0: goto L_00c0;
        case 0xd0: goto L_00d0;
        case 0xd8: goto L_00d8;
        case 0xe8: goto L_00e8;
        case 0xf0: goto L_00f0;
        case 0x12c: goto L_012c;
        case 0x138: goto L_0138;
        case 0x150: goto L_0150;
        case 0x160: goto L_0160;
        case 0x168: goto L_0168;
        case 0x170: goto L_0170;
        case 0x1a4: goto L_01a4;
        case 0x1b0: goto L_01b0;
        case 0x1c4: goto L_01c4;
        case 0x1d4: goto L_01d4;
        case 0x1d8: goto L_01d8;
        case 0x1f0: goto L_01f0;
        case 0x1f8: goto L_01f8;
        case 0x200: goto L_0200;
        case 0x208: goto L_0208;
        case 0x210: goto L_0210;
        case 0x220: goto L_0220;
        case 0x230: goto L_0230;
        case 0x240: goto L_0240;
        case 0x264: goto L_0264;
        case 0x270: goto L_0270;
        case 0x284: goto L_0284;
        case 0x290: goto L_0290;
        case 0x2a8: goto L_02a8;
        case 0x2b0: goto L_02b0;
        case 0x2b8: goto L_02b8;
        case 0x2c0: goto L_02c0;
        case 0x2dc: goto L_02dc;
        case 0x2e8: goto L_02e8;
        case 0x304: goto L_0304;
        case 0x314: goto L_0314;
        case 0x31c: goto L_031c;
        case 0x328: goto L_0328;
        case 0x334: goto L_0334;
        case 0x344: goto L_0344;
        case 0x34c: goto L_034c;
        case 0x358: goto L_0358;
        case 0x364: goto L_0364;
        case 0x37c: goto L_037c;
        case 0x394: goto L_0394;
        case 0x3a4: goto L_03a4;
        case 0x3ac: goto L_03ac;
        case 0x3b8: goto L_03b8;
        case 0x3c4: goto L_03c4;
        case 0x3d4: goto L_03d4;
        case 0x3dc: goto L_03dc;
        case 0x3e8: goto L_03e8;
        case 0x3f4: goto L_03f4;
        case 0x404: goto L_0404;
        case 0x408: goto L_0408;
        case 0x40c: goto L_040c;
        case 0x414: goto L_0414;
        case 0x430: goto L_0430;
        case 0x440: goto L_0440;
        case 0x464: goto L_0464;
        case 0x470: goto L_0470;
        case 0x484: goto L_0484;
        case 0x494: goto L_0494;
        case 0x49c: goto L_049c;
        case 0x4a4: goto L_04a4;
        case 0x4a8: goto L_04a8;
        case 0x4ac: goto L_04ac;
        case 0x4b0: goto L_04b0;
        case 0x4c0: goto L_04c0;
        case 0x4c8: goto L_04c8;
        case 0x4d0: goto L_04d0;
        case 0x4d8: goto L_04d8;
        case 0x4dc: goto L_04dc;
        case 0x4e0: goto L_04e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff60u);
        st<uint32_t>(call, (r[29].uw[0] + 0x98u), f[23]);
        st<uint32_t>(call, (r[29].uw[0] + 0x80u), f[20]);
        f[23] = f[12];
        f[20] = f[13];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[16].ud[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x88u), f[21]);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[19].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[17].ud[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x90u), f[22]);
        if (call.callGuest(8, call.callee(0), call.at(0x38))) // __ieee754_powf
            return;
    L_0038:
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(1))));
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            f[21] = f[0];
            if (c)
            {
                goto L_04d8;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(2), call.at(0x50))) // isnanf
            return;
    L_0050:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            f[0] = f[21];
            if (c)
            {
                goto L_04dc;
            }
        }
        f[12] = f[23];
        if (call.callGuest(8, call.callee(3), call.at(0x60))) // isnanf
            return;
    L_0060:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_00f0;
            }
        }
        f[0] = r[0].uw[0];
        bozo::fcompare(call.ctx, bozo::ps2f::eq(f[20], f[0]));
        {
            const bool c = !bozo::fcond(call.ctx);
            r[2].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_04d8;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(4));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(5), call.at(0x98))) // fptodp
            return;
    L_0098:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(6), call.at(0xa4))) // fptodp
            return;
    L_00a4:
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
        f[12] = f[23];
        if (call.callGuest(8, call.callee(7), call.at(0xb0))) // fptodp
            return;
    L_00b0:
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[16].ud[0] != r[2].ud[0];
            if (c)
            {
                goto L_00d0;
            }
        }
    L_00c0:
        r[2].ud[0] = r[0].ud[0] | 0xffc0ull;
        r[2].ud[0] = r[2].ud[0] << 46;
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
        goto L_04ac;
    L_00d0:
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(8), call.at(0xd8))) // matherr
            return;
    L_00d8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
            if (c)
            {
                goto L_04b0;
            }
        }
        if (call.callGuest(8, call.callee(9), call.at(0xe8))) // __errno
            return;
    L_00e8:
        r[3].ud[0] = sx(r[0].uw[0] + 0x21u);
        goto L_04a8;
    L_00f0:
        f[22] = r[0].uw[0];
        bozo::fcompare(call.ctx, bozo::ps2f::eq(f[23], f[22]));
        {
            const bool c = !bozo::fcond(call.ctx);
            if (c)
            {
                goto L_0208;
            }
        }
        bozo::fcompare(call.ctx, bozo::ps2f::eq(f[20], f[22]));
        {
            const bool c = !bozo::fcond(call.ctx);
            r[2].ud[0] = sx(call.hi(10));
            if (c)
            {
                goto L_0168;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(10));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(11), call.at(0x12c))) // fptodp
            return;
    L_012c:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(12), call.at(0x138))) // fptodp
            return;
    L_0138:
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xc0)))
                    return;
                goto L_00c0;
            }
        }
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(13), call.at(0x150))) // matherr
            return;
    L_0150:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
            if (c)
            {
                goto L_04b0;
            }
        }
        if (call.callGuest(8, call.callee(14), call.at(0x160))) // __errno
            return;
    L_0160:
        r[3].ud[0] = sx(r[0].uw[0] + 0x21u);
        goto L_04a8;
    L_0168:
        f[12] = f[20];
        if (call.callGuest(8, call.callee(15), call.at(0x170))) // finitef
            return;
    L_0170:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            f[0] = f[21];
            if (c)
            {
                goto L_04dc;
            }
        }
        bozo::fcompare(call.ctx, bozo::ps2f::lt(f[20], f[22]));
        {
            const bool c = !bozo::fcond(call.ctx);
            r[2].ud[0] = sx(call.hi(16));
            if (c)
            {
                goto L_04dc;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(16));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(17), call.at(0x1a4))) // fptodp
            return;
    L_01a4:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(18), call.at(0x1b0))) // fptodp
            return;
    L_01b0:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
            if (c)
            {
                goto L_01c4;
            }
        }
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[4].ud[0]);
        goto L_01d8;
    L_01c4:
        r[2].ud[0] = sx(call.hi(20));
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[5].ud[0] = ld<uint64_t>(call, (r[2].uw[0] + call.lo(20)));
        if (call.callGuest(8, call.callee(19), call.at(0x1d4))) // dpsub
            return;
    L_01d4:
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
    L_01d8:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(21))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                goto L_01f8;
            }
        }
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(22), call.at(0x1f0))) // matherr
            return;
    L_01f0:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
            if (c)
            {
                goto L_04b0;
            }
        }
    L_01f8:
        if (call.callGuest(8, call.callee(23), call.at(0x200))) // __errno
            return;
    L_0200:
        r[3].ud[0] = sx(r[0].uw[0] + 0x21u);
        goto L_04a8;
    L_0208:
        f[12] = f[21];
        if (call.callGuest(8, call.callee(24), call.at(0x210))) // finitef
            return;
    L_0210:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_0414;
            }
        }
        f[12] = f[23];
        if (call.callGuest(8, call.callee(25), call.at(0x220))) // finitef
            return;
    L_0220:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0414;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(26), call.at(0x230))) // finitef
            return;
    L_0230:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0414;
            }
        }
        f[12] = f[21];
        if (call.callGuest(8, call.callee(27), call.at(0x240))) // isnanf
            return;
    L_0240:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(28));
            if (c)
            {
                goto L_02c0;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(28));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(29), call.at(0x264))) // fptodp
            return;
    L_0264:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(30), call.at(0x270))) // fptodp
            return;
    L_0270:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
            if (c)
            {
                goto L_0284;
            }
        }
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
        goto L_0290;
    L_0284:
        r[2].ud[0] = sx(call.hi(31));
        r[3].ud[0] = ld<uint64_t>(call, (r[2].uw[0] + call.lo(31)));
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[3].ud[0]);
    L_0290:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(32))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                goto L_02b0;
            }
        }
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(33), call.at(0x2a8))) // matherr
            return;
    L_02a8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
            if (c)
            {
                goto L_04b0;
            }
        }
    L_02b0:
        if (call.callGuest(8, call.callee(34), call.at(0x2b8))) // __errno
            return;
    L_02b8:
        r[3].ud[0] = sx(r[0].uw[0] + 0x21u);
        goto L_04a8;
    L_02c0:
        r[3].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(35));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(36), call.at(0x2dc))) // fptodp
            return;
    L_02dc:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(37), call.at(0x2e8))) // fptodp
            return;
    L_02e8:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
            if (c)
            {
                goto L_037c;
            }
        }
        r[1].ud[0] = sx(call.hi(38));
        r[2].ud[0] = ld<uint64_t>(call, (r[1].uw[0] + call.lo(38)));
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(39), call.at(0x304))) // fptodp
            return;
    L_0304:
        r[5].ud[0] = r[0].ud[0] | 0xff80ull;
        r[5].ud[0] = r[5].ud[0] << 46;
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(40), call.at(0x314))) // dpmul
            return;
    L_0314:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(41), call.at(0x31c))) // dptofp
            return;
    L_031c:
        f[20] = f[0];
        f[12] = f[23];
        if (call.callGuest(8, call.callee(42), call.at(0x328))) // fptodp
            return;
    L_0328:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(43), call.at(0x334))) // dpcmp
            return;
    L_0334:
        {
            const bool c = r[2].sd[0] >= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(44))));
            if (c)
            {
                goto L_040c;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(45), call.at(0x344))) // fptodp
            return;
    L_0344:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(46), call.at(0x34c))) // rint
            return;
    L_034c:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        f[12] = f[20];
        if (call.callGuest(8, call.callee(47), call.at(0x358))) // fptodp
            return;
    L_0358:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(48), call.at(0x364))) // dpcmp
            return;
    L_0364:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(49))));
            if (c)
            {
                goto L_040c;
            }
        }
        r[1].ud[0] = sx(call.hi(50));
        r[2].ud[0] = ld<uint64_t>(call, (r[1].uw[0] + call.lo(50)));
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
        goto L_040c;
    L_037c:
        r[2].ud[0] = sx(call.hi(51));
        f[12] = f[20];
        r[17].ud[0] = ld<uint64_t>(call, (r[2].uw[0] + call.lo(51)));
        r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[17].ud[0]);
        if (call.callGuest(8, call.callee(52), call.at(0x394))) // fptodp
            return;
    L_0394:
        r[5].ud[0] = r[0].ud[0] | 0xff80ull;
        r[5].ud[0] = r[5].ud[0] << 46;
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(53), call.at(0x3a4))) // dpmul
            return;
    L_03a4:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(54), call.at(0x3ac))) // dptofp
            return;
    L_03ac:
        f[20] = f[0];
        f[12] = f[23];
        if (call.callGuest(8, call.callee(55), call.at(0x3b8))) // fptodp
            return;
    L_03b8:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(56), call.at(0x3c4))) // dpcmp
            return;
    L_03c4:
        {
            const bool c = r[2].sd[0] >= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(57))));
            if (c)
            {
                goto L_040c;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(58), call.at(0x3d4))) // fptodp
            return;
    L_03d4:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(59), call.at(0x3dc))) // rint
            return;
    L_03dc:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        f[12] = f[20];
        if (call.callGuest(8, call.callee(60), call.at(0x3e8))) // fptodp
            return;
    L_03e8:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(61), call.at(0x3f4))) // dpcmp
            return;
    L_03f4:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0408;
            }
        }
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(62), call.at(0x404))) // dpsub
            return;
    L_0404:
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[2].ud[0]);
    L_0408:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(63))));
    L_040c:
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        goto L_0484;
    L_0414:
        f[0] = r[0].uw[0];
        bozo::fcompare(call.ctx, bozo::ps2f::eq(f[21], f[0]));
        {
            const bool c = !bozo::fcond(call.ctx);
            f[0] = f[21];
            if (c)
            {
                goto L_04dc;
            }
        }
        f[12] = f[23];
        if (call.callGuest(8, call.callee(64), call.at(0x430))) // finitef
            return;
    L_0430:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            f[0] = f[21];
            if (c)
            {
                goto L_04dc;
            }
        }
        f[12] = f[20];
        if (call.callGuest(8, call.callee(65), call.at(0x440))) // finitef
            return;
    L_0440:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(66));
            if (c)
            {
                goto L_04d8;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x4u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(66));
        st<uint32_t>(call, r[29].uw[0], r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        f[12] = f[23];
        st<uint32_t>(call, (r[29].uw[0] + 0x20u), r[0].uw[0]);
        if (call.callGuest(8, call.callee(67), call.at(0x464))) // fptodp
            return;
    L_0464:
        f[12] = f[20];
        st<uint64_t>(call, (r[29].uw[0] + 0x8u), r[2].ud[0]);
        if (call.callGuest(8, call.callee(68), call.at(0x470))) // fptodp
            return;
    L_0470:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[2].ud[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(69))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint64_t>(call, (r[29].uw[0] + 0x18u), r[4].ud[0]);
    L_0484:
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                goto L_049c;
            }
        }
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(70), call.at(0x494))) // matherr
            return;
    L_0494:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
            if (c)
            {
                goto L_04b0;
            }
        }
    L_049c:
        if (call.callGuest(8, call.callee(71), call.at(0x4a4))) // __errno
            return;
    L_04a4:
        r[3].ud[0] = sx(r[0].uw[0] + 0x22u);
    L_04a8:
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
    L_04ac:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
    L_04b0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_04c8;
            }
        }
        if (call.callGuest(8, call.callee(72), call.at(0x4c0))) // __errno
            return;
    L_04c0:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
    L_04c8:
        r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x18u));
        if (call.callGuest(8, call.callee(73), call.at(0x4d0))) // dptofp
            return;
    L_04d0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
        goto L_04e0;
    L_04d8:
        f[0] = f[21];
    L_04dc:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x70u));
    L_04e0:
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        f[23] = ld<uint32_t>(call, (r[29].uw[0] + 0x98u));
        f[22] = ld<uint32_t>(call, (r[29].uw[0] + 0x90u));
        f[21] = ld<uint32_t>(call, (r[29].uw[0] + 0x88u));
        f[20] = ld<uint32_t>(call, (r[29].uw[0] + 0x80u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0xa0u);
            return;
        }
    }
    SHARED_RESUMES(powf, 0x38, 0x50, 0x60, 0x98, 0xa4, 0xb0, 0xc0, 0xd0, 0xd8, 0xe8, 0xf0, 0x12c, 0x138, 0x150, 0x160,
                   0x168, 0x170, 0x1a4, 0x1b0, 0x1c4, 0x1d4, 0x1d8, 0x1f0, 0x1f8, 0x200, 0x208, 0x210, 0x220, 0x230,
                   0x240, 0x264, 0x270, 0x284, 0x290, 0x2a8, 0x2b0, 0x2b8, 0x2c0, 0x2dc, 0x2e8, 0x304, 0x314, 0x31c,
                   0x328, 0x334, 0x344, 0x34c, 0x358, 0x364, 0x37c, 0x394, 0x3a4, 0x3ac, 0x3b8, 0x3c4, 0x3d4, 0x3dc,
                   0x3e8, 0x3f4, 0x404, 0x408, 0x40c, 0x414, 0x430, 0x440, 0x464, 0x470, 0x484, 0x494, 0x49c, 0x4a4,
                   0x4a8, 0x4ac, 0x4b0, 0x4c0, 0x4c8, 0x4d0, 0x4d8, 0x4dc, 0x4e0);

    // double rint(double x): rounds to an integer in the current rounding mode (fdlibm's s_rint.c, soft double). It
    // calls dpadd, dpsub.
    // From TMB 0x216390 rint. Matches VP2S 0x12d6e8 fn_12d6e8.
    SHARED_ROUTINE(rint, SHARED_SIG(0xa42fe31a2959300eull, 0x1fc), calls, v0v1, "ghghhgccghhcghgcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0xc4: goto L_00c4;
        case 0xd0: goto L_00d0;
        case 0xf8: goto L_00f8;
        case 0x130: goto L_0130;
        case 0x144: goto L_0144;
        case 0x164: goto L_0164;
        case 0x16c: goto L_016c;
        case 0x184: goto L_0184;
        case 0x18c: goto L_018c;
        case 0x1a8: goto L_01a8;
        case 0x1d4: goto L_01d4;
        case 0x1e0: goto L_01e0;
        case 0x1e4: goto L_01e4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        r[5].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[2].ud[0] << 32;
        r[7].ud[0] = static_cast<uint64_t>(r[7].sd[0] >> 32);
        r[6].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[2].ud[0] = sx(static_cast<uint32_t>(r[6].sw[0] >> 20));
        r[3].ud[0] = r[2].ud[0] & 0x7ffull;
        r[8].ud[0] = sx(r[3].uw[0] + 0xfffffc01u);
        r[2].ud[0] = r[8].sd[0] < 20ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[19].ud[0] = sx(r[6].uw[0] >> 31);
            if (c)
            {
                goto L_0144;
            }
        }
        {
            const bool c = r[8].sd[0] >= 0;
            r[2].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_00f8;
            }
        }
        r[18].ud[0] = sx(call.hi(0));
        r[18].ud[0] = r[18].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[2].ud[0] = r[6].ud[0] & r[18].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_0184;
            }
        }
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[4].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[6].ud[0] & r[2].ud[0];
        r[7].ud[0] = r[7].ud[0] | r[2].ud[0];
        r[6].ud[0] = r[6].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] - r[7].uw[0]);
        r[2].ud[0] = r[7].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] >> 12);
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        r[6].ud[0] = r[6].ud[0] | r[2].ud[0];
        r[3].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[17].ud[0] = sx(call.hi(4));
        r[17].ud[0] = r[17].ud[0] >> 32;
        r[2].ud[0] = r[6].ud[0] << 32;
        r[3].ud[0] = r[3].ud[0] & r[17].ud[0];
        r[5].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[4].ud[0] = sx(call.hi(5));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        r[2].ud[0] = sx(r[19].uw[0] << 3);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[16].ud[0] = ld<uint64_t>(call, r[2].uw[0]);
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xc4))) // dpadd
            return;
    L_00c4:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0xd0))) // dpsub
            return;
    L_00d0:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[3].ud[0] = r[6].ud[0] & r[18].ud[0];
        r[2].ud[0] = sx(r[19].uw[0] << 31);
        r[4].ud[0] = r[4].ud[0] & r[17].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[3].ud[0] = r[3].ud[0] << 32;
        r[4].ud[0] = r[4].ud[0] | r[3].ud[0];
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        goto L_01e0;
    L_00f8:
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(8));
        r[4].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[8].uw[0] & 31u)));
        r[3].ud[0] = r[6].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[7].ud[0];
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] >> 1);
            if (c)
            {
                goto L_0184;
            }
        }
        r[2].ud[0] = r[6].ud[0] & r[4].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x13u);
            if (c)
            {
                goto L_01a8;
            }
        }
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[3].ud[0] = ~(r[0].ud[0] | r[4].ud[0]);
            if (c)
            {
                goto L_0130;
            }
        }
        r[7].ud[0] = sx(call.hi(9));
        goto L_01a8;
    L_0130:
        r[2].ud[0] = sx(call.hi(10));
        r[3].ud[0] = r[6].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[8].uw[0] & 31u)));
        r[6].ud[0] = r[3].ud[0] | r[2].ud[0];
        goto L_01a8;
    L_0144:
        r[2].ud[0] = r[8].sd[0] < 52ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[8].ud[0] = sx(r[3].uw[0] + 0xfffffbedu);
                goto L_016c;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x400u);
        {
            const bool c = r[8].ud[0] != r[2].ud[0];
            r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01e0;
            }
        }
        r[4].ud[0] = r[5].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(11), call.at(0x164))) // dpadd
            return;
    L_0164:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        goto L_01e4;
    L_016c:
        r[2].ud[0] = sx(call.hi(12));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(12));
        r[4].ud[0] = sx(r[2].uw[0] >> (r[8].uw[0] & 31u));
        r[3].ud[0] = r[7].ud[0] & r[4].ud[0];
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] >> 1);
            if (c)
            {
                goto L_018c;
            }
        }
    L_0184:
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
        goto L_01e0;
    L_018c:
        r[2].ud[0] = r[7].ud[0] & r[4].ud[0];
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = ~(r[0].ud[0] | r[4].ud[0]);
            if (c)
            {
                goto L_01a8;
            }
        }
        r[2].ud[0] = sx(call.hi(13));
        r[3].ud[0] = r[7].ud[0] & r[3].ud[0];
        r[2].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> (r[8].uw[0] & 31u)));
        r[7].ud[0] = r[3].ud[0] | r[2].ud[0];
    L_01a8:
        r[2].ud[0] = r[7].ud[0] << 32;
        r[2].ud[0] = r[2].ud[0] >> 32;
        r[9].ud[0] = r[6].ud[0] << 32;
        r[5].ud[0] = r[9].ud[0] | r[2].ud[0];
        r[3].ud[0] = sx(call.hi(14));
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(14));
        r[2].ud[0] = sx(r[19].uw[0] << 3);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[16].ud[0] = ld<uint64_t>(call, r[2].uw[0]);
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(15), call.at(0x1d4))) // dpadd
            return;
    L_01d4:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(16), call.at(0x1e0))) // dpsub
            return;
    L_01e0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
    L_01e4:
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(rint, 0xc4, 0xd0, 0xf8, 0x130, 0x144, 0x164, 0x16c, 0x184, 0x18c, 0x1a8, 0x1d4, 0x1e0, 0x1e4);

    // int _vfprintf_r(struct _reent *ptr, FILE *fp, const char *fmt, va_list ap): newlib's formatted output
    // (unbuffered streams through __sbprintf). It calls localeconv, __swsetup, __sbprintf, _mbtowc_r, __sprint, isinf,
    // dpcmp, isnan, cvt, exponent, memchr, strlen, __umoddi3, __udivdi3.
    // From TMB 0x21e408 _vfprintf_r.
    SHARED_ROUTINE(_vfprintf_r_gcc, SHARED_SIG(0x1401aed03aabcc7bull, 0x1518), calls, v0, "cccggccgcchgcgccggccgggccchcccgcgcgcgccgccgcgggccgcggccgcggcgcgcccgcggcccgccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x6c: goto L_006c;
        case 0x74: goto L_0074;
        case 0x88: goto L_0088;
        case 0xb0: goto L_00b0;
        case 0xb8: goto L_00b8;
        case 0xe0: goto L_00e0;
        case 0xe8: goto L_00e8;
        case 0x108: goto L_0108;
        case 0x12c: goto L_012c;
        case 0x174: goto L_0174;
        case 0x17c: goto L_017c;
        case 0x188: goto L_0188;
        case 0x1b4: goto L_01b4;
        case 0x1bc: goto L_01bc;
        case 0x1c0: goto L_01c0;
        case 0x1c4: goto L_01c4;
        case 0x1d8: goto L_01d8;
        case 0x200: goto L_0200;
        case 0x218: goto L_0218;
        case 0x228: goto L_0228;
        case 0x240: goto L_0240;
        case 0x24c: goto L_024c;
        case 0x254: goto L_0254;
        case 0x260: goto L_0260;
        case 0x298: goto L_0298;
        case 0x2b0: goto L_02b0;
        case 0x2d8: goto L_02d8;
        case 0x2ec: goto L_02ec;
        case 0x2f8: goto L_02f8;
        case 0x300: goto L_0300;
        case 0x330: goto L_0330;
        case 0x340: goto L_0340;
        case 0x350: goto L_0350;
        case 0x37c: goto L_037c;
        case 0x384: goto L_0384;
        case 0x394: goto L_0394;
        case 0x3b4: goto L_03b4;
        case 0x3b8: goto L_03b8;
        case 0x3d0: goto L_03d0;
        case 0x3e0: goto L_03e0;
        case 0x3e4: goto L_03e4;
        case 0x3fc: goto L_03fc;
        case 0x410: goto L_0410;
        case 0x420: goto L_0420;
        case 0x428: goto L_0428;
        case 0x42c: goto L_042c;
        case 0x440: goto L_0440;
        case 0x448: goto L_0448;
        case 0x450: goto L_0450;
        case 0x460: goto L_0460;
        case 0x474: goto L_0474;
        case 0x480: goto L_0480;
        case 0x488: goto L_0488;
        case 0x49c: goto L_049c;
        case 0x4c4: goto L_04c4;
        case 0x4dc: goto L_04dc;
        case 0x4f8: goto L_04f8;
        case 0x508: goto L_0508;
        case 0x528: goto L_0528;
        case 0x54c: goto L_054c;
        case 0x554: goto L_0554;
        case 0x57c: goto L_057c;
        case 0x588: goto L_0588;
        case 0x59c: goto L_059c;
        case 0x5ac: goto L_05ac;
        case 0x5b0: goto L_05b0;
        case 0x5c4: goto L_05c4;
        case 0x5e0: goto L_05e0;
        case 0x5fc: goto L_05fc;
        case 0x610: goto L_0610;
        case 0x614: goto L_0614;
        case 0x62c: goto L_062c;
        case 0x63c: goto L_063c;
        case 0x640: goto L_0640;
        case 0x648: goto L_0648;
        case 0x66c: goto L_066c;
        case 0x680: goto L_0680;
        case 0x694: goto L_0694;
        case 0x6a8: goto L_06a8;
        case 0x6b0: goto L_06b0;
        case 0x6b8: goto L_06b8;
        case 0x6c0: goto L_06c0;
        case 0x6c4: goto L_06c4;
        case 0x6dc: goto L_06dc;
        case 0x6ec: goto L_06ec;
        case 0x6f0: goto L_06f0;
        case 0x6f8: goto L_06f8;
        case 0x704: goto L_0704;
        case 0x70c: goto L_070c;
        case 0x728: goto L_0728;
        case 0x738: goto L_0738;
        case 0x73c: goto L_073c;
        case 0x750: goto L_0750;
        case 0x754: goto L_0754;
        case 0x764: goto L_0764;
        case 0x778: goto L_0778;
        case 0x7a8: goto L_07a8;
        case 0x7b0: goto L_07b0;
        case 0x7c0: goto L_07c0;
        case 0x7fc: goto L_07fc;
        case 0x810: goto L_0810;
        case 0x81c: goto L_081c;
        case 0x838: goto L_0838;
        case 0x850: goto L_0850;
        case 0x860: goto L_0860;
        case 0x86c: goto L_086c;
        case 0x878: goto L_0878;
        case 0x8a8: goto L_08a8;
        case 0x8b0: goto L_08b0;
        case 0x8b4: goto L_08b4;
        case 0x8bc: goto L_08bc;
        case 0x8cc: goto L_08cc;
        case 0x8d0: goto L_08d0;
        case 0x8d4: goto L_08d4;
        case 0x8d8: goto L_08d8;
        case 0x908: goto L_0908;
        case 0x918: goto L_0918;
        case 0x940: goto L_0940;
        case 0x944: goto L_0944;
        case 0x984: goto L_0984;
        case 0x990: goto L_0990;
        case 0x9a0: goto L_09a0;
        case 0x9dc: goto L_09dc;
        case 0x9f0: goto L_09f0;
        case 0x9f8: goto L_09f8;
        case 0xa38: goto L_0a38;
        case 0xa84: goto L_0a84;
        case 0xa8c: goto L_0a8c;
        case 0xa9c: goto L_0a9c;
        case 0xaa0: goto L_0aa0;
        case 0xad0: goto L_0ad0;
        case 0xad4: goto L_0ad4;
        case 0xb10: goto L_0b10;
        case 0xb18: goto L_0b18;
        case 0xb28: goto L_0b28;
        case 0xb64: goto L_0b64;
        case 0xb74: goto L_0b74;
        case 0xb78: goto L_0b78;
        case 0xb7c: goto L_0b7c;
        case 0xb98: goto L_0b98;
        case 0xb9c: goto L_0b9c;
        case 0xbd8: goto L_0bd8;
        case 0xbe0: goto L_0be0;
        case 0xbf0: goto L_0bf0;
        case 0xc2c: goto L_0c2c;
        case 0xc3c: goto L_0c3c;
        case 0xc40: goto L_0c40;
        case 0xc68: goto L_0c68;
        case 0xc7c: goto L_0c7c;
        case 0xcc8: goto L_0cc8;
        case 0xcd0: goto L_0cd0;
        case 0xcf4: goto L_0cf4;
        case 0xd2c: goto L_0d2c;
        case 0xd34: goto L_0d34;
        case 0xd50: goto L_0d50;
        case 0xd90: goto L_0d90;
        case 0xd98: goto L_0d98;
        case 0xdb0: goto L_0db0;
        case 0xdb8: goto L_0db8;
        case 0xde0: goto L_0de0;
        case 0xe2c: goto L_0e2c;
        case 0xe34: goto L_0e34;
        case 0xe70: goto L_0e70;
        case 0xe78: goto L_0e78;
        case 0xe90: goto L_0e90;
        case 0xed0: goto L_0ed0;
        case 0xed8: goto L_0ed8;
        case 0xef0: goto L_0ef0;
        case 0xef8: goto L_0ef8;
        case 0xf2c: goto L_0f2c;
        case 0xf34: goto L_0f34;
        case 0xf70: goto L_0f70;
        case 0xfb8: goto L_0fb8;
        case 0xfc4: goto L_0fc4;
        case 0xfe0: goto L_0fe0;
        case 0x1020: goto L_1020;
        case 0x1028: goto L_1028;
        case 0x1040: goto L_1040;
        case 0x1048: goto L_1048;
        case 0x107c: goto L_107c;
        case 0x1084: goto L_1084;
        case 0x10c4: goto L_10c4;
        case 0x10fc: goto L_10fc;
        case 0x1108: goto L_1108;
        case 0x1150: goto L_1150;
        case 0x1158: goto L_1158;
        case 0x11a4: goto L_11a4;
        case 0x11b8: goto L_11b8;
        case 0x120c: goto L_120c;
        case 0x1214: goto L_1214;
        case 0x1220: goto L_1220;
        case 0x1268: goto L_1268;
        case 0x1280: goto L_1280;
        case 0x12c0: goto L_12c0;
        case 0x12c8: goto L_12c8;
        case 0x12e0: goto L_12e0;
        case 0x12e8: goto L_12e8;
        case 0x1310: goto L_1310;
        case 0x1338: goto L_1338;
        case 0x1344: goto L_1344;
        case 0x134c: goto L_134c;
        case 0x1354: goto L_1354;
        case 0x1358: goto L_1358;
        case 0x1370: goto L_1370;
        case 0x1380: goto L_1380;
        case 0x138c: goto L_138c;
        case 0x1394: goto L_1394;
        case 0x139c: goto L_139c;
        case 0x13a0: goto L_13a0;
        case 0x13c0: goto L_13c0;
        case 0x1404: goto L_1404;
        case 0x1410: goto L_1410;
        case 0x1428: goto L_1428;
        case 0x1430: goto L_1430;
        case 0x1460: goto L_1460;
        case 0x1468: goto L_1468;
        case 0x149c: goto L_149c;
        case 0x14a4: goto L_14a4;
        case 0x14b0: goto L_14b0;
        case 0x14c4: goto L_14c4;
        case 0x14cc: goto L_14cc;
        case 0x14d0: goto L_14d0;
        case 0x14d4: goto L_14d4;
        case 0x14e8: goto L_14e8;
        case 0x14ec: goto L_14ec;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffd30u);
        st<uint64_t>(call, (r[29].uw[0] + 0x270u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x230u), r[16].ud[0]);
        r[20].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x1e8u), r[5].uw[0]);
        r[16].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x2c0u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x2b0u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x2a0u), r[23].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x290u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x280u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x260u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x250u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x240u), r[17].ud[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1e4u), r[4].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x40))) // localeconv
            return;
    L_0040:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        st<uint32_t>(call, (r[29].uw[0] + 0x1f8u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[3].ud[0] = ld<uint16_t>(call, (r[2].uw[0] + 0xcu));
        r[2].ud[0] = r[3].ud[0] & 0x8ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x1d8u), r[0].uw[0]);
            if (c)
            {
                goto L_006c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x10u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[3].ud[0] = r[3].ud[0] & 0x1aull;
            if (c)
            {
                goto L_0088;
            }
        }
    L_006c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        if (call.callGuest(8, call.callee(1), call.at(0x74))) // __swsetup
            return;
    L_0074:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
            if (c)
            {
                goto L_14e8;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[3].ud[0] = ld<uint16_t>(call, (r[5].uw[0] + 0xcu));
        r[3].ud[0] = r[3].ud[0] & 0x1aull;
    L_0088:
        r[2].ud[0] = sx(r[0].uw[0] + 0xau);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_00b8;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[6].uw[0] + 0xeu))));
        {
            const bool c = r[2].sd[0] < 0;
            r[4].ud[0] = r[6].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00b8;
            }
        }
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[20].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0xb0))) // __sbprintf
            return;
    L_00b0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x2c0u));
        goto L_14ec;
    L_00b8:
        r[2].ud[0] = sx(r[29].uw[0] + 0x1d4u);
        r[3].ud[0] = sx(r[29].uw[0] + 0x1d8u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[17].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[16].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1f0u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x218u), r[2].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x21cu), r[3].uw[0]);
    L_00e0:
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[18].ud[0] = sx(r[0].uw[0] + 0x25u);
    L_00e8:
        r[5].ud[0] = sx(call.hi(3));
        r[6].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(3))));
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(4))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x218u)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[8].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x21cu)));
        if (call.callGuest(8, call.callee(5), call.at(0x108))) // _mbtowc_r
            return;
    L_0108:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].sd[0] <= 0;
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
            if (c)
            {
                goto L_012c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1d4u)));
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        {
            const bool c = r[2].ud[0] != r[18].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[3].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xe8)))
                    return;
                goto L_00e8;
            }
        }
        r[3].ud[0] = sx(r[3].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[3].uw[0]);
    L_012c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[18].ud[0] = sx(r[4].uw[0] - r[19].uw[0]);
        {
            const bool c = r[18].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0188;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[18].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[18].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_017c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(6), call.at(0x174))) // __sprint
            return;
    L_0174:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_017c:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
        r[5].ud[0] = sx(r[5].uw[0] + r[18].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1f0u), r[5].uw[0]);
    L_0188:
        {
            const bool c = r[16].sd[0] <= 0;
            r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
            if (c)
            {
                goto L_14b0;
            }
        }
        r[30].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x20cu), r[0].uw[0]);
        r[18].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x1f4u), r[0].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[6].uw[0]);
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[0].uw[0]));
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        goto L_01c4;
    L_01b4:
        r[4].ud[0] = ld<uint8_t>(call, r[2].uw[0]);
        goto L_01c4;
    L_01bc:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
    L_01c0:
        r[4].ud[0] = ld<uint8_t>(call, r[3].uw[0]);
    L_01c4:
        r[2].ud[0] = sx(r[4].uw[0] << 24);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[23].ud[0] = sx(static_cast<uint32_t>(r[2].sw[0] >> 24));
        r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[4].uw[0]);
    L_01d8:
        r[3].ud[0] = sx(r[23].uw[0] + 0xffffffe0u);
        r[2].ud[0] = r[3].ud[0] < 0x59ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(7));
            if (c)
            {
                goto L_08bc;
            }
        }
        r[3].ud[0] = sx(r[3].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(7));
        r[3].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const uint32_t target = r[4].uw[0];
            switch (target - call.entry()) /* a jump table */
            {
            case 0x200: goto L_0200;
            case 0x8bc: goto L_08bc;
            case 0x218: goto L_0218;
            case 0x228: goto L_0228;
            case 0x24c: goto L_024c;
            case 0x240: goto L_0240;
            case 0x260: goto L_0260;
            case 0x2ec: goto L_02ec;
            case 0x2f8: goto L_02f8;
            case 0x3b4: goto L_03b4;
            case 0x3fc: goto L_03fc;
            case 0x330: goto L_0330;
            case 0x610: goto L_0610;
            case 0x6c0: goto L_06c0;
            case 0x6f8: goto L_06f8;
            case 0x394: goto L_0394;
            case 0x3b8: goto L_03b8;
            case 0x340: goto L_0340;
            case 0x350: goto L_0350;
            case 0x5c4: goto L_05c4;
            case 0x614: goto L_0614;
            case 0x648: goto L_0648;
            case 0x384: goto L_0384;
            case 0x66c: goto L_066c;
            case 0x6c4: goto L_06c4;
            case 0x704: goto L_0704;
            default: break;
            }
            call.jumpGuest(target);
            return;
        }
    L_0200:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, (r[29].uw[0] + 0x1d1u))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1b4)))
                    return;
                goto L_01b4;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x20u);
        goto L_0254;
    L_0218:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x1ull;
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0228:
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        {
            const bool c = r[2].sd[0] >= 0;
            st<uint32_t>(call, (r[29].uw[0] + 0x1f4u), r[2].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1bc)))
                    return;
                goto L_01bc;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] - r[2].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x1f4u), r[2].uw[0]);
    L_0240:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x4ull;
        if (call.checkpoint(32, call.at(0x1c0)))
            return;
        goto L_01c0;
    L_024c:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2bu);
    L_0254:
        r[4].ud[0] = ld<uint8_t>(call, r[5].uw[0]);
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[2].uw[0]));
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0260:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2au);
        r[23].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[6].uw[0])));
        r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
        {
            const bool c = r[23].ud[0] != r[2].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[6].uw[0]);
            if (c)
            {
                goto L_0298;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[2].ud[0] = sx(r[0].uw[0] + 0xfffffffeu);
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        r[18].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        r[2].ud[0] = r[2].sd[0] < r[16].sd[0] ? 1u : 0u;
        if (r[2].ud[0] != 0)
            r[18].ud[0] = r[16].ud[0];
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0298:
        r[2].ud[0] = sx(r[23].uw[0] + 0xffffffd0u);
        r[2].ud[0] = r[2].ud[0] < 0xaull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_02d8;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0xau);
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[3].uw[0]);
    L_02b0:
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffd0u);
        r[16].ud[0] = sx(r[2].uw[0] + r[23].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[23].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[2].uw[0])));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[2].uw[0]);
        r[2].ud[0] = sx(r[23].uw[0] + 0xffffffd0u);
        r[2].ud[0] = r[2].ud[0] < 0xaull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[3].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x2b0)))
                    return;
                goto L_02b0;
            }
        }
    L_02d8:
        r[2].ud[0] = sx(r[0].uw[0] + 0xfffffffeu);
        r[18].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].sd[0] < r[16].sd[0] ? 1u : 0u;
        if (r[2].ud[0] != 0)
            r[18].ud[0] = r[16].ud[0];
        if (call.checkpoint(32, call.at(0x1d8)))
            return;
        goto L_01d8;
    L_02ec:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x80ull;
        if (call.checkpoint(32, call.at(0x1c0)))
            return;
        goto L_01c0;
    L_02f8:
        r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[0].uw[0] + 0xau);
    L_0300:
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[3].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffd0u);
        r[16].ud[0] = sx(r[2].uw[0] + r[23].uw[0]);
        r[23].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[4].uw[0])));
        r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[23].uw[0] + 0xffffffd0u);
        r[2].ud[0] = r[2].ud[0] < 0xaull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[4].uw[0]);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x300)))
                    return;
                goto L_0300;
            }
        }
        st<uint32_t>(call, (r[29].uw[0] + 0x1f4u), r[16].uw[0]);
        if (call.checkpoint(32, call.at(0x1d8)))
            return;
        goto L_01d8;
    L_0330:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x8ull;
        r[4].ud[0] = ld<uint8_t>(call, r[5].uw[0]);
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0340:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x40ull;
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0350:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[2].uw[0])));
        r[2].ud[0] = sx(r[0].uw[0] + 0x6cu);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[4].ud[0] = ld<uint8_t>(call, r[5].uw[0]);
            if (c)
            {
                goto L_037c;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x1u);
        r[30].ud[0] = r[30].ud[0] | 0x20ull;
        st<uint32_t>(call, (r[29].uw[0] + 0x1ecu), r[5].uw[0]);
        r[4].ud[0] = ld<uint8_t>(call, r[5].uw[0]);
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_037c:
        r[30].ud[0] = r[30].ud[0] | 0x10ull;
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0384:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1ecu)));
        r[30].ud[0] = r[30].ud[0] | 0x20ull;
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        if (call.checkpoint(32, call.at(0x1c4)))
            return;
        goto L_01c4;
    L_0394:
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[19].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[2].ud[0] = ld<uint8_t>(call, (r[20].uw[0] + 0xfffffff8u));
        r[21].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[0].uw[0]));
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        st<uint8_t>(call, (r[29].uw[0] + 0x60u), static_cast<uint8_t>(r[2].uw[0]));
        goto L_08d4;
    L_03b4:
        r[30].ud[0] = r[30].ud[0] | 0x10ull;
    L_03b8:
        r[2].ud[0] = r[30].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x40ull;
            if (c)
            {
                goto L_03d0;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[16].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_03e4;
    L_03d0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
            if (c)
            {
                goto L_03e0;
            }
        }
        r[16].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[20].uw[0] + 0xfffffff8u))));
        goto L_03e4;
    L_03e0:
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
    L_03e4:
        {
            const bool c = r[16].sd[0] >= 0;
            r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0754;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2du);
        r[16].ud[0] = r[0].ud[0] - r[16].ud[0];
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[2].uw[0]));
        goto L_0754;
    L_03fc:
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        {
            const bool c = r[18].ud[0] != r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x67u);
            if (c)
            {
                goto L_0410;
            }
        }
        r[18].ud[0] = sx(r[0].uw[0] + 0x6u);
        goto L_0428;
    L_0410:
        {
            const bool c = r[23].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x47u);
            if (c)
            {
                goto L_0420;
            }
        }
        {
            const bool c = r[23].ud[0] != r[2].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x8ull;
            if (c)
            {
                goto L_042c;
            }
        }
    L_0420:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (r[18].ud[0] == 0)
            r[18].ud[0] = r[2].ud[0];
    L_0428:
        r[2].ud[0] = r[30].ud[0] & 0x8ull;
    L_042c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
            if (c)
            {
                goto L_0440;
            }
        }
        r[2].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        st<uint64_t>(call, (r[29].uw[0] + 0x200u), r[2].ud[0]);
        goto L_0448;
    L_0440:
        r[3].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        st<uint64_t>(call, (r[29].uw[0] + 0x200u), r[3].ud[0]);
    L_0448:
        r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
        if (call.callGuest(8, call.callee(8), call.at(0x450))) // isinf
            return;
    L_0450:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
            if (c)
            {
                goto L_0480;
            }
        }
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(9), call.at(0x460))) // dpcmp
            return;
    L_0460:
        {
            const bool c = r[2].sd[0] >= 0;
            r[2].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_0474;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x2du);
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[2].uw[0]));
        r[2].ud[0] = sx(call.hi(10));
    L_0474:
        r[21].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[19].ud[0] = sx(r[2].uw[0] + call.lo(11));
        goto L_08d0;
    L_0480:
        r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
        if (call.callGuest(8, call.callee(12), call.at(0x488))) // isnan
            return;
    L_0488:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(13));
            if (c)
            {
                goto L_049c;
            }
        }
        r[21].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[19].ud[0] = sx(r[2].uw[0] + call.lo(13));
        goto L_08d0;
    L_049c:
        r[30].ud[0] = r[30].ud[0] | 0x100ull;
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e4u)));
        r[5].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
        r[6].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[30].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[29].uw[0] + 0x1d0u);
        r[9].ud[0] = sx(r[29].uw[0] + 0x1dcu);
        r[10].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[11].ud[0] = sx(r[29].uw[0] + 0x1e0u);
        if (call.callGuest(8, call.callee(14), call.at(0x4c4))) // cvt
            return;
    L_04c4:
        r[19].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] + 0x67u);
        {
            const bool c = r[23].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x47u);
            if (c)
            {
                goto L_04dc;
            }
        }
        {
            const bool c = r[23].ud[0] != r[2].ud[0];
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
            if (c)
            {
                goto L_0508;
            }
        }
    L_04dc:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[2].ud[0] = r[5].sd[0] < -3ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = r[23].ud[0] ^ 0x67ull;
            if (c)
            {
                goto L_04f8;
            }
        }
        r[2].ud[0] = r[18].sd[0] < r[5].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[23].ud[0] = sx(r[0].uw[0] + 0x67u);
                goto L_0508;
            }
        }
    L_04f8:
        r[2].ud[0] = sx(r[0].uw[0] + 0x65u);
        r[3].ud[0] = sx(r[0].uw[0] + 0x45u);
        r[23].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (r[4].ud[0] != 0)
            r[23].ud[0] = r[3].ud[0];
    L_0508:
        r[2].ud[0] = r[23].sd[0] < 102ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[5].uw[0] + 0xffffffffu);
            if (c)
            {
                goto L_0554;
            }
        }
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x1dcu), r[2].uw[0]);
        r[6].ud[0] = r[23].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(15), call.at(0x528))) // exponent
            return;
    L_0528:
        st<uint32_t>(call, (r[29].uw[0] + 0x208u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x208u)));
        r[3].ud[0] = r[2].sd[0] < 2ll ? 1u : 0u;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[21].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
            if (c)
            {
                goto L_054c;
            }
        }
        r[2].ud[0] = r[30].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, (r[29].uw[0] + 0x1d0u))));
            if (c)
            {
                goto L_05b0;
            }
        }
    L_054c:
        r[21].ud[0] = sx(r[21].uw[0] + 0x1u);
        goto L_05ac;
    L_0554:
        r[2].ud[0] = sx(r[0].uw[0] + 0x66u);
        {
            const bool c = r[23].ud[0] != r[2].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
            if (c)
            {
                goto L_0588;
            }
        }
        {
            const bool c = r[5].sd[0] <= 0;
            r[21].ud[0] = sx(r[18].uw[0] + 0x2u);
            if (c)
            {
                goto L_05ac;
            }
        }
        {
            const bool c = r[18].ud[0] != r[0].ud[0];
            r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_057c;
            }
        }
        r[2].ud[0] = r[30].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, (r[29].uw[0] + 0x1d0u))));
            if (c)
            {
                goto L_05b0;
            }
        }
    L_057c:
        r[2].ud[0] = sx(r[5].uw[0] + 0x1u);
        r[21].ud[0] = sx(r[2].uw[0] + r[18].uw[0]);
        goto L_05ac;
    L_0588:
        r[2].ud[0] = r[5].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x1ull;
            if (c)
            {
                goto L_059c;
            }
        }
        r[21].ud[0] = sx(r[5].uw[0] + r[2].uw[0]);
        goto L_05ac;
    L_059c:
        {
            const bool c = r[5].sd[0] > 0;
            r[21].ud[0] = sx(r[3].uw[0] + 0x1u);
            if (c)
            {
                goto L_05ac;
            }
        }
        r[2].ud[0] = sx(r[3].uw[0] + 0x2u);
        r[21].ud[0] = sx(r[2].uw[0] - r[5].uw[0]);
    L_05ac:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, (r[29].uw[0] + 0x1d0u))));
    L_05b0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x2du);
            if (c)
            {
                goto L_08d0;
            }
        }
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[2].uw[0]));
        goto L_08d4;
    L_05c4:
        r[2].ud[0] = r[30].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
            if (c)
            {
                goto L_05e0;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        st<uint64_t>(call, r[2].uw[0], r[5].ud[0]);
        if (call.checkpoint(32, call.at(0xe0)))
            return;
        goto L_00e0;
    L_05e0:
        r[2].ud[0] = r[30].ud[0] & 0x40ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
            if (c)
            {
                goto L_05fc;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        st<uint16_t>(call, r[2].uw[0], static_cast<uint16_t>(r[6].uw[0]));
        if (call.checkpoint(32, call.at(0xe0)))
            return;
        goto L_00e0;
    L_05fc:
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
        if (call.checkpoint(32, call.at(0xe0)))
            return;
        goto L_00e0;
    L_0610:
        r[30].ud[0] = r[30].ud[0] | 0x10ull;
    L_0614:
        r[2].ud[0] = r[30].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x40ull;
            if (c)
            {
                goto L_062c;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[16].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_0640;
    L_062c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
            if (c)
            {
                goto L_063c;
            }
        }
        r[16].ud[0] = ld<uint16_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_0640;
    L_063c:
        r[16].ud[0] = ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u));
    L_0640:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0750;
    L_0648:
        r[2].ud[0] = sx(call.hi(16));
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(16));
        r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint32_t>(call, (r[29].uw[0] + 0x214u), r[2].uw[0]);
        r[30].ud[0] = r[30].ud[0] | 0x2ull;
        r[23].ud[0] = sx(r[0].uw[0] + 0x78u);
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        goto L_0750;
    L_066c:
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u)));
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(17));
            if (c)
            {
                goto L_0680;
            }
        }
        r[19].ud[0] = sx(r[2].uw[0] + call.lo(17));
    L_0680:
        {
            const bool c = r[18].sd[0] < 0;
            r[4].ud[0] = r[19].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_06b0;
            }
        }
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(18), call.at(0x694))) // memchr
            return;
    L_0694:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[21].ud[0] = sx(r[2].uw[0] - r[19].uw[0]);
            if (c)
            {
                goto L_06a8;
            }
        }
        r[2].ud[0] = r[18].sd[0] < r[21].sd[0] ? 1u : 0u;
        if (r[2].ud[0] != 0)
            r[21].ud[0] = r[18].ud[0];
        goto L_08cc;
    L_06a8:
        r[21].ud[0] = r[18].ud[0] + r[0].ud[0];
        goto L_08cc;
    L_06b0:
        r[4].ud[0] = r[19].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(19), call.at(0x6b8)))
            return;
    L_06b8:
        r[21].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_08cc;
    L_06c0:
        r[30].ud[0] = r[30].ud[0] | 0x10ull;
    L_06c4:
        r[2].ud[0] = r[30].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x40ull;
            if (c)
            {
                goto L_06dc;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[16].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_06f0;
    L_06dc:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
            if (c)
            {
                goto L_06ec;
            }
        }
        r[16].ud[0] = ld<uint16_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_06f0;
    L_06ec:
        r[16].ud[0] = ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u));
    L_06f0:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        goto L_0750;
    L_06f8:
        r[2].ud[0] = sx(call.hi(20));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(20));
        goto L_070c;
    L_0704:
        r[2].ud[0] = sx(call.hi(21));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(21));
    L_070c:
        st<uint32_t>(call, (r[29].uw[0] + 0x214u), r[2].uw[0]);
        r[2].ud[0] = r[30].ud[0] & 0x10ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x40ull;
            if (c)
            {
                goto L_0728;
            }
        }
        r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
        r[16].ud[0] = ld<uint64_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_073c;
    L_0728:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[20].ud[0] = sx(r[20].uw[0] + 0x8u);
            if (c)
            {
                goto L_0738;
            }
        }
        r[16].ud[0] = ld<uint16_t>(call, (r[20].uw[0] + 0xfffffff8u));
        goto L_073c;
    L_0738:
        r[16].ud[0] = ld<uint32_t>(call, (r[20].uw[0] + 0xfffffff8u));
    L_073c:
        r[3].ud[0] = r[30].ud[0] & 0x1ull;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (c)
            {
                goto L_0750;
            }
        }
        r[2].ud[0] = r[30].ud[0] | 0x2ull;
        if (r[16].ud[0] != 0)
            r[30].ud[0] = r[2].ud[0];
    L_0750:
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[0].uw[0]));
    L_0754:
        {
            const bool c = r[18].sd[0] < 0;
            st<uint32_t>(call, (r[29].uw[0] + 0x20cu), r[18].uw[0]);
            if (c)
            {
                goto L_0764;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffff7fu);
        r[30].ud[0] = r[30].ud[0] & r[2].ud[0];
    L_0764:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[19].ud[0] = sx(r[29].uw[0] + 0x1bcu);
            if (c)
            {
                goto L_0778;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20cu)));
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
            if (c)
            {
                goto L_08a8;
            }
        }
    L_0778:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[16].ud[0] < 0xaull ? 1u : 0u;
            if (c)
            {
                goto L_07fc;
            }
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (c)
            {
                goto L_07b0;
            }
        }
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(call.hi(22));
            if (c)
            {
                goto L_086c;
            }
        }
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[19].ud[0] = sx(r[2].uw[0] + call.lo(22));
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
        r[4].ud[0] = r[19].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(23), call.at(0x7a8)))
            return;
    L_07a8:
        r[21].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_08d8;
    L_07b0:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[21].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[3].ud[0] = r[30].ud[0] & 0x1ull;
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
    L_07c0:
        r[2].ud[0] = r[16].ud[0] & 0x7ull;
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] + 0x30ull;
        r[16].ud[0] = r[16].ud[0] >> 3;
        r[2].ud[0] = r[2].ud[0] & 0xffull;
        st<uint8_t>(call, r[19].uw[0], static_cast<uint8_t>(r[2].uw[0]));
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x7c0)))
                    return;
                goto L_07c0;
            }
        }
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(r[0].uw[0] + 0x30u);
            if (c)
            {
                goto L_08b0;
            }
        }
        {
            const bool c = r[2].ud[0] == r[3].ud[0];
            r[2].ud[0] = sx(r[19].uw[0] + 0xfffffea4u);
            if (c)
            {
                goto L_08b4;
            }
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
        st<uint8_t>(call, r[19].uw[0], static_cast<uint8_t>(r[3].uw[0]));
        goto L_08b0;
    L_07fc:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
            if (c)
            {
                goto L_0850;
            }
        }
        r[21].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
    L_0810:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[0].uw[0] + 0xau);
        if (call.callGuest(8, call.callee(24), call.at(0x81c))) // __umoddi3
            return;
    L_081c:
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] + 0x30ull;
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[2].ud[0] & 0xffull;
        r[5].ud[0] = sx(r[0].uw[0] + 0xau);
        st<uint8_t>(call, r[19].uw[0], static_cast<uint8_t>(r[2].uw[0]));
        if (call.callGuest(8, call.callee(25), call.at(0x838))) // __udivdi3
            return;
    L_0838:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[16].ud[0] < 0xaull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[16].ud[0] + 0x30ull;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x810)))
                    return;
                goto L_0810;
            }
        }
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
        goto L_0860;
    L_0850:
        r[21].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
        r[2].ud[0] = r[16].ud[0] + 0x30ull;
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
    L_0860:
        r[2].ud[0] = r[2].ud[0] & 0xffull;
        st<uint8_t>(call, r[19].uw[0], static_cast<uint8_t>(r[2].uw[0]));
        goto L_08b0;
    L_086c:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[21].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
    L_0878:
        r[2].ud[0] = r[16].ud[0] & 0xfull;
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x214u)));
        r[2].ud[0] = r[2].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[19].ud[0] = sx(r[19].uw[0] + 0xffffffffu);
        r[2].ud[0] = sx(r[6].uw[0] + r[2].uw[0]);
        r[16].ud[0] = r[16].ud[0] >> 4;
        r[3].ud[0] = ld<uint8_t>(call, r[2].uw[0]);
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint8_t>(call, r[19].uw[0], static_cast<uint8_t>(r[3].uw[0]));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x878)))
                    return;
                goto L_0878;
            }
        }
        r[2].ud[0] = sx(r[19].uw[0] + 0xfffffea4u);
        goto L_08b4;
    L_08a8:
        r[21].ud[0] = sx(r[29].uw[0] + 0x60u);
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
    L_08b0:
        r[2].ud[0] = sx(r[19].uw[0] + 0xfffffea4u);
    L_08b4:
        r[21].ud[0] = sx(r[21].uw[0] - r[2].uw[0]);
        goto L_08d8;
    L_08bc:
        {
            const bool c = r[23].ud[0] == r[0].ud[0];
            r[19].ud[0] = sx(r[29].uw[0] + 0x60u);
            if (c)
            {
                goto L_14b0;
            }
        }
        st<uint8_t>(call, (r[29].uw[0] + 0x60u), static_cast<uint8_t>(r[23].uw[0]));
        r[21].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_08cc:
        st<uint8_t>(call, (r[29].uw[0] + 0x1d1u), static_cast<uint8_t>(r[0].uw[0]));
    L_08d0:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
    L_08d4:
        r[22].ud[0] = r[30].ud[0] & 0x84ull;
    L_08d8:
        st<uint32_t>(call, (r[29].uw[0] + 0x210u), r[21].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20cu)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20cu)));
        r[2].ud[0] = r[21].sd[0] < r[4].sd[0] ? 1u : 0u;
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, (r[29].uw[0] + 0x1d1u))));
        if (r[2].ud[0] == 0)
            r[5].ud[0] = r[21].ud[0];
        r[4].ud[0] = ld<uint8_t>(call, (r[29].uw[0] + 0x1d1u));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x210u), r[5].uw[0]);
            if (c)
            {
                goto L_0908;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x210u), r[5].uw[0]);
        goto L_0918;
    L_0908:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[2].ud[0] = r[30].ud[0] & 0x2ull;
        r[6].ud[0] = sx(r[2].uw[0] + r[6].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x210u), r[6].uw[0]);
    L_0918:
        {
            const bool c = r[22].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f4u)));
            if (c)
            {
                goto L_09f8;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[16].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_09f8;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(call.hi(26));
            if (c)
            {
                goto L_09a0;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        goto L_0944;
    L_0940:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
    L_0944:
        r[4].ud[0] = sx(r[6].uw[0] + 0x6320u);
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0990;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        st128(call, (r[29].uw[0] + 0x220u), &r[6]);
        if (call.callGuest(8, call.callee(27), call.at(0x984))) // __sprint
            return;
    L_0984:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            ld128(call, (r[29].uw[0] + 0x220u), &r[6]);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
    L_0990:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x940)))
                    return;
                goto L_0940;
            }
        }
    L_09a0:
        r[2].ud[0] = sx(r[6].uw[0] + 0x6320u);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_09f0;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(28), call.at(0x9dc))) // __sprint
            return;
    L_09dc:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[18].ud[0] = sx(r[29].uw[0] + 0x28u);
        r[4].ud[0] = ld<uint8_t>(call, (r[29].uw[0] + 0x1d1u));
        goto L_09f8;
    L_09f0:
        r[4].ud[0] = ld<uint8_t>(call, (r[29].uw[0] + 0x1d1u));
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
    L_09f8:
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0a38;
            }
        }
        r[4].ud[0] = sx(r[29].uw[0] + 0x1d1u);
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0a9c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        goto L_0a84;
    L_0a38:
        r[2].ud[0] = r[30].ud[0] & 0x2ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(r[0].uw[0] + 0x30u);
            if (c)
            {
                goto L_0aa0;
            }
        }
        st<uint8_t>(call, (r[29].uw[0] + 0x1c1u), static_cast<uint8_t>(r[23].uw[0]));
        st<uint8_t>(call, (r[29].uw[0] + 0x1c0u), static_cast<uint8_t>(r[3].uw[0]));
        r[2].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[3].ud[0] = sx(r[29].uw[0] + 0x1c0u);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[3].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[4].ud[0] = sx(r[4].uw[0] + 0x2u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[4].uw[0]);
        r[3].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0a9c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
    L_0a84:
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(29), call.at(0xa8c))) // __sprint
            return;
    L_0a8c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[18].ud[0] = sx(r[29].uw[0] + 0x28u);
        goto L_0aa0;
    L_0a9c:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
    L_0aa0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x80u);
        {
            const bool c = r[22].ud[0] != r[2].ud[0];
            r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20cu)));
            if (c)
            {
                goto L_0b7c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f4u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[16].ud[0] = sx(r[4].uw[0] - r[5].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_0b7c;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(30));
            if (c)
            {
                goto L_0b28;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        goto L_0ad4;
    L_0ad0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
    L_0ad4:
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(30));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0b18;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(31), call.at(0xb10))) // __sprint
            return;
    L_0b10:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0b18:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xad0)))
                    return;
                goto L_0ad0;
            }
        }
    L_0b28:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(32));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0b74;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(33), call.at(0xb64))) // __sprint
            return;
    L_0b64:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[18].ud[0] = sx(r[29].uw[0] + 0x28u);
        goto L_0b78;
    L_0b74:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
    L_0b78:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20cu)));
    L_0b7c:
        r[16].ud[0] = sx(r[6].uw[0] - r[21].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_0c40;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(34));
            if (c)
            {
                goto L_0bf0;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        goto L_0b9c;
    L_0b98:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
    L_0b9c:
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(34));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0be0;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(35), call.at(0xbd8))) // __sprint
            return;
    L_0bd8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0be0:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb98)))
                    return;
                goto L_0b98;
            }
        }
    L_0bf0:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(36));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0c3c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(37), call.at(0xc2c))) // __sprint
            return;
    L_0c2c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[18].ud[0] = sx(r[29].uw[0] + 0x28u);
        goto L_0c40;
    L_0c3c:
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
    L_0c40:
        r[2].ud[0] = r[30].ud[0] & 0x100ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = r[23].sd[0] < 102ll ? 1u : 0u;
                goto L_0c68;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[21].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[21].uw[0]);
        goto L_1370;
    L_0c68:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
            if (c)
            {
                goto L_11a4;
            }
        }
        r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(38), call.at(0xc7c))) // dpcmp
            return;
    L_0c7c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
            if (c)
            {
                goto L_0de0;
            }
        }
        r[2].ud[0] = sx(call.hi(39));
        r[16].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(39));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0cd0;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(40), call.at(0xcc8))) // __sprint
            return;
    L_0cc8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0cd0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[2].ud[0] = r[2].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
                goto L_0cf4;
            }
        }
        r[2].ud[0] = r[30].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x4ull;
            if (c)
            {
                goto L_13a0;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_0cf4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f8u)));
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_0d34;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(41), call.at(0xd2c))) // __sprint
            return;
    L_0d2c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0d34:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[16].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_139c;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(42));
            if (c)
            {
                goto L_0db0;
            }
        }
    L_0d50:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(42));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0d98;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(43), call.at(0xd90))) // __sprint
            return;
    L_0d90:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0d98:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[22].uw[0] + call.lo(44));
            if (c)
            {
                if (call.checkpoint(32, call.at(0xd50)))
                    return;
                goto L_0d50;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        goto L_0db8;
    L_0db0:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(45));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_0db8:
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
        goto L_1380;
    L_0de0:
        {
            const bool c = r[3].sd[0] > 0;
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
            if (c)
            {
                goto L_0f70;
            }
        }
        r[2].ud[0] = sx(call.hi(46));
        r[16].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(46));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0e34;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(47), call.at(0xe2c))) // __sprint
            return;
    L_0e2c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0e34:
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f8u)));
        st<uint32_t>(call, r[17].uw[0], r[3].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_0e78;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(48), call.at(0xe70))) // __sprint
            return;
    L_0e70:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0e78:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[16].ud[0] = sx(r[0].uw[0] - r[2].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_0f34;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(49));
            if (c)
            {
                goto L_0ef0;
            }
        }
    L_0e90:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(49));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0ed8;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(50), call.at(0xed0))) // __sprint
            return;
    L_0ed0:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0ed8:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[22].uw[0] + call.lo(51));
            if (c)
            {
                if (call.checkpoint(32, call.at(0xe90)))
                    return;
                goto L_0e90;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        goto L_0ef8;
    L_0ef0:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(52));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_0ef8:
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_0f34;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(53), call.at(0xf2c))) // __sprint
            return;
    L_0f2c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_0f34:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        r[5].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[5].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_139c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        goto L_138c;
    L_0f70:
        r[2].ud[0] = r[3].sd[0] < r[4].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[3].uw[0]);
                goto L_10c4;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[4].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_0fc4;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(54), call.at(0xfb8))) // __sprint
            return;
    L_0fb8:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
    L_0fc4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[16].ud[0] = sx(r[2].uw[0] - r[5].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_1084;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(55));
            if (c)
            {
                goto L_1040;
            }
        }
    L_0fe0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(55));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1028;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(56), call.at(0x1020))) // __sprint
            return;
    L_1020:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_1028:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[22].uw[0] + call.lo(57));
            if (c)
            {
                if (call.checkpoint(32, call.at(0xfe0)))
                    return;
                goto L_0fe0;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        goto L_1048;
    L_1040:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(58));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_1048:
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1084;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(59), call.at(0x107c))) // __sprint
            return;
    L_107c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_1084:
        r[2].ud[0] = r[30].ud[0] & 0x1ull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(60));
            if (c)
            {
                goto L_139c;
            }
        }
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(60));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[3].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
        goto L_1380;
    L_10c4:
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + r[5].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_1108;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(61), call.at(0x10fc))) // __sprint
            return;
    L_10fc:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
    L_1108:
        r[2].ud[0] = sx(call.hi(62));
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(62));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[3].uw[0]);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[19].ud[0] = sx(r[19].uw[0] + r[5].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1158;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(63), call.at(0x1150))) // __sprint
            return;
    L_1150:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_1158:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] - r[3].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1dcu)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] - r[5].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[4].uw[0]);
        r[3].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_139c;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        goto L_138c;
    L_11a4:
        r[2].ud[0] = r[2].sd[0] < 2ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x1ull;
            if (c)
            {
                goto L_11b8;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_1310;
            }
        }
    L_11b8:
        r[4].ud[0] = ld<uint8_t>(call, r[19].uw[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x2eu);
        st<uint8_t>(call, (r[29].uw[0] + 0x1c1u), static_cast<uint8_t>(r[2].uw[0]));
        r[3].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint8_t>(call, (r[29].uw[0] + 0x1c0u), static_cast<uint8_t>(r[4].uw[0]));
        r[2].ud[0] = sx(r[29].uw[0] + 0x1c0u);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[3].uw[0]);
        r[19].ud[0] = sx(r[19].uw[0] + 0x1u);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x2u);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1214;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(64), call.at(0x120c))) // __sprint
            return;
    L_120c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_1214:
        r[4].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x200u));
        r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(65), call.at(0x1220))) // dpcmp
            return;
    L_1220:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
            if (c)
            {
                goto L_1268;
            }
        }
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e0u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[5].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        {
            const bool c = r[5].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
            if (c)
            {
                goto L_1354;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        goto L_1344;
    L_1268:
        r[16].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_1354;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(call.hi(66));
            if (c)
            {
                goto L_12e0;
            }
        }
    L_1280:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(r[22].uw[0] + call.lo(66));
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_12c8;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(67), call.at(0x12c0))) // __sprint
            return;
    L_12c0:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_12c8:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[22].uw[0] + call.lo(68));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x1280)))
                    return;
                goto L_1280;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        goto L_12e8;
    L_12e0:
        r[2].ud[0] = sx(r[22].uw[0] + call.lo(69));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_12e8:
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
        goto L_1338;
    L_1310:
        st<uint32_t>(call, r[17].uw[0], r[19].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
    L_1338:
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x208u)));
            if (c)
            {
                goto L_1358;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
    L_1344:
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(70), call.at(0x134c))) // __sprint
            return;
    L_134c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_1354:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x208u)));
    L_1358:
        st<uint32_t>(call, r[17].uw[0], r[29].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[4].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
    L_1370:
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[2].uw[0]);
        r[4].ud[0] = r[3].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[3].uw[0]);
    L_1380:
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[30].ud[0] & 0x4ull;
            if (c)
            {
                goto L_13a0;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
    L_138c:
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(71), call.at(0x1394))) // __sprint
            return;
    L_1394:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
            if (c)
            {
                goto L_14d0;
            }
        }
    L_139c:
        r[2].ud[0] = r[30].ud[0] & 0x4ull;
    L_13a0:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f4u)));
            if (c)
            {
                goto L_1468;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[16].ud[0] = sx(r[5].uw[0] - r[6].uw[0]);
        {
            const bool c = r[16].sd[0] <= 0;
            r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
            if (c)
            {
                goto L_1468;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = sx(call.hi(73));
            if (c)
            {
                goto L_1428;
            }
        }
    L_13c0:
        r[2].ud[0] = sx(r[0].uw[0] + 0x10u);
        r[4].ud[0] = sx(r[6].uw[0] + 0x6320u);
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[2].uw[0]);
        r[17].ud[0] = sx(r[17].uw[0] + 0x8u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(r[3].uw[0] + 0x10u);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1410;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        st128(call, (r[29].uw[0] + 0x220u), &r[6]);
        if (call.callGuest(8, call.callee(72), call.at(0x1404))) // __sprint
            return;
    L_1404:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            ld128(call, (r[29].uw[0] + 0x220u), &r[6]);
            if (c)
            {
                goto L_14d0;
            }
        }
        r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
    L_1410:
        r[16].ud[0] = sx(r[16].uw[0] + 0xfffffff0u);
        r[2].ud[0] = r[16].sd[0] < 17ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[6].uw[0] + 0x6320u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x13c0)))
                    return;
                goto L_13c0;
            }
        }
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
        goto L_1430;
    L_1428:
        r[2].ud[0] = sx(r[6].uw[0] + call.lo(73));
        st<uint32_t>(call, (r[17].uw[0] + 0x4u), r[16].uw[0]);
    L_1430:
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x14u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] + r[16].uw[0]);
        r[4].ud[0] = r[2].sd[0] < 8ll ? 1u : 0u;
        st<uint32_t>(call, (r[29].uw[0] + 0x18u), r[3].uw[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[2].uw[0]);
            if (c)
            {
                goto L_1468;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(74), call.at(0x1460))) // __sprint
            return;
    L_1460:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
            if (c)
            {
                goto L_14d4;
            }
        }
    L_1468:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f4u)));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x210u)));
        r[2].ud[0] = r[3].sd[0] < r[4].sd[0] ? 1u : 0u;
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
        if (r[2].ud[0] == 0)
            r[4].ud[0] = r[5].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        r[6].ud[0] = sx(r[6].uw[0] + r[4].uw[0]);
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x1f0u), r[6].uw[0]);
            if (c)
            {
                goto L_14a4;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(75), call.at(0x149c))) // __sprint
            return;
    L_149c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
            if (c)
            {
                goto L_14d4;
            }
        }
    L_14a4:
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[0].uw[0]);
        r[17].ud[0] = sx(r[29].uw[0] + 0x20u);
        if (call.checkpoint(32, call.at(0xe0)))
            return;
        goto L_00e0;
    L_14b0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x18u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
            if (c)
            {
                goto L_14cc;
            }
        }
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(76), call.at(0x14c4))) // __sprint
            return;
    L_14c4:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
            if (c)
            {
                goto L_14d4;
            }
        }
    L_14cc:
        st<uint32_t>(call, (r[29].uw[0] + 0x14u), r[0].uw[0]);
    L_14d0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1e8u)));
    L_14d4:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x1f0u)));
        r[3].ud[0] = ld<uint16_t>(call, (r[2].uw[0] + 0xcu));
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[3].ud[0] = r[3].ud[0] & 0x40ull;
        if (r[3].ud[0] == 0)
            r[2].ud[0] = r[4].ud[0];
    L_14e8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x2c0u));
    L_14ec:
        r[30].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x2b0u));
        r[23].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x2a0u));
        r[22].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x290u));
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x280u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x270u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x260u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x250u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x240u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x230u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x2d0u);
            return;
        }
    }
    SHARED_RESUMES(_vfprintf_r_gcc, 0x40, 0x6c, 0x74, 0x88, 0xb0, 0xb8, 0xe0, 0xe8, 0x108, 0x12c, 0x174, 0x17c, 0x188,
                   0x1b4, 0x1bc, 0x1c0, 0x1c4, 0x1d8, 0x200, 0x218, 0x228, 0x240, 0x24c, 0x254, 0x260, 0x298, 0x2b0,
                   0x2d8, 0x2ec, 0x2f8, 0x300, 0x330, 0x340, 0x350, 0x37c, 0x384, 0x394, 0x3b4, 0x3b8, 0x3d0, 0x3e0,
                   0x3e4, 0x3fc, 0x410, 0x420, 0x428, 0x42c, 0x440, 0x448, 0x450, 0x460, 0x474, 0x480, 0x488, 0x49c,
                   0x4c4, 0x4dc, 0x4f8, 0x508, 0x528, 0x54c, 0x554, 0x57c, 0x588, 0x59c, 0x5ac, 0x5b0, 0x5c4, 0x5e0,
                   0x5fc, 0x610, 0x614, 0x62c, 0x63c, 0x640, 0x648, 0x66c, 0x680, 0x694, 0x6a8, 0x6b0, 0x6b8, 0x6c0,
                   0x6c4, 0x6dc, 0x6ec, 0x6f0, 0x6f8, 0x704, 0x70c, 0x728, 0x738, 0x73c, 0x750, 0x754, 0x764, 0x778,
                   0x7a8, 0x7b0, 0x7c0, 0x7fc, 0x810, 0x81c, 0x838, 0x850, 0x860, 0x86c, 0x878, 0x8a8, 0x8b0, 0x8b4,
                   0x8bc, 0x8cc, 0x8d0, 0x8d4, 0x8d8, 0x908, 0x918, 0x940, 0x944, 0x984, 0x990, 0x9a0, 0x9dc, 0x9f0,
                   0x9f8, 0xa38, 0xa84, 0xa8c, 0xa9c, 0xaa0, 0xad0, 0xad4, 0xb10, 0xb18, 0xb28, 0xb64, 0xb74, 0xb78,
                   0xb7c, 0xb98, 0xb9c, 0xbd8, 0xbe0, 0xbf0, 0xc2c, 0xc3c, 0xc40, 0xc68, 0xc7c, 0xcc8, 0xcd0, 0xcf4,
                   0xd2c, 0xd34, 0xd50, 0xd90, 0xd98, 0xdb0, 0xdb8, 0xde0, 0xe2c, 0xe34, 0xe70, 0xe78, 0xe90, 0xed0,
                   0xed8, 0xef0, 0xef8, 0xf2c, 0xf34, 0xf70, 0xfb8, 0xfc4, 0xfe0, 0x1020, 0x1028, 0x1040, 0x1048,
                   0x107c, 0x1084, 0x10c4, 0x10fc, 0x1108, 0x1150, 0x1158, 0x11a4, 0x11b8, 0x120c, 0x1214, 0x1220,
                   0x1268, 0x1280, 0x12c0, 0x12c8, 0x12e0, 0x12e8, 0x1310, 0x1338, 0x1344, 0x134c, 0x1354, 0x1358,
                   0x1370, 0x1380, 0x138c, 0x1394, 0x139c, 0x13a0, 0x13c0, 0x1404, 0x1410, 0x1428, 0x1430, 0x1460,
                   0x1468, 0x149c, 0x14a4, 0x14b0, 0x14c4, 0x14cc, 0x14d0, 0x14d4, 0x14e8, 0x14ec);

    // int atexit(void (*fn)(void)): registers fn in the reent's list of 32-entry blocks (r->_atexit; a new block
    // malloc'd when the top one is full); 0, or -1 when no block can be had. It calls malloc.
    // From TMB 0x21c268 atexit.
    SHARED_ROUTINE(atexit, SHARED_SIG(0x935d5cab43b63c91ull, 0x98), calls, v0, "gcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x44: goto L_0044;
        case 0x58: goto L_0058;
        case 0x70: goto L_0070;
        case 0x84: goto L_0084;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[16].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(0))));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x148u)));
        {
            const bool c = r[5].ud[0] != r[0].ud[0];
            r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_002c;
            }
        }
        r[5].ud[0] = sx(r[2].uw[0] + 0x14cu);
        st<uint32_t>(call, (r[2].uw[0] + 0x148u), r[5].uw[0]);
    L_002c:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
        r[2].ud[0] = r[4].sd[0] < 32ll ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[3].ud[0] = sx(r[4].uw[0] << 2);
            if (c)
            {
                goto L_0070;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x88u);
        if (call.callGuest(8, call.callee(1), call.at(0x44)))
            return;
    L_0044:
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[5].ud[0] != r[0].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(2))));
            if (c)
            {
                goto L_0058;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        goto L_0084;
    L_0058:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x148u)));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x148u), r[5].uw[0]);
        r[3].ud[0] = sx(r[4].uw[0] << 2);
    L_0070:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[5].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[17].uw[0]);
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[4].uw[0]);
    L_0084:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(atexit, 0x2c, 0x44, 0x58, 0x70, 0x84);

    // int finitef(float x): nonzero when x is finite: the exponent bits below all ones (sf_finite.c). A leaf (no
    // calls).
    // From TMB 0x216590 finitef. Matches VP2S 0x12dcc8 fn_12dcc8.
    SHARED_ROUTINE(finitef, SHARED_SIG(0x92b084b000d4fd36ull, 0x24), calls, v0, "gh")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        r[3].ud[0] = sx(f[12]);
        r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(call.hi(0));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        {
            r[2].ud[0] = sx(r[2].uw[0] >> 31);
            return;
        }
    }
}
