// SPDX-License-Identifier: MIT
// GCC 2.9x's libgcc2.c (static constructors and destructors, exit, 64-bit float conversions): shared decomp routines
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

    // void __do_global_dtors(void): runs the static destructors (__DTOR_LIST__, in order). It calls a function
    // pointer.
    // From TMB 0x216770 __do_global_dtors.
    SHARED_ROUTINE(__do_global_dtors, SHARED_SIG(0x2268e9cc19a182c8ull, 0x54), calls, none, "gggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x34: goto L_0034;
        case 0x44: goto L_0044;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[4].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(0))));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0044;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(1))));
        r[2].ud[0] = sx(r[2].uw[0] + 0x4u);
    L_0028:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xfffffffcu)));
        {
            const uint32_t target = r[3].uw[0];
            st<uint32_t>(call, (r[16].uw[0] + call.lo(2)), r[2].uw[0]);
            if (call.callGuest(8, target, call.at(0x34)))
                return;
        }
    L_0034:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + call.lo(3))));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[2].uw[0] + 0x4u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
    L_0044:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__do_global_dtors, 0x28, 0x34, 0x44);

    // void __do_global_ctors(void): runs the static constructors (__CTOR_LIST__, last first), then registers
    // __do_global_dtors. It calls a function pointer.
    // From TMB 0x2167c8 __do_global_ctors.
    SHARED_ROUTINE(__do_global_ctors, SHARED_SIG(0x8cc28ff4f2f5b1bcull, 0xb0), calls, none, "gggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x64: goto L_0064;
        case 0x88: goto L_0088;
        case 0x94: goto L_0094;
        case 0x9c: goto L_009c;
        default: break;
        }
        r[7].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + call.lo(0))));
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[3].ud[0] = sx(r[7].uw[0] + call.lo(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        {
            const bool c = r[5].ud[0] != r[2].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0064;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[5].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0064;
            }
        }
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[5].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[7].uw[0] + call.lo(2));
    L_0040:
        r[3].ud[0] = r[5].ud[0] + 0x1ull;
        r[6].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[6].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[5].ud[0] = r[6].ud[0] + r[0].ud[0];
                if (call.checkpoint(32, call.at(0x40)))
                    return;
                goto L_0040;
            }
        }
    L_0064:
        r[17].ud[0] = r[5].ud[0] << 32;
        r[17].ud[0] = static_cast<uint64_t>(r[17].sd[0] >> 32);
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(3));
            if (c)
            {
                goto L_009c;
            }
        }
        r[3].ud[0] = sx(r[17].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(3));
        r[16].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
    L_0088:
        r[17].ud[0] = sx(r[17].uw[0] + 0xffffffffu);
        {
            const uint32_t target = r[2].uw[0];
            r[16].ud[0] = sx(r[16].uw[0] + 0xfffffffcu);
            if (call.callGuest(8, target, call.at(0x94)))
                return;
        }
    L_0094:
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
                if (call.checkpoint(32, call.at(0x88)))
                    return;
                goto L_0088;
            }
        }
    L_009c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(__do_global_ctors, 0x40, 0x64, 0x88, 0x94, 0x9c);
    SHARED_WAITS(__do_global_ctors);

    // void __main(void): the static constructors, once. It calls __do_global_ctors.
    // From TMB 0x216878 __main.
    SHARED_ROUTINE(__main, SHARED_SIG(0xcf36b550ea6fcce7ull, 0x20), calls, none, "gtg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        r[3].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0018;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + call.lo(2)), r[2].uw[0]);
        call.tailCallRef(1);
        return; // __do_global_ctors
    L_0018:
        {
            return;
        }
    }
    SHARED_RESUMES(__main, 0x18);
    SHARED_WAITS(__main);

    // void exit(int status): the static destructors, then newlib's _cleanup, then _exit. It calls __do_global_dtors,
    // _cleanup, _exit.
    // From TMB 0x217808 exit. Matches VP2S 0x124f70 exit.
    SHARED_ROUTINE(exit_gcc, SHARED_SIG(0x9e1d18806c21fe8aull, 0x30), calls, none, "cct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x1c: goto L_001c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // __do_global_dtors
            return;
    L_0014:
        if (call.callGuest(8, call.callee(1), call.at(0x1c))) // _cleanup
            return;
    L_001c:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
        call.tailCallRef(2);
        return; // _exit
        call.jumpGuest(call.at(0x30));
        return; // falls through into the next function
    }
    SHARED_RESUMES(exit_gcc, 0x14, 0x1c);
    SHARED_WAITS(exit_gcc);

    // long long __fixsfdi(float a): float to a 64-bit integer: the negated unsigned conversion of a negative. It calls
    // __fixunssfdi.
    // From TMB 0x217838 __fixsfdi.
    SHARED_ROUTINE(__fixsfdi, SHARED_SIG(0x6e311dd21487ab6full, 0x3c), calls, v0v1, "cc")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        default: break;
        }
        f[0] = r[0].uw[0];
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        bozo::fcompare(call.ctx, bozo::ps2f::lt(f[12], f[0]));
        {
            const bool c = !bozo::fcond(call.ctx);
            st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
            if (c)
            {
                goto L_0028;
            }
        }
        f[12] = f[12] ^ 0x80000000u;
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // __fixunssfdi
            return;
    L_0020:
        r[2].ud[0] = r[0].ud[0] - r[2].ud[0];
        goto L_0030;
    L_0028:
        if (call.callGuest(8, call.callee(1), call.at(0x30))) // __fixunssfdi
            return;
    L_0030:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__fixsfdi, 0x20, 0x28, 0x30);

    // float __floatdisf(long long u): a 64-bit integer to float (rounded once, through the soft double routines). It
    // calls litodp, dpmul, dpadd, dptofp.
    // From TMB 0x217a08 __floatdisf. Matches VP2S 0x125220 fn_125220.
    SHARED_ROUTINE(__floatdisf, SHARED_SIG(0x6243b25a1c1415f9ull, 0xe0), calls, f0, "ccchcccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x64: goto L_0064;
        case 0x70: goto L_0070;
        case 0x7c: goto L_007c;
        case 0x9c: goto L_009c;
        case 0xb4: goto L_00b4;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0xc8: goto L_00c8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[3].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[3].ud[0] = r[3].ud[0] >> 11;
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
        r[2].ud[0] = r[2].ud[0] << 11;
        r[2].ud[0] = r[2].ud[0] >> 10;
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[3].ud[0] = r[17].ud[0] + r[3].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0050;
            }
        }
        r[2].ud[0] = r[17].ud[0] << 32;
        r[2].ud[0] = static_cast<uint64_t>(r[2].sd[0] >> 32);
        r[2].ud[0] = r[2].ud[0] & 0x7ffull;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x800u);
            if (c)
            {
                goto L_0050;
            }
        }
        r[17].ud[0] = r[17].ud[0] | r[2].ud[0];
    L_0050:
        r[16].ud[0] = r[0].ud[0] | 0x81e0ull;
        r[16].ud[0] = r[16].ud[0] << 47;
        r[4].ud[0] = static_cast<uint64_t>(r[17].sd[0] >> 32);
        if (call.callGuest(8, call.callee(0), call.at(0x64))) // litodp
            return;
    L_0064:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x70))) // dpmul
            return;
    L_0070:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(2), call.at(0x7c))) // dpmul
            return;
    L_007c:
        r[16].ud[0] = sx(call.hi(3));
        r[16].ud[0] = r[16].ud[0] >> 32;
        r[18].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[17].ud[0] & r[16].ud[0];
        r[16].ud[0] = r[16].ud[0] << 32;
        r[16].ud[0] = static_cast<uint64_t>(r[16].sd[0] >> 32);
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(4), call.at(0x9c))) // litodp
            return;
    L_009c:
        {
            const bool c = r[16].sd[0] >= 0;
            if (c)
            {
                r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
                goto L_00b8;
            }
        }
        r[5].ud[0] = r[0].ud[0] | 0x83e0ull;
        r[5].ud[0] = r[5].ud[0] << 47;
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0xb4))) // dpadd
            return;
    L_00b4:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
    L_00b8:
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(6), call.at(0xc0))) // dpadd
            return;
    L_00c0:
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0xc8))) // dptofp
            return;
    L_00c8:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(__floatdisf, 0x50, 0x64, 0x70, 0x7c, 0x9c, 0xb4, 0xb8, 0xc0, 0xc8);
}
