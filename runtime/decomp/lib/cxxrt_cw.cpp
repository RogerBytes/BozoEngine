// SPDX-License-Identifier: MIT
// The CodeWarrior C++ runtime (operator delete, std::exception, terminate, the global destructors' chain): shared
// decomp routines (docs/specs/shared-decomp.md), written from DC's hand-written copies (DC_Recomp's
// decomp/src/cxxrt.cpp), every address of DC's turned into a reference (call.ref, hi, lo, callee, tailCallRef, at).
// Each routine names the DC function it was written from and the TMB and VP2S functions whose signature it matches
// (docs/shared-decomp-matches.md).
//
// DC's notes:
//   The C++ runtime the game links (CodeWarrior's): operator delete, std::exception and std::bad_exception, terminate
//   and unexpected with their default handlers, and the registration of global objects for destruction at exit.

#include "bozo/decomp/shared.h"
#include "bozo/decomp/ps2float.h"
#include "bozo/recomp.h"
#include <cstdint>
#include <initializer_list>

namespace bozo::decomp::lib
{
    namespace
    {
        uint64_t sx(uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
        int64_t sd(uint64_t v) { return static_cast<int64_t>(v); }
        uint32_t &word(const Call &call, uint32_t a) { return *Ptr<uint32_t>{call.ram, a}; }
        uint64_t &dword(const Call &call, uint32_t a) { return *Ptr<uint64_t>{call.ram, a}; }
        uint8_t &byte(const Call &call, uint32_t a) { return *Ptr<uint8_t>{call.ram, a}; }
    }

    // __dl(void *): it calls free, __unexpected.
    // From DC 0x122550 __dl__FPv.
    SHARED_ROUTINE(__dl__FPv, SHARED_SIG(0x682b240ebf6b5404ull, 0x40), calls, v0, "cc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x10}, {30, 0}};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        case 0x24: goto L_0024;
        default: break;
        }
        call.open(0x40, saves);
        r[30].ud[0] = sx(call.sp() + 0);
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // free
            return;
    L_0014:
        r[29].ud[0] = sx(r[30].uw[0] + 0);
        goto L_0030;
        r[4].ud[0] = sx(r[30].uw[0] + 0x20);
        if (call.callGuest(8, call.callee(1), call.at(0x24))) // __unexpected
            return;
    L_0024:
        if (call.checkpoint(32, call.at(0x24)))
            return;
        goto L_0024;
        r[29].ud[0] = sx(r[30].uw[0] + 0);
    L_0030:
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(__dl__FPv, 0x14, 0x24);

    // what__Q23std9exceptionCFv (DC 0x122600): the same code as _localeconv_r (one shared routine binds both).


