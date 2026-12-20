// SPDX-License-Identifier: MIT
// Sony's libpad (the request block sent to the IOP): shared decomp routines (docs/specs/shared-decomp.md, step 3),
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

    // int _send_to_iop(int port, int slot): sends a pad's request block to the IOP by SIF DMA (after the last one is
    // done), double-buffered. It calls sceSifDmaStat, printf, SyncDCache, sceSifSetDma.
    // From TMB 0x204e80 _send_to_iop.
    SHARED_ROUTINE(_send_to_iop_2130, SHARED_SIG(0x5b76bd02fdd384e6ull, 0x130), calls, v0, "gcgcgccgcgg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x58: goto L_0058;
        case 0x74: goto L_0074;
        case 0x7c: goto L_007c;
        case 0xa8: goto L_00a8;
        case 0xc8: goto L_00c8;
        case 0xec: goto L_00ec;
        case 0xf0: goto L_00f0;
        case 0x10c: goto L_010c;
        case 0x110: goto L_0110;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffe90u);
        r[3].ud[0] = sx(r[0].uw[0] + 0x1cu);
        st<uint64_t>(call, (r[29].uw[0] + 0x140u), r[20].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0x70u);
        st<uint64_t>(call, (r[29].uw[0] + 0x130u), r[19].ud[0]);
        r[20].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[19].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[2].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[20].uw[0], r[2].uw[0]);
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[19].uw[0], r[3].uw[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x150u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x120u), r[18].ud[0]);
        r[21].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x100u), r[16].ud[0]);
        r[18].ud[0] = sx(r[21].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x160u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x110u), r[17].ud[0]);
        r[16].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[5].ud[0] = sx(r[18].uw[0] + r[16].uw[0]);
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0xcu)));
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        if (call.callGuest(8, call.callee(1), call.at(0x58)))
            return;
    L_0058:
        {
            const bool c = r[2].sd[0] < 0;
            r[2].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_007c;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(2))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_010c;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(4));
        if (call.callGuest(8, call.callee(3), call.at(0x74)))
            return;
    L_0074:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x160u));
        goto L_0110;
    L_007c:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[2].ud[0] = sx(r[18].uw[0] + r[16].uw[0]);
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[5].ud[0] = sx(r[17].uw[0] + 0x20u);
        r[2].ud[0] = r[3].ud[0] & 0x1ull;
        st<uint32_t>(call, r[17].uw[0], r[3].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 5);
        r[16].ud[0] = sx(r[16].uw[0] + r[2].uw[0]);
        if (call.callGuest(8, call.callee(5), call.at(0xa8)))
            return;
    L_00a8:
        r[2].ud[0] = sx(r[0].uw[0] + 0x20u);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[16].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[17].uw[0]);
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[29].uw[0] + 0x8u), r[2].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0xcu), r[0].uw[0]);
        if (call.callGuest(8, call.callee(6), call.at(0xc8)))
            return;
    L_00c8:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[3].ud[0] = sx(r[0].uw[0] + 0x1cu);
            if (c)
            {
                goto L_00f0;
            }
        }
        r[2].ud[0] = sx(call.hi(7));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(7))));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(9));
            if (c)
            {
                goto L_00ec;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(9));
        if (call.callGuest(8, call.callee(8), call.at(0xec)))
            return;
    L_00ec:
        r[3].ud[0] = sx(r[0].uw[0] + 0x1cu);
    L_00f0:
        r[4].ud[0] = sx(r[0].uw[0] + 0x70u);
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[19].uw[0], r[3].uw[0]);
        r[4].ud[0] = bozo::mult(call.ctx->hi1, call.ctx->lo1, r[20].uw[0], r[4].uw[0]);
        r[2].ud[0] = sx(r[21].uw[0] + call.lo(10));
        r[3].ud[0] = sx(r[3].uw[0] + r[4].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[16].uw[0]);
    L_010c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x160u));
    L_0110:
        r[21].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x150u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x140u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x130u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x120u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x110u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x100u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x170u);
            return;
        }
    }
    SHARED_RESUMES(_send_to_iop_2130, 0x58, 0x74, 0x7c, 0xa8, 0xc8, 0xec, 0xf0, 0x10c, 0x110);
}
