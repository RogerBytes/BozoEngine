// SPDX-License-Identifier: MIT
// Sony's crt0 and libkernel's C helpers (glue.c, thread.c): shared decomp routines (docs/specs/shared-decomp.md, step
// 3), written from TMB's code (SCUS_971.01): the generated code of each function, statement for statement (in TMB's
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

    // void _start(void): the ELF's entry: clears the bss, sets up the thread (InitThread syscall: gp, stack, heap),
    // FlushCache, main(argc, argv), Exit. It calls InitThread, FlushCache, main, Exit.
    // From TMB 0x100008 _start.
    SHARED_ROUTINE(_start, SHARED_SIG(0xe9c00a0488a4dd80ull, 0xa8), calls, none, "gggggggggccgct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x80: goto L_0080;
        case 0x88: goto L_0088;
        case 0xa0: goto L_00a0;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(1));
    L_0010:
        st128(call, r[2].uw[0], &r[0]);
        r[1].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1u : 0u;
        {
            const bool c = r[1].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[2].uw[0] + 0x10u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x10)))
                    return;
                goto L_0010;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[5].ud[0] = sx(call.hi(3));
        r[6].ud[0] = sx(call.hi(4));
        r[7].ud[0] = sx(call.hi(5));
        r[8].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(3));
        r[6].ud[0] = sx(r[6].uw[0] + call.lo(4));
        r[7].ud[0] = sx(r[7].uw[0] + call.lo(5));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(6));
        r[28].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[0].uw[0] + 0x3cu);
        call.ctx->pc = call.at(0x58);
        call.syscall(0x0);
        r[29].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(call.hi(7));
        r[5].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(7));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(8));
        r[3].ud[0] = sx(r[0].uw[0] + 0x3du);
        call.ctx->pc = call.at(0x74);
        call.syscall(0x0);
        if (call.callGuest(8, call.callee(9), call.at(0x80)))
            return;
    L_0080:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(10), call.at(0x88)))
            return;
    L_0088:
        call.ctx->pc = call.at(0x88);
        call.setInterrupts(true);
        r[2].ud[0] = sx(call.hi(11));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(11));
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[5].ud[0] = sx(r[2].uw[0] + 0x4u);
        if (call.callGuest(8, call.callee(12), call.at(0xa0))) // main
            return;
    L_00a0:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        call.tailCallRef(13);
        return; // Exit
        call.jumpGuest(call.at(0xa8));
        return; // falls through into the next function
    }
    SHARED_RESUMES(_start, 0x10, 0x80, 0x88, 0xa0);
    SHARED_WAITS(_start);

    // void _exit(int status): Exit. It calls Exit.
    // From TMB 0x1000b0 _exit.
    SHARED_ROUTINE(_exit_2130, SHARED_SIG(0x91dd106b08de1ec8ull, 0x8), calls, none, "t")
    {
        auto &r = call.ctx->r;
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        call.tailCallRef(0);
        return; // Exit
        call.jumpGuest(call.at(0x8));
        return; // falls through into the next function
    }
    SHARED_WAITS(_exit_2130);

    // void VSync2(void): waits for the next vblank: SetVSyncFlag, GS CSR's VSINT cleared, then a loop (checkpointed)
    // until CSR or the flag says it came. It calls SetVSyncFlag.
    // From TMB 0x223a60 VSync2.
    SHARED_ROUTINE(VSync2_2130, SHARED_SIG(0x1e18e6d2ef953bb5ull, 0x60), calls, none, "cggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x28: goto L_0028;
        case 0x48: goto L_0048;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[29].ud[0] | 0x8ull;
        if (call.callGuest(8, call.callee(0), call.at(0x14)))
            return;
    L_0014:
        r[2].ud[0] = sx(call.hi(1));
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[3].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
    L_0028:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        r[2].ud[0] = r[2].ud[0] & 0x4ull;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x4u);
            if (c)
            {
                goto L_0048;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x4u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
    L_0048:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[1].ud[0] = sx(call.hi(3));
        st<uint32_t>(call, (r[1].uw[0] + call.lo(3)), r[2].uw[0]);
        r[2].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x8u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(VSync2_2130, 0x14, 0x28, 0x48);

    // void *sbrk(ptrdiff_t incr): grows the heap up to EndOfHeap (DI/EI around it); ENOMEM past it. It calls
    // EndOfHeap, __errno.
    // From TMB 0x223bf8 sbrk. Matches VP2S 0x1378e0 fn_1378e0.
    SHARED_ROUTINE(sbrk_2130, SHARED_SIG(0x2436589968533f6dull, 0xac), calls, v0, "hhggcgcgg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x4c: goto L_004c;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x6c: goto L_006c;
        case 0x7c: goto L_007c;
        case 0x88: goto L_0088;
        case 0x94: goto L_0094;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx((call.ctx->pc = call.at(0x14), call.cop0Read(12)));
        r[2].ud[0] = sx(call.hi(0));
        r[17].ud[0] = r[17].ud[0] & r[2].ud[0];
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[18].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_004c;
            }
        }
    L_0028:
        call.ctx->pc = call.at(0x28);
        call.setInterrupts(false);
        /* no caches, no pipeline to drain */
    r[2].ud[0] = sx((call.ctx->pc = call.at(0x30), call.cop0Read(12)));
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(2))));
        goto L_0050;
    L_004c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(3))));
    L_0050:
        r[16].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0x58)))
            return;
    L_0058:
        r[2].ud[0] = r[2].ud[0] < r[16].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(5))));
            if (c)
            {
                goto L_0088;
            }
        }
        if (call.callGuest(8, call.callee(6), call.at(0x6c))) // __errno
            return;
    L_006c:
        r[3].ud[0] = sx(r[0].uw[0] + 0xcu);
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[2].uw[0], r[3].uw[0]);
            if (c)
            {
                goto L_007c;
            }
        }
        call.ctx->pc = call.at(0x78);
        call.setInterrupts(true);
    L_007c:
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(7));
        goto L_0094;
    L_0088:
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[18].uw[0] + call.lo(8)), r[16].uw[0]);
            if (c)
            {
                goto L_0094;
            }
        }
        call.ctx->pc = call.at(0x90);
        call.setInterrupts(true);
    L_0094:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(sbrk_2130, 0x28, 0x4c, 0x50, 0x58, 0x6c, 0x7c, 0x88, 0x94);

    // void topThread(void *arg): the helper thread of the interrupt-side thread calls: waits on its semaphore, then
    // runs the next request of its ring (rotate a ready queue, wake up or suspend a thread; an unknown one reported
    // with kprintf). It calls WaitSema, WakeupThread, RotateThreadReadyQueue, SuspendThread, kprintf.
    // From TMB 0x224360 topThread. Matches VP2S 0x137ee0 fn_137ee0.
    SHARED_ROUTINE(topThread_2130, SHARED_SIG(0x506cd20613ebe43eull, 0xd8), calls, none, "cggcccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        case 0x88: goto L_0088;
        case 0x98: goto L_0098;
        case 0xa0: goto L_00a0;
        case 0xa8: goto L_00a8;
        case 0xb0: goto L_00b0;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0xc8: goto L_00c8;
        case 0xd0: goto L_00d0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[22].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[18].ud[0] = sx(r[17].uw[0] + 0x8u);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        r[16].ud[0] = sx(r[17].uw[0] + 0x9u);
    L_0040:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[22].uw[0] + call.lo(1))));
        if (call.callGuest(8, call.callee(0), call.at(0x48)))
            return;
    L_0048:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[3].ud[0] = r[3].ud[0] & 0x1ffull;
        r[4].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[3].ud[0] = sx(r[3].uw[0] << 1);
        st<uint32_t>(call, r[17].uw[0], r[4].uw[0]);
        r[2].ud[0] = sx(r[18].uw[0] + r[3].uw[0]);
        r[6].ud[0] = sx(r[16].uw[0] + r[3].uw[0]);
        r[2].ud[0] = ld<uint8_t>(call, r[2].uw[0]);
        {
            const bool c = r[2].ud[0] == r[20].ud[0];
            r[5].ud[0] = r[2].sd[0] < 2ll ? 1u : 0u;
            if (c)
            {
                goto L_00a8;
            }
        }
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[21].uw[0] + call.lo(2));
            if (c)
            {
                goto L_0088;
            }
        }
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[6].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0098;
            }
        }
        goto L_00c8;
    L_0088:
        {
            const bool c = r[2].ud[0] == r[19].ud[0];
            r[3].ud[0] = sx(r[16].uw[0] + r[3].uw[0]);
            if (c)
            {
                goto L_00b8;
            }
        }
        goto L_00c8;
    L_0098:
        r[4].ud[0] = ld<uint8_t>(call, r[3].uw[0]);
        if (call.callGuest(8, call.callee(3), call.at(0xa0)))
            return;
    L_00a0:
        if (call.checkpoint(32, call.at(0x40)))
            return;
        goto L_0040;
    L_00a8:
        r[4].ud[0] = ld<uint8_t>(call, r[6].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0xb0)))
            return;
    L_00b0:
        if (call.checkpoint(32, call.at(0x40)))
            return;
        goto L_0040;
    L_00b8:
        r[4].ud[0] = ld<uint8_t>(call, r[3].uw[0]);
        if (call.callGuest(8, call.callee(5), call.at(0xc0)))
            return;
    L_00c0:
        if (call.checkpoint(32, call.at(0x40)))
            return;
        goto L_0040;
    L_00c8:
        if (call.callGuest(8, call.callee(6), call.at(0xd0))) // kprintf
            return;
    L_00d0:
        if (call.checkpoint(32, call.at(0x40)))
            return;
        goto L_0040;
        call.jumpGuest(call.at(0xd8));
        return; // falls through into the next function
    }
    SHARED_RESUMES(topThread_2130, 0x40, 0x48, 0x88, 0x98, 0xa0, 0xa8, 0xb0, 0xb8, 0xc0, 0xc8, 0xd0);
    SHARED_WAITS(topThread_2130);
}
