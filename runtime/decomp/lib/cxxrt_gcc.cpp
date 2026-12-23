// SPDX-License-Identifier: MIT
// GCC 2.9x's C++ runtime (libgcc's exception.cc, tinfo.cc, tinfo2.cc, new1.cc, new2.cc: exceptions, RTTI, operator new
// and delete): shared decomp routines (docs/specs/shared-decomp.md, step 3), written from TMB's code (SCUS_971.01):
// the generated code of each function, statement for statement (in TMB's lifter's form), every address of TMB's turned
// into a reference (call.ref, hi, lo, callee, tailCallRef, at). Each routine names the TMB function it was written
// from and the VP2S and DC functions whose signature it matches (docs/shared-decomp-matches.md).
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

    // void terminate(): calls the terminate handler (__terminate_func). It calls a function pointer.
    // From TMB 0x218840 terminate__Fv. Also binds TMB 0x218888 unexpected__Fv.
    SHARED_ROUTINE(terminate__Fv, SHARED_SIG(0x00cf948bd93aae4eull, 0x18), calls, none, "g")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + call.lo(0))));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        {
            const uint32_t target = r[3].uw[0];
            if (call.callGuest(8, target, call.at(0x18)))
                return;
        }
    L_0018:
        call.jumpGuest(call.at(0x18));
        return; // falls through into the next function
    }

    // unexpected__Fv (TMB 0x218888): the same code as terminate__Fv (one shared routine binds both).
    // void *__cp_exception_info(): the current exception's cp_eh_info (the thread's eh info's caught list head). It
    // calls __get_eh_info.
    // From TMB 0x2188a0 __cp_exception_info.
    SHARED_ROUTINE(__cp_exception_info, SHARED_SIG(0xe04f8fdc184357d1ull, 0x24), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __get_eh_info
            return;
    L_0010:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x8u);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__cp_exception_info, 0x10);

    // cp_eh_info *__cp_eh_info(): the current exception's info, or null. It calls __get_eh_info.
    // From TMB 0x2188c8 __cp_eh_info.
    SHARED_ROUTINE(__cp_eh_info, SHARED_SIG(0x5533913979c945a3ull, 0x20), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __get_eh_info
            return;
    L_0010:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__cp_eh_info, 0x10);

    // cp_eh_info *__start_cp_handler(): marks the current exception caught (handlers count up, caught set). It calls
    // __get_eh_info.
    // From TMB 0x2188e8 __start_cp_handler.
    SHARED_ROUTINE(__start_cp_handler, SHARED_SIG(0x75063875c529225bull, 0x38), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __get_eh_info
            return;
    L_0010:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[4].ud[0] = ld<uint64_t>(call, (r[3].uw[0] + 0x20u));
        r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[3].uw[0] + 0x14u), r[5].uw[0]);
        r[4].ud[0] = r[4].ud[0] + 0x1ull;
        st<uint64_t>(call, (r[3].uw[0] + 0x20u), r[4].ud[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__start_cp_handler, 0x10);

    // void *__eh_alloc(size_t size): malloc for an exception object, terminate if it fails. It calls malloc,
    // terminate__Fv.
    // From TMB 0x218920 __eh_alloc.
    SHARED_ROUTINE(__eh_alloc, SHARED_SIG(0x8eab2b81934da55eull, 0x28), calls, v0, "cc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x20: goto L_0020;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10)))
            return;
    L_0010:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
            if (c)
            {
                goto L_0020;
            }
        }
        if (call.callGuest(8, call.callee(1), call.at(0x20))) // terminate__Fv
            return;
    L_0020:
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__eh_alloc, 0x10, 0x20);

    // void *__cplus_type_matcher(__eh_info *info, void *match_info, exception_descriptor *desc): whether a thrown C++
    // exception matches a catch clause's type (through __throw_type_match_rtti). It calls __throw_type_match_rtti, a
    // function pointer.
    // From TMB 0x218968 __cplus_type_matcher.
    SHARED_ROUTINE(__cplus_type_matcher, SHARED_SIG(0xa22e8849dd482fc6ull, 0x6c), calls, v0, "gc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x3c: goto L_003c;
        case 0x44: goto L_0044;
        case 0x54: goto L_0054;
        case 0x5c: goto L_005c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0024;
            }
        }
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[6].uw[0] + 0x4u))));
        r[2].ud[0] = sx(r[0].uw[0] + 0x4u);
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_005c;
            }
        }
    L_0024:
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(0));
        {
            const bool c = r[5].ud[0] != r[2].ud[0];
            if (c)
            {
                goto L_003c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        goto L_005c;
    L_003c:
        {
            const uint32_t target = r[5].uw[0];
            if (call.callGuest(8, target, call.at(0x44)))
                return;
        }
    L_0044:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xcu)));
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x28u)));
        if (call.callGuest(8, call.callee(1), call.at(0x54))) // __throw_type_match_rtti
            return;
    L_0054:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[2].uw[0]);
                goto L_005c;
            }
        }
    L_005c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__cplus_type_matcher, 0x24, 0x3c, 0x44, 0x54, 0x5c);

    // void __cp_push_exception(void *value, void *type, void (*cleanup)(void *, int)): pushes a new exception object
    // onto the thread's caught list. It calls __eh_alloc, __get_eh_info.
    // From TMB 0x2189d8 __cp_push_exception.
    SHARED_ROUTINE(__cp_push_exception, SHARED_SIG(0xf61b4e1006b87a5full, 0x90), calls, none, "cgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x68: goto L_0068;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[19].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[17].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x30u);
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // __eh_alloc
            return;
    L_002c:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        r[2].ud[0] = sx(call.hi(1));
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[18].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x10u), r[17].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(1));
        st<uint32_t>(call, (r[16].uw[0] + 0x28u), r[19].uw[0]);
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[19].uw[0]);
        st<uint64_t>(call, (r[16].uw[0] + 0x20u), r[0].ud[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x14u), r[0].uw[0]);
        st<uint32_t>(call, r[16].uw[0], r[2].uw[0]);
        st<uint16_t>(call, (r[16].uw[0] + 0x4u), static_cast<uint16_t>(r[4].uw[0]));
        st<uint16_t>(call, (r[16].uw[0] + 0x6u), static_cast<uint16_t>(r[3].uw[0]));
        if (call.callGuest(8, call.callee(2), call.at(0x68))) // __get_eh_info
            return;
    L_0068:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        st<uint32_t>(call, (r[16].uw[0] + 0x18u), r[3].uw[0]);
        st<uint32_t>(call, r[2].uw[0], r[16].uw[0]);
        r[19].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(__cp_push_exception, 0x2c, 0x68);

    // void __cp_pop_exception(cp_eh_info *p): drops an exception once its last handler is done: destroys and frees the
    // object. It calls __get_eh_info, terminate__Fv, __is_pointer__FPv, __eh_free, a function pointer.
    // From TMB 0x218a68 __cp_pop_exception.
    SHARED_ROUTINE(__cp_pop_exception, SHARED_SIG(0x9a97cf9268a63ceaull, 0xc4), calls, none, "ccccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x40: goto L_0040;
        case 0x58: goto L_0058;
        case 0x5c: goto L_005c;
        case 0x6c: goto L_006c;
        case 0x74: goto L_0074;
        case 0x7c: goto L_007c;
        case 0x94: goto L_0094;
        case 0x9c: goto L_009c;
        case 0xac: goto L_00ac;
        case 0xb4: goto L_00b4;
        case 0xb8: goto L_00b8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // __get_eh_info
            return;
    L_0014:
        r[3].ud[0] = ld<uint64_t>(call, (r[16].uw[0] + 0x20u));
        r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = r[3].ud[0] + 0xffffffffffffffffull;
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[16].uw[0] + 0x20u), r[3].ud[0]);
            if (c)
            {
                goto L_00b4;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        {
            const bool c = r[16].ud[0] != r[3].ud[0];
            if (c)
            {
                goto L_0040;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x14u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
            if (c)
            {
                goto L_00b8;
            }
        }
    L_0040:
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0074;
            }
        }
        {
            const bool c = r[3].ud[0] == r[16].ud[0];
            if (c)
            {
                goto L_006c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x18u)));
        goto L_005c;
    L_0058:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x18u)));
    L_005c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[3].uw[0] + 0x18u);
            if (c)
            {
                goto L_0074;
            }
        }
        {
            const bool c = r[2].ud[0] != r[16].ud[0];
            r[3].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x58)))
                    return;
                goto L_0058;
            }
        }
    L_006c:
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x18u)));
                goto L_007c;
            }
        }
    L_0074:
        if (call.callGuest(8, call.callee(1), call.at(0x7c))) // terminate__Fv
            return;
    L_007c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x10u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
            if (c)
            {
                goto L_0094;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        {
            const uint32_t target = r[3].uw[0];
            r[5].ud[0] = sx(r[0].uw[0] + 0x2u);
            if (call.callGuest(8, target, call.at(0x94)))
                return;
        }
    L_0094:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0xcu)));
        if (call.callGuest(8, call.callee(2), call.at(0x9c))) // __is_pointer__FPv
            return;
    L_009c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_00ac;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x28u)));
        if (call.callGuest(8, call.callee(3), call.at(0xac))) // __eh_free
            return;
    L_00ac:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(4), call.at(0xb4))) // __eh_free
            return;
    L_00b4:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
    L_00b8:
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__cp_pop_exception, 0x14, 0x40, 0x58, 0x5c, 0x6c, 0x74, 0x7c, 0x94, 0x9c, 0xac, 0xb4, 0xb8);

    // void __uncatch_exception(): puts the current exception back to uncaught (a rethrow). It calls __get_eh_info,
    // terminate__Fv.
    // From TMB 0x218b30 __uncatch_exception.
    SHARED_ROUTINE(__uncatch_exception, SHARED_SIG(0x82f511eb40d83b5cull, 0x30), calls, none, "cc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x24: goto L_0024;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __get_eh_info
            return;
    L_0010:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
            if (c)
            {
                goto L_0024;
            }
        }
        if (call.callGuest(8, call.callee(1), call.at(0x24))) // terminate__Fv
            return;
    L_0024:
        st<uint32_t>(call, (r[2].uw[0] + 0x14u), r[0].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__uncatch_exception, 0x10, 0x24);
    SHARED_WAITS(__uncatch_exception);

    // void __check_eh_spec(int n, const void **spec): an exception specification check: unexpected() if the exception
    // matches none of the types, bad_exception if allowed. It calls __get_eh_info, __throw_type_match_rtti,
    // __uncatch_exception, __throw, unexpected__Fv, __start_cp_handler, __tf13bad_exception, __eh_alloc,
    // __cp_push_exception, terminate__Fv, __cp_pop_exception, a function pointer.
    // From TMB 0x218b60 __check_eh_spec.
    SHARED_ROUTINE(__check_eh_spec, SHARED_SIG(0xde1e971d249d95ffull, 0x1b4), calls, none, "cccccccccccchgcccgccccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x40: goto L_0040;
        case 0x50: goto L_0050;
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x78: goto L_0078;
        case 0x80: goto L_0080;
        case 0x88: goto L_0088;
        case 0x8c: goto L_008c;
        case 0xa8: goto L_00a8;
        case 0xb8: goto L_00b8;
        case 0xc8: goto L_00c8;
        case 0xd0: goto L_00d0;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        case 0xf0: goto L_00f0;
        case 0x104: goto L_0104;
        case 0x10c: goto L_010c;
        case 0x120: goto L_0120;
        case 0x124: goto L_0124;
        case 0x12c: goto L_012c;
        case 0x134: goto L_0134;
        case 0x14c: goto L_014c;
        case 0x160: goto L_0160;
        case 0x168: goto L_0168;
        case 0x178: goto L_0178;
        case 0x180: goto L_0180;
        case 0x188: goto L_0188;
        case 0x194: goto L_0194;
        case 0x19c: goto L_019c;
        case 0x1a4: goto L_01a4;
        case 0x1ac: goto L_01ac;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff80u);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        r[21].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[19].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[31].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // __get_eh_info
            return;
    L_002c:
        {
            const bool c = r[19].sd[0] <= 0;
            r[18].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
            if (c)
            {
                goto L_0070;
            }
        }
        r[17].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[19].ud[0] + r[0].ud[0];
    L_0040:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x8u)));
        if (call.callGuest(8, call.callee(1), call.at(0x50))) // __throw_type_match_rtti
            return;
    L_0050:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[16].ud[0] = sx(r[16].uw[0] + 0xffffffffu);
                goto L_0068;
            }
        }
        if (call.callGuest(8, call.callee(2), call.at(0x60))) // __uncatch_exception
            return;
    L_0060:
        if (call.callGuest(8, call.callee(3), call.at(0x68))) // __throw
            return;
    L_0068:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[17].uw[0] + 0x4u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x40)))
                    return;
                goto L_0040;
            }
        }
    L_0070:
        if (call.callGuest(8, call.callee(4), call.at(0x78))) // unexpected__Fv
            return;
    L_0078:
        if (call.callGuest(8, call.callee(5), call.at(0x80))) // __throw
            return;
    L_0080:
        if (call.callGuest(8, call.callee(6), call.at(0x88))) // __start_cp_handler
            return;
    L_0088:
        r[20].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_008c:
        {
            const bool c = r[18].ud[0] == r[20].ud[0];
            if (c)
            {
                goto L_00d8;
            }
        }
        {
            const bool c = r[19].sd[0] <= 0;
            r[18].ud[0] = r[20].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00d8;
            }
        }
        r[17].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[19].ud[0] + r[0].ud[0];
    L_00a8:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0xcu)));
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x8u)));
        if (call.callGuest(8, call.callee(7), call.at(0xb8))) // __throw_type_match_rtti
            return;
    L_00b8:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[16].ud[0] = sx(r[16].uw[0] + 0xffffffffu);
                goto L_00d0;
            }
        }
        if (call.callGuest(8, call.callee(8), call.at(0xc8))) // __uncatch_exception
            return;
    L_00c8:
        if (call.callGuest(8, call.callee(9), call.at(0xd0))) // __throw
            return;
    L_00d0:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            r[17].ud[0] = sx(r[17].uw[0] + 0x4u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xa8)))
                    return;
                goto L_00a8;
            }
        }
    L_00d8:
        r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(10), call.at(0xe0))) // __tf13bad_exception
            return;
    L_00e0:
        {
            const bool c = r[19].sd[0] <= 0;
            r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0178;
            }
        }
        r[2].ud[0] = sx(r[16].uw[0] << 2);
    L_00f0:
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x8u)));
        r[2].ud[0] = sx(r[2].uw[0] + r[21].uw[0]);
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        if (call.callGuest(8, call.callee(11), call.at(0x104))) // __throw_type_match_rtti
            return;
    L_0104:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(13));
            if (c)
            {
                goto L_0168;
            }
        }
    L_010c:
        r[18].ud[0] = sx(call.hi(12));
        r[17].ud[0] = sx(r[2].uw[0] + call.lo(13));
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, r[29].uw[0], r[17].uw[0]);
        if (call.callGuest(8, call.callee(14), call.at(0x120))) // __eh_alloc
            return;
    L_0120:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0124:
        st<uint32_t>(call, r[16].uw[0], r[17].uw[0]);
        goto L_0134;
    L_012c:
        if (call.callGuest(8, call.callee(15), call.at(0x134))) // __throw
            return;
    L_0134:
        r[2].ud[0] = sx(r[18].uw[0] + 0x5de0u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0x14c)))
                return;
        }
    L_014c:
        r[6].ud[0] = sx(call.hi(17));
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[6].uw[0] + call.lo(17));
        if (call.callGuest(8, call.callee(16), call.at(0x160))) // __cp_push_exception
            return;
    L_0160:
        if (call.callGuest(8, call.callee(18), call.at(0x168))) // __throw
            return;
    L_0168:
        r[16].ud[0] = sx(r[16].uw[0] + 0x1u);
        r[2].ud[0] = r[16].sd[0] < r[19].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[16].uw[0] << 2);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xf0)))
                    return;
                goto L_00f0;
            }
        }
    L_0178:
        if (call.callGuest(8, call.callee(19), call.at(0x180))) // terminate__Fv
            return;
    L_0180:
        if (call.callGuest(8, call.callee(20), call.at(0x188))) // __throw
            return;
    L_0188:
        r[2].ud[0] = sx(r[18].uw[0] + 0x5de0u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        if (call.checkpoint(32, call.at(0x12c)))
            return;
        goto L_012c;
    L_0194:
        r[4].ud[0] = r[20].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(21), call.at(0x19c))) // __cp_pop_exception
            return;
    L_019c:
        if (call.checkpoint(32, call.at(0x180)))
            return;
        goto L_0180;
    L_01a4:
        if (call.checkpoint(32, call.at(0x78)))
            return;
        goto L_0078;
    L_01ac:
        if (call.callGuest(8, call.callee(22), call.at(0x1b4))) // terminate__Fv
            return;
    L_01b4:
        call.jumpGuest(call.at(0x1b4));
        return; // falls through into the next function
    }
    SHARED_RESUMES(__check_eh_spec, 0x2c, 0x40, 0x50, 0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0x8c, 0xa8, 0xb8, 0xc8, 0xd0,
                   0xd8, 0xe0, 0xf0, 0x104, 0x10c, 0x120, 0x124, 0x12c, 0x134, 0x14c, 0x160, 0x168, 0x178, 0x180, 0x188,
                   0x194, 0x19c, 0x1a4, 0x1ac);
    SHARED_WAITS(__check_eh_spec);

    // void *__throw_bad_cast(): throws std::bad_cast. It calls __eh_alloc, __throw, __cp_push_exception, a function
    // pointer.
    // From TMB 0x218d18 __throw_bad_cast. Also binds TMB 0x218d98 __throw_bad_typeid.
    SHARED_ROUTINE(__throw_bad_cast, SHARED_SIG(0xbbeb34045d226f92ull, 0x80), calls, v0, "gccggccg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x30: goto L_0030;
        case 0x38: goto L_0038;
        case 0x40: goto L_0040;
        case 0x58: goto L_0058;
        case 0x6c: goto L_006c;
        case 0x74: goto L_0074;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[17].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[18].ud[0] = sx(call.hi(3));
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint32_t>(call, r[29].uw[0], r[17].uw[0]);
        if (call.callGuest(8, call.callee(1), call.at(0x2c))) // __eh_alloc
            return;
    L_002c:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0030:
        st<uint32_t>(call, r[16].uw[0], r[17].uw[0]);
        goto L_0040;
    L_0038:
        if (call.callGuest(8, call.callee(2), call.at(0x40))) // __throw
            return;
    L_0040:
        r[2].ud[0] = sx(r[18].uw[0] + call.lo(3));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0x58)))
                return;
        }
    L_0058:
        r[6].ud[0] = sx(call.hi(4));
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[6].uw[0] + call.lo(4));
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0x6c))) // __cp_push_exception
            return;
    L_006c:
        if (call.callGuest(8, call.callee(6), call.at(0x74))) // __throw
            return;
    L_0074:
        r[2].ud[0] = sx(r[18].uw[0] + call.lo(7));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        if (call.checkpoint(32, call.at(0x38)))
            return;
        goto L_0038;
        call.jumpGuest(call.at(0x80));
        return; // falls through into the next function
    }
    SHARED_RESUMES(__throw_bad_cast, 0x2c, 0x30, 0x38, 0x40, 0x58, 0x6c, 0x74);
    SHARED_WAITS(__throw_bad_cast);

    // __throw_bad_typeid (TMB 0x218d98): the same code as __throw_bad_cast (one shared routine binds both).
    // bool uncaught_exception(): whether an exception is thrown and not yet caught. It calls __get_eh_info.
    // From TMB 0x218e18 uncaught_exception__Fv.
    SHARED_ROUTINE(uncaught_exception__Fv, SHARED_SIG(0xc12cee703a30c5dcull, 0x34), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        case 0x24: goto L_0024;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __get_eh_info
            return;
    L_0010:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0024;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x14u)));
        r[3].ud[0] = r[2].ud[0] < 0x1ull ? 1u : 0u;
    L_0024:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = r[3].ud[0] + r[0].ud[0];
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(uncaught_exception__Fv, 0x10, 0x24);

    // const char *exception::what() const: the dynamic type's name (typeid(*this).name()). It calls a function
    // pointer.
    // From TMB 0x218e50 what__C9exception.
    SHARED_ROUTINE(what__C9exception, SHARED_SIG(0x0750cfe05cde93bfull, 0x28), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0x18)))
                return;
        }
    L_0018:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(what__C9exception, 0x18);
    SHARED_WAITS(what__C9exception);

    // bad_exception::~bad_exception(): the destructor; deletes the object when the in-charge flag says so. It calls
    // __builtin_delete.
    // From TMB 0x218e78 _$_13bad_exception. Also binds TMB 0x218f10 _$_9exception, 0x21b318 _$_10bad_typeid, 0x21b3b0
    // _$_8bad_cast.
    SHARED_ROUTINE(___13bad_exception, SHARED_SIG(0xca9c4b4e45ef6060ull, 0x30), calls, none, "gc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[5].ud[0] = r[5].ud[0] & 0x1ull;
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
            if (c)
            {
                goto L_0024;
            }
        }
        if (call.callGuest(8, call.callee(1), call.at(0x24))) // __builtin_delete
            return;
    L_0024:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(___13bad_exception, 0x24);
    SHARED_WAITS(___13bad_exception);

    // const type_info &__tf13bad_exception(): bad_exception's type_info, built on first use (__rtti_si over
    // exception). It calls __tf9exception, __rtti_si.
    // From TMB 0x218ec0 __tf13bad_exception. Also binds TMB 0x21b190 __tf17__class_type_info, 0x21b220
    // __tf14__si_type_info, 0x21b2a8 __tf16__user_type_info, 0x21b360 __tf10bad_typeid and 8 more.
    SHARED_ROUTINE(__tf13bad_exception, SHARED_SIG(0x45d3b5c907bb972dull, 0x50), calls, v0, "ggcggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x3c: goto L_003c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[3].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        r[16].ud[0] = sx(r[3].uw[0] + call.lo(1));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
            if (c)
            {
                goto L_003c;
            }
        }
        if (call.callGuest(8, call.callee(2), call.at(0x24))) // __tf9exception
            return;
    L_0024:
        r[5].ud[0] = sx(call.hi(3));
        r[6].ud[0] = sx(call.hi(4));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(3));
        r[6].ud[0] = sx(r[6].uw[0] + call.lo(4));
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0x3c))) // __rtti_si
            return;
    L_003c:
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__tf13bad_exception, 0x24, 0x3c);
    SHARED_WAITS(__tf13bad_exception);

    // _$_9exception (TMB 0x218f10): the same code as ___13bad_exception (one shared routine binds both).
    // const type_info &__tf9exception(): exception's type_info, built on first use (__rtti_user). It calls
    // __rtti_user.
    // From TMB 0x218f58 __tf9exception. Also binds TMB 0x21b488 __tf9type_info.
    SHARED_ROUTINE(__tf9exception, SHARED_SIG(0x3deae0bfa52d7a31ull, 0x40), calls, v0, "ggcg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[3].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + call.lo(0))));
        r[16].ud[0] = sx(r[3].uw[0] + call.lo(1));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
            if (c)
            {
                goto L_002c;
            }
        }
        r[5].ud[0] = sx(call.hi(3));
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(3));
        if (call.callGuest(8, call.callee(2), call.at(0x2c))) // __rtti_user
            return;
    L_002c:
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__tf9exception, 0x2c);

    // type_info::~type_info(): the destructor; deletes the object when asked. It calls __builtin_delete.
    // From TMB 0x21adf8 _$_9type_info.
    SHARED_ROUTINE(___9type_info, SHARED_SIG(0x36fc4da2d43dcc50ull, 0x30), calls, none, "gc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        r[5].ud[0] = r[5].ud[0] & 0x1ull;
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
            if (c)
            {
                goto L_0024;
            }
        }
        if (call.callGuest(8, call.callee(1), call.at(0x24))) // __builtin_delete
            return;
    L_0024:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(___9type_info, 0x24);
    SHARED_WAITS(___9type_info);

    // bool type_info::operator==(const type_info &) const: the same type: the same name (pointer, or strcmp). It calls
    // strcmp.
    // From TMB 0x21ae28 __eq__C9type_infoRC9type_info.
    SHARED_ROUTINE(__eq__C9type_infoRC9type_info, SHARED_SIG(0xe8caf5b455b2e96dull, 0x40), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        {
            const bool c = r[5].ud[0] == r[4].ud[0];
            r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0028;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        if (call.callGuest(8, call.callee(0), call.at(0x20)))
            return;
    L_0020:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0030;
            }
        }
    L_0028:
        r[16].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
    L_0030:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__eq__C9type_infoRC9type_info, 0x20, 0x28, 0x30);

    // void *__user_type_info::dcast(const type_info &, int, void *, const type_info *, void *) const: a dynamic cast
    // within a class with no bases: the object itself if the types match. It calls __eq__C9type_infoRC9type_info.
    // From TMB 0x21aed0 dcast__C16__user_type_infoRC9type_infoiPvPC9type_infoT3.
    SHARED_ROUTINE(dcast__C16__user_type_infoRC9type_infoiPvPC9type_infoT3, SHARED_SIG(0x723f8b0315dbe633ull, 0x2c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // __eq__C9type_infoRC9type_info
            return;
    L_0014:
        if (r[2].ud[0] == 0)
            r[16].ud[0] = r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(dcast__C16__user_type_infoRC9type_infoiPvPC9type_infoT3, 0x14);

    // void *__si_type_info::dcast(...) const: a dynamic cast through a single public base. It calls
    // __eq__C9type_infoRC9type_info, a function pointer.
    // From TMB 0x21af00 dcast__C14__si_type_infoRC9type_infoiPvPC9type_infoT3.
    SHARED_ROUTINE(dcast__C14__si_type_infoRC9type_infoiPvPC9type_infoT3, SHARED_SIG(0xb07c235c1c4f3fdcull, 0x94), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x70: goto L_0070;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff90u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = r[8].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[31].ud[0]);
        r[18].ud[0] = r[7].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x3c))) // __eq__C9type_infoRC9type_info
            return;
    L_003c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[18].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0070;
            }
        }
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + 0x4u)));
        r[8].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[3].uw[0] + 0x10u))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x14u)));
        {
            const uint32_t target = r[2].uw[0];
            r[4].ud[0] = sx(r[10].uw[0] + r[4].uw[0]);
            if (call.callGuest(8, target, call.at(0x70)))
                return;
        }
    L_0070:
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
    SHARED_RESUMES(dcast__C14__si_type_infoRC9type_infoiPvPC9type_infoT3, 0x3c, 0x70);

    // void *__class_type_info::dcast(...) const: a dynamic cast through multiple (and virtual) bases, with ambiguity
    // checks. It calls __eq__C9type_infoRC9type_info, a function pointer.
    // From TMB 0x21af98 dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3.
    SHARED_ROUTINE(dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3, SHARED_SIG(0xda33ab3896fe4600ull, 0x1d8), calls, v0, "cg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x48: goto L_0048;
        case 0x68: goto L_0068;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0xc0: goto L_00c0;
        case 0xec: goto L_00ec;
        case 0x108: goto L_0108;
        case 0x13c: goto L_013c;
        case 0x168: goto L_0168;
        case 0x180: goto L_0180;
        case 0x188: goto L_0188;
        case 0x18c: goto L_018c;
        case 0x190: goto L_0190;
        case 0x1a4: goto L_01a4;
        case 0x1a8: goto L_01a8;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff50u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        r[20].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[30].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[23].ud[0]);
        r[30].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[21].ud[0]);
        r[23].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[31].ud[0]);
        r[21].ud[0] = r[8].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[22].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        st<uint32_t>(call, r[29].uw[0], r[7].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x48))) // __eq__C9type_infoRC9type_info
            return;
    L_0048:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_01a8;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
        r[19].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[0].uw[0]);
            if (c)
            {
                goto L_01a4;
            }
        }
        r[22].ud[0] = r[0].ud[0] + r[0].ud[0];
    L_0068:
        {
            const bool c = r[30].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0090;
            }
        }
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x8u)));
        r[3].ud[0] = sx(r[22].uw[0] + r[10].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[2].uw[0] >> 30);
        {
            const bool c = r[2].ud[0] != r[4].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x4u)));
            if (c)
            {
                goto L_0190;
            }
        }
        r[10].ud[0] = sx(r[22].uw[0] + r[10].uw[0]);
        goto L_0098;
    L_0090:
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x8u)));
        r[10].ud[0] = sx(r[22].uw[0] + r[10].uw[0]);
    L_0098:
        r[2].ud[0] = sx(call.hi(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + 0x4u)));
        r[2].ud[0] = r[2].ud[0] | static_cast<uint64_t>(call.lo(1));
        r[4].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[2].ud[0] = r[3].ud[0] & r[2].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] >> 29);
        r[3].ud[0] = r[3].ud[0] & 0x1ull;
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[16].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
            if (c)
            {
                goto L_00c0;
            }
        }
        r[16].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
    L_00c0:
        r[10].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[20].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[30].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + 0x4u)));
        r[8].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[23].ud[0] + r[0].ud[0];
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[3].uw[0] + 0x10u))));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x14u)));
        {
            const uint32_t target = r[2].uw[0];
            r[4].ud[0] = sx(r[10].uw[0] + r[4].uw[0]);
            if (call.callGuest(8, target, call.at(0xec)))
                return;
        }
    L_00ec:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
                goto L_018c;
            }
        }
        {
            const bool c = r[19].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_0108;
            }
        }
        r[19].ud[0] = r[16].ud[0] + r[0].ud[0];
        goto L_0188;
    L_0108:
        {
            const bool c = r[19].ud[0] == r[16].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
                goto L_018c;
            }
        }
        {
            const bool c = r[21].ud[0] == r[0].ud[0];
            r[5].ud[0] = r[21].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0180;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = r[19].ud[0] + r[0].ud[0];
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[3].uw[0] + 0x10u))));
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x14u)));
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const uint32_t target = r[2].uw[0];
            r[4].ud[0] = sx(r[20].uw[0] + r[4].uw[0]);
            if (call.callGuest(8, target, call.at(0x13c)))
                return;
        }
    L_013c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[20].uw[0] + 0x4u)));
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[3].uw[0] + 0x10u))));
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x14u)));
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(r[20].uw[0] + r[4].uw[0]);
        {
            const uint32_t target = r[2].uw[0];
            r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (call.callGuest(8, target, call.at(0x168)))
                return;
        }
    L_0168:
        {
            const bool c = r[17].ud[0] == r[2].ud[0];
            if (c)
            {
                r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
                goto L_01a8;
            }
        }
        {
            const bool c = r[17].ud[0] == r[23].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
                goto L_018c;
            }
        }
        {
            const bool c = r[2].ud[0] == r[23].ud[0];
            r[19].ud[0] = r[16].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0188;
            }
        }
    L_0180:
        r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_01a8;
    L_0188:
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0xcu)));
    L_018c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x4u)));
    L_0190:
        r[2].ud[0] = sx(r[2].uw[0] + 0x1u);
        st<uint32_t>(call, (r[29].uw[0] + 0x4u), r[2].uw[0]);
        r[2].ud[0] = r[2].ud[0] < r[5].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[22].ud[0] = sx(r[22].uw[0] + 0x8u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x68)))
                    return;
                goto L_0068;
            }
        }
    L_01a4:
        r[2].ud[0] = r[19].ud[0] + r[0].ud[0];
    L_01a8:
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
    SHARED_RESUMES(dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3, 0x48, 0x68, 0x90, 0x98, 0xc0, 0xec, 0x108,
                   0x13c, 0x168, 0x180, 0x188, 0x18c, 0x190, 0x1a4, 0x1a8);
    SHARED_WAITS(dcast__C17__class_type_infoRC9type_infoiPvPC9type_infoT3);

    // __class_type_info::__class_type_info(const char *, const base_info *, size_t): the constructor: name, base list
    // and count, vtable. A leaf (no calls).
    // From TMB 0x21b170 __17__class_type_infoPCcPCQ217__class_type_info9base_infoUi.
    SHARED_ROUTINE(__17__class_type_infoPCcPCQ217__class_type_info9base_infoUi, SHARED_SIG(0x028c6caa42fd80a7ull, 0x20), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[6].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        {
            st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[7].uw[0]);
            return;
        }
    }
    SHARED_WAITS(__17__class_type_infoPCcPCQ217__class_type_info9base_infoUi);

    // __tf17__class_type_info (TMB 0x21b190): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf14__si_type_info (TMB 0x21b220): the same code as __tf13bad_exception (one shared routine binds both).
    // __user_type_info::__user_type_info(const char *): the constructor: name and vtable. A leaf (no calls).
    // From TMB 0x21b290 __16__user_type_infoPCc.
    SHARED_ROUTINE(__16__user_type_infoPCc, SHARED_SIG(0x46a0384752fcad13ull, 0x18), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(0));
        st<uint32_t>(call, r[2].uw[0], r[5].uw[0]);
        {
            st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[3].uw[0]);
            return;
        }
    }
    SHARED_WAITS(__16__user_type_infoPCc);

    // __tf16__user_type_info (TMB 0x21b2a8): the same code as __tf13bad_exception (one shared routine binds both).
    // _$_10bad_typeid (TMB 0x21b318): the same code as ___13bad_exception (one shared routine binds both).
    // __tf10bad_typeid (TMB 0x21b360): the same code as __tf13bad_exception (one shared routine binds both).
    // _$_8bad_cast (TMB 0x21b3b0): the same code as ___13bad_exception (one shared routine binds both).
    // __tf8bad_cast (TMB 0x21b3f8): the same code as __tf13bad_exception (one shared routine binds both).
    // bool type_info::operator!=(const type_info &) const: not operator==. It calls __eq__C9type_infoRC9type_info.
    // From TMB 0x21b448 __ne__C9type_infoRC9type_info.
    SHARED_ROUTINE(__ne__C9type_infoRC9type_info, SHARED_SIG(0xe1d2796439317212ull, 0x20), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // __eq__C9type_infoRC9type_info
            return;
    L_0010:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = r[2].ud[0] ^ 0x1ull;
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__ne__C9type_infoRC9type_info, 0x10);

    // __tf9type_info (TMB 0x21b488): the same code as __tf9exception (one shared routine binds both).
    // bool type_info::before(const type_info &) const: the collation order: strcmp of the names < 0. It calls strcmp.
    // From TMB 0x21b4c8 before__C9type_infoRC9type_info.
    SHARED_ROUTINE(before__C9type_infoRC9type_info, SHARED_SIG(0x0f9c77862c529e2dull, 0x24), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        if (call.callGuest(8, call.callee(0), call.at(0x14)))
            return;
    L_0014:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] >> 31);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(before__C9type_infoRC9type_info, 0x14);

    // void *__throw_type_match_rtti(const void *catch_type, const void *throw_type, void *objptr): whether a thrown
    // object matches a catch type (same type, pointers with qualification conversions, a base class through dcast);
    // the adjusted object or null. It calls __eq__C9type_infoRC9type_info, __dynamic_cast, __tfv, a function pointer.
    // From TMB 0x21b4f0 __throw_type_match_rtti.
    SHARED_ROUTINE(__throw_type_match_rtti, SHARED_SIG(0xe114f8f075c4cda7ull, 0x4c8), calls, v0, "cggcggcggcggcggccccggcggcggcggcggcggcggcggcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x54: goto L_0054;
        case 0x80: goto L_0080;
        case 0x84: goto L_0084;
        case 0x9c: goto L_009c;
        case 0xc4: goto L_00c4;
        case 0xc8: goto L_00c8;
        case 0x104: goto L_0104;
        case 0x148: goto L_0148;
        case 0x158: goto L_0158;
        case 0x18c: goto L_018c;
        case 0x19c: goto L_019c;
        case 0x1d0: goto L_01d0;
        case 0x1e0: goto L_01e0;
        case 0x1ec: goto L_01ec;
        case 0x224: goto L_0224;
        case 0x22c: goto L_022c;
        case 0x23c: goto L_023c;
        case 0x264: goto L_0264;
        case 0x268: goto L_0268;
        case 0x274: goto L_0274;
        case 0x298: goto L_0298;
        case 0x2a0: goto L_02a0;
        case 0x2b0: goto L_02b0;
        case 0x2d8: goto L_02d8;
        case 0x2dc: goto L_02dc;
        case 0x2f4: goto L_02f4;
        case 0x31c: goto L_031c;
        case 0x320: goto L_0320;
        case 0x340: goto L_0340;
        case 0x350: goto L_0350;
        case 0x370: goto L_0370;
        case 0x374: goto L_0374;
        case 0x384: goto L_0384;
        case 0x3a4: goto L_03a4;
        case 0x3a8: goto L_03a8;
        case 0x3c8: goto L_03c8;
        case 0x3f4: goto L_03f4;
        case 0x404: goto L_0404;
        case 0x430: goto L_0430;
        case 0x440: goto L_0440;
        case 0x480: goto L_0480;
        case 0x488: goto L_0488;
        case 0x490: goto L_0490;
        case 0x494: goto L_0494;
        case 0x498: goto L_0498;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff50u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[17].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[22].ud[0]);
        r[16].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0xa0u), r[31].ud[0]);
        r[22].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x90u), r[30].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[23].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[21].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[20].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[18].ud[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x3c))) // __eq__C9type_infoRC9type_info
            return;
    L_003c:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[22].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0498;
            }
        }
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            st<uint32_t>(call, r[29].uw[0], r[0].uw[0]);
            if (c)
            {
                goto L_0054;
            }
        }
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0084;
    L_0054:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(1));
        r[8].ud[0] = sx(call.hi(2));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(1));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(2));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x80))) // __dynamic_cast
            return;
    L_0080:
        r[10].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0084:
        {
            const bool c = r[10].ud[0] != r[0].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + 0x4u)));
                goto L_0274;
            }
        }
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
                goto L_009c;
            }
        }
        r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_00c8;
    L_009c:
        r[5].ud[0] = sx(call.hi(4));
        r[8].ud[0] = sx(call.hi(5));
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(4));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(5));
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(6), call.at(0xc4))) // __dynamic_cast
            return;
    L_00c4:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_00c8:
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0104;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(7));
        r[8].ud[0] = sx(call.hi(8));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(7));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(8));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[7].ud[0] = sx(r[17].uw[0] + r[7].uw[0]);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(9), call.at(0x104))) // __dynamic_cast
            return;
    L_0104:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
                goto L_0498;
            }
        }
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0148;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(10));
        r[8].ud[0] = sx(call.hi(11));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(10));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(11));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(12), call.at(0x148))) // __dynamic_cast
            return;
    L_0148:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[19].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0158;
            }
        }
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xcu)));
    L_0158:
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_018c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(13));
        r[8].ud[0] = sx(call.hi(14));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(13));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(14));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[17].uw[0] + r[7].uw[0]);
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(15), call.at(0x18c))) // __dynamic_cast
            return;
    L_018c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_019c;
            }
        }
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[18].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xcu)));
    L_019c:
        r[2].ud[0] = r[19].ud[0] & 0x1ull;
        r[20].ud[0] = r[18].ud[0] & 0x1ull;
        r[2].ud[0] = r[20].sd[0] < r[2].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        r[3].ud[0] = r[19].ud[0] & 0x2ull;
        r[2].ud[0] = r[18].ud[0] & 0x2ull;
        r[2].ud[0] = r[2].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(16), call.at(0x1d0))) // __eq__C9type_infoRC9type_info
            return;
    L_01d0:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[29].uw[0], r[22].uw[0]);
                goto L_0494;
            }
        }
        if (call.callGuest(8, call.callee(17), call.at(0x1e0))) // __tfv
            return;
    L_01e0:
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(18), call.at(0x1ec))) // __eq__C9type_infoRC9type_info
            return;
    L_01ec:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_022c;
            }
        }
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[8].ud[0] = sx(call.hi(20));
            if (c)
            {
                goto L_0490;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(19));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(19));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(20));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(21), call.at(0x224))) // __dynamic_cast
            return;
    L_0224:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[29].uw[0], r[22].uw[0]);
                goto L_0494;
            }
        }
    L_022c:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
                goto L_023c;
            }
        }
        r[10].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0268;
    L_023c:
        r[5].ud[0] = sx(call.hi(22));
        r[8].ud[0] = sx(call.hi(23));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(22));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(23));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(24), call.at(0x264))) // __dynamic_cast
            return;
    L_0264:
        r[10].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0268:
        {
            const bool c = r[10].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_02a0;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[10].uw[0] + 0x4u)));
    L_0274:
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[3].uw[0] + 0x10u))));
        r[8].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x14u)));
        r[9].ud[0] = r[0].ud[0] + r[0].ud[0];
        {
            const uint32_t target = r[2].uw[0];
            r[4].ud[0] = sx(r[10].uw[0] + r[4].uw[0]);
            if (call.callGuest(8, target, call.at(0x298)))
                return;
        }
    L_0298:
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        goto L_0494;
    L_02a0:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
                goto L_02b0;
            }
        }
        r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_02dc;
    L_02b0:
        r[5].ud[0] = sx(call.hi(25));
        r[8].ud[0] = sx(call.hi(26));
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(25));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(26));
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(27), call.at(0x2d8))) // __dynamic_cast
            return;
    L_02d8:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_02dc:
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
                goto L_02f4;
            }
        }
        r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0320;
    L_02f4:
        r[5].ud[0] = sx(call.hi(28));
        r[8].ud[0] = sx(call.hi(29));
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(28));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(29));
        r[7].ud[0] = sx(r[17].uw[0] + r[7].uw[0]);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(30), call.at(0x31c))) // __dynamic_cast
            return;
    L_031c:
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0320:
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[30].ud[0] = sx(call.hi(37));
            if (c)
            {
                goto L_0494;
            }
        }
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        r[21].ud[0] = sx(call.hi(32));
        r[23].ud[0] = sx(call.hi(31));
        goto L_03c8;
    L_0340:
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
                goto L_0350;
            }
        }
        r[17].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_0374;
    L_0350:
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[23].uw[0] + call.lo(31));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[21].uw[0] + call.lo(32));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[7].ud[0] = sx(r[17].uw[0] + r[7].uw[0]);
        if (call.callGuest(8, call.callee(33), call.at(0x370))) // __dynamic_cast
            return;
    L_0370:
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0374:
        {
            const bool c = r[16].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
                goto L_0384;
            }
        }
        r[16].ud[0] = r[0].ud[0] + r[0].ud[0];
        goto L_03a8;
    L_0384:
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[23].uw[0] + call.lo(34));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[21].uw[0] + call.lo(35));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        if (call.callGuest(8, call.callee(36), call.at(0x3a4))) // __dynamic_cast
            return;
    L_03a4:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_03a8:
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[18].ud[0] ^ 0x1ull;
            if (c)
            {
                goto L_0494;
            }
        }
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[2].ud[0] = r[2].ud[0] & 0x1ull;
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x8u)));
        if (r[2].ud[0] != 0)
            r[20].ud[0] = r[0].ud[0];
    L_03c8:
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_03f4;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[5].ud[0] = sx(r[30].uw[0] + call.lo(37));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[21].uw[0] + call.lo(38));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[9].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[7].ud[0] = sx(r[16].uw[0] + r[7].uw[0]);
        if (call.callGuest(8, call.callee(39), call.at(0x3f4))) // __dynamic_cast
            return;
    L_03f4:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[19].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0404;
            }
        }
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[19].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xcu)));
    L_0404:
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0430;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[5].ud[0] = sx(r[30].uw[0] + call.lo(40));
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[8].ud[0] = sx(r[21].uw[0] + call.lo(41));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[9].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[7].ud[0] = sx(r[17].uw[0] + r[7].uw[0]);
        if (call.callGuest(8, call.callee(42), call.at(0x430))) // __dynamic_cast
            return;
    L_0430:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[18].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0440;
            }
        }
        r[17].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x8u)));
        r[18].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0xcu)));
    L_0440:
        r[6].ud[0] = r[19].ud[0] & 0x1ull;
        r[5].ud[0] = r[18].ud[0] & 0x1ull;
        r[2].ud[0] = r[5].sd[0] < r[6].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = r[19].ud[0] & 0x2ull;
            if (c)
            {
                goto L_0494;
            }
        }
        r[3].ud[0] = r[18].ud[0] & 0x2ull;
        r[2].ud[0] = r[3].sd[0] < r[4].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
            if (c)
            {
                goto L_0498;
            }
        }
        {
            const bool c = r[20].ud[0] != r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
                goto L_0480;
            }
        }
        r[2].ud[0] = r[6].sd[0] < r[5].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[4].sd[0] < r[3].sd[0] ? 1u : 0u;
            if (c)
            {
                goto L_0494;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0494;
            }
        }
    L_0480:
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(43), call.at(0x488))) // __eq__C9type_infoRC9type_info
            return;
    L_0488:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x340)))
                    return;
                goto L_0340;
            }
        }
    L_0490:
        st<uint32_t>(call, r[29].uw[0], r[22].uw[0]);
    L_0494:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
    L_0498:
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
    SHARED_RESUMES(__throw_type_match_rtti, 0x3c, 0x54, 0x80, 0x84, 0x9c, 0xc4, 0xc8, 0x104, 0x148, 0x158, 0x18c, 0x19c,
                   0x1d0, 0x1e0, 0x1ec, 0x224, 0x22c, 0x23c, 0x264, 0x268, 0x274, 0x298, 0x2a0, 0x2b0, 0x2d8, 0x2dc,
                   0x2f4, 0x31c, 0x320, 0x340, 0x350, 0x370, 0x374, 0x384, 0x3a4, 0x3a8, 0x3c8, 0x3f4, 0x404, 0x430,
                   0x440, 0x480, 0x488, 0x490, 0x494, 0x498);

    // bool __is_pointer(void *p): whether a type_info is a __pointer_type_info (dynamic_cast). It calls
    // __dynamic_cast.
    // From TMB 0x21b9b8 __is_pointer__FPv.
    SHARED_ROUTINE(__is_pointer__FPv, SHARED_SIG(0x92e959a85b4258a6ull, 0x50), calls, v0, "ggc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xfffffff0u);
        r[3].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[31].ud[0]);
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0040;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[5].ud[0] = sx(call.hi(0));
        r[8].ud[0] = sx(call.hi(1));
        r[5].ud[0] = sx(r[5].uw[0] + call.lo(0));
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, r[2].uw[0])));
        r[8].ud[0] = sx(r[8].uw[0] + call.lo(1));
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        r[9].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[7].ud[0] = sx(r[3].uw[0] + r[7].uw[0]);
        r[6].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(2), call.at(0x40))) // __dynamic_cast
            return;
    L_0040:
        r[31].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[2].ud[0] = r[0].ud[0] < r[2].ud[0] ? 1u : 0u;
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x10u);
            return;
        }
    }
    SHARED_RESUMES(__is_pointer__FPv, 0x40);

    // void *__dynamic_cast(const type_info &(*from)(void), const type_info &(*to)(void), int require_public, void
    // *address, const type_info &(*sub)(void), void *subptr): dynamic_cast: the from type's dcast towards the target.
    // It calls a function pointer.
    // From TMB 0x21bad0 __dynamic_cast.
    SHARED_ROUTINE(__dynamic_cast, SHARED_SIG(0xe1e9f38deba3cb8eull, 0xac), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x40: goto L_0040;
        case 0x58: goto L_0058;
        case 0x60: goto L_0060;
        case 0x80: goto L_0080;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffff70u);
        st<uint64_t>(call, (r[29].uw[0] + 0x70u), r[23].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x60u), r[22].ud[0]);
        r[23].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[21].ud[0]);
        r[22].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[20].ud[0]);
        r[21].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        r[20].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x80u), r[31].ud[0]);
        {
            const uint32_t target = r[4].uw[0];
            r[19].ud[0] = r[8].ud[0] + r[0].ud[0];
            if (call.callGuest(8, target, call.at(0x40)))
                return;
        }
    L_0040:
        r[17].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x4u)));
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int16_t>(ld<uint16_t>(call, (r[16].uw[0] + 0x10u))));
        r[16].ud[0] = sx(r[16].uw[0] + 0x10u);
        {
            const uint32_t target = r[20].uw[0];
            r[17].ud[0] = sx(r[17].uw[0] + r[2].uw[0]);
            if (call.callGuest(8, target, call.at(0x58)))
                return;
        }
    L_0058:
        {
            const uint32_t target = r[19].uw[0];
            r[18].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (call.callGuest(8, target, call.at(0x60)))
                return;
        }
    L_0060:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[18].ud[0] + r[0].ud[0];
        r[6].ud[0] = r[21].ud[0] + r[0].ud[0];
        r[7].ud[0] = r[22].ud[0] + r[0].ud[0];
        r[9].ud[0] = r[23].ud[0] + r[0].ud[0];
        {
            const uint32_t target = r[3].uw[0];
            r[8].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (call.callGuest(8, target, call.at(0x80)))
                return;
        }
    L_0080:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x80u));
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
    SHARED_RESUMES(__dynamic_cast, 0x40, 0x58, 0x60, 0x80);

    // __tf17__array_type_info (TMB 0x21bf38): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf16__ptmd_type_info (TMB 0x21bfa8): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf16__ptmf_type_info (TMB 0x21c018): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf16__func_type_info (TMB 0x21c088): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf19__builtin_type_info (TMB 0x21c0f8): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf16__attr_type_info (TMB 0x21c168): the same code as __tf13bad_exception (one shared routine binds both).
    // __tf19__pointer_type_info (TMB 0x21c1d8): the same code as __tf13bad_exception (one shared routine binds both).
    // void *operator new(size_t size): malloc (size 0 as 1); while it fails, the new handler, or throws bad_alloc when
    // there is none. It calls malloc, __eh_alloc, __throw, __cp_push_exception, __start_cp_handler, __tf9bad_alloc,
    // __check_eh_spec, __cp_pop_exception, terminate__Fv, a function pointer.
    // From TMB 0x21acd0 __builtin_new.
    SHARED_ROUTINE(__builtin_new, SHARED_SIG(0x628dbda5bc848c0cull, 0x128), calls, v0, "chgccgcgccccccccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x30: goto L_0030;
        case 0x3c: goto L_003c;
        case 0x50: goto L_0050;
        case 0x54: goto L_0054;
        case 0x5c: goto L_005c;
        case 0x64: goto L_0064;
        case 0x7c: goto L_007c;
        case 0x90: goto L_0090;
        case 0x98: goto L_0098;
        case 0xa0: goto L_00a0;
        case 0xa8: goto L_00a8;
        case 0xb8: goto L_00b8;
        case 0xc0: goto L_00c0;
        case 0xcc: goto L_00cc;
        case 0xd4: goto L_00d4;
        case 0xdc: goto L_00dc;
        case 0xec: goto L_00ec;
        case 0xf4: goto L_00f4;
        case 0xfc: goto L_00fc;
        case 0x104: goto L_0104;
        case 0x10c: goto L_010c;
        case 0x114: goto L_0114;
        case 0x118: goto L_0118;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffa0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[17].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint64_t>(call, (r[29].uw[0] + 0x50u), r[31].ud[0]);
        if (r[4].ud[0] != 0)
            r[17].ud[0] = r[4].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(0), call.at(0x24)))
            return;
    L_0024:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
            if (c)
            {
                goto L_0114;
            }
        }
        r[16].ud[0] = sx(call.hi(1));
    L_0030:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x35e8u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[18].ud[0] = sx(call.hi(5));
            if (c)
            {
                goto L_0098;
            }
        }
    L_003c:
        r[2].ud[0] = sx(call.hi(2));
        r[17].ud[0] = sx(r[2].uw[0] + call.lo(2));
        r[4].ud[0] = sx(r[0].uw[0] + 0x4u);
        st<uint32_t>(call, r[29].uw[0], r[17].uw[0]);
        if (call.callGuest(8, call.callee(3), call.at(0x50))) // __eh_alloc
            return;
    L_0050:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0054:
        st<uint32_t>(call, r[16].uw[0], r[17].uw[0]);
        goto L_0064;
    L_005c:
        if (call.callGuest(8, call.callee(4), call.at(0x64))) // __throw
            return;
    L_0064:
        r[2].ud[0] = sx(r[18].uw[0] + call.lo(5));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0x7c)))
                return;
        }
    L_007c:
        r[6].ud[0] = sx(call.hi(7));
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[6].ud[0] = sx(r[6].uw[0] + call.lo(7));
        if (call.callGuest(8, call.callee(6), call.at(0x90))) // __cp_push_exception
            return;
    L_0090:
        if (call.callGuest(8, call.callee(8), call.at(0x98))) // __throw
            return;
    L_0098:
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0xa0)))
                return;
        }
    L_00a0:
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(9), call.at(0xa8)))
            return;
    L_00a8:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x50u));
            if (c)
            {
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        goto L_0118;
    L_00b8:
        if (call.callGuest(8, call.callee(10), call.at(0xc0))) // __throw
            return;
    L_00c0:
        r[2].ud[0] = sx(r[18].uw[0] + 0x5de0u);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        if (call.checkpoint(32, call.at(0x5c)))
            return;
        goto L_005c;
    L_00cc:
        if (call.callGuest(8, call.callee(11), call.at(0xd4))) // __start_cp_handler
            return;
    L_00d4:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(12), call.at(0xdc))) // __tf9bad_alloc
            return;
    L_00dc:
        st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[2].uw[0]);
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[5].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(13), call.at(0xec))) // __check_eh_spec
            return;
    L_00ec:
        if (call.callGuest(8, call.callee(14), call.at(0xf4))) // __throw
            return;
    L_00f4:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(15), call.at(0xfc))) // __cp_pop_exception
            return;
    L_00fc:
        if (call.checkpoint(32, call.at(0xec)))
            return;
        goto L_00ec;
    L_0104:
        if (call.checkpoint(32, call.at(0xb8)))
            return;
        goto L_00b8;
    L_010c:
        if (call.callGuest(8, call.callee(16), call.at(0x114))) // terminate__Fv
            return;
    L_0114:
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
    L_0118:
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x60u);
            return;
        }
    }
    SHARED_RESUMES(__builtin_new, 0x24, 0x30, 0x3c, 0x50, 0x54, 0x5c, 0x64, 0x7c, 0x90, 0x98, 0xa0, 0xa8, 0xb8, 0xc0,
                   0xcc, 0xd4, 0xdc, 0xec, 0xf4, 0xfc, 0x104, 0x10c, 0x114, 0x118);
    SHARED_WAITS(__builtin_new);

    // void operator delete(void *ptr): free, if not null. It calls free, __throw, __start_cp_handler, __check_eh_spec,
    // __cp_pop_exception, terminate__Fv.
    // From TMB 0x21ac58 __builtin_delete.
    SHARED_ROUTINE(__builtin_delete, SHARED_SIG(0x99f79b09891d01a9ull, 0x78), calls, none, "ccccccc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x20: goto L_0020;
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        case 0x34: goto L_0034;
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x60: goto L_0060;
        case 0x68: goto L_0068;
        case 0x6c: goto L_006c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[31].ud[0]);
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_0068;
            }
        }
        if (call.callGuest(8, call.callee(0), call.at(0x18)))
            return;
    L_0018:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        goto L_006c;
    L_0020:
        if (call.callGuest(8, call.callee(1), call.at(0x28))) // __throw
            return;
    L_0028:
        if (call.callGuest(8, call.callee(2), call.at(0x30))) // __start_cp_handler
            return;
    L_0030:
        r[16].ud[0] = r[2].ud[0] + r[0].ud[0];
    L_0034:
        r[4].ud[0] = r[0].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(3), call.at(0x40))) // __check_eh_spec
            return;
    L_0040:
        if (call.callGuest(8, call.callee(4), call.at(0x48))) // __throw
            return;
    L_0048:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(5), call.at(0x50))) // __cp_pop_exception
            return;
    L_0050:
        if (call.checkpoint(32, call.at(0x40)))
            return;
        goto L_0040;
    L_0058:
        if (call.checkpoint(32, call.at(0x20)))
            return;
        goto L_0020;
    L_0060:
        if (call.callGuest(8, call.callee(6), call.at(0x68))) // terminate__Fv
            return;
    L_0068:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
    L_006c:
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(__builtin_delete, 0x18, 0x20, 0x28, 0x30, 0x34, 0x40, 0x48, 0x50, 0x58, 0x60, 0x68, 0x6c);
    SHARED_WAITS(__builtin_delete);

    // bad_exception::bad_exception(): the constructor: the vtable word. A leaf (no calls).
    // From TMB 0x218ea8 __13bad_exception. Also binds TMB 0x218f40 __9exception, 0x21b348 __10bad_typeid, 0x21b3e0
    // __8bad_cast.
    SHARED_ROUTINE(__13bad_exception, SHARED_SIG(0x3e0bf07d7eb25c3aull, 0x14), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(0));
        {
            st<uint32_t>(call, r[4].uw[0], r[3].uw[0]);
            return;
        }
    }

    // __9exception (TMB 0x218f40): the same code as __13bad_exception (one shared routine binds both).
    // void __rtti_class(void *addr, const char *name, const __class_type_info::base_info *bl, size_t bn):
    // placement-constructs a __class_type_info at addr (nothing when addr is 0): its vtable, the name n, its base list
    // and count. A leaf (no calls).
    // From TMB 0x21ae68 __rtti_class.
    SHARED_ROUTINE(__rtti_class, SHARED_SIG(0xb46783c1c70fcea0ull, 0x24), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(0));
            if (c)
            {
                goto L_001c;
            }
        }
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[7].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[6].uw[0]);
    L_001c:
        {
            return;
        }
    }
    SHARED_RESUMES(__rtti_class, 0x1c);

    // void __rtti_si(void *addr, const char *n, const type_info *ti): placement-constructs a __si_type_info at addr
    // (nothing when addr is 0): its vtable, the name n and its single base. A leaf (no calls).
    // From TMB 0x21ae90 __rtti_si. Also binds TMB 0x21ba08 __rtti_ptr.
    SHARED_ROUTINE(__rtti_si, SHARED_SIG(0xed1f2f170cea3668ull, 0x20), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(0));
            if (c)
            {
                goto L_0018;
            }
        }
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[6].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
    L_0018:
        {
            return;
        }
    }
    SHARED_RESUMES(__rtti_si, 0x18);

    // void __rtti_user(void *addr, const char *name): placement-constructs a __user_type_info at addr (nothing when
    // addr is 0): its vtable, the name n. A leaf (no calls).
    // From TMB 0x21aeb0 __rtti_user. Also binds TMB 0x21ba50 __rtti_func, 0x21ba70 __rtti_ptmf, 0x21ba90 __rtti_ptmd,
    // 0x21bab0 __rtti_array.
    SHARED_ROUTINE(__rtti_user, SHARED_SIG(0x02190efc1514740bull, 0x1c), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(0));
            if (c)
            {
                goto L_0014;
            }
        }
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
    L_0014:
        {
            return;
        }
    }
    SHARED_RESUMES(__rtti_user, 0x14);

    // __si_type_info::__si_type_info(const char *n, const __user_type_info &b): the constructor: the vtable, the name
    // and the base. A leaf (no calls).
    // From TMB 0x21b200 __14__si_type_infoPCcRC16__user_type_info.
    SHARED_ROUTINE(__14__si_type_infoPCcRC16__user_type_info, SHARED_SIG(0xde328e0451354d6cull, 0x1c), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        r[2].ud[0] = sx(call.hi(0));
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[6].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        {
            r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
            return;
        }
    }

    // __10bad_typeid (TMB 0x21b348): the same code as __13bad_exception (one shared routine binds both).
    // __8bad_cast (TMB 0x21b3e0): the same code as __13bad_exception (one shared routine binds both).
    // const char *type_info::name() const: the type's name (its word 0). A leaf (no calls).
    // From TMB 0x21b468 name__C9type_info.
    SHARED_ROUTINE(name__C9type_info, SHARED_SIG(0x5a5fcf61b11d0c12ull, 0x8), calls, v0, "")
    {
        auto &r = call.ctx->r;
        {
            r[2].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
            return;
        }
    }

    // __rtti_ptr (TMB 0x21ba08): the same code as __rtti_si (one shared routine binds both).
    // void __rtti_attr(void *addr, const char *n, int attrval, const type_info *ti): placement-constructs a
    // __attr_type_info at addr (nothing when addr is 0): its vtable, the name n, the qualifiers and the type. A leaf
    // (no calls).
    // From TMB 0x21ba28 __rtti_attr.
    SHARED_ROUTINE(__rtti_attr, SHARED_SIG(0x370585eec71c2b10ull, 0x24), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(0));
            if (c)
            {
                goto L_001c;
            }
        }
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[6].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[7].uw[0]);
    L_001c:
        {
            return;
        }
    }
    SHARED_RESUMES(__rtti_attr, 0x1c);

    // __rtti_func (TMB 0x21ba50): the same code as __rtti_user (one shared routine binds both).
    // __rtti_ptmf (TMB 0x21ba70): the same code as __rtti_user (one shared routine binds both).
    // __rtti_ptmd (TMB 0x21ba90): the same code as __rtti_user (one shared routine binds both).
    // __rtti_array (TMB 0x21bab0): the same code as __rtti_user (one shared routine binds both).
    // const type_info &__tfv(): the type_info of a builtin type (void), built in its static on the first call (the
    // vtable word set, the name). A leaf (no calls).
    // From TMB 0x21bb80 __tfv. Also binds TMB 0x21bbb8 __tfx, 0x21bbf0 __tfl, 0x21bc28 __tfi, 0x21bc60 __tfs and 12
    // more.
    SHARED_ROUTINE(__tfv, SHARED_SIG(0x28b4549aad652476ull, 0x34), calls, v0, "gggggg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        r[4].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + call.lo(0))));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[5].ud[0] = sx(r[4].uw[0] + call.lo(1));
            if (c)
            {
                goto L_002c;
            }
        }
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            r[3].ud[0] = sx(call.hi(2));
            if (c)
            {
                goto L_002c;
            }
        }
        r[2].ud[0] = sx(call.hi(3));
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(2));
        r[2].ud[0] = sx(r[2].uw[0] + call.lo(3));
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, (r[4].uw[0] + call.lo(4)), r[3].uw[0]);
    L_002c:
        {
            r[2].ud[0] = sx(r[4].uw[0] + call.lo(5));
            return;
        }
    }
    SHARED_RESUMES(__tfv, 0x2c);

    // __tfx (TMB 0x21bbb8): the same code as __tfv (one shared routine binds both).
    // __tfl (TMB 0x21bbf0): the same code as __tfv (one shared routine binds both).
    // __tfi (TMB 0x21bc28): the same code as __tfv (one shared routine binds both).
    // __tfs (TMB 0x21bc60): the same code as __tfv (one shared routine binds both).
    // __tfb (TMB 0x21bc98): the same code as __tfv (one shared routine binds both).
    // __tfc (TMB 0x21bcd0): the same code as __tfv (one shared routine binds both).
    // __tfw (TMB 0x21bd08): the same code as __tfv (one shared routine binds both).
    // __tfr (TMB 0x21bd40): the same code as __tfv (one shared routine binds both).
    // __tfd (TMB 0x21bd78): the same code as __tfv (one shared routine binds both).
    // __tff (TMB 0x21bdb0): the same code as __tfv (one shared routine binds both).
    // __tfUi (TMB 0x21bde8): the same code as __tfv (one shared routine binds both).
    // __tfUl (TMB 0x21be20): the same code as __tfv (one shared routine binds both).
    // __tfUx (TMB 0x21be58): the same code as __tfv (one shared routine binds both).
    // __tfUs (TMB 0x21be90): the same code as __tfv (one shared routine binds both).
    // __tfUc (TMB 0x21bec8): the same code as __tfv (one shared routine binds both).
    // __tfSc (TMB 0x21bf00): the same code as __tfv (one shared routine binds both).
    // void *operator new[](size_t, void *place): placement new[]: place. A leaf (no calls).
    // From TMB 0x21abb8 __vn__FUiPv. Also binds TMB 0x21abc0 __nw__FUiPv. Matches VP2S 0x1266d0 fn_1266d0, 0x127398
    // fn_127398, 0x133388 fn_133388.
    SHARED_ROUTINE(__vn__FUiPv, SHARED_SIG(0xc2a4f98e0d416011ull, 0x8), calls, v0, "")
    {
        auto &r = call.ctx->r;
        {
            r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
            return;
        }
    }

    // __nw__FUiPv (TMB 0x21abc0): the same code as __vn__FUiPv (one shared routine binds both).
}
