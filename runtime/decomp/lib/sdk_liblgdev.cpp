// SPDX-License-Identifier: MIT
// Logitech's liblgdev (the EE client of the USB wheel driver, lgdev.irx: RPC calls): shared decomp routines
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

    // int lgDevGetState(int dev): the state of a device (a warning if the library is not initialised). It calls
    // printf.
    // From TMB 0x20f990 lgDevGetState.
    SHARED_ROUTINE(lgDevGetState, SHARED_SIG(0x88192d222d3791e8ull, 0x30), calls, v0, "cgcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x20: goto L_0020;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[4].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x14)))
            return;
    L_0014:
        r[4].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(3));
        if (call.callGuest(8, call.callee(2), call.at(0x20)))
            return;
    L_0020:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(lgDevGetState, 0x14, 0x20);

    // int lgDevEnumHint(int hint): sets the enumeration hint. It calls printf.
    // From TMB 0x20f9c0 lgDevEnumHint.
    SHARED_ROUTINE(lgDevEnumHint, SHARED_SIG(0x98ef922327584121ull, 0x4c), calls, v0, "cgggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x24: goto L_0024;
        case 0x3c: goto L_003c;
        case 0x40: goto L_0040;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
            if (c)
            {
                goto L_0024;
            }
        }
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x18)))
            return;
    L_0018:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        goto L_0040;
    L_0024:
        r[5].ud[0] = sx(call.hi(3));
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(3))));
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
            if (c)
            {
                goto L_003c;
            }
        }
        st<uint32_t>(call, (r[5].uw[0] + call.lo(4)), r[0].uw[0]);
    L_003c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0040:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(lgDevEnumHint, 0x18, 0x24, 0x3c, 0x40);

    // int lgDevEnumerate(int index, lgDevInfo *info): the device at an index (RPC to the IOP module). It calls
    // lgDevASync, printf, sceSifCallRpc.
    // From TMB 0x20fa10 lgDevEnumerate.
    SHARED_ROUTINE(lgDevEnumerate, SHARED_SIG(0x7ced5b6316e63785ull, 0x100), calls, v0, "ccggggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x3c: goto L_003c;
        case 0x48: goto L_0048;
        case 0x7c: goto L_007c;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        case 0xe4: goto L_00e4;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // lgDevASync
            return;
    L_0028:
        {
            const bool c = r[18].ud[0] != r[0].ud[0];
            r[19].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0048;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x3c)))
            return;
    L_003c:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_00e4;
    L_0048:
        r[4].ud[0] = sx(call.hi(5));
        r[16].ud[0] = sx(r[19].uw[0] + call.lo(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[17].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x7c)))
            return;
    L_007c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_00d8;
            }
        }
        r[2].ud[0] = call.ldl((r[16].uw[0] + 0x27u), r[2].ud[0]);
        r[2].ud[0] = call.ldr((r[16].uw[0] + 0x20u), r[2].ud[0]);
        r[3].ud[0] = call.ldl((r[16].uw[0] + 0x2fu), r[3].ud[0]);
        r[3].ud[0] = call.ldr((r[16].uw[0] + 0x28u), r[3].ud[0]);
        r[4].ud[0] = call.ldl((r[16].uw[0] + 0x37u), r[4].ud[0]);
        r[4].ud[0] = call.ldr((r[16].uw[0] + 0x30u), r[4].ud[0]);
        call.sdl((r[18].uw[0] + 0x7u), r[2].ud[0]);
        call.sdr(r[18].uw[0], r[2].ud[0]);
        call.sdl((r[18].uw[0] + 0xfu), r[3].ud[0]);
        call.sdr((r[18].uw[0] + 0x8u), r[3].ud[0]);
        call.sdl((r[18].uw[0] + 0x17u), r[4].ud[0]);
        call.sdr((r[18].uw[0] + 0x10u), r[4].ud[0]);
        r[5].ud[0] = sx(call.hi(7));
        r[2].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(7))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
        r[3].ud[0] = r[3].ud[0] & r[2].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[4].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(8))));
        st<uint32_t>(call, (r[5].uw[0] + call.lo(9)), r[3].uw[0]);
        goto L_00e4;
    L_00d8:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(11));
        if (call.callGuest(8, call.callee(10), call.at(0xe0)))
            return;
    L_00e0:
        r[2].ud[0] = sx(call.hi(12));
    L_00e4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(lgDevEnumerate, 0x28, 0x3c, 0x48, 0x7c, 0xd8, 0xe0, 0xe4);

    // int lgDevOpen(int index, int *dev): opens a device (RPC). It calls lgDevASync, printf, sceSifCallRpc.
    // From TMB 0x20fb10 lgDevOpen.
    SHARED_ROUTINE(lgDevOpen, SHARED_SIG(0x089be098d3646865ull, 0xe4), calls, v0, "ccggggcgcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x3c: goto L_003c;
        case 0x48: goto L_0048;
        case 0x7c: goto L_007c;
        case 0x98: goto L_0098;
        case 0xbc: goto L_00bc;
        case 0xc4: goto L_00c4;
        case 0xc8: goto L_00c8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // lgDevASync
            return;
    L_0028:
        {
            const bool c = r[18].ud[0] != r[0].ud[0];
            r[19].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0048;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x3c)))
            return;
    L_003c:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_00c8;
    L_0048:
        r[4].ud[0] = sx(call.hi(5));
        r[16].ud[0] = sx(r[19].uw[0] + call.lo(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[17].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x7c)))
            return;
    L_007c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(13));
            if (c)
            {
                goto L_00bc;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        r[4].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(7));
        st<uint32_t>(call, r[18].uw[0], r[5].uw[0]);
        if (call.callGuest(8, call.callee(8), call.at(0x98)))
            return;
    L_0098:
        r[5].ud[0] = sx(call.hi(9));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(9))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(10))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(11)), r[3].uw[0]);
        goto L_00c8;
    L_00bc:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(13));
        if (call.callGuest(8, call.callee(12), call.at(0xc4)))
            return;
    L_00c4:
        r[2].ud[0] = sx(call.hi(14));
    L_00c8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(lgDevOpen, 0x28, 0x3c, 0x48, 0x7c, 0x98, 0xbc, 0xc4, 0xc8);

    // int lgDevClose(int dev): closes a device (RPC). It calls lgDevASync, sceSifCallRpc, printf.
    // From TMB 0x20fbf8 lgDevClose.
    SHARED_ROUTINE(lgDevClose, SHARED_SIG(0xa7b2168477e839d5ull, 0xa8), calls, v0, "cggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x58: goto L_0058;
        case 0x84: goto L_0084;
        case 0x8c: goto L_008c;
        case 0x90: goto L_0090;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[18].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // lgDevASync
            return;
    L_0024:
        r[17].ud[0] = sx(r[18].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[17].uw[0] + 0x8u), r[16].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x3u);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x58)))
            return;
    L_0058:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_0084;
            }
        }
        r[5].ud[0] = sx(call.hi(4));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(4))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + call.lo(5))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(6)), r[3].uw[0]);
        goto L_0090;
    L_0084:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        if (call.callGuest(8, call.callee(7), call.at(0x8c)))
            return;
    L_008c:
        r[2].ud[0] = sx(call.hi(9));
    L_0090:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(lgDevClose, 0x24, 0x58, 0x84, 0x8c, 0x90);

    // int lgDevGetDeviceProperty(int dev, int prop, void *value): reads a device property (RPC). It calls lgDevASync,
    // printf, sceSifCallRpc.
    // From TMB 0x20fca0 lgDevGetDeviceProperty.
    SHARED_ROUTINE(lgDevGetDeviceProperty, SHARED_SIG(0x701de76391b5a903ull, 0xe8), calls, v0, "ccggggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x44: goto L_0044;
        case 0x50: goto L_0050;
        case 0x88: goto L_0088;
        case 0xbc: goto L_00bc;
        case 0xc4: goto L_00c4;
        case 0xc8: goto L_00c8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // lgDevASync
            return;
    L_0030:
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            r[20].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0050;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x44)))
            return;
    L_0044:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_00c8;
    L_0050:
        r[4].ud[0] = sx(call.hi(5));
        r[16].ud[0] = sx(r[20].uw[0] + call.lo(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[17].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, (r[16].uw[0] + 0x10u), r[18].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x88)))
            return;
    L_0088:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_00bc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x14u)));
        r[6].ud[0] = sx(call.hi(7));
        r[5].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        st<uint32_t>(call, r[19].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(7))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(8))));
        r[3].ud[0] = r[3].ud[0] | r[4].ud[0];
        st<uint32_t>(call, (r[6].uw[0] + call.lo(9)), r[3].uw[0]);
        goto L_00c8;
    L_00bc:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(11));
        if (call.callGuest(8, call.callee(10), call.at(0xc4)))
            return;
    L_00c4:
        r[2].ud[0] = sx(call.hi(12));
    L_00c8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(lgDevGetDeviceProperty, 0x30, 0x44, 0x50, 0x88, 0xbc, 0xc4, 0xc8);

    // int lgDevSetDeviceProperty(int dev, int prop, const void *value): writes a device property (RPC). It calls
    // lgDevASync, sceSifCallRpc, printf.
    // From TMB 0x20fd88 lgDevSetDeviceProperty.
    SHARED_ROUTINE(lgDevSetDeviceProperty, SHARED_SIG(0x56c8254b82baf1fcull, 0xc8), calls, v0, "cggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0x70: goto L_0070;
        case 0x9c: goto L_009c;
        case 0xa4: goto L_00a4;
        case 0xa8: goto L_00a8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[18].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[20].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x34))) // lgDevASync
            return;
    L_0034:
        r[19].ud[0] = sx(r[20].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[19].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[19].uw[0] + 0x10u), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        st<uint32_t>(call, (r[19].uw[0] + 0x14u), r[18].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x5u);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[7].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x70)))
            return;
    L_0070:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_009c;
            }
        }
        r[5].ud[0] = sx(call.hi(4));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(4))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(5))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(6)), r[3].uw[0]);
        goto L_00a8;
    L_009c:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        if (call.callGuest(8, call.callee(7), call.at(0xa4)))
            return;
    L_00a4:
        r[2].ud[0] = sx(call.hi(9));
    L_00a8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(lgDevSetDeviceProperty, 0x34, 0x70, 0x9c, 0xa4, 0xa8);

    // int lgDevRead(int dev, lgDevState *state): reads a device's input state (RPC). It calls lgDevASync, printf,
    // sceSifCallRpc.
    // From TMB 0x20fe50 lgDevRead.
    SHARED_ROUTINE(lgDevRead, SHARED_SIG(0x2790c4757f30e19cull, 0x100), calls, v0, "ccggggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x44: goto L_0044;
        case 0x50: goto L_0050;
        case 0x88: goto L_0088;
        case 0xd4: goto L_00d4;
        case 0xdc: goto L_00dc;
        case 0xe0: goto L_00e0;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // lgDevASync
            return;
    L_0030:
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            r[20].ud[0] = sx(call.hi(4));
            if (c)
            {
                goto L_0050;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x44)))
            return;
    L_0044:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_00e0;
    L_0050:
        r[4].ud[0] = sx(call.hi(5));
        r[16].ud[0] = sx(r[20].uw[0] + call.lo(4));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[17].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x6u);
        st<uint32_t>(call, (r[16].uw[0] + 0x1cu), r[18].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0x88)))
            return;
    L_0088:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_00d4;
            }
        }
        r[4].ud[0] = sx(call.hi(7));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(7))));
        r[3].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        r[2].ud[0] = r[2].ud[0] | r[5].ud[0];
        st<uint32_t>(call, (r[4].uw[0] + call.lo(8)), r[2].uw[0]);
        r[2].ud[0] = call.ldl((r[16].uw[0] + 0x27u), r[2].ud[0]);
        r[2].ud[0] = call.ldr((r[16].uw[0] + 0x20u), r[2].ud[0]);
        r[3].ud[0] = call.ldl((r[16].uw[0] + 0x2fu), r[3].ud[0]);
        r[3].ud[0] = call.ldr((r[16].uw[0] + 0x28u), r[3].ud[0]);
        call.sdl((r[19].uw[0] + 0x7u), r[2].ud[0]);
        call.sdr(r[19].uw[0], r[2].ud[0]);
        call.sdl((r[19].uw[0] + 0xfu), r[3].ud[0]);
        call.sdr((r[19].uw[0] + 0x8u), r[3].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(9))));
        goto L_00e0;
    L_00d4:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(11));
        if (call.callGuest(8, call.callee(10), call.at(0xdc)))
            return;
    L_00dc:
        r[2].ud[0] = sx(call.hi(12));
    L_00e0:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(lgDevRead, 0x30, 0x44, 0x50, 0x88, 0xd4, 0xdc, 0xe0);

    // int lgDevSetForceEffect(int dev, int effect, const lgForceEffect *params): sets up a force-feedback effect
    // (RPC). It calls lgDevASync, printf, sceSifCallRpc.
    // From TMB 0x20ff50 lgDevSetForceEffect.
    SHARED_ROUTINE(lgDevSetForceEffect, SHARED_SIG(0xf94769344658aad2ull, 0x178), calls, v0, "cggcgggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x64: goto L_0064;
        case 0xc4: goto L_00c4;
        case 0x118: goto L_0118;
        case 0x14c: goto L_014c;
        case 0x154: goto L_0154;
        case 0x158: goto L_0158;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x30))) // lgDevASync
            return;
    L_0030:
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0040;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        goto L_0050;
    L_0040:
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            r[20].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_0064;
            }
        }
        r[4].ud[0] = sx(call.hi(2));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
    L_0050:
        if (call.callGuest(8, call.callee(3), call.at(0x58)))
            return;
    L_0058:
        r[2].ud[0] = sx(call.hi(4));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(4));
        goto L_0158;
    L_0064:
        r[4].ud[0] = sx(call.hi(6));
        r[16].ud[0] = sx(r[20].uw[0] + call.lo(5));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(6));
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[18].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x7u);
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[2].uw[0]);
        r[2].ud[0] = call.ldl((r[19].uw[0] + 0x7u), r[2].ud[0]);
        r[2].ud[0] = call.ldr(r[19].uw[0], r[2].ud[0]);
        r[3].ud[0] = call.ldl((r[19].uw[0] + 0xfu), r[3].ud[0]);
        r[3].ud[0] = call.ldr((r[19].uw[0] + 0x8u), r[3].ud[0]);
        r[12].ud[0] = call.ldl((r[19].uw[0] + 0x17u), r[12].ud[0]);
        r[12].ud[0] = call.ldr((r[19].uw[0] + 0x10u), r[12].ud[0]);
        r[13].ud[0] = call.ldl((r[19].uw[0] + 0x1fu), r[13].ud[0]);
        r[13].ud[0] = call.ldr((r[19].uw[0] + 0x18u), r[13].ud[0]);
        call.sdl((r[16].uw[0] + 0x27u), r[2].ud[0]);
        call.sdr((r[16].uw[0] + 0x20u), r[2].ud[0]);
        call.sdl((r[16].uw[0] + 0x2fu), r[3].ud[0]);
    L_00c4:
        call.sdr((r[16].uw[0] + 0x28u), r[3].ud[0]);
        call.sdl((r[16].uw[0] + 0x37u), r[12].ud[0]);
        call.sdr((r[16].uw[0] + 0x30u), r[12].ud[0]);
        call.sdl((r[16].uw[0] + 0x3fu), r[13].ud[0]);
        call.sdr((r[16].uw[0] + 0x38u), r[13].ud[0]);
        r[2].ud[0] = call.ldl((r[19].uw[0] + 0x27u), r[2].ud[0]);
        r[2].ud[0] = call.ldr((r[19].uw[0] + 0x20u), r[2].ud[0]);
        r[3].ud[0] = call.ldl((r[19].uw[0] + 0x2fu), r[3].ud[0]);
        r[3].ud[0] = call.ldr((r[19].uw[0] + 0x28u), r[3].ud[0]);
        r[12].ud[0] = call.ldl((r[19].uw[0] + 0x37u), r[12].ud[0]);
        r[12].ud[0] = call.ldr((r[19].uw[0] + 0x30u), r[12].ud[0]);
        r[13].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + 0x38u)));
        call.sdl((r[16].uw[0] + 0x47u), r[2].ud[0]);
        call.sdr((r[16].uw[0] + 0x40u), r[2].ud[0]);
        call.sdl((r[16].uw[0] + 0x4fu), r[3].ud[0]);
        call.sdr((r[16].uw[0] + 0x48u), r[3].ud[0]);
        call.sdl((r[16].uw[0] + 0x57u), r[12].ud[0]);
        call.sdr((r[16].uw[0] + 0x50u), r[12].ud[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x58u), r[13].uw[0]);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x118)))
            return;
    L_0118:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(12));
            if (c)
            {
                goto L_014c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xcu)));
        r[6].ud[0] = sx(call.hi(8));
        r[5].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        st<uint32_t>(call, r[17].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[6].uw[0] + call.lo(8))));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
        r[3].ud[0] = r[3].ud[0] & r[5].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + call.lo(9))));
        r[3].ud[0] = r[3].ud[0] | r[4].ud[0];
        st<uint32_t>(call, (r[6].uw[0] + call.lo(10)), r[3].uw[0]);
        goto L_0158;
    L_014c:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(12));
        if (call.callGuest(8, call.callee(11), call.at(0x154)))
            return;
    L_0154:
        r[2].ud[0] = sx(call.hi(13));
    L_0158:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x60u));
        r[20].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x70u);
            return;
        }
    }
    SHARED_RESUMES(lgDevSetForceEffect, 0x30, 0x40, 0x50, 0x58, 0x64, 0xc4, 0x118, 0x14c, 0x154, 0x158);

    // int lgDevStartForceEffect(int dev, int effect): starts an effect (RPC). It calls lgDevASync, sceSifCallRpc,
    // printf.
    // From TMB 0x2100c8 lgDevStartForceEffect.
    SHARED_ROUTINE(lgDevStartForceEffect, SHARED_SIG(0x98eb0dcc8d00c53aull, 0xb8), calls, v0, "cggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x64: goto L_0064;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[19].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // lgDevASync
            return;
    L_002c:
        r[18].ud[0] = sx(r[19].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + 0xcu), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x64)))
            return;
    L_0064:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_0090;
            }
        }
        r[5].ud[0] = sx(call.hi(4));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(4))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(5))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(6)), r[3].uw[0]);
        goto L_009c;
    L_0090:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        if (call.callGuest(8, call.callee(7), call.at(0x98)))
            return;
    L_0098:
        r[2].ud[0] = sx(call.hi(9));
    L_009c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(lgDevStartForceEffect, 0x2c, 0x64, 0x90, 0x98, 0x9c);

    // int lgDevStopForceEffect(int dev, int effect): stops an effect (RPC). It calls lgDevASync, sceSifCallRpc,
    // printf.
    // From TMB 0x210180 lgDevStopForceEffect.
    SHARED_ROUTINE(lgDevStopForceEffect, SHARED_SIG(0x9c7e30d4e6d94d03ull, 0xb8), calls, v0, "cggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x64: goto L_0064;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[19].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // lgDevASync
            return;
    L_002c:
        r[18].ud[0] = sx(r[19].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + 0xcu), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x9u);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x64)))
            return;
    L_0064:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_0090;
            }
        }
        r[5].ud[0] = sx(call.hi(4));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(4))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(5))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(6)), r[3].uw[0]);
        goto L_009c;
    L_0090:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        if (call.callGuest(8, call.callee(7), call.at(0x98)))
            return;
    L_0098:
        r[2].ud[0] = sx(call.hi(9));
    L_009c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(lgDevStopForceEffect, 0x2c, 0x64, 0x90, 0x98, 0x9c);

    // int lgDevDestroyForceEffect(int dev, int effect): destroys an effect (RPC). It calls lgDevASync, sceSifCallRpc,
    // printf.
    // From TMB 0x210238 lgDevDestroyForceEffect.
    SHARED_ROUTINE(lgDevDestroyForceEffect, SHARED_SIG(0x941006d9a1563b28ull, 0xb8), calls, v0, "cggcgggcgh")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x64: goto L_0064;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        r[19].ud[0] = sx(call.hi(1));
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // lgDevASync
            return;
    L_002c:
        r[18].ud[0] = sx(r[19].uw[0] + call.lo(1));
        r[4].ud[0] = sx(call.hi(2));
        st<uint32_t>(call, (r[18].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[18].uw[0] + 0xcu), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0xau);
        r[6].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[11].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x64)))
            return;
    L_0064:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(8));
            if (c)
            {
                goto L_0090;
            }
        }
        r[5].ud[0] = sx(call.hi(4));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x18u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(4))));
        r[4].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[19].uw[0] + call.lo(5))));
        r[3].ud[0] = r[3].ud[0] & r[4].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + call.lo(6)), r[3].uw[0]);
        goto L_009c;
    L_0090:
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        if (call.callGuest(8, call.callee(7), call.at(0x98)))
            return;
    L_0098:
        r[2].ud[0] = sx(call.hi(9));
    L_009c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(lgDevDestroyForceEffect, 0x2c, 0x64, 0x90, 0x98, 0x9c);

    // int lgDevASync(int mode): whether the last asynchronous RPC is done (sceSifCheckStatRpc). It calls
    // sceSifCheckStatRpc.
    // From TMB 0x2102f0 lgDevASync.
    SHARED_ROUTINE(lgDevASync, SHARED_SIG(0xdbb01fde168d5ae0ull, 0x4c), calls, v0, "cgcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x40: goto L_0040;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0030;
            }
        }
        r[16].ud[0] = sx(call.hi(1));
    L_0018:
        r[4].ud[0] = sx(r[16].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x20)))
            return;
    L_0020:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x18)))
                    return;
                goto L_0018;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        goto L_0040;
    L_0030:
        r[4].ud[0] = sx(call.hi(3));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(3));
        if (call.callGuest(8, call.callee(2), call.at(0x3c)))
            return;
    L_003c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
    L_0040:
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(lgDevASync, 0x18, 0x20, 0x30, 0x3c, 0x40);

    // void fnReadEndFunc(void *data): the asynchronous read's end callback: copies the state received and marks it
    // done. A leaf (no calls).
    // From TMB 0x210340 fnReadEndFunc.
    SHARED_ROUTINE(fnReadEndFunc, SHARED_SIG(0x057266a237afe2c6ull, 0x44), calls, none, "gg")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x5cu)));
        r[5].ud[0] = sx(call.hi(0));
        r[6].ud[0] = sx(r[0].uw[0] + 0xfffffffdu);
        r[2].ud[0] = call.ldl((r[4].uw[0] + 0x27u), r[2].ud[0]);
        r[2].ud[0] = call.ldr((r[4].uw[0] + 0x20u), r[2].ud[0]);
        r[7].ud[0] = call.ldl((r[4].uw[0] + 0x2fu), r[7].ud[0]);
        r[7].ud[0] = call.ldr((r[4].uw[0] + 0x28u), r[7].ud[0]);
        call.sdl((r[3].uw[0] + 0x7u), r[2].ud[0]);
        call.sdr(r[3].uw[0], r[2].ud[0]);
        call.sdl((r[3].uw[0] + 0xfu), r[7].ud[0]);
        call.sdr((r[3].uw[0] + 0x8u), r[7].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + call.lo(0))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x18u)));
        r[2].ud[0] = r[2].ud[0] & r[6].ud[0];
        r[3].ud[0] = r[2].ud[0] | r[3].ud[0];
        {
            st<uint32_t>(call, (r[5].uw[0] + call.lo(1)), r[3].uw[0]);
            return;
        }
    }

    // int lgDevAEnumHint(int hint): lgDevEnumHint, asynchronous. It calls printf, lgDevASync, sceSifCallRpc.
    // From TMB 0x2103e0 lgDevAEnumHint.
    SHARED_ROUTINE(lgDevAEnumHint, SHARED_SIG(0x4e3843bf8d2b92f6ull, 0xa0), calls, v0, "cggccgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x2c: goto L_002c;
        case 0x34: goto L_0034;
        case 0x44: goto L_0044;
        case 0x50: goto L_0050;
        case 0x8c: goto L_008c;
        case 0x90: goto L_0090;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
            if (c)
            {
                goto L_002c;
            }
        }
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x20)))
            return;
    L_0020:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        goto L_0090;
    L_002c:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(3), call.at(0x34))) // lgDevASync
            return;
    L_0034:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_0050;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        if (call.callGuest(8, call.callee(4), call.at(0x44)))
            return;
    L_0044:
        r[2].ud[0] = sx(call.hi(6));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(6));
        goto L_0090;
    L_0050:
        r[2].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(call.hi(8));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(7));
        r[11].ud[0] = sx(call.hi(9));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[2].uw[0] + 0x60u), r[16].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(9));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x6u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        if (call.callGuest(8, call.callee(10), call.at(0x8c)))
            return;
    L_008c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0090:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(lgDevAEnumHint, 0x20, 0x2c, 0x34, 0x44, 0x50, 0x8c, 0x90);

    // int lgDevARead(int dev, lgDevState *state): lgDevRead, asynchronous (fnReadEndFunc at its end). It calls printf,
    // lgDevASync, sceSifCallRpc.
    // From TMB 0x210480 lgDevARead.
    SHARED_ROUTINE(lgDevARead, SHARED_SIG(0x4e481d508cf8c229ull, 0xc0), calls, v0, "cggccgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x44: goto L_0044;
        case 0x54: goto L_0054;
        case 0x60: goto L_0060;
        case 0xa4: goto L_00a4;
        case 0xa8: goto L_00a8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[6].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
            if (c)
            {
                goto L_003c;
            }
        }
        r[4].ud[0] = sx(call.hi(1));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        if (call.callGuest(8, call.callee(0), call.at(0x30)))
            return;
    L_0030:
        r[2].ud[0] = sx(call.hi(2));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(2));
        goto L_00a8;
    L_003c:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(3), call.at(0x44))) // lgDevASync
            return;
    L_0044:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_0060;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        if (call.callGuest(8, call.callee(4), call.at(0x54)))
            return;
    L_0054:
        r[2].ud[0] = sx(call.hi(6));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(6));
        goto L_00a8;
    L_0060:
        r[2].ud[0] = sx(call.hi(7));
        r[4].ud[0] = sx(call.hi(8));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(7));
        r[11].ud[0] = sx(call.hi(9));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[2].uw[0] + 0x8u), r[17].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x1cu), r[18].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        st<uint32_t>(call, (r[2].uw[0] + 0x5cu), r[16].uw[0]);
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(9));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x6u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        if (call.callGuest(8, call.callee(10), call.at(0xa4)))
            return;
    L_00a4:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_00a8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(lgDevARead, 0x30, 0x3c, 0x44, 0x54, 0x60, 0xa4, 0xa8);

    // int lgDevASetForceEffect(int dev, int effect, const lgForceEffect *params): lgDevSetForceEffect, asynchronous.
    // It calls printf, lgDevASync, sceSifCallRpc.
    // From TMB 0x210540 lgDevASetForceEffect.
    SHARED_ROUTINE(lgDevASetForceEffect, SHARED_SIG(0xe45f14908820448full, 0x148), calls, v0, "ggcgccgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x44: goto L_0044;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x68: goto L_0068;
        case 0x74: goto L_0074;
        case 0x12c: goto L_012c;
        case 0x130: goto L_0130;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[18].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[5].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
            if (c)
            {
                goto L_0030;
            }
        }
        r[4].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(0));
        goto L_003c;
    L_0030:
        {
            const bool c = r[18].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0050;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
    L_003c:
        if (call.callGuest(8, call.callee(2), call.at(0x44)))
            return;
    L_0044:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_0130;
    L_0050:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(4), call.at(0x58))) // lgDevASync
            return;
    L_0058:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(6));
            if (c)
            {
                goto L_0074;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(6));
        if (call.callGuest(8, call.callee(5), call.at(0x68)))
            return;
    L_0068:
        r[2].ud[0] = sx(call.hi(7));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(7));
        goto L_0130;
    L_0074:
        r[2].ud[0] = sx(call.hi(8));
        r[4].ud[0] = sx(call.hi(9));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(8));
        r[11].ud[0] = sx(call.hi(10));
        st<uint32_t>(call, (r[2].uw[0] + 0x8u), r[17].uw[0]);
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[16].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(9));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(10));
        r[5].ud[0] = sx(r[0].uw[0] + 0x7u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[3].ud[0] = call.ldl((r[18].uw[0] + 0x7u), r[3].ud[0]);
        r[3].ud[0] = call.ldr(r[18].uw[0], r[3].ud[0]);
        r[12].ud[0] = call.ldl((r[18].uw[0] + 0xfu), r[12].ud[0]);
        r[12].ud[0] = call.ldr((r[18].uw[0] + 0x8u), r[12].ud[0]);
        r[13].ud[0] = call.ldl((r[18].uw[0] + 0x17u), r[13].ud[0]);
        r[13].ud[0] = call.ldr((r[18].uw[0] + 0x10u), r[13].ud[0]);
        r[14].ud[0] = call.ldl((r[18].uw[0] + 0x1fu), r[14].ud[0]);
        r[14].ud[0] = call.ldr((r[18].uw[0] + 0x18u), r[14].ud[0]);
        call.sdl((r[2].uw[0] + 0x27u), r[3].ud[0]);
        call.sdr((r[2].uw[0] + 0x20u), r[3].ud[0]);
        call.sdl((r[2].uw[0] + 0x2fu), r[12].ud[0]);
        call.sdr((r[2].uw[0] + 0x28u), r[12].ud[0]);
        call.sdl((r[2].uw[0] + 0x37u), r[13].ud[0]);
        call.sdr((r[2].uw[0] + 0x30u), r[13].ud[0]);
        call.sdl((r[2].uw[0] + 0x3fu), r[14].ud[0]);
        call.sdr((r[2].uw[0] + 0x38u), r[14].ud[0]);
        r[3].ud[0] = call.ldl((r[18].uw[0] + 0x27u), r[3].ud[0]);
        r[3].ud[0] = call.ldr((r[18].uw[0] + 0x20u), r[3].ud[0]);
        r[12].ud[0] = call.ldl((r[18].uw[0] + 0x2fu), r[12].ud[0]);
        r[12].ud[0] = call.ldr((r[18].uw[0] + 0x28u), r[12].ud[0]);
        r[13].ud[0] = call.ldl((r[18].uw[0] + 0x37u), r[13].ud[0]);
        r[13].ud[0] = call.ldr((r[18].uw[0] + 0x30u), r[13].ud[0]);
        r[14].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x38u)));
        call.sdl((r[2].uw[0] + 0x47u), r[3].ud[0]);
        call.sdr((r[2].uw[0] + 0x40u), r[3].ud[0]);
        call.sdl((r[2].uw[0] + 0x4fu), r[12].ud[0]);
        call.sdr((r[2].uw[0] + 0x48u), r[12].ud[0]);
        call.sdl((r[2].uw[0] + 0x57u), r[13].ud[0]);
        call.sdr((r[2].uw[0] + 0x50u), r[13].ud[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x58u), r[14].uw[0]);
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        if (call.callGuest(8, call.callee(11), call.at(0x12c)))
            return;
    L_012c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0130:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(lgDevASetForceEffect, 0x30, 0x3c, 0x44, 0x50, 0x58, 0x68, 0x74, 0x12c, 0x130);

    // int lgDevAStartForceEffect(int dev, int effect): lgDevStartForceEffect, asynchronous. It calls lgDevASync,
    // printf, sceSifCallRpc.
    // From TMB 0x210688 lgDevAStartForceEffect.
    SHARED_ROUTINE(lgDevAStartForceEffect, SHARED_SIG(0xed8cd1a720b91204ull, 0x94), calls, v0, "ccgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x7c: goto L_007c;
        case 0x80: goto L_0080;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // lgDevASync
            return;
    L_0020:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_003c;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x30)))
            return;
    L_0030:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_0080;
    L_003c:
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(4));
        r[11].ud[0] = sx(call.hi(6));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[2].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(6));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x8u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        if (call.callGuest(8, call.callee(7), call.at(0x7c)))
            return;
    L_007c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0080:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(lgDevAStartForceEffect, 0x20, 0x30, 0x3c, 0x7c, 0x80);

    // int lgDevAStopForceEffect(int dev, int effect): lgDevStopForceEffect, asynchronous. It calls lgDevASync, printf,
    // sceSifCallRpc.
    // From TMB 0x210720 lgDevAStopForceEffect.
    SHARED_ROUTINE(lgDevAStopForceEffect, SHARED_SIG(0xd020422aba808ca5ull, 0x94), calls, v0, "ccgggggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x7c: goto L_007c;
        case 0x80: goto L_0080;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // lgDevASync
            return;
    L_0020:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_003c;
            }
        }
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x30)))
            return;
    L_0030:
        r[2].ud[0] = sx(call.hi(3));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(3));
        goto L_0080;
    L_003c:
        r[2].ud[0] = sx(call.hi(4));
        r[4].ud[0] = sx(call.hi(5));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(4));
        r[11].ud[0] = sx(call.hi(6));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[2].uw[0] + 0x8u), r[16].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[17].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(5));
        r[11].ud[0] = sx(r[11].uw[0] + call.lo(6));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x9u);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[0].uw[0] + 0x5cu);
        r[9].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(r[0].uw[0] + 0x5cu);
        if (call.callGuest(8, call.callee(7), call.at(0x7c)))
            return;
    L_007c:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0080:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(lgDevAStopForceEffect, 0x20, 0x30, 0x3c, 0x7c, 0x80);
}