    // std::unexpected(): a leaf (no calls).
    // From DC 0x122880 unexpected__3stdFv.
    SHARED_ROUTINE(unexpected__3stdFv, SHARED_SIG(0x422c9db5c443e273ull, 0x24), calls, v0, "g")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0}};
        switch (call.fromOffset())
        {
        case 0x18: goto L_0018;
        default: break;
        }
        call.open(0x10, saves);
        r[1].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(word(call, call.ref(0)));
        if (call.callGuest(8, r[2].uw[0], call.at(0x18)))
            return;
    L_0018:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(unexpected__3stdFv, 0x18);

    // terminate__3stdFv (DC 0x1228b0): the same code as unexpected__3stdFv (one shared routine binds both).


    // duhandler__3stdFv (DC 0x1228e0): the same code as unexpected__3stdFv (one shared routine binds both).


    // std::dthandler(): it calls abort.
    // From DC 0x122910 dthandler__3stdFv.
    SHARED_ROUTINE(dthandler__3stdFv, SHARED_SIG(0x1fd2bffee9f04a21ull, 0x1c), calls, v0, "c")
    {
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0}};
        switch (call.fromOffset())
        {
        case 0x10: goto L_0010;
        default: break;
        }
        call.open(0x10, saves);
        if (call.callGuest(8, call.callee(0), call.at(0x10))) // abort
            return;
    L_0010:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(dthandler__3stdFv, 0x10);

    // __register_global_object(): a leaf (no calls).
    // From DC 0x122930 __register_global_object.
    SHARED_ROUTINE(__register_global_object, SHARED_SIG(0xcfeb3d6efd3f2ae5ull, 0x24), leaf, v0, "gg")
    {
        auto &r = call.ctx->r;
        r[1].ud[0] = sx(call.hi(0));
        r[3].ud[0] = sx(word(call, call.ref(0)));
        r[2] = r[4];
        word(call, r[6].uw[0]) = r[3].uw[0];
        word(call, r[6].uw[0] + 0x4) = r[5].uw[0];
        word(call, r[6].uw[0] + 0x8) = r[4].uw[0];
        r[1].ud[0] = sx(call.hi(1));
        word(call, call.ref(1)) = r[6].uw[0];
        return;
    }

    // std::bad_exception::~bad_exception(): it calls __dl, __unexpected.
    // From DC 0x122d00 __dt__Q23std13bad_exceptionFv.
    SHARED_ROUTINE(__dt__Q23std13bad_exceptionFv, SHARED_SIG(0x523e4067d663c14cull, 0x84), calls, v0, "ggcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x20}, {30, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x50: goto L_0050;
        case 0x64: goto L_0064;
        default: break;
        }
        call.open(0x50, saves);
        r[16] = r[4];
        {
            const bool c = r[16].ud[0] == 0;
            r[30].ud[0] = sx(call.sp() + 0);
            if (c)
                goto L_0050;
        }
        r[2].ud[0] = sx(call.hi(0));
        r[2].ud[0] = sx(call.ref(0));
        {
            const bool c = r[16].ud[0] == 0;
            word(call, r[16].uw[0]) = r[2].uw[0];
            if (c)
                goto L_0038;
        }
        r[2].ud[0] = sx(call.hi(1));
        r[2].ud[0] = sx(call.ref(1));
        word(call, r[16].uw[0]) = r[2].uw[0];
    L_0038:
        r[2].ud[0] = r[5].ud[0] << 48;
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 48);
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            r[2] = r[16];
            if (c)
                goto L_0054;
        }
        r[4] = r[16];
        if (call.callGuest(8, call.callee(2), call.at(0x50))) // __dl
            return;
    L_0050:
        r[2] = r[16];
    L_0054:
        r[29].ud[0] = sx(r[30].uw[0] + 0);
        goto L_0070;
        r[4].ud[0] = sx(r[30].uw[0] + 0x30);
        if (call.callGuest(8, call.callee(3), call.at(0x64))) // __unexpected
            return;
    L_0064:
        if (call.checkpoint(32, call.at(0x64)))
            return;
        goto L_0064;
        r[29].ud[0] = sx(r[30].uw[0] + 0);
    L_0070:
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(__dt__Q23std13bad_exceptionFv, 0x50, 0x64);

    // what__Q23std13bad_exceptionCFv (DC 0x122d90): the same code as _localeconv_r (one shared routine binds both).


    // __construct_array(): a leaf (no calls).
    // From DC 0x1222d0 __construct_array.
    SHARED_ROUTINE(__construct_array, SHARED_SIG(0xd2f0f711c810aed2ull, 0x12c), calls, v0, "")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x80}, {23, 0x70}, {22, 0x60}, {21, 0x50},
                                                                    {20, 0x40}, {19, 0x30}, {18, 0x20}, {17, 0x10},
                                                                    {16, 0}};
        switch (call.fromOffset())
        {
        case 0x74: goto L_0074;
        case 0x6c: goto L_006c;
        case 0xe0: goto L_00e0;
        case 0xc8: goto L_00c8;
        default: break;
        }
        call.open(0xb0, saves);
        r[19].ud[0] = sx(call.sp() + 0x94);
        r[21] = r[7];
        word(call, call.sp() + 0x90) = r[4].uw[0];
        r[23].ud[0] = sx(call.sp() + 0x98);
        r[20] = r[8];
        word(call, r[19].uw[0]) = r[21].uw[0];
        r[18].ud[0] = sx(call.sp() + 0x9c);
        word(call, r[23].uw[0]) = r[20].uw[0];
        word(call, r[18].uw[0]) = r[6].uw[0];
        r[3].ud[0] = sx(word(call, r[23].uw[0]));
        r[17].ud[0] = sx(call.sp() + 0xa0);
        r[22] = r[5];
        r[16] = r[4];
        word(call, r[17].uw[0]) = r[3].uw[0];
        word(call, r[17].uw[0]) = 0;
        goto L_0088;
        r[5].ud[0] = 1;
    L_006c:
        r[4] = r[16];
        if (call.callGuest(8, r[22].uw[0], call.at(0x74)))
            return;
    L_0074:
        r[3].ud[0] = sx(word(call, r[17].uw[0]));
        r[16].ud[0] = sx(r[16].uw[0] + r[21].uw[0]);
        r[3].ud[0] = sx(r[3].uw[0] + 0x1);
        word(call, r[17].uw[0]) = r[3].uw[0];
    L_0088:
        r[5].ud[0] = sx(word(call, r[17].uw[0]));
        r[3].ud[0] = r[5].ud[0] < r[20].ud[0] ? 1 : 0;
        if (r[3].ud[0] != 0)
        {
            r[5].ud[0] = 1;
            if (call.checkpoint(32, call.at(0x6c)))
                return;
            goto L_006c;
        }
        r[3].ud[0] = sx(word(call, r[23].uw[0]));
        r[1].ud[0] = r[5].ud[0] < r[3].ud[0] ? 1 : 0;
        if (r[1].ud[0] == 0)
            goto L_0100;
        r[3].ud[0] = sx(word(call, r[18].uw[0]));
        if (r[3].ud[0] == 0)
            goto L_0100;
        r[3].ud[0] = sx(word(call, r[19].uw[0]));
        r[4].ud[0] = sx(word(call, call.sp() + 0x90));
        r[3].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[3].uw[0], r[5].uw[0]);
        r[16].ud[0] = sx(r[4].uw[0] + r[3].uw[0]);
        goto L_00f0;
    L_00c8:
        r[3].ud[0] = sx(word(call, r[19].uw[0]));
        r[2].ud[0] = sx(word(call, r[18].uw[0]));
        r[5].ud[0] = sx(0xffffffff);
        r[16].ud[0] = sx(r[16].uw[0] - r[3].uw[0]);
        r[4] = r[16];
        if (call.callGuest(8, r[2].uw[0], call.at(0xe0)))
            return;
    L_00e0:
        r[3].ud[0] = sx(word(call, r[17].uw[0]));
        r[3].ud[0] = sx(r[3].uw[0] - 0x1);
        word(call, r[17].uw[0]) = r[3].uw[0];
    L_00f0:
        r[3].ud[0] = sx(word(call, r[17].uw[0]));
        if (r[3].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0xc8)))
                return;
            goto L_00c8;
        }
    L_0100:
        goto out;
    out:
        call.close(0xb0, saves);
    }
    SHARED_RESUMES(__construct_array, 0x74, 0x6c, 0xe0, 0xc8);

    // __construct_new_array(): a leaf (no calls).
    // From DC 0x122400 __construct_new_array.
    SHARED_ROUTINE(__construct_new_array, SHARED_SIG(0xce1423316969950bull, 0x14c), calls, v0, "")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x90}, {30, 0x80}, {23, 0x70}, {22, 0x60},
                                                                    {21, 0x50}, {20, 0x40}, {19, 0x30}, {18, 0x20},
                                                                    {17, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x90: goto L_0090;
        case 0x88: goto L_0088;
        case 0xf8: goto L_00f8;
        case 0xe0: goto L_00e0;
        default: break;
        }
        call.open(0xc0, saves);
        r[22] = r[5];
        r[21] = r[7];
        r[20] = r[8];
        {
            const bool c = r[4].ud[0] == 0;
            r[16] = r[4];
            if (c)
                goto L_0118;
        }
        word(call, r[16].uw[0]) = r[21].uw[0];
        word(call, r[16].uw[0] + 0x4) = r[20].uw[0];
        {
            const bool c = r[22].ud[0] == 0;
            r[16].ud[0] = sx(r[16].uw[0] + 0x10);
            if (c)
                goto L_0118;
        }
        r[19].ud[0] = sx(call.sp() + 0xa4);
        word(call, call.sp() + 0xa0) = r[16].uw[0];
        r[30].ud[0] = sx(call.sp() + 0xa8);
        word(call, r[19].uw[0]) = r[21].uw[0];
        r[23].ud[0] = sx(call.sp() + 0xac);
        word(call, r[30].uw[0]) = r[20].uw[0];
        word(call, r[23].uw[0]) = r[6].uw[0];
        r[2].ud[0] = sx(word(call, r[30].uw[0]));
        r[18].ud[0] = sx(call.sp() + 0xb0);
        r[17] = r[16];
        word(call, r[18].uw[0]) = r[2].uw[0];
        word(call, r[18].uw[0]) = 0;
        goto L_00a0;
        r[5].ud[0] = 1;
    L_0088:
        r[4] = r[17];
        if (call.callGuest(8, r[22].uw[0], call.at(0x90)))
            return;
    L_0090:
        r[2].ud[0] = sx(word(call, r[18].uw[0]));
        r[17].ud[0] = sx(r[17].uw[0] + r[21].uw[0]);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
        word(call, r[18].uw[0]) = r[2].uw[0];
    L_00a0:
        r[4].ud[0] = sx(word(call, r[18].uw[0]));
        r[2].ud[0] = r[4].ud[0] < r[20].ud[0] ? 1 : 0;
        {
            const bool c = r[2].ud[0] != 0;
            r[5].ud[0] = 1;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x88)))
                    return;
                goto L_0088;
            }
        }
        r[2].ud[0] = sx(word(call, r[30].uw[0]));
        r[1].ud[0] = r[4].ud[0] < r[2].ud[0] ? 1 : 0;
        {
            const bool c = r[1].ud[0] == 0;
            r[2] = r[16];
            if (c)
                goto L_011c;
        }
        r[2].ud[0] = sx(word(call, r[23].uw[0]));
        if (r[2].ud[0] == 0)
            goto L_0118;
        r[2].ud[0] = sx(word(call, r[19].uw[0]));
        r[3].ud[0] = sx(word(call, call.sp() + 0xa0));
        r[2].ud[0] = bozo::mult(call.ctx->hi, call.ctx->lo, r[2].uw[0], r[4].uw[0]);
        r[17].ud[0] = sx(r[3].uw[0] + r[2].uw[0]);
        goto L_0108;
    L_00e0:
        r[3].ud[0] = sx(word(call, r[19].uw[0]));
        r[2].ud[0] = sx(word(call, r[23].uw[0]));
        r[5].ud[0] = sx(0xffffffff);
        r[17].ud[0] = sx(r[17].uw[0] - r[3].uw[0]);
        r[4] = r[17];
        if (call.callGuest(8, r[2].uw[0], call.at(0xf8)))
            return;
    L_00f8:
        r[2].ud[0] = sx(word(call, r[18].uw[0]));
        r[2].ud[0] = sx(r[2].uw[0] - 0x1);
        word(call, r[18].uw[0]) = r[2].uw[0];
    L_0108:
        r[2].ud[0] = sx(word(call, r[18].uw[0]));
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0xe0)))
                return;
            goto L_00e0;
        }
    L_0118:
        r[2] = r[16];
    L_011c:
        goto out;
    out:
        call.close(0xc0, saves);
    }
    SHARED_RESUMES(__construct_new_array, 0x90, 0x88, 0xf8, 0xe0);

    // std::exception::~exception(): it calls __dl, __unexpected.
    // From DC 0x122590 __dt__Q23std9exceptionFv.
    SHARED_ROUTINE(__dt__Q23std9exceptionFv, SHARED_SIG(0x5fa66a76b4f67ed4ull, 0x6c), calls, v0, "gcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x20}, {30, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x3c: goto L_003c;
        case 0x4c: goto L_004c;
        default: break;
        }
        call.open(0x50, saves);
        r[16] = r[4];
        {
            const bool c = r[16].ud[0] == 0;
            r[30].ud[0] = sx(call.sp() + 0);
            if (c)
                goto L_003c;
        }
        r[3].ud[0] = sx(call.hi(0));
        r[2].ud[0] = r[5].ud[0] << 48;
        r[3].ud[0] = sx(call.ref(0));
        r[2].ud[0] = static_cast<uint64_t>(sd(r[2].ud[0]) >> 48);
        {
            const bool c = sd(r[2].ud[0]) <= 0;
            word(call, r[16].uw[0]) = r[3].uw[0];
            if (c)
                goto L_003c;
        }
        if (call.callGuest(8, call.callee(1), call.at(0x3c))) // __dl
            return;
    L_003c:
        r[2] = r[16];
        goto L_0054;
        r[4].ud[0] = sx(r[30].uw[0] + 0x30);
        if (call.callGuest(8, call.callee(2), call.at(0x4c))) // __unexpected
            return;
    L_004c:
        if (call.checkpoint(32, call.at(0x4c)))
            return;
        goto L_004c;
    L_0054:
        r[29].ud[0] = sx(r[30].uw[0] + 0);
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(__dt__Q23std9exceptionFv, 0x3c, 0x4c);

    // __throw_catch_compare(): a leaf (no calls).
    // From DC 0x122610 __throw_catch_compare.
    SHARED_ROUTINE(__throw_catch_compare, SHARED_SIG(0x1264f5be1659faedull, 0x26c), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0xdc: goto L_00dc;
        case 0x104: goto L_0104;
        case 0x138: goto L_0138;
        case 0x158: goto L_0158;
        case 0xe0: goto L_00e0;
        case 0x198: goto L_0198;
        case 0x234: goto L_0234;
        default: break;
        }
        dword(call, r[6].uw[0]) = 0;
        {
            const bool c = r[5].ud[0] != 0;
            r[2] = r[5];
            if (c)
                goto L_0014;
        }
        r[2].ud[0] = 1;
        goto L_0264;
    L_0014:
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[5].uw[0])));
        r[3].ud[0] = 0x50;
        if (r[7].ud[0] != r[3].ud[0])
            goto L_008c;
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        r[3].ud[0] = 0x43;
        if (r[7].ud[0] != r[3].ud[0])
            goto L_003c;
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_003c:
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        r[3].ud[0] = 0x56;
        if (r[7].ud[0] != r[3].ud[0])
            goto L_0050;
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_0050:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        r[2].ud[0] = 0x76;
        {
            const bool c = r[3].ud[0] != r[2].ud[0];
            r[2] = r[5];
            if (c)
                goto L_008c;
        }
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        r[2].ud[0] = 0x50;
        {
            const bool c = r[3].ud[0] == r[2].ud[0];
            r[2].ud[0] = 1;
            if (c)
                goto L_0080;
        }
        r[2].ud[0] = 0x2a;
        if (r[3].ud[0] != r[2].ud[0])
            goto L_0088;
        r[2].ud[0] = 1;
    L_0080:
        goto L_0264;
    L_0088:
        r[2] = r[5];
    L_008c:
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        r[3].ud[0] = 0x21;
        {
            const bool c = r[7].ud[0] == r[3].ud[0];
            r[3] = r[4];
            if (c)
                goto L_00c0;
        }
        r[3].ud[0] = 0x2a;
        if (r[7].ud[0] == r[3].ud[0])
            goto L_00bc;
        r[5].ud[0] = 0x52;
        r[9].ud[0] = 0x43;
        r[7].ud[0] = 0x56;
        r[6].ud[0] = 0x50;
        goto L_020c;
    L_00bc:
        r[3] = r[4];
    L_00c0:
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[3].uw[0])));
        r[4].ud[0] = sx(r[3].uw[0] + 0x1);
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        {
            const bool c = r[7].ud[0] == r[3].ud[0];
            r[2].ud[0] = sx(r[2].uw[0] + 0x1);
            if (c)
                goto L_00dc;
        }
        r[2] = {};
        goto L_0264;
    L_00dc:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
    L_00e0:
        r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        {
            const bool c = r[8].ud[0] != r[3].ud[0];
            r[2].ud[0] = sx(r[2].uw[0] + 0x1);
            if (c)
                goto L_0138;
        }
        r[7].ud[0] = 0x21;
        {
            const bool c = r[8].ud[0] != r[7].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x1);
            if (c)
            {
                if (call.checkpoint(32, call.at(0xdc)))
                    return;
                goto L_00dc;
            }
        }
        r[5] = {};
        goto L_0120;
        r[3].ud[0] = r[2].ud[0] << 32;
    L_0104:
        r[2].ud[0] = r[5].ud[0] << 2;
        r[2].ud[0] = r[2].ud[0] + r[5].ud[0];
        r[3].ud[0] = static_cast<uint64_t>(sd(r[3].ud[0]) >> 32);
        r[2].ud[0] = r[2].ud[0] << 1;
        r[2].ud[0] = r[3].ud[0] + r[2].ud[0];
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        r[5].ud[0] = r[2].ud[0] + 0xffffffffffffffd0ull;
    L_0120:
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        {
            const bool c = r[2].ud[0] != r[7].ud[0];
            r[3].ud[0] = r[2].ud[0] << 32;
            if (c)
            {
                if (call.checkpoint(32, call.at(0x104)))
                    return;
                goto L_0104;
            }
        }
        r[2].ud[0] = 1;
        dword(call, r[6].uw[0]) = r[5].ud[0];
        goto L_0264;
    L_0138:
        r[2] = r[4];
        r[4].ud[0] = sx(r[2].uw[0] + 0x1);
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        r[3].ud[0] = 0x21;
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x138)))
                return;
            goto L_0138;
        }
    L_0158:
        r[2] = r[4];
        r[4].ud[0] = sx(r[2].uw[0] + 0x1);
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        if (r[2].ud[0] != r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x158)))
                return;
            goto L_0158;
        }
        r[2].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        {
            const bool c = r[2].ud[0] != 0;
            r[2].ud[0] = sx(r[5].uw[0] + 0x1);
            if (c)
                goto L_018c;
        }
        r[2] = {};
        goto L_0264;
        r[2].ud[0] = sx(r[5].uw[0] + 0x1);
    L_018c:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        if (call.checkpoint(32, call.at(0xe0)))
            return;
        goto L_00e0;
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_0198:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        {
            const bool c = r[3].ud[0] != r[9].ud[0];
            r[4].ud[0] = sx(r[4].uw[0] + 0x1);
            if (c)
                goto L_01c0;
        }
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        if (r[3].ud[0] != r[9].ud[0])
        {
            r[2].ud[0] = sx(r[2].uw[0] + 0x1);
            goto L_01bc;
        }
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_01bc:
    L_01c0:
        r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        if (r[8].ud[0] != r[9].ud[0])
            goto L_01d4;
        r[2] = {};
        goto L_0264;
    L_01d4:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        if (r[3].ud[0] != r[7].ud[0])
            goto L_01f8;
        if (r[8].ud[0] != r[7].ud[0])
        {
            r[2].ud[0] = sx(r[2].uw[0] + 0x1);
            goto L_01f4;
        }
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_01f4:
    L_01f8:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        if (r[3].ud[0] != r[7].ud[0])
            goto L_020c;
        r[2] = {};
        goto L_0264;
    L_020c:
        r[8].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        if (r[8].ud[0] == r[6].ud[0])
            goto L_0220;
        if (r[8].ud[0] != r[5].ud[0])
            goto L_0250;
    L_0220:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        if (r[8].ud[0] == r[3].ud[0])
        {
            r[2].ud[0] = sx(r[2].uw[0] + 0x1);
            if (call.checkpoint(32, call.at(0x198)))
                return;
            goto L_0198;
        }
        r[5].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        goto L_0254;
    L_0234:
        if (r[5].ud[0] != 0)
        {
            r[4].ud[0] = sx(r[4].uw[0] + 0x1);
            goto L_0248;
        }
        r[2].ud[0] = 1;
        goto L_0264;
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
    L_0248:
        r[2].ud[0] = sx(r[2].uw[0] + 0x1);
    L_0250:
        r[5].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
    L_0254:
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[2].uw[0])));
        if (r[5].ud[0] == r[3].ud[0])
        {
            if (call.checkpoint(32, call.at(0x234)))
                return;
            goto L_0234;
        }
        r[2] = {};
    L_0264:
        return;
    }
    SHARED_RESUMES(__throw_catch_compare, 0xdc, 0x104, 0x138, 0x158, 0xe0, 0x198, 0x234);

    // __initialize_cpp_rts(): a leaf (no calls).
    // From DC 0x122960 __initialize_cpp_rts.
    SHARED_ROUTINE(__initialize_cpp_rts, SHARED_SIG(0xb394cbf22e4f9a15ull, 0x54), calls, v0, "")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x20}, {17, 0x10}};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x20: goto L_0020;
        default: break;
        }
        call.open(0x30, saves);
        r[17] = r[5];
        sq(call.ram, call.sp(), &r[16]);
        r[1].ud[0] = r[4].ud[0] < r[17].ud[0] ? 1 : 0;
        {
            const bool c = r[1].ud[0] == 0;
            r[16] = r[4];
            if (c)
                goto L_0040;
        }
    L_0020:
        r[2].ud[0] = sx(word(call, r[16].uw[0]));
        if (call.callGuest(8, r[2].uw[0], call.at(0x2c)))
            return;
    L_002c:
        r[16].ud[0] = sx(r[16].uw[0] + 0x4);
        r[3].ud[0] = r[16].ud[0] < r[17].ud[0] ? 1 : 0;
        if (r[3].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x20)))
                return;
            goto L_0020;
        }
    L_0040:
        lq(call.ram, call.sp(), &r[16]);
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(__initialize_cpp_rts, 0x2c, 0x20);

    // __DecodeUnsignedNumber(char *, unsigned int *): a leaf (no calls).
    // From DC 0x1229c0 __DecodeUnsignedNumber__FPcPUi.
    SHARED_ROUTINE(__DecodeUnsignedNumber__FPcPUi, SHARED_SIG(0x4bb290a755ab59a8ull, 0xa0), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = byte(call, r[4].uw[0]);
        r[2].ud[0] = r[3].ud[0] & 0x1;
        if (r[2].ud[0] != 0)
            goto L_0020;
        r[2].ud[0] = sx(r[3].uw[0] >> 1);
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x1);
        goto L_0098;
    L_0020:
        r[2].ud[0] = r[3].ud[0] & 0x2;
        {
            const bool c = r[2].ud[0] != 0;
            r[7].ud[0] = byte(call, r[4].uw[0] + 0x1);
            if (c)
                goto L_0044;
        }
        r[2].ud[0] = sx(r[3].uw[0] >> 2);
        r[2].ud[0] = sx(r[2].uw[0] << 8);
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x2);
        goto L_0098;
    L_0044:
        r[2].ud[0] = r[3].ud[0] & 0x4;
        {
            const bool c = r[2].ud[0] != 0;
            r[6].ud[0] = byte(call, r[4].uw[0] + 0x2);
            if (c)
                goto L_0070;
        }
        r[2].ud[0] = sx(r[3].uw[0] >> 3);
        r[3].ud[0] = sx(r[2].uw[0] << 16);
        r[2].ud[0] = sx(r[7].uw[0] << 8);
        r[2].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[2].ud[0] = r[6].ud[0] | r[2].ud[0];
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x3);
        goto L_0098;
    L_0070:
        r[2].ud[0] = sx(r[3].uw[0] >> 3);
        r[3].ud[0] = sx(r[2].uw[0] << 24);
        r[2].ud[0] = sx(r[7].uw[0] << 16);
        r[3].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(r[6].uw[0] << 8);
        r[6].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[3].ud[0] = byte(call, r[4].uw[0] + 0x3);
        r[2].ud[0] = sx(r[4].uw[0] + 0x4);
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        word(call, r[5].uw[0]) = r[3].uw[0];
    L_0098:
        return;
    }

    // __DecodeSignedNumber(char *, int *): a leaf (no calls).
    // From DC 0x122a60 __DecodeSignedNumber__FPcPi.
    SHARED_ROUTINE(__DecodeSignedNumber__FPcPi, SHARED_SIG(0x08cfaf4c62710f64ull, 0xa0), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        r[3].ud[0] = static_cast<uint64_t>(static_cast<int8_t>(byte(call, r[4].uw[0])));
        r[2].ud[0] = r[3].ud[0] & 0x1;
        if (r[2].ud[0] != 0)
            goto L_0020;
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 1));
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x1);
        goto L_0098;
    L_0020:
        r[2].ud[0] = r[3].ud[0] & 0x2;
        {
            const bool c = r[2].ud[0] != 0;
            r[7].ud[0] = byte(call, r[4].uw[0] + 0x1);
            if (c)
                goto L_0044;
        }
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 2));
        r[2].ud[0] = sx(r[2].uw[0] << 8);
        r[2].ud[0] = r[2].ud[0] | r[7].ud[0];
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x2);
        goto L_0098;
    L_0044:
        r[2].ud[0] = r[3].ud[0] & 0x4;
        {
            const bool c = r[2].ud[0] != 0;
            r[6].ud[0] = byte(call, r[4].uw[0] + 0x2);
            if (c)
                goto L_0070;
        }
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 3));
        r[3].ud[0] = sx(r[2].uw[0] << 16);
        r[2].ud[0] = sx(r[7].uw[0] << 8);
        r[2].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[2].ud[0] = r[6].ud[0] | r[2].ud[0];
        word(call, r[5].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[4].uw[0] + 0x3);
        goto L_0098;
    L_0070:
        r[2].ud[0] = sx(static_cast<uint32_t>(static_cast<int32_t>(r[3].uw[0]) >> 3));
        r[3].ud[0] = sx(r[2].uw[0] << 24);
        r[2].ud[0] = sx(r[7].uw[0] << 16);
        r[3].ud[0] = r[3].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(r[6].uw[0] << 8);
        r[6].ud[0] = r[2].ud[0] | r[3].ud[0];
        r[3].ud[0] = byte(call, r[4].uw[0] + 0x3);
        r[2].ud[0] = sx(r[4].uw[0] + 0x4);
        r[3].ud[0] = r[3].ud[0] | r[6].ud[0];
        word(call, r[5].uw[0]) = r[3].uw[0];
    L_0098:
        return;
    }

    // __end__catch(): a leaf (no calls).
    // From DC 0x122b00 __end__catch.
    SHARED_ROUTINE(__end__catch, SHARED_SIG(0xde7ae8282971b347ull, 0x38), calls, v0, "")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0}};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        default: break;
        }
        call.open(0x10, saves);
        r[3].ud[0] = sx(word(call, r[4].uw[0]));
        if (r[3].ud[0] == 0)
            goto L_002c;
        r[6].ud[0] = sx(word(call, r[4].uw[0] + 0x8));
        if (r[6].ud[0] == 0)
            goto L_002c;
        r[5].ud[0] = sx(0xffffffff);
        r[4] = r[3];
        if (call.callGuest(8, r[6].uw[0], call.at(0x2c)))
            return;
    L_002c:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(__end__catch, 0x2c);

    // __unexpected(): it calls std::unexpected, __DecodeUnsignedNumber, __DecodeSignedNumber, __throw_catch_compare,
    // __throw, __end__catch, std::terminate.
    // From DC 0x122b40 __unexpected.
    SHARED_ROUTINE(__unexpected, SHARED_SIG(0xa977ca6d78d03891ull, 0x1c0), calls, v0, "ccccccgcggcgcc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x50}, {30, 0x40}, {19, 0x30}, {18, 0x20},
                                                                    {17, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x2c: goto L_002c;
        case 0x40: goto L_0040;
        case 0x4c: goto L_004c;
        case 0x58: goto L_0058;
        case 0xa8: goto L_00a8;
        case 0x74: goto L_0074;
        case 0xec: goto L_00ec;
        case 0x130: goto L_0130;
        case 0xf8: goto L_00f8;
        case 0x188: goto L_0188;
        case 0x194: goto L_0194;
        case 0x19c: goto L_019c;
        default: break;
        }
        call.open(0xa0, saves);
        r[16].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
        r[30].ud[0] = sx(call.sp() + 0);
        word(call, r[30].uw[0] + 0x84) = call.sp();
        if (call.callGuest(8, call.callee(0), call.at(0x2c))) // std::unexpected
            return;
    L_002c:
        goto L_0194;
        r[4].ud[0] = sx(r[16].uw[0] + 0x1);
        r[5].ud[0] = sx(r[30].uw[0] + 0x60);
        if (call.callGuest(8, call.callee(1), call.at(0x40))) // __DecodeUnsignedNumber
            return;
    L_0040:
        r[5].ud[0] = sx(r[30].uw[0] + 0x64);
        r[4] = r[2];
        if (call.callGuest(8, call.callee(2), call.at(0x4c))) // __DecodeUnsignedNumber
            return;
    L_004c:
        r[5].ud[0] = sx(r[30].uw[0] + 0x68);
        r[4] = r[2];
        if (call.callGuest(8, call.callee(3), call.at(0x58))) // __DecodeSignedNumber
            return;
    L_0058:
        r[19].ud[0] = sx(r[30].uw[0] + 0x6c);
        word(call, r[19].uw[0]) = r[2].uw[0];
        r[2].ud[0] = sx(r[30].uw[0] + 0x70);
        r[17].ud[0] = sx(word(call, r[19].uw[0]));
        r[18].ud[0] = sx(word(call, r[2].uw[0] + 0x4));
        r[16] = {};
        goto L_00c0;
    L_0074:
        r[7].ud[0] = byte(call, r[17].uw[0] + 0x1);
        r[3].ud[0] = byte(call, r[17].uw[0] + 0x2);
        r[2].ud[0] = byte(call, r[17].uw[0] + 0x3);
        r[5].ud[0] = byte(call, r[17].uw[0]);
        r[6].ud[0] = sx(r[30].uw[0] + 0x88);
        r[7].ud[0] = sx(r[7].uw[0] << 8);
        r[3].ud[0] = sx(r[3].uw[0] << 16);
        r[2].ud[0] = sx(r[2].uw[0] << 24);
        r[5].ud[0] = r[5].ud[0] | r[7].ud[0];
        r[3].ud[0] = r[3].ud[0] | r[5].ud[0];
        r[4] = r[18];
        r[5].ud[0] = r[2].ud[0] | r[3].ud[0];
        if (call.callGuest(8, call.callee(4), call.at(0xa8))) // __throw_catch_compare
            return;
    L_00a8:
        if (r[2].ud[0] == 0)
        {
            r[17].ud[0] = sx(r[17].uw[0] + 0x4);
            goto L_00bc;
        }
        r[2].ud[0] = 1;
        goto L_00d4;
        r[17].ud[0] = sx(r[17].uw[0] + 0x4);
    L_00bc:
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
    L_00c0:
        r[2].ud[0] = sx(word(call, r[30].uw[0] + 0x60));
        r[2].ud[0] = r[16].ud[0] < r[2].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x74)))
                return;
            goto L_0074;
        }
        r[2] = {};
    L_00d4:
        if (r[2].ud[0] == 0)
            goto L_00ec;
        r[4] = {};
        r[5] = {};
        r[6] = {};
        if (call.callGuest(8, call.callee(5), call.at(0xec))) // __throw
            return;
    L_00ec:
        r[17].ud[0] = sx(word(call, r[19].uw[0]));
        r[16] = {};
        goto L_0148;
    L_00f8:
        r[7].ud[0] = byte(call, r[17].uw[0] + 0x1);
        r[6].ud[0] = byte(call, r[17].uw[0]);
        r[5].ud[0] = byte(call, r[17].uw[0] + 0x2);
        r[2].ud[0] = sx(call.hi(6));
        r[4].ud[0] = sx(call.ref(6));
        r[3].ud[0] = byte(call, r[17].uw[0] + 0x3);
        r[2].ud[0] = sx(r[7].uw[0] << 8);
        r[6].ud[0] = r[6].ud[0] | r[2].ud[0];
        r[2].ud[0] = sx(r[5].uw[0] << 16);
        r[5].ud[0] = r[2].ud[0] | r[6].ud[0];
        r[6].ud[0] = sx(r[30].uw[0] + 0x90);
        r[2].ud[0] = sx(r[3].uw[0] << 24);
        r[5].ud[0] = r[2].ud[0] | r[5].ud[0];
        if (call.callGuest(8, call.callee(7), call.at(0x130))) // __throw_catch_compare
            return;
    L_0130:
        if (r[2].ud[0] == 0)
        {
            r[17].ud[0] = sx(r[17].uw[0] + 0x4);
            goto L_0144;
        }
        r[2].ud[0] = 1;
        goto L_015c;
        r[17].ud[0] = sx(r[17].uw[0] + 0x4);
    L_0144:
        r[16].ud[0] = sx(r[16].uw[0] + 0x1);
    L_0148:
        r[2].ud[0] = sx(word(call, r[30].uw[0] + 0x60));
        r[2].ud[0] = r[16].ud[0] < r[2].ud[0] ? 1 : 0;
        if (r[2].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0xf8)))
                return;
            goto L_00f8;
        }
        r[2] = {};
    L_015c:
        {
            const bool c = r[2].ud[0] == 0;
            r[4].ud[0] = sx(r[30].uw[0] + 0x70);
            if (c)
                goto L_018c;
        }
        r[2].ud[0] = sx(call.hi(8));
        r[2].ud[0] = sx(call.ref(8));
        word(call, r[30].uw[0] + 0x9c) = r[2].uw[0];
        r[2].ud[0] = sx(call.hi(9));
        r[4].ud[0] = sx(call.ref(9));
        r[2].ud[0] = sx(call.hi(11));
        r[5].ud[0] = sx(r[30].uw[0] + 0x9c);
        r[6].ud[0] = call.at(0x1c0);
        if (call.callGuest(8, call.callee(10), call.at(0x188))) // __throw
            return;
    L_0188:
        r[4].ud[0] = sx(r[30].uw[0] + 0x70);
    L_018c:
        if (call.callGuest(8, call.callee(12), call.at(0x194))) // __end__catch
            return;
    L_0194:
        if (call.callGuest(8, call.callee(13), call.at(0x19c))) // std::terminate
            return;
    L_019c:
        r[29].ud[0] = sx(r[30].uw[0] + 0);
        goto out;
    out:
        call.close(0xa0, saves);
    }
    SHARED_RESUMES(__unexpected, 0x2c, 0x40, 0x4c, 0x58, 0xa8, 0x74, 0xec, 0x130, 0xf8, 0x188, 0x194, 0x19c);
}
