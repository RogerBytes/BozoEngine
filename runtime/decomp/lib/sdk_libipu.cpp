// SPDX-License-Identifier: MIT
// Sony's libipu (the IPU's DMA state saved and restored, its sync): shared decomp routines
// (docs/specs/shared-decomp.md, step 3), written from TMB's code (SCUS_971.01): the generated code of each function,
// statement for statement (in TMB's lifter's form), every address of TMB's turned into a reference (call.ref, hi, lo,
// callee, tailCallRef, at). Each routine names the TMB function it was written from and the VP2S and DC functions
// whose signature it matches (docs/shared-decomp-matches.md).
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

    // void sceIpuStopDMA(sceIpuDmaEnv *env): stops the IPU's two DMA channels (DI, D_ENABLEW) and saves their
    // registers and the IPU's bit position. A leaf (no calls).
    // From TMB 0x20f2a8 sceIpuStopDMA.
    SHARED_ROUTINE(sceIpuStopDMA, SHARED_SIG(0x2aeb411a2cea8cacull, 0x17c), calls, none, "hhgggggggghhgggggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x8: goto L_0008;
        case 0xb0: goto L_00b0;
        case 0xd0: goto L_00d0;
        default: break;
        }
        r[8].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(call.hi(0));
    L_0008:
        call.ctx->pc = call.at(0x8);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0x10), call.cop0Read(12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x8)))
                    return;
                goto L_0008;
            }
        }
        r[6].ud[0] = sx(call.hi(2));
        r[3].ud[0] = sx(call.hi(1));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(2));
        r[5].ud[0] = sx(call.hi(3));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(3));
        r[7].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(call.hi(5));
        r[2].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[7].ud[0] = r[7].ud[0] | static_cast<uint64_t>(call.lo(4));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[7].uw[0], r[3].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        call.ctx->pc = call.at(0x68);
        call.setInterrupts(true);
        r[2].ud[0] = sx(call.hi(6));
        r[3].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(6));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(7));
        r[5].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[4].ud[0] = sx(call.hi(8));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(8));
        r[6].ud[0] = sx(call.hi(9));
        st<uint32_t>(call, r[8].uw[0], r[5].uw[0]);
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0x8u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0xcu), r[2].uw[0]);
    L_00b0:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[2].ud[0] = r[2].ud[0] & 0xf0ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb0)))
                    return;
                goto L_00b0;
            }
        }
        r[3].ud[0] = sx(call.hi(10));
    L_00d0:
        call.ctx->pc = call.at(0xd0);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0xd8), call.cop0Read(12)));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xd0)))
                    return;
                goto L_00d0;
            }
        }
        r[5].ud[0] = sx(call.hi(12));
        r[6].ud[0] = sx(call.hi(11));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(12));
        r[4].ud[0] = sx(call.hi(13));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(13));
        r[7].ud[0] = sx(call.hi(14));
        r[3].ud[0] = sx(call.hi(15));
        r[2].ud[0] = r[2].ud[0] | r[6].ud[0];
        r[7].ud[0] = r[7].ud[0] | static_cast<uint64_t>(call.lo(14));
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(15));
        st<uint32_t>(call, r[7].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        call.ctx->pc = call.at(0x12c);
        call.setInterrupts(true);
        r[2].ud[0] = sx(call.hi(16));
        r[3].ud[0] = sx(call.hi(17));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(16));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(17));
        r[6].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[4].ud[0] = sx(call.hi(18));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(18));
        r[5].ud[0] = sx(call.hi(19));
        st<uint32_t>(call, (r[8].uw[0] + 0x10u), r[6].uw[0]);
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(19));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0x14u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0x18u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        st<uint32_t>(call, (r[8].uw[0] + 0x1cu), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        {
            st<uint32_t>(call, (r[8].uw[0] + 0x20u), r[3].uw[0]);
            return;
        }
    }
    SHARED_RESUMES(sceIpuStopDMA, 0x8, 0xb0, 0xd0);

    // void sceIpuRestartDMA(sceIpuDmaEnv *env): restarts the IPU's DMA channels from a saved state. A leaf (no calls).
    // From TMB 0x20f428 sceIpuRestartDMA.
    SHARED_ROUTINE(sceIpuRestartDMA, SHARED_SIG(0x2c52e48db21aaf02ull, 0x1d0), calls, none, "gghhgggggggggghhgggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x70: goto L_0070;
        case 0xd0: goto L_00d0;
        case 0xd8: goto L_00d8;
        case 0x108: goto L_0108;
        case 0x168: goto L_0168;
        case 0x1c8: goto L_01c8;
        default: break;
        }
        r[8].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x1cu)));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x8u)));
        r[3].ud[0] = sx(r[2].uw[0] >> 8);
        r[12].ud[0] = r[2].ud[0] & 0x7full;
        r[2].ud[0] = sx(r[2].uw[0] >> 16);
        r[3].ud[0] = r[3].ud[0] & 0xfull;
        r[2].ud[0] = r[2].ud[0] & 0x3ull;
        r[5].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x10u)));
        r[11].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 4);
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            r[10].ud[0] = sx(r[5].uw[0] - r[2].uw[0]);
            if (c)
            {
                goto L_00d0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x14u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(0));
            if (c)
            {
                goto L_00d0;
            }
        }
        r[4].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(1));
        st<uint32_t>(call, r[2].uw[0], r[6].uw[0]);
        r[5].ud[0] = sx(call.hi(2));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x14u)));
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x18u)));
        r[9].ud[0] = r[3].ud[0] | 0x100ull;
    L_0070:
        call.ctx->pc = call.at(0x70);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0x78), call.cop0Read(12)));
        r[2].ud[0] = r[2].ud[0] & r[5].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x70)))
                    return;
                goto L_0070;
            }
        }
        r[6].ud[0] = sx(call.hi(4));
        r[7].ud[0] = sx(call.hi(3));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(4));
        r[5].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(5));
        r[3].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(6));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(7));
        st<uint32_t>(call, r[3].uw[0], r[9].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        call.ctx->pc = call.at(0xcc);
        call.setInterrupts(true);
    L_00d0:
        r[3].ud[0] = sx(call.hi(8));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(8));
    L_00d8:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0xd8)))
                    return;
                goto L_00d8;
            }
        }
        r[2].ud[0] = sx(call.hi(9));
        r[3].ud[0] = sx(call.hi(10));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(9));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(10));
        st<uint32_t>(call, r[2].uw[0], r[12].uw[0]);
    L_0108:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x108)))
                    return;
                goto L_0108;
            }
        }
        {
            const bool c = r[10].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_01c8;
            }
        }
        {
            const bool c = r[11].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_01c8;
            }
        }
        r[4].ud[0] = sx(call.hi(12));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(11));
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(12));
        st<uint32_t>(call, r[2].uw[0], r[10].uw[0]);
        r[3].ud[0] = sx(call.hi(13));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(13));
        r[5].ud[0] = sx(call.hi(14));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x4u)));
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[11].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0xcu)));
        r[8].ud[0] = r[2].ud[0] | 0x100ull;
    L_0168:
        call.ctx->pc = call.at(0x168);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0x170), call.cop0Read(12)));
        r[2].ud[0] = r[2].ud[0] & r[5].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x168)))
                    return;
                goto L_0168;
            }
        }
        r[6].ud[0] = sx(call.hi(16));
        r[7].ud[0] = sx(call.hi(15));
        r[6].ud[0] = r[6].ud[0] | static_cast<uint64_t>(call.lo(16));
        r[5].ud[0] = sx(call.hi(17));
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[5].ud[0] = r[5].ud[0] | static_cast<uint64_t>(call.lo(17));
        r[3].ud[0] = sx(call.hi(18));
        r[4].ud[0] = sx(call.hi(19));
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(18));
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        r[4].ud[0] = r[4].ud[0] | static_cast<uint64_t>(call.lo(19));
        st<uint32_t>(call, r[3].uw[0], r[8].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        r[2].ud[0] = r[2].ud[0] & r[4].ud[0];
        st<uint32_t>(call, r[5].uw[0], r[2].uw[0]);
        call.ctx->pc = call.at(0x1c4);
        call.setInterrupts(true);
    L_01c8:
        {
            return;
        }
    }
    SHARED_RESUMES(sceIpuRestartDMA, 0x70, 0xd0, 0xd8, 0x108, 0x168, 0x1c8);

    // int sceIpuSync(int mode, unsigned short timeout): waits for the IPU to be idle (mode 0), or says whether it is
    // busy. A leaf (no calls).
    // From TMB 0x20f5f8 sceIpuSync.
    SHARED_ROUTINE(sceIpuSync, SHARED_SIG(0x562f34d23eada789ull, 0x68), calls, v0, "gg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        case 0x28: goto L_0028;
        case 0x4c: goto L_004c;
        case 0x5c: goto L_005c;
        case 0x60: goto L_0060;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_001c;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        goto L_0060;
    L_001c:
        r[3].ud[0] = sx(call.hi(0));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(0));
    L_0028:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].sd[0] < 0;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[3].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_005c;
    L_004c:
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = sx(r[3].uw[0] >> 31);
    L_005c:
        r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
    L_0060:
        {
            return;
        }
    }
    SHARED_RESUMES(sceIpuSync, 0x1c, 0x28, 0x4c, 0x5c, 0x60);
}
