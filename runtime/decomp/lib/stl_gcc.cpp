// SPDX-License-Identifier: MIT
// The SGI STL of GCC 2.9x (stl_alloc.h's allocators; stl_map.h and stl_tree.h instantiated for TMB's map<unsigned
// short, unsigned short> and map<unsigned int, unsigned short>: they bind by signature, so any game whose
// instantiation compiles to the same code): shared decomp routines (docs/specs/shared-decomp.md, step 3), written from
// TMB's code (SCUS_971.01): the generated code of each function, statement for statement (in TMB's lifter's form),
// every address of TMB's turned into a reference (call.ref, hi, lo, callee, tailCallRef, at). Each routine names the
// TMB function it was written from and the VP2S and DC functions whose signature it matches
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

    // void *__malloc_alloc_template<0>::_S_oom_malloc(size_t n): malloc failed: calls the out-of-memory handler and
    // retries; with none, prints "out of memory" and exits. It calls printf, exit, malloc, a function pointer.
    // From TMB 0x1fa900 _S_oom_malloc__t23__malloc_alloc_template1i0Ui.
    SHARED_ROUTINE(_S_oom_malloc__t23__malloc_alloc_template1i0Ui, SHARED_SIG(0xd9d0110d0b4df021ull, 0x64), calls, v0, "pcgccp")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x30: goto L_0030;
        case 0x38: goto L_0038;
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = sx(call.hi(2));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (call.ref(0))));
    L_0020:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                goto L_0038;
            }
        }
        r[4].ud[0] = sx(r[17].uw[0] + call.lo(2));
        if (call.callGuest(8, call.callee(1), call.at(0x30)))
            return;
    L_0030:
        r[4].ud[0] = sx(r[0].uw[0] + 0x1u);
        if (call.callGuest(8, call.callee(3), call.at(0x38))) // exit
            return;
    L_0038:
        {
            const uint32_t target = r[2].uw[0];
            if (call.callGuest(8, target, call.at(0x40)))
                return;
        }
    L_0040:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(4), call.at(0x48)))
            return;
    L_0048:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (call.ref(5))));
                if (call.checkpoint(32, call.at(0x20)))
                    return;
                goto L_0020;
            }
        }
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(_S_oom_malloc__t23__malloc_alloc_template1i0Ui, 0x20, 0x30, 0x38, 0x40, 0x48);
    SHARED_WAITS(_S_oom_malloc__t23__malloc_alloc_template1i0Ui);

    // char *__default_alloc_template<false, 0>::_S_chunk_alloc(size_t size, int &nobjs): a chunk for the node
    // allocator's free lists: from the pool, else a new heap block (malloc), leftovers to their free list. It calls
    // malloc, _S_oom_malloc__t23__malloc_alloc_template1i0Ui.
    // From TMB 0x1fa968 _S_chunk_alloc__t24__default_alloc_template2b0i0UiRi.
    SHARED_ROUTINE(_S_chunk_alloc__t24__default_alloc_template2b0i0UiRi, SHARED_SIG(0xf9476efb4df00da7ull, 0x194), calls, v0, "pppppppggcpgpcpcppppp")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x4c: goto L_004c;
        case 0x64: goto L_0064;
        case 0x7c: goto L_007c;
        case 0x98: goto L_0098;
        case 0xe0: goto L_00e0;
        case 0xe8: goto L_00e8;
        case 0x110: goto L_0110;
        case 0x13c: goto L_013c;
        case 0x148: goto L_0148;
        case 0x158: goto L_0158;
        case 0x15c: goto L_015c;
        case 0x17c: goto L_017c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        r[6].ud[0] = sx(ld<uint32_t>(call, (call.ref(0))));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
    L_0020:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[3].ud[0] = sx(ld<uint32_t>(call, (call.ref(1))));
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(r[3].uw[0] - r[6].uw[0]);
        r[2].ud[0] = r[5].ud[0] < r[4].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0064;
            }
        }
        r[6].ud[0] = sx(r[6].uw[0] + r[4].uw[0]);
        r[2].ud[0] = r[7].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (call.ref(2)), r[6].uw[0]);
        goto L_017c;
    L_004c:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        r[3].ud[0] = sx(r[6].uw[0] + r[5].uw[0]);
        st<uint32_t>(call, (call.ref(3)), r[6].uw[0]);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        st<uint32_t>(call, (call.ref(4)), r[3].uw[0]);
        if (call.checkpoint(32, call.at(0x20)))
            return;
        goto L_0020;
    L_0064:
        r[2].ud[0] = r[5].ud[0] < r[16].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(ld<uint32_t>(call, (call.ref(5))));
            if (c)
            {
                goto L_0098;
            }
        }
        bozo::divu(call.ctx->hi, call.ctx->lo, r[5].uw[0], r[16].uw[0]);
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            if (c)
            {
                call.ctx->pc = call.at(0x78);
                call.breakpoint(0x7);
                goto L_007c;
            }
        }
    L_007c:
        r[2].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[3].ud[0] = call.ctx->lo;
        r[4].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[16].uw[0], r[3].uw[0]);
        st<uint32_t>(call, r[18].uw[0], r[3].uw[0]);
        r[6].ud[0] = sx(r[4].uw[0] + r[6].uw[0]);
        st<uint32_t>(call, (call.ref(6)), r[6].uw[0]);
        goto L_017c;
    L_0098:
        r[3].ud[0] = sx(call.hi(7));
        r[3].ud[0] = r[3].ud[0] | static_cast<uint64_t>(call.lo(7));
        r[4].ud[0] = sx(r[4].uw[0] << 1);
        r[2].ud[0] = sx(r[2].uw[0] >> 4);
        r[2].ud[0] = sx(r[2].uw[0] + 0x7u);
        r[2].ud[0] = r[2].ud[0] & r[3].ud[0];
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            r[17].ud[0] = sx(r[4].uw[0] + r[2].uw[0]);
            if (c)
            {
                goto L_00e0;
            }
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0x7u);
        r[4].ud[0] = sx(call.hi(8));
        r[2].ud[0] = sx(r[2].uw[0] >> 3);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(8));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        st<uint32_t>(call, r[6].uw[0], r[3].uw[0]);
        st<uint32_t>(call, r[2].uw[0], r[6].uw[0]);
    L_00e0:
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(9), call.at(0xe8)))
            return;
    L_00e8:
        r[6].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[6].ud[0] != r[0].ud[0];
            st<uint32_t>(call, (call.ref(10)), r[6].uw[0]);
            if (c)
            {
                goto L_015c;
            }
        }
        r[5].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[2].ud[0] = r[5].ud[0] < 0x81ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(call.hi(11));
            if (c)
            {
                goto L_013c;
            }
        }
        r[2].ud[0] = sx(r[5].uw[0] + 0x7u);
        r[3].ud[0] = sx(r[4].uw[0] + call.lo(11));
    L_0110:
        r[2].ud[0] = sx(r[2].uw[0] >> 3);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[7].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x4c)))
                    return;
                goto L_004c;
            }
        }
        r[5].ud[0] = sx(r[5].uw[0] + 0x8u);
        r[2].ud[0] = r[5].ud[0] < 0x81ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(r[5].uw[0] + 0x7u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x110)))
                    return;
                goto L_0110;
            }
        }
    L_013c:
        st<uint32_t>(call, (call.ref(12)), r[0].uw[0]);
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(13), call.at(0x148)))
            return;
    L_0148:
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (call.ref(14)), r[2].uw[0]);
                goto L_015c;
            }
        }
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(15), call.at(0x158))) // _S_oom_malloc__t23__malloc_alloc_template1i0Ui
            return;
    L_0158:
        st<uint32_t>(call, (call.ref(16)), r[2].uw[0]);
    L_015c:
        r[2].ud[0] = sx(ld<uint32_t>(call, (call.ref(17))));
        r[3].ud[0] = sx(ld<uint32_t>(call, (call.ref(18))));
        r[6].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(r[3].uw[0] + r[17].uw[0]);
        r[2].ud[0] = sx(r[6].uw[0] + r[17].uw[0]);
        st<uint32_t>(call, (call.ref(19)), r[3].uw[0]);
        st<uint32_t>(call, (call.ref(20)), r[2].uw[0]);
        if (call.checkpoint(32, call.at(0x20)))
            return;
        goto L_0020;
    L_017c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            return;
        }
    }
    SHARED_RESUMES(_S_chunk_alloc__t24__default_alloc_template2b0i0UiRi, 0x20, 0x4c, 0x64, 0x7c, 0x98, 0xe0, 0xe8,
                   0x110, 0x13c, 0x148, 0x158, 0x15c, 0x17c);
    SHARED_WAITS(_S_chunk_alloc__t24__default_alloc_template2b0i0UiRi);

    // void *__default_alloc_template<false, 0>::_S_refill(size_t n): refills a free list with up to 20 nodes of a
    // chunk; returns the first. It calls _S_chunk_alloc__t24__default_alloc_template2b0i0UiRi.
    // From TMB 0x1fab00 _S_refill__t24__default_alloc_template2b0i0Ui.
    SHARED_ROUTINE(_S_refill__t24__default_alloc_template2b0i0Ui, SHARED_SIG(0xe48bedc8b0ad8dc8ull, 0xa0), calls, v0, "cg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x68: goto L_0068;
        case 0x88: goto L_0088;
        case 0x8c: goto L_008c;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        r[2].ud[0] = sx(r[0].uw[0] + 0x14u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[16].ud[0]);
        r[5].ud[0] = r[29].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // _S_chunk_alloc__t24__default_alloc_template2b0i0UiRi
            return;
    L_0020:
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[4].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[4].ud[0] == r[2].ud[0];
            r[2].ud[0] = sx(r[16].uw[0] + 0x7u);
            if (c)
            {
                goto L_008c;
            }
        }
        r[3].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(r[2].uw[0] >> 3);
        r[3].ud[0] = sx(r[3].uw[0] + call.lo(1));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[6].ud[0] = sx(r[7].uw[0] + r[16].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[5].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[2].uw[0] + r[3].uw[0]);
        r[4].ud[0] = sx(r[4].uw[0] + 0xffffffffu);
        st<uint32_t>(call, r[2].uw[0], r[6].uw[0]);
        r[3].ud[0] = sx(r[0].uw[0] + 0x1u);
        {
            const bool c = r[4].ud[0] == r[3].ud[0];
            r[6].ud[0] = sx(r[5].uw[0] + r[16].uw[0]);
            if (c)
            {
                goto L_0088;
            }
        }
    L_0068:
        st<uint32_t>(call, r[5].uw[0], r[6].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1u);
        r[5].ud[0] = r[6].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[6].ud[0] = sx(r[5].uw[0] + r[16].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        {
            const bool c = r[2].ud[0] != r[3].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0x68)))
                    return;
                goto L_0068;
            }
        }
    L_0088:
        st<uint32_t>(call, r[5].uw[0], r[0].uw[0]);
    L_008c:
        r[2].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(_S_refill__t24__default_alloc_template2b0i0Ui, 0x20, 0x68, 0x88, 0x8c);
    SHARED_WAITS(_S_refill__t24__default_alloc_template2b0i0Ui);

    // map<unsigned short, unsigned short>::~map(): destroys the tree; deletes the object when asked. It calls
    // _$_t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUs, __builtin_delete.
    // From TMB 0x1fb730 _$_t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs. Also binds TMB 0x1fb8e8
    // _$_t3map4ZUiZUsZt4less1ZUiZt9allocator1ZUs.
    SHARED_ROUTINE(___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs, SHARED_SIG(0xf6e14b0fa3a1933bull, 0x50), calls, none, "ct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x40: goto L_0040;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[16].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x2u);
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // ___t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUs
            return;
    L_0020:
        r[16].ud[0] = r[16].ud[0] & 0x1ull;
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
            if (c)
            {
                goto L_0040;
            }
        }
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
        call.tailCallRef(1);
        return; // __builtin_delete
    L_0040:
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs, 0x20, 0x40);
    SHARED_WAITS(___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs);

    // void _GLOBAL_$D$texmDupMap(): the static destructor of texmDupMap. It calls
    // _$_t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs.
    // From TMB 0x1fb780 _GLOBAL_$D$texmDupMap.
    SHARED_ROUTINE(_GLOBAL__D_texmDupMap, SHARED_SIG(0xb917e94e9be8f0d6ull, 0x10), calls, none, "tg")
    {
        auto &r = call.ctx->r;
        r[4].ud[0] = sx(call.hi(1));
        r[5].ud[0] = sx(r[0].uw[0] + 0x2u);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        call.tailCallRef(0);
        return; // _$_t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs
        call.jumpGuest(call.at(0x10));
        return; // falls through into the next function
    }
    SHARED_WAITS(_GLOBAL__D_texmDupMap);

    // allocator<pair<const unsigned short, unsigned short> >::~allocator(): deletes the object when asked. It calls
    // __builtin_delete.
    // From TMB 0x1fb790 _$_t9allocator1Zt4pair2ZCUsZUs. Also binds TMB 0x1fb848 _$_t9allocator1Zt4pair2ZCUiZUs.
    SHARED_ROUTINE(___t9allocator1Zt4pair2ZCUsZUs, SHARED_SIG(0xa1887811f592593bull, 0x1c), calls, none, "t")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        r[5].ud[0] = r[5].ud[0] & 0x1ull;
        {
            const bool c = r[5].ud[0] == r[0].ud[0];
            if (c)
            {
                goto L_0014;
            }
        }
        call.tailCallRef(0);
        return; // __builtin_delete
    L_0014:
        {
            return;
        }
    }
    SHARED_RESUMES(___t9allocator1Zt4pair2ZCUsZUs, 0x14);
    SHARED_WAITS(___t9allocator1Zt4pair2ZCUsZUs);

    // void _GLOBAL_$I$texmDupMap(): the static constructor of texmDupMap: its header node (from the node allocator),
    // an empty tree. It calls _S_refill__t24__default_alloc_template2b0i0Ui, _$_t9allocator1Zt4pair2ZCUsZUs.
    // From TMB 0x1fb7b0 _GLOBAL_$I$texmDupMap.
    SHARED_ROUTINE(_GLOBAL__I_texmDupMap, SHARED_SIG(0xa5583f4effb49180ull, 0x98), calls, none, "gggcc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x44: goto L_0044;
        case 0x50: goto L_0050;
        case 0x84: goto L_0084;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[2].ud[0] = sx(call.hi(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[17].ud[0]);
        r[5].ud[0] = sx(r[2].uw[0] + call.lo(0));
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[16].ud[0]);
        r[3].ud[0] = sx(call.hi(1));
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[16].ud[0] = sx(r[3].uw[0] + call.lo(1));
        r[17].ud[0] = sx(r[29].uw[0] + 0x10u);
        st<uint32_t>(call, (r[3].uw[0] + call.lo(2)), r[0].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x8u)));
        {
            const bool c = r[4].ud[0] != r[0].ud[0];
            st<uint8_t>(call, (r[29].uw[0] + 0x10u), static_cast<uint8_t>(r[0].uw[0]));
            if (c)
            {
                goto L_0044;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(3), call.at(0x3c))) // _S_refill__t24__default_alloc_template2b0i0Ui
            return;
    L_003c:
        r[6].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_0050;
    L_0044:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[4].uw[0]));
        r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[5].uw[0] + 0x8u), r[2].uw[0]);
    L_0050:
        r[2].ud[0] = ld<uint8_t>(call, r[17].uw[0]);
        r[4].ud[0] = r[29].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[16].uw[0], r[6].uw[0]);
        r[5].ud[0] = sx(r[0].uw[0] + 0x2u);
        st<uint8_t>(call, (r[16].uw[0] + 0x8u), static_cast<uint8_t>(r[2].uw[0]));
        st<uint32_t>(call, (r[6].uw[0] + 0x4u), r[0].uw[0]);
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[0].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        st<uint32_t>(call, r[6].uw[0], r[0].uw[0]);
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[3].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[2].uw[0]);
        if (call.callGuest(8, call.callee(4), call.at(0x84))) // ___t9allocator1Zt4pair2ZCUsZUs
            return;
    L_0084:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(_GLOBAL__I_texmDupMap, 0x3c, 0x44, 0x50, 0x84);
    SHARED_WAITS(_GLOBAL__I_texmDupMap);

    // _$_t9allocator1Zt4pair2ZCUiZUs (TMB 0x1fb848): the same code as ___t9allocator1Zt4pair2ZCUsZUs (one shared routine binds both).
    // void _Rb_tree_alloc_base<pair<const unsigned int, unsigned short>, allocator<...>,
    // true>::_M_put_node(_Rb_tree_node<...> *p): returns a node to the allocator. It calls
    // deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi.
    // From TMB 0x1fb868
    // _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs. Also
    // binds TMB 0x1fac38
    // _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUsZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUsZUs.
    SHARED_ROUTINE(_M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs, SHARED_SIG(0xe75a9d8cb0c7fa9cull, 0xc), calls, none, "t")
    {
        auto &r = call.ctx->r;
        r[4].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(r[0].uw[0] + 0x1u);
        call.tailCallRef(0);
        return; // deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi
        call.jumpGuest(call.at(0xc));
        return; // falls through into the next function
    }
    SHARED_WAITS(_M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs);

    // void simple_alloc<_Rb_tree_node<pair<const unsigned int, unsigned short> >, __default_alloc_template<false, 0>
    // >::deallocate(_Rb_tree_node<...> *p, size_t n): frees n nodes (n times the node size). It calls
    // deallocate__t24__default_alloc_template2b0i0PvUi.
    // From TMB 0x1fb878
    // deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi.
    SHARED_ROUTINE(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi, SHARED_SIG(0x35a3580852984bcaull, 0x24), calls, none, "t")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[5].ud[0] = sx(r[0].uw[0] + 0x18u);
            if (c)
            {
                goto L_001c;
            }
        }
        bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[5].uw[0]);
        r[5].ud[0] = call.ctx->lo;
        call.tailCallRef(0);
        return; // deallocate__t24__default_alloc_template2b0i0PvUi
    L_001c:
        {
            return;
        }
    }
    SHARED_RESUMES(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi, 0x1c);
    SHARED_WAITS(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUiZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUiZUsUi);

    // void __default_alloc_template<false, 0>::deallocate(void *p, size_t n): a block of over 128 bytes to free, else
    // onto its free list. It calls deallocate__t23__malloc_alloc_template1i0PvUi.
    // From TMB 0x1fb8a0 deallocate__t24__default_alloc_template2b0i0PvUi.
    SHARED_ROUTINE(deallocate__t24__default_alloc_template2b0i0PvUi, SHARED_SIG(0x997b1e40f6b125a9ull, 0x40), calls, none, "tg")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        r[2].ud[0] = r[5].ud[0] < 0x81ull ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[6].ud[0] = r[4].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0014;
            }
        }
        call.tailCallRef(0);
        return; // deallocate__t23__malloc_alloc_template1i0PvUi
    L_0014:
        r[2].ud[0] = sx(r[5].uw[0] + 0x7u);
        r[4].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(r[2].uw[0] >> 3);
        r[4].ud[0] = sx(r[4].uw[0] + call.lo(1));
        r[2].ud[0] = sx(r[2].uw[0] + 0xffffffffu);
        r[2].ud[0] = sx(r[2].uw[0] << 2);
        r[2].ud[0] = sx(r[2].uw[0] + r[4].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        st<uint32_t>(call, r[6].uw[0], r[3].uw[0]);
        {
            st<uint32_t>(call, r[2].uw[0], r[6].uw[0]);
            return;
        }
    }
    SHARED_RESUMES(deallocate__t24__default_alloc_template2b0i0PvUi, 0x14);
    SHARED_WAITS(deallocate__t24__default_alloc_template2b0i0PvUi);

    // void __malloc_alloc_template<0>::deallocate(void *p, size_t n): free. It calls free.
    // From TMB 0x1fb8e0 deallocate__t23__malloc_alloc_template1i0PvUi. Also binds TMB 0x1faba0
    // destroy_node__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs,
    // 0x1fac48
    // destroy_node__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs.
    // Matches VP2S 0x100218 thunk_FUN_00141958, 0x141898 thunk_FUN_00140cf8.
    SHARED_ROUTINE(deallocate__t23__malloc_alloc_template1i0PvUi, SHARED_SIG(0xefe4fb84103a30a5ull, 0x8), calls, none, "t")
    {
        auto &r = call.ctx->r;
        call.tailCallRef(0);
        return; // free
    }
    SHARED_WAITS(deallocate__t23__malloc_alloc_template1i0PvUi);

    // _$_t3map4ZUiZUsZt4less1ZUiZt9allocator1ZUs (TMB 0x1fb8e8): the same code as ___t3map4ZUsZUsZt4less1ZUsZt9allocator1ZUs (one shared routine binds both).
    // _Rb_tree<unsigned int, pair<const unsigned int, unsigned short>, ...>::~_Rb_tree(): clears the tree (_M_erase
    // from the root), then the base's destructor. It calls
    // _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs,
    // _$_t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs.
    // From TMB 0x1fb938 _$_t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs.
    // Also binds TMB 0x1fb6c8
    // _$_t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUs.
    SHARED_ROUTINE(___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs, SHARED_SIG(0x80afeba07b5267e1ull, 0x64), calls, none, "ct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x48: goto L_0048;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x4u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0048;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs
            return;
    L_002c:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[0].uw[0]);
        st<uint32_t>(call, (r[2].uw[0] + 0x8u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        st<uint32_t>(call, (r[3].uw[0] + 0x4u), r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[2].uw[0]);
    L_0048:
        r[4].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
        call.tailCallRef(1);
        return; // _$_t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs
        call.jumpGuest(call.at(0x64));
        return; // falls through into the next function
    }
    SHARED_RESUMES(___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs, 0x2c,
                   0x48);
    SHARED_WAITS(___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs);

    // _Rb_tree_base<pair<const unsigned int, unsigned short>, allocator<...> >::~_Rb_tree_base(): returns the header
    // node; deletes the object when asked. It calls
    // _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs,
    // __builtin_delete.
    // From TMB 0x1fb9a0 _$_t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs. Also binds TMB 0x1fb678
    // _$_t13_Rb_tree_base2Zt4pair2ZCUsZUsZt9allocator1ZUs.
    SHARED_ROUTINE(___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs, SHARED_SIG(0x72a55c57fe6d9fbfull, 0x50), calls, none, "ct")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x40: goto L_0040;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffd0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        r[17].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[31].ud[0]);
        r[16].ud[0] = r[5].ud[0] + r[0].ud[0];
        r[5].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        if (call.callGuest(8, call.callee(0), call.at(0x20))) // _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs
            return;
    L_0020:
        r[16].ud[0] = r[16].ud[0] & 0x1ull;
        {
            const bool c = r[16].ud[0] == r[0].ud[0];
            r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
            if (c)
            {
                goto L_0040;
            }
        }
        r[4].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
        call.tailCallRef(1);
        return; // __builtin_delete
    L_0040:
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x30u);
            return;
        }
    }
    SHARED_RESUMES(___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs, 0x20, 0x40);
    SHARED_WAITS(___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs);

    // destroy_node__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs (TMB 0x1faba0): the same code as deallocate__t23__malloc_alloc_template1i0PvUi (one shared routine binds both).
    // void _Rb_tree<unsigned int, ...>::_M_erase(_Rb_tree_node<...> *x): erases a subtree without rebalancing:
    // recursion on the right, iteration on the left. It calls
    // _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs,
    // destroy_node__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs.
    // From TMB 0x1faba8
    // _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs.
    // Also binds TMB 0x1fac50
    // _M_erase__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs.
    SHARED_ROUTINE(_M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs, SHARED_SIG(0xcb268a63aaf7fb2aull, 0x64), calls, none, "cc")
    {
        auto &r = call.ctx->r;
        bool recursed = false;
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x4c: goto L_004c;
        default: break;
        }
    L_0000:
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffc0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[31].ud[0]);
        r[17].ud[0] = r[5].ud[0] + r[0].ud[0];
        {
            const bool c = r[17].ud[0] == r[0].ud[0];
            st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
            if (c)
            {
                goto L_004c;
            }
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
    L_0028:
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        recursed = true;
        if (call.callGuest(8, call.callee(0), call.at(0x30)))
            return;
        if (call.ctx->outcall)
        {
            call.leaveThread(call.at(0x30));
            if (call.ctx->leaving)
                return;
        } // _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs
    L_0030:
        r[16].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0x8u)));
        r[5].ud[0] = r[17].ud[0] + r[0].ud[0];
        r[4].ud[0] = r[18].ud[0] + r[0].ud[0];
        if (call.callGuest(8, call.callee(1), call.at(0x40))) // destroy_node__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs
            return;
    L_0040:
        r[17].ud[0] = r[16].ud[0] + r[0].ud[0];
        {
            const bool c = r[17].ud[0] != r[0].ud[0];
            if (c)
            {
                r[5].ud[0] = sx(ld<uint32_t>(call, (r[17].uw[0] + 0xcu)));
                if (call.checkpoint(32, call.at(0x28)))
                    return;
                goto L_0028;
            }
        }
    L_004c:
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        r[18].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x20u));
        r[17].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x10u));
        r[16].ud[0] = ld<uint64_t>(call, r[29].uw[0]);
        {
            const uint32_t target = r[31].uw[0];
            r[29].ud[0] = sx(r[29].uw[0] + 0x40u);
            if (recursed && target != call.at(0x30) && call.jump(target))
                return;
            return;
        }
    }
    SHARED_RESUMES(_M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs, 0x28,
                   0x30, 0x40, 0x4c);
    SHARED_WAITS(_M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs);

    // void simple_alloc<_Rb_tree_node<pair<const unsigned short, unsigned short> >, __default_alloc_template<false, 0>
    // >::deallocate(_Rb_tree_node<...> *p, size_t n): frees n nodes (n times the node size). It calls
    // deallocate__t24__default_alloc_template2b0i0PvUi.
    // From TMB 0x1fac10
    // deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi.
    SHARED_ROUTINE(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi, SHARED_SIG(0xd50451ceddb8a68eull, 0x24), calls, none, "t")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x1c: goto L_001c;
        default: break;
        }
        r[2].ud[0] = r[5].ud[0] + r[0].ud[0];
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[5].ud[0] = sx(r[0].uw[0] + 0x14u);
            if (c)
            {
                goto L_001c;
            }
        }
        bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[5].uw[0]);
        r[5].ud[0] = call.ctx->lo;
        call.tailCallRef(0);
        return; // deallocate__t24__default_alloc_template2b0i0PvUi
    L_001c:
        {
            return;
        }
    }
    SHARED_RESUMES(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi, 0x1c);
    SHARED_WAITS(deallocate__t12simple_alloc2Zt13_Rb_tree_node1Zt4pair2ZCUsZUsZt24__default_alloc_template2b0i0Pt13_Rb_tree_node1Zt4pair2ZCUsZUsUi);

    // _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUsZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUsZUs (TMB 0x1fac38): the same code as _M_put_node__t19_Rb_tree_alloc_base3Zt4pair2ZCUiZUsZt9allocator1ZUsb1Pt13_Rb_tree_node1Zt4pair2ZCUiZUs (one shared routine binds both).
    // destroy_node__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs (TMB 0x1fac48): the same code as deallocate__t23__malloc_alloc_template1i0PvUi (one shared routine binds both).
    // _M_erase__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUsZUs (TMB 0x1fac50): the same code as _M_erase__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsPt13_Rb_tree_node1Zt4pair2ZCUiZUs (one shared routine binds both).
    // iterator _Rb_tree<unsigned int, ...>::_M_insert(_Rb_tree_node_base *x, _Rb_tree_node_base *y, const value_type
    // &v): links a new node (from the node allocator) under y, then rebalances (_Rb_tree_rebalance, inlined). It calls
    // _S_refill__t24__default_alloc_template2b0i0Ui.
    // From TMB 0x1facb8
    // _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs.
    SHARED_ROUTINE(_M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs, SHARED_SIG(0xf56b1c1ea8e6705eull, 0x374), calls, v0, "hgcgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x50: goto L_0050;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x74: goto L_0074;
        case 0x90: goto L_0090;
        case 0xb0: goto L_00b0;
        case 0xc0: goto L_00c0;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        case 0xe4: goto L_00e4;
        case 0x100: goto L_0100;
        case 0x114: goto L_0114;
        case 0x118: goto L_0118;
        case 0x148: goto L_0148;
        case 0x174: goto L_0174;
        case 0x194: goto L_0194;
        case 0x1b0: goto L_01b0;
        case 0x1c0: goto L_01c0;
        case 0x1cc: goto L_01cc;
        case 0x1f4: goto L_01f4;
        case 0x210: goto L_0210;
        case 0x220: goto L_0220;
        case 0x228: goto L_0228;
        case 0x240: goto L_0240;
        case 0x254: goto L_0254;
        case 0x274: goto L_0274;
        case 0x290: goto L_0290;
        case 0x2a0: goto L_02a0;
        case 0x2ac: goto L_02ac;
        case 0x2d4: goto L_02d4;
        case 0x2f0: goto L_02f0;
        case 0x300: goto L_0300;
        case 0x304: goto L_0304;
        case 0x308: goto L_0308;
        case 0x330: goto L_0330;
        case 0x33c: goto L_033c;
        case 0x340: goto L_0340;
        case 0x344: goto L_0344;
        case 0x348: goto L_0348;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            r[17].ud[0] = r[8].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        {
            const bool c = r[6].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0050;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[17].uw[0]));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[16].uw[0] + 0x10u)));
        r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(3));
            if (c)
            {
                goto L_00c0;
            }
        }
    L_004c:
        r[2].ud[0] = sx(call.hi(0));
    L_0050:
        r[4].ud[0] = sx(r[2].uw[0] + call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
                goto L_0070;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(2), call.at(0x68))) // _S_refill__t24__default_alloc_template2b0i0Ui
            return;
    L_0068:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_0074;
    L_0070:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
    L_0074:
        r[2].ud[0] = sx(r[3].uw[0] + 0x10u);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[9].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0090;
            }
        }
        r[2].ud[0] = call.ldl((r[17].uw[0] + 0x7u), r[2].ud[0]);
        r[2].ud[0] = call.ldr(r[17].uw[0], r[2].ud[0]);
        call.sdl((r[3].uw[0] + 0x17u), r[2].ud[0]);
        call.sdr((r[3].uw[0] + 0x10u), r[2].ud[0]);
    L_0090:
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[9].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        {
            const bool c = r[16].ud[0] != r[3].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
                goto L_00b0;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[9].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[9].uw[0]);
        goto L_0114;
    L_00b0:
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[9].uw[0]);
                goto L_0114;
            }
        }
        st<uint32_t>(call, (r[9].uw[0] + 0x4u), r[16].uw[0]);
        goto L_0118;
    L_00c0:
        r[4].ud[0] = sx(r[2].uw[0] + call.lo(3));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
                goto L_00e0;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(4), call.at(0xd8))) // _S_refill__t24__default_alloc_template2b0i0Ui
            return;
    L_00d8:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_00e4;
    L_00e0:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
    L_00e4:
        r[2].ud[0] = sx(r[3].uw[0] + 0x10u);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[9].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0100;
            }
        }
        r[2].ud[0] = call.ldl((r[17].uw[0] + 0x7u), r[2].ud[0]);
        r[2].ud[0] = call.ldr(r[17].uw[0], r[2].ud[0]);
        call.sdl((r[3].uw[0] + 0x17u), r[2].ud[0]);
        call.sdr((r[3].uw[0] + 0x10u), r[2].ud[0]);
    L_0100:
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[9].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[9].uw[0]);
                goto L_0114;
            }
        }
    L_0114:
        st<uint32_t>(call, (r[9].uw[0] + 0x4u), r[16].uw[0]);
    L_0118:
        r[8].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[9].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[9].uw[0] + 0xcu), r[0].uw[0]);
        st<uint32_t>(call, r[9].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        {
            const bool c = r[9].ud[0] == r[3].ud[0];
            r[6].ud[0] = sx(r[2].uw[0] + 0x4u);
            if (c)
            {
                goto L_0330;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
            if (c)
            {
                goto L_033c;
            }
        }
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
    L_0148:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                goto L_0228;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
                goto L_0174;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0240;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
    L_0174:
        {
            const bool c = r[8].ud[0] != r[4].ud[0];
            r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01cc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        st<uint32_t>(call, (r[7].uw[0] + 0xcu), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[8].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0194;
            }
        }
        st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[7].uw[0]);
    L_0194:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
                goto L_01b0;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[4].uw[0]);
        goto L_01c0;
    L_01b0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[4].uw[0]);
                goto L_01c0;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[4].uw[0]);
    L_01c0:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[7].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0x4u), r[4].uw[0]);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
    L_01cc:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0xcu)));
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0xcu)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[4].uw[0]);
                goto L_01f4;
            }
        }
    L_01f4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
                goto L_0210;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[5].uw[0]);
        goto L_0220;
    L_0210:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[5].uw[0]);
                goto L_0220;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[5].uw[0]);
    L_0220:
        st<uint32_t>(call, (r[5].uw[0] + 0xcu), r[4].uw[0]);
        goto L_0304;
    L_0228:
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
                goto L_0254;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
                goto L_0254;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0240:
        r[8].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        goto L_0308;
    L_0254:
        {
            const bool c = r[8].ud[0] != r[4].ud[0];
            r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_02ac;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        st<uint32_t>(call, (r[7].uw[0] + 0x8u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[8].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0274;
            }
        }
        st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[7].uw[0]);
    L_0274:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
                goto L_0290;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[4].uw[0]);
        goto L_02a0;
    L_0290:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[4].uw[0]);
                goto L_02a0;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[4].uw[0]);
    L_02a0:
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[7].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0x4u), r[4].uw[0]);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
    L_02ac:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x8u)));
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[4].uw[0]);
                goto L_02d4;
            }
        }
    L_02d4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
                goto L_02f0;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[5].uw[0]);
        goto L_0300;
    L_02f0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[5].uw[0]);
                goto L_0300;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[5].uw[0]);
    L_0300:
        st<uint32_t>(call, (r[5].uw[0] + 0x8u), r[4].uw[0]);
    L_0304:
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[5].uw[0]);
    L_0308:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[8].ud[0] == r[4].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0344;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x4u)));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x148)))
                    return;
                goto L_0148;
            }
        }
        r[3].ud[0] = sx(r[10].uw[0] + 0x1u);
        goto L_0348;
    L_0330:
        r[4].ud[0] = r[9].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
        goto L_0340;
    L_033c:
        r[4].ud[0] = r[3].ud[0] + r[0].ud[0];
    L_0340:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0344:
        r[3].ud[0] = sx(r[10].uw[0] + 0x1u);
    L_0348:
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[2].ud[0] = r[19].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[18].uw[0] + 0x4u), r[3].uw[0]);
        st<uint32_t>(call, r[19].uw[0], r[9].uw[0]);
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
    SHARED_RESUMES(_M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs, 0x4c,
                   0x50, 0x68, 0x70, 0x74, 0x90, 0xb0, 0xc0, 0xd8, 0xe0, 0xe4, 0x100, 0x114, 0x118, 0x148, 0x174, 0x194,
                   0x1b0, 0x1c0, 0x1cc, 0x1f4, 0x210, 0x220, 0x228, 0x240, 0x254, 0x274, 0x290, 0x2a0, 0x2ac, 0x2d4,
                   0x2f0, 0x300, 0x304, 0x308, 0x330, 0x33c, 0x340, 0x344, 0x348);
    SHARED_WAITS(_M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs);

    // pair<iterator, bool> _Rb_tree<unsigned int, ...>::insert_unique(const value_type &v): finds where the key goes;
    // inserts it unless it is there (the result through the hidden return pointer). It calls
    // _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs.
    // From TMB 0x1fb030
    // insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs.
    SHARED_ROUTINE(insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs, SHARED_SIG(0x5a43cd8ce1e5af80ull, 0x168), calls, v0, "cc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x44: goto L_0044;
        case 0x4c: goto L_004c;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x9c: goto L_009c;
        case 0xa0: goto L_00a0;
        case 0xb8: goto L_00b8;
        case 0xdc: goto L_00dc;
        case 0xf0: goto L_00f0;
        case 0x114: goto L_0114;
        case 0x11c: goto L_011c;
        case 0x120: goto L_0120;
        case 0x13c: goto L_013c;
        case 0x140: goto L_0140;
        case 0x150: goto L_0150;
        case 0x154: goto L_0154;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[7].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[16].ud[0]);
        r[8].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        r[9].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
        r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
    L_0030:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x10u)));
        r[2].ud[0] = r[9].ud[0] < r[2].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
                goto L_0044;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
    L_0044:
        {
            const bool c = r[6].ud[0] != r[0].ud[0];
            if (c)
            {
                r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
    L_004c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[29].uw[0], r[7].uw[0]);
            if (c)
            {
                goto L_011c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[2].uw[0]);
            if (c)
            {
                goto L_0070;
            }
        }
        r[4].ud[0] = sx(r[29].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(0), call.at(0x68))) // _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs
            return;
    L_0068:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
        goto L_0140;
    L_0070:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[10].ud[0] = r[29].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_009c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        {
            const bool c = r[3].ud[0] != r[7].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
                goto L_00a0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
        r[9].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        goto L_0120;
    L_009c:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
    L_00a0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00dc;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[9].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
            if (c)
            {
                goto L_0114;
            }
        }
    L_00b8:
        r[4].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb8)))
                    return;
                goto L_00b8;
            }
        }
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_00dc:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[9].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
            if (c)
            {
                goto L_0114;
            }
        }
    L_00f0:
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xf0)))
                    return;
                goto L_00f0;
            }
        }
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_0114:
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_011c:
        r[9].ud[0] = sx(ld<uint32_t>(call, r[8].uw[0]));
    L_0120:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x10u)));
        r[2].ud[0] = r[2].ud[0] < r[9].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
                goto L_0150;
            }
        }
        r[4].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(1), call.at(0x13c))) // _M_insert__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUiZUs
            return;
    L_013c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
    L_0140:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
        goto L_0154;
    L_0150:
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[0].uw[0]);
    L_0154:
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs, 0x30,
                   0x44, 0x4c, 0x68, 0x70, 0x9c, 0xa0, 0xb8, 0xdc, 0xf0, 0x114, 0x11c, 0x120, 0x13c, 0x140, 0x150,
                   0x154);
    SHARED_WAITS(insert_unique__t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUsRCt4pair2ZCUiZUs);

    // iterator _Rb_tree<unsigned short, ...>::_M_insert(_Rb_tree_node_base *x, _Rb_tree_node_base *y, const value_type
    // &v): links a new node under y, then rebalances. It calls _S_refill__t24__default_alloc_template2b0i0Ui.
    // From TMB 0x1fb198
    // _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs.
    SHARED_ROUTINE(_M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs, SHARED_SIG(0xa43fbd5ae9218b16ull, 0x374), calls, v0, "hgcgc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x4c: goto L_004c;
        case 0x50: goto L_0050;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x74: goto L_0074;
        case 0x90: goto L_0090;
        case 0xb0: goto L_00b0;
        case 0xc0: goto L_00c0;
        case 0xd8: goto L_00d8;
        case 0xe0: goto L_00e0;
        case 0xe4: goto L_00e4;
        case 0x100: goto L_0100;
        case 0x114: goto L_0114;
        case 0x118: goto L_0118;
        case 0x148: goto L_0148;
        case 0x174: goto L_0174;
        case 0x194: goto L_0194;
        case 0x1b0: goto L_01b0;
        case 0x1c0: goto L_01c0;
        case 0x1cc: goto L_01cc;
        case 0x1f4: goto L_01f4;
        case 0x210: goto L_0210;
        case 0x220: goto L_0220;
        case 0x228: goto L_0228;
        case 0x240: goto L_0240;
        case 0x254: goto L_0254;
        case 0x274: goto L_0274;
        case 0x290: goto L_0290;
        case 0x2a0: goto L_02a0;
        case 0x2ac: goto L_02ac;
        case 0x2d4: goto L_02d4;
        case 0x2f0: goto L_02f0;
        case 0x300: goto L_0300;
        case 0x304: goto L_0304;
        case 0x308: goto L_0308;
        case 0x330: goto L_0330;
        case 0x33c: goto L_033c;
        case 0x340: goto L_0340;
        case 0x344: goto L_0344;
        case 0x348: goto L_0348;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[19].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x20u), r[18].ud[0]);
        r[19].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x10u), r[17].ud[0]);
        r[18].ud[0] = r[5].ud[0] + r[0].ud[0];
        st<uint64_t>(call, r[29].uw[0], r[16].ud[0]);
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[16].ud[0] = r[7].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            r[17].ud[0] = r[8].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        {
            const bool c = r[6].ud[0] != r[0].ud[0];
            r[2].ud[0] = sx(call.hi(1));
            if (c)
            {
                goto L_0050;
            }
        }
        r[2].ud[0] = ld<uint16_t>(call, r[17].uw[0]);
        r[3].ud[0] = ld<uint16_t>(call, (r[16].uw[0] + 0x10u));
        r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(call.hi(3));
            if (c)
            {
                goto L_00c0;
            }
        }
    L_004c:
        r[2].ud[0] = sx(call.hi(0));
    L_0050:
        r[4].ud[0] = sx(r[2].uw[0] + call.lo(1));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
                goto L_0070;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(2), call.at(0x68))) // _S_refill__t24__default_alloc_template2b0i0Ui
            return;
    L_0068:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_0074;
    L_0070:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
    L_0074:
        r[2].ud[0] = sx(r[3].uw[0] + 0x10u);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[9].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0090;
            }
        }
        r[2].ud[0] = call.lwl((r[17].uw[0] + 0x3u), r[2].ud[0]);
        r[2].ud[0] = call.lwr(r[17].uw[0], r[2].ud[0]);
        call.swl((r[3].uw[0] + 0x13u), r[2].ud[0]);
        call.swr((r[3].uw[0] + 0x10u), r[2].ud[0]);
    L_0090:
        st<uint32_t>(call, (r[16].uw[0] + 0x8u), r[9].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        {
            const bool c = r[16].ud[0] != r[3].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
                goto L_00b0;
            }
        }
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[9].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        st<uint32_t>(call, (r[2].uw[0] + 0xcu), r[9].uw[0]);
        goto L_0114;
    L_00b0:
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[9].uw[0]);
                goto L_0114;
            }
        }
        st<uint32_t>(call, (r[9].uw[0] + 0x4u), r[16].uw[0]);
        goto L_0118;
    L_00c0:
        r[4].ud[0] = sx(r[2].uw[0] + call.lo(3));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
                goto L_00e0;
            }
        }
        r[4].ud[0] = sx(r[0].uw[0] + 0x18u);
        if (call.callGuest(8, call.callee(4), call.at(0xd8))) // _S_refill__t24__default_alloc_template2b0i0Ui
            return;
    L_00d8:
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        goto L_00e4;
    L_00e0:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
    L_00e4:
        r[2].ud[0] = sx(r[3].uw[0] + 0x10u);
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[9].ud[0] = r[3].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0100;
            }
        }
        r[2].ud[0] = call.lwl((r[17].uw[0] + 0x3u), r[2].ud[0]);
        r[2].ud[0] = call.lwr(r[17].uw[0], r[2].ud[0]);
        call.swl((r[3].uw[0] + 0x13u), r[2].ud[0]);
        call.swr((r[3].uw[0] + 0x10u), r[2].ud[0]);
    L_0100:
        st<uint32_t>(call, (r[16].uw[0] + 0xcu), r[9].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[16].ud[0] == r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[9].uw[0]);
                goto L_0114;
            }
        }
    L_0114:
        st<uint32_t>(call, (r[9].uw[0] + 0x4u), r[16].uw[0]);
    L_0118:
        r[8].ud[0] = r[9].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[9].uw[0] + 0x8u), r[0].uw[0]);
        st<uint32_t>(call, (r[9].uw[0] + 0xcu), r[0].uw[0]);
        st<uint32_t>(call, r[9].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, r[18].uw[0]));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        {
            const bool c = r[9].ud[0] == r[3].ud[0];
            r[6].ud[0] = sx(r[2].uw[0] + 0x4u);
            if (c)
            {
                goto L_0330;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[16].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
            if (c)
            {
                goto L_033c;
            }
        }
        r[7].ud[0] = r[16].ud[0] + r[0].ud[0];
    L_0148:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                goto L_0228;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
                goto L_0174;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0240;
            }
        }
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
    L_0174:
        {
            const bool c = r[8].ud[0] != r[4].ud[0];
            r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_01cc;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        st<uint32_t>(call, (r[7].uw[0] + 0xcu), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[8].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0194;
            }
        }
        st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[7].uw[0]);
    L_0194:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
                goto L_01b0;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[4].uw[0]);
        goto L_01c0;
    L_01b0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[4].uw[0]);
                goto L_01c0;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[4].uw[0]);
    L_01c0:
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[7].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0x4u), r[4].uw[0]);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
    L_01cc:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0xcu)));
        st<uint32_t>(call, (r[4].uw[0] + 0x8u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0xcu)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[4].uw[0]);
                goto L_01f4;
            }
        }
    L_01f4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
                goto L_0210;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[5].uw[0]);
        goto L_0220;
    L_0210:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[5].uw[0]);
                goto L_0220;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[5].uw[0]);
    L_0220:
        st<uint32_t>(call, (r[5].uw[0] + 0xcu), r[4].uw[0]);
        goto L_0304;
    L_0228:
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
                goto L_0254;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, r[3].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
                goto L_0254;
            }
        }
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0240:
        r[8].ud[0] = r[4].ud[0] + r[0].ud[0];
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[3].uw[0], r[2].uw[0]);
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        goto L_0308;
    L_0254:
        {
            const bool c = r[8].ud[0] != r[4].ud[0];
            r[5].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_02ac;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        st<uint32_t>(call, (r[7].uw[0] + 0x8u), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[8].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0274;
            }
        }
        st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[7].uw[0]);
    L_0274:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[7].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
                goto L_0290;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[4].uw[0]);
        goto L_02a0;
    L_0290:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[4].uw[0]);
                goto L_02a0;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[4].uw[0]);
    L_02a0:
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[7].uw[0]);
        st<uint32_t>(call, (r[7].uw[0] + 0x4u), r[4].uw[0]);
        r[7].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
    L_02ac:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, r[7].uw[0], r[2].uw[0]);
        r[5].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        st<uint32_t>(call, r[4].uw[0], r[0].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x8u)));
        st<uint32_t>(call, (r[4].uw[0] + 0xcu), r[2].uw[0]);
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[2].uw[0] + 0x4u), r[4].uw[0]);
                goto L_02d4;
            }
        }
    L_02d4:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        st<uint32_t>(call, (r[5].uw[0] + 0x4u), r[2].uw[0]);
        r[3].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[4].ud[0] != r[3].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
                goto L_02f0;
            }
        }
        st<uint32_t>(call, r[6].uw[0], r[5].uw[0]);
        goto L_0300;
    L_02f0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[4].ud[0] != r[2].ud[0];
            if (c)
            {
                st<uint32_t>(call, (r[3].uw[0] + 0xcu), r[5].uw[0]);
                goto L_0300;
            }
        }
        st<uint32_t>(call, (r[3].uw[0] + 0x8u), r[5].uw[0]);
    L_0300:
        st<uint32_t>(call, (r[5].uw[0] + 0x8u), r[4].uw[0]);
    L_0304:
        st<uint32_t>(call, (r[4].uw[0] + 0x4u), r[5].uw[0]);
    L_0308:
        r[4].ud[0] = sx(ld<uint32_t>(call, r[6].uw[0]));
        {
            const bool c = r[8].ud[0] == r[4].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                goto L_0344;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[8].uw[0] + 0x4u)));
        r[7].ud[0] = r[2].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, r[2].uw[0]));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            if (c)
            {
                if (call.checkpoint(32, call.at(0x148)))
                    return;
                goto L_0148;
            }
        }
        r[3].ud[0] = sx(r[10].uw[0] + 0x1u);
        goto L_0348;
    L_0330:
        r[4].ud[0] = r[9].ud[0] + r[0].ud[0];
        r[10].ud[0] = sx(ld<uint32_t>(call, (r[18].uw[0] + 0x4u)));
        goto L_0340;
    L_033c:
        r[4].ud[0] = r[3].ud[0] + r[0].ud[0];
    L_0340:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
    L_0344:
        r[3].ud[0] = sx(r[10].uw[0] + 0x1u);
    L_0348:
        st<uint32_t>(call, r[4].uw[0], r[2].uw[0]);
        r[2].ud[0] = r[19].ud[0] + r[0].ud[0];
        st<uint32_t>(call, (r[18].uw[0] + 0x4u), r[3].uw[0]);
        st<uint32_t>(call, r[19].uw[0], r[9].uw[0]);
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
    SHARED_RESUMES(_M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs, 0x4c,
                   0x50, 0x68, 0x70, 0x74, 0x90, 0xb0, 0xc0, 0xd8, 0xe0, 0xe4, 0x100, 0x114, 0x118, 0x148, 0x174, 0x194,
                   0x1b0, 0x1c0, 0x1cc, 0x1f4, 0x210, 0x220, 0x228, 0x240, 0x254, 0x274, 0x290, 0x2a0, 0x2ac, 0x2d4,
                   0x2f0, 0x300, 0x304, 0x308, 0x330, 0x33c, 0x340, 0x344, 0x348);
    SHARED_WAITS(_M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs);

    // pair<iterator, bool> _Rb_tree<unsigned short, ...>::insert_unique(const value_type &v): inserts the key unless
    // it is there. It calls
    // _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs.
    // From TMB 0x1fb510
    // insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs.
    SHARED_ROUTINE(insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs, SHARED_SIG(0x5787ee0d220a2798ull, 0x168), calls, v0, "cc")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        case 0x44: goto L_0044;
        case 0x4c: goto L_004c;
        case 0x68: goto L_0068;
        case 0x70: goto L_0070;
        case 0x9c: goto L_009c;
        case 0xa0: goto L_00a0;
        case 0xb8: goto L_00b8;
        case 0xdc: goto L_00dc;
        case 0xf0: goto L_00f0;
        case 0x114: goto L_0114;
        case 0x11c: goto L_011c;
        case 0x120: goto L_0120;
        case 0x13c: goto L_013c;
        case 0x140: goto L_0140;
        case 0x150: goto L_0150;
        case 0x154: goto L_0154;
        default: break;
        }
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffb0u);
        r[7].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        st<uint64_t>(call, (r[29].uw[0] + 0x30u), r[16].ud[0]);
        r[8].ud[0] = r[6].ud[0] + r[0].ud[0];
        st<uint64_t>(call, (r[29].uw[0] + 0x40u), r[31].ud[0]);
        r[16].ud[0] = r[4].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        {
            const bool c = r[6].ud[0] == r[0].ud[0];
            r[3].ud[0] = r[7].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_004c;
            }
        }
        r[9].ud[0] = ld<uint16_t>(call, r[8].uw[0]);
        r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
    L_0030:
        r[2].ud[0] = ld<uint16_t>(call, (r[7].uw[0] + 0x10u));
        r[2].ud[0] = r[9].ud[0] < r[2].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
                goto L_0044;
            }
        }
        r[6].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
    L_0044:
        {
            const bool c = r[6].ud[0] != r[0].ud[0];
            if (c)
            {
                r[7].ud[0] = r[6].ud[0] + r[0].ud[0];
                if (call.checkpoint(32, call.at(0x30)))
                    return;
                goto L_0030;
            }
        }
    L_004c:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            st<uint32_t>(call, r[29].uw[0], r[7].uw[0]);
            if (c)
            {
                goto L_011c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[7].ud[0] != r[2].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[2].uw[0]);
            if (c)
            {
                goto L_0070;
            }
        }
        r[4].ud[0] = sx(r[29].uw[0] + 0x20u);
        if (call.callGuest(8, call.callee(0), call.at(0x68))) // _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs
            return;
    L_0068:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x20u)));
        goto L_0140;
    L_0070:
        r[2].ud[0] = sx(ld<uint32_t>(call, r[7].uw[0]));
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[10].ud[0] = r[29].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_009c;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[2].uw[0] + 0x4u)));
        {
            const bool c = r[3].ud[0] != r[7].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
                goto L_00a0;
            }
        }
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0xcu)));
        r[9].ud[0] = ld<uint16_t>(call, r[8].uw[0]);
        st<uint32_t>(call, r[29].uw[0], r[2].uw[0]);
        goto L_0120;
    L_009c:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
    L_00a0:
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x8u)));
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = r[2].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_00dc;
            }
        }
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[9].ud[0] = ld<uint16_t>(call, r[8].uw[0]);
            if (c)
            {
                goto L_0114;
            }
        }
    L_00b8:
        r[4].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0xcu)));
        r[3].ud[0] = r[2].ud[0] + r[0].ud[0];
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xb8)))
                    return;
                goto L_00b8;
            }
        }
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_00dc:
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0x4u)));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[9].ud[0] = ld<uint16_t>(call, r[8].uw[0]);
            if (c)
            {
                goto L_0114;
            }
        }
    L_00f0:
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        r[4].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x4u)));
        r[3].ud[0] = sx(ld<uint32_t>(call, r[10].uw[0]));
        r[2].ud[0] = sx(ld<uint32_t>(call, (r[4].uw[0] + 0x8u)));
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            if (c)
            {
                if (call.checkpoint(32, call.at(0xf0)))
                    return;
                goto L_00f0;
            }
        }
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_0114:
        st<uint32_t>(call, r[10].uw[0], r[4].uw[0]);
        goto L_0120;
    L_011c:
        r[9].ud[0] = ld<uint16_t>(call, r[8].uw[0]);
    L_0120:
        r[3].ud[0] = sx(ld<uint32_t>(call, r[29].uw[0]));
        r[2].ud[0] = ld<uint16_t>(call, (r[3].uw[0] + 0x10u));
        r[2].ud[0] = r[2].ud[0] < r[9].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
                goto L_0150;
            }
        }
        r[4].ud[0] = sx(r[29].uw[0] + 0x10u);
        if (call.callGuest(8, call.callee(1), call.at(0x13c))) // _M_insert__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsP18_Rb_tree_node_baseT1RCt4pair2ZCUsZUs
            return;
    L_013c:
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[29].uw[0] + 0x10u)));
    L_0140:
        r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[2].uw[0]);
        st<uint32_t>(call, r[16].uw[0], r[3].uw[0]);
        goto L_0154;
    L_0150:
        st<uint32_t>(call, (r[16].uw[0] + 0x4u), r[0].uw[0]);
    L_0154:
        r[2].ud[0] = r[16].ud[0] + r[0].ud[0];
        r[31].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x40u));
        r[16].ud[0] = ld<uint64_t>(call, (r[29].uw[0] + 0x30u));
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x50u);
            return;
        }
    }
    SHARED_RESUMES(insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs, 0x30,
                   0x44, 0x4c, 0x68, 0x70, 0x9c, 0xa0, 0xb8, 0xdc, 0xf0, 0x114, 0x11c, 0x120, 0x13c, 0x140, 0x150,
                   0x154);
    SHARED_WAITS(insert_unique__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCt4pair2ZCUsZUs);

    // _$_t13_Rb_tree_base2Zt4pair2ZCUsZUsZt9allocator1ZUs (TMB 0x1fb678): the same code as ___t13_Rb_tree_base2Zt4pair2ZCUiZUsZt9allocator1ZUs (one shared routine binds both).
    // _$_t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUs (TMB 0x1fb6c8): the same code as ___t8_Rb_tree5ZUiZt4pair2ZCUiZUsZt10_Select1st1Zt4pair2ZCUiZUsZt4less1ZUiZt9allocator1ZUs (one shared routine binds both).

    // _Rb_tree<unsigned short, pair<const unsigned short, unsigned short>, ...>::find(const unsigned short &k): the
    // node holding key k, or end(): the lower bound walk, then the key compared (the iterator returned through the
    // hidden pointer). A leaf (no calls).
    // From TMB 0x1c12a0
    // find__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCUs.
    SHARED_ROUTINE(find__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCUs, SHARED_SIG(0x18e46593f276f90aull, 0x6c), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x20: goto L_0020;
        case 0x34: goto L_0034;
        case 0x3c: goto L_003c;
        case 0x5c: goto L_005c;
        case 0x60: goto L_0060;
        default: break;
        }
        r[5].ud[0] = sx(ld<uint32_t>(call, r[5].uw[0]));
        r[29].ud[0] = sx(r[29].uw[0] + 0xffffffe0u);
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[5].uw[0] + 0x4u)));
        {
            const bool c = r[3].ud[0] == r[0].ud[0];
            r[7].ud[0] = r[5].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_003c;
            }
        }
        r[8].ud[0] = ld<uint16_t>(call, r[6].uw[0]);
        r[2].ud[0] = ld<uint16_t>(call, (r[3].uw[0] + 0x10u));
    L_0020:
        r[2].ud[0] = r[2].ud[0] < r[8].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            if (c)
            {
                r[3].ud[0] = sx(ld<uint32_t>(call, (r[3].uw[0] + 0xcu)));
                goto L_0034;
            }
        }
        r[7].ud[0] = r[3].ud[0] + r[0].ud[0];
        r[3].ud[0] = sx(ld<uint32_t>(call, (r[7].uw[0] + 0x8u)));
    L_0034:
        {
            const bool c = r[3].ud[0] != r[0].ud[0];
            if (c)
            {
                r[2].ud[0] = ld<uint16_t>(call, (r[3].uw[0] + 0x10u));
                if (call.checkpoint(32, call.at(0x20)))
                    return;
                goto L_0020;
            }
        }
    L_003c:
        st<uint32_t>(call, r[29].uw[0], r[7].uw[0]);
        {
            const bool c = r[7].ud[0] == r[5].ud[0];
            st<uint32_t>(call, (r[29].uw[0] + 0x10u), r[5].uw[0]);
            if (c)
            {
                goto L_005c;
            }
        }
        r[2].ud[0] = ld<uint16_t>(call, r[6].uw[0]);
        r[3].ud[0] = ld<uint16_t>(call, (r[7].uw[0] + 0x10u));
        r[2].ud[0] = r[2].ud[0] < r[3].ud[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            if (c)
            {
                st<uint32_t>(call, r[4].uw[0], r[7].uw[0]);
                goto L_0060;
            }
        }
    L_005c:
        st<uint32_t>(call, r[4].uw[0], r[5].uw[0]);
    L_0060:
        r[2].ud[0] = r[4].ud[0] + r[0].ud[0];
        {
            r[29].ud[0] = sx(r[29].uw[0] + 0x20u);
            return;
        }
    }
    SHARED_RESUMES(find__t8_Rb_tree5ZUsZt4pair2ZCUsZUsZt10_Select1st1Zt4pair2ZCUsZUsZt4less1ZUsZt9allocator1ZUsRCUs, 0x20,
                   0x34, 0x3c, 0x5c, 0x60);

    // bool lexicographical_compare(const signed char *first1, const signed char *last1, const signed char *first2,
    // const signed char *last2): whether the first range orders before the second, byte by byte (the string class's
    // compare instantiates it). A leaf (no calls).
    // From TMB 0x1c11d0 lexicographical_compare__H2ZPCScZPCSc_X01X01X11X11_b.
    SHARED_ROUTINE(lexicographical_compare__H2ZPCScZPCSc_X01X01X11X11_b, SHARED_SIG(0x54a28cb4c03ed53bull, 0x68), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x30: goto L_0030;
        case 0x40: goto L_0040;
        case 0x50: goto L_0050;
        case 0x60: goto L_0060;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            if (c)
            {
                goto L_0050;
            }
        }
        {
            const bool c = r[6].ud[0] == r[7].ud[0];
            if (c)
            {
                goto L_0050;
            }
        }
        r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[4].uw[0])));
    L_0018:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[6].uw[0])));
        r[2].ud[0] = r[8].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[2].ud[0] = r[3].sd[0] < r[8].sd[0] ? 1u : 0u;
            if (c)
            {
                goto L_0030;
            }
        }
        {
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            return;
        }
    L_0030:
        {
            const bool c = r[2].ud[0] == r[0].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
            if (c)
            {
                goto L_0040;
            }
        }
        {
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            return;
        }
    L_0040:
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0050;
            }
        }
        {
            const bool c = r[6].ud[0] != r[7].ud[0];
            if (c)
            {
                r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[4].uw[0])));
                if (call.checkpoint(32, call.at(0x18)))
                    return;
                goto L_0018;
            }
        }
    L_0050:
        {
            const bool c = r[4].ud[0] != r[5].ud[0];
            r[2].ud[0] = r[0].ud[0] + r[0].ud[0];
            if (c)
            {
                goto L_0060;
            }
        }
        r[2].ud[0] = r[6].ud[0] ^ r[7].ud[0];
        r[2].ud[0] = r[0].ud[0] < r[2].ud[0] ? 1u : 0u;
    L_0060:
        {
            return;
        }
    }
    SHARED_RESUMES(lexicographical_compare__H2ZPCScZPCSc_X01X01X11X11_b, 0x18, 0x30, 0x40, 0x50, 0x60);

    // int __lexicographical_compare_3way(const signed char *first1, const signed char *last1, const signed char
    // *first2, const signed char *last2): the two ranges compared byte by byte: negative, 0 or positive. A leaf (no
    // calls).
    // From TMB 0x1c1238 __lexicographical_compare_3way__H2ZPCScZPCSc_X01X01X11X11_i.
    SHARED_ROUTINE(__lexicographical_compare_3way__H2ZPCScZPCSc_X01X01X11X11_i, SHARED_SIG(0x5c81bfdb6f68f68full, 0x68), calls, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        case 0x40: goto L_0040;
        case 0x48: goto L_0048;
        case 0x50: goto L_0050;
        case 0x58: goto L_0058;
        case 0x60: goto L_0060;
        default: break;
        }
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            if (c)
            {
                goto L_0040;
            }
        }
        {
            const bool c = r[6].ud[0] == r[7].ud[0];
            r[2].ud[0] = r[4].ud[0] ^ r[5].ud[0];
            if (c)
            {
                goto L_0048;
            }
        }
        r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[4].uw[0])));
    L_0018:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[6].uw[0])));
        r[2].ud[0] = r[8].sd[0] < r[3].sd[0] ? 1u : 0u;
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[2].ud[0] = r[3].sd[0] < r[8].sd[0] ? 1u : 0u;
            if (c)
            {
                goto L_0050;
            }
        }
        {
            const bool c = r[2].ud[0] != r[0].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x1u);
            if (c)
            {
                goto L_0058;
            }
        }
        {
            const bool c = r[4].ud[0] == r[5].ud[0];
            r[6].ud[0] = sx(r[6].uw[0] + 0x1u);
            if (c)
            {
                goto L_0040;
            }
        }
        {
            const bool c = r[6].ud[0] != r[7].ud[0];
            if (c)
            {
                r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(ld<uint8_t>(call, r[4].uw[0])));
                if (call.checkpoint(32, call.at(0x18)))
                    return;
                goto L_0018;
            }
        }
    L_0040:
        {
            const bool c = r[6].ud[0] != r[7].ud[0];
            r[2].ud[0] = r[4].ud[0] ^ r[5].ud[0];
            if (c)
            {
                goto L_0060;
            }
        }
    L_0048:
        {
            r[2].ud[0] = r[0].ud[0] < r[2].ud[0] ? 1u : 0u;
            return;
        }
    L_0050:
        {
            r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
            return;
        }
    L_0058:
        {
            r[2].ud[0] = sx(r[0].uw[0] + 0x1u);
            return;
        }
    L_0060:
        {
            r[2].ud[0] = sx(r[0].uw[0] + 0xffffffffu);
            return;
        }
    }
    SHARED_RESUMES(__lexicographical_compare_3way__H2ZPCScZPCSc_X01X01X11X11_i, 0x18, 0x40, 0x48, 0x50, 0x58, 0x60);
}
