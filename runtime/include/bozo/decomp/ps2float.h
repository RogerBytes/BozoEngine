// Shared decomp routines (docs/specs/shared-decomp.md): the PS2's float arithmetic, as TMB's and DC's decomps use it.
//
// PS2 singles are not IEEE (no infinities or NaNs, no denormals; the FPU's add and sub truncate). Values are kept as
// plain `float` in the views (a copy keeps the bits), but every operation goes through BozoEngine's bit-exact
// arithmetic (bozo/ops_fpu.h), never the host's float unit.
#pragma once

#include "bozo/ops_fpu.h"

#include <cstdint>
#include <cstring>

namespace bozo::decomp::ps2
{
    inline uint32_t bits(float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    }
    inline float value(uint32_t u)
    {
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }

    // The FPU (COP1: add.s, sub.s, mul.s). Its flags are not kept (the recompiled code drops them too).
    inline float add(float a, float b)
    {
        uint32_t flags = 0;
        return value(bozo::ps2f::add(bits(a), bits(b), flags));
    }
    inline float sub(float a, float b)
    {
        uint32_t flags = 0;
        return value(bozo::ps2f::sub(bits(a), bits(b), flags));
    }
    inline float mul(float a, float b)
    {
        uint32_t flags = 0;
        return value(bozo::ps2f::mul(bits(a), bits(b), flags));
    }

    inline float div(float a, float b)
    {
        uint32_t flags = 0;
        return value(bozo::ps2f::div(bits(a), bits(b), flags));
    }
    inline float sqrt(float a)
    {
        uint32_t flags = 0;
        return value(bozo::ps2f::sqrt(bits(a), flags));
    }
    // abs.s and neg.s: the sign bit cleared or flipped (no rounding, no flags).
    inline float abs(float a) { return value(bits(a) & 0x7fffffffu); }
    inline float neg(float a) { return value(bits(a) ^ 0x80000000u); }
    // cvt.s.w: an int to a float, rounded to nearest.
    inline float fromInt(int32_t i) { return value(bozo::ps2f::fromInt(static_cast<uint32_t>(i))); }

    // VU0 in macro mode (vadd, vsub, vmul a field): add and sub round to nearest, as mul does. VU0's flags are not
    // kept (the game clears them before it reads them).
    namespace vu
    {
        inline float add(float a, float b)
        {
            uint32_t flags = 0;
            return value(bozo::ps2f::addNearest(bits(a), bits(b), flags));
        }
        inline float sub(float a, float b)
        {
            uint32_t flags = 0;
            return value(bozo::ps2f::subNearest(bits(a), bits(b), flags));
        }
        inline float mul(float a, float b)
        {
            uint32_t flags = 0;
            return value(bozo::ps2f::mul(bits(a), bits(b), flags));
        }
        inline float sqrt(float a) { return ps2::sqrt(a); }
        inline float div(float a, float b) { return ps2::div(a, b); }
        // a / sqrt(b) (VRSQRT).
        inline float rsqrt(float a, float b)
        {
            uint32_t flags = 0;
            return value(bozo::ps2f::rsqrt(bits(a), bits(b), flags));
        }
        // The accumulator forms: the product rounded first, then the sum (VMADD, VMSUB, and the OPMULA/OPMSUB pair).
        inline float madd(float acc, float a, float b) { return add(acc, mul(a, b)); }
        inline float msub(float acc, float a, float b) { return sub(acc, mul(a, b)); }
    }

    // c.eq.s: equal in the PS2's order (+0 and -0 equal).
    inline bool equal(float a, float b) { return bozo::ps2f::eq(bits(a), bits(b)); }
    // c.lt.s, c.le.s: in the same order.
    inline bool less(float a, float b) { return bozo::ps2f::lt(bits(a), bits(b)); }
    inline bool lessEqual(float a, float b) { return bozo::ps2f::le(bits(a), bits(b)); }

    // VU0's MAX and MINI, a field: the larger / smaller in the PS2's order (sign and magnitude).
    inline float max(float a, float b) { return value(bozo::ps2f::max(bits(a), bits(b))); }
    inline float min(float a, float b) { return value(bozo::ps2f::min(bits(a), bits(b))); }
}
