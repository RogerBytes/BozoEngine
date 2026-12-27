// SPDX-License-Identifier: MIT
// The 4-float vector math of libvu0 (libvu0.cpp, from DC's decomp/src/vector.h): VU0 macro mode
// arithmetic, PS2 rounding (bozo/decomp/ps2float.h).
#pragma once

#include "bozo/decomp/call.h"
#include "bozo/decomp/ps2float.h"
#include "bozo/ops_vu0.h"

#include <bit>

namespace bozo::decomp::lib
{
    using decomp::Mat4;
    using decomp::Vec4;
    namespace vu = decomp::ps2::vu;

    // Field by field, all four fields.
    inline Vec4 max(const Vec4 &a, const Vec4 &b)
    {
        using decomp::ps2::max;
        return {max(a.x, b.x), max(a.y, b.y), max(a.z, b.z), max(a.w, b.w)};
    }
    inline Vec4 min(const Vec4 &a, const Vec4 &b)
    {
        using decomp::ps2::min;
        return {min(a.x, b.x), min(a.y, b.y), min(a.z, b.z), min(a.w, b.w)};
    }
    inline Vec4 sub(const Vec4 &a, const Vec4 &b)
    {
        return {vu::sub(a.x, b.x), vu::sub(a.y, b.y), vu::sub(a.z, b.z), vu::sub(a.w, b.w)};
    }
    inline Vec4 add(const Vec4 &a, const Vec4 &b)
    {
        return {vu::add(a.x, b.x), vu::add(a.y, b.y), vu::add(a.z, b.z), vu::add(a.w, b.w)};
    }
    inline Vec4 scale(const Vec4 &v, float s)
    {
        return {vu::mul(v.x, s), vu::mul(v.y, s), vu::mul(v.z, s), vu::mul(v.w, s)};
    }

    // p.x * m.row[0] + p.y * m.row[1] + p.z * m.row[2] + p.w * m.row[3], all four fields, summed in that order in
    // VU0's accumulator (each product rounded, then the sum).
    inline Vec4 apply(const Mat4 &m, const Vec4 &p)
    {
#ifdef BOZO_VU0_SIMD
        namespace simd = bozo::vu0::simd;
        __m128i bad = _mm_setzero_si128();
        const auto product = [&bad](const Vec4 &row, float scale)
        {
            return simd::mul(std::bit_cast<__m128i>(row), _mm_castps_si128(_mm_set1_ps(scale)), bad);
        };
        __m128i acc = product(m.row[0], p.x);
        acc = simd::add(acc, product(m.row[1], p.y), bad);
        acc = simd::add(acc, product(m.row[2], p.z), bad);
        acc = simd::add(acc, product(m.row[3], p.w), bad);
        if (_mm_movemask_epi8(bad) == 0)
            return std::bit_cast<Vec4>(acc);
#endif
        Vec4 r;
        for (int i = 0; i < 4; ++i)
            r[i] = vu::madd(vu::madd(vu::madd(vu::mul(m.row[0][i], p.x), m.row[1][i], p.y), m.row[2][i], p.z),
                            m.row[3][i], p.w);
        return r;
    }
    // a then b: every row of b through a (MulMatrix(out, a, b) = b * a with points as rows).
    inline Mat4 multiply(const Mat4 &a, const Mat4 &b)
    {
        return {{apply(a, b.row[0]), apply(a, b.row[1]), apply(a, b.row[2]), apply(a, b.row[3])}};
    }

    // x*x' + y*y' + z*z', in that order.
    inline float dot(const Vec4 &a, const Vec4 &b)
    {
        return vu::add(vu::add(vu::mul(a.x, b.x), vu::mul(a.y, b.y)), vu::mul(a.z, b.z));
    }
    // a x b (x, y, z; w 0), as OPMULA/OPMSUB compute it.
    inline Vec4 cross(const Vec4 &a, const Vec4 &b)
    {
        return {vu::msub(vu::mul(a.y, b.z), b.y, a.z), vu::msub(vu::mul(a.z, b.x), b.z, a.x),
                vu::msub(vu::mul(a.x, b.y), b.x, a.y), 0.0f};
    }
    // v / |v| (x, y, z; w 0): 1 / sqrt(x² + y² + z²), the sum as `dot`, then each field times it.
    inline Vec4 normalize(const Vec4 &v)
    {
        const float inverse = vu::div(1.0f, vu::add(0.0f, vu::sqrt(dot(v, v))));
        return {vu::mul(v.x, inverse), vu::mul(v.y, inverse), vu::mul(v.z, inverse), 0.0f};
    }

    // The length of x, y, z (w ignored): sqrt(zÂ² + (xÂ² + yÂ²)), summed in that order as the game's VU0 code does.
    inline float length(const Vec4 &v)
    {
        const float xx = vu::mul(v.x, v.x), yy = vu::mul(v.y, v.y), zz = vu::mul(v.z, v.z);
        return vu::sqrt(vu::add(zz, vu::add(xx, yy)));
    }
    // sceVu0InversMatrix(out, m) (libvu0.cpp), with the registers it leaves.
    void inverseMatrix(const decomp::Call &call, uint32_t out, uint32_t m);

    // sceVu0CopyVector(to, from): 16 bytes, through a2 (left holding them).
    inline void copyVector(const decomp::Call &call, uint32_t to, uint32_t from)
    {
        const Vec4 v = call.mem<Vec4>(from & ~15u);
        call.mem<Vec4>(to & ~15u) = v;
        call.leaveQuad(6, &v);
    }
    // sceVu0CopyMatrix's work: through a2, a3, t0, t1, left holding the rows.
    inline void copyMatrix(const decomp::Call &call, uint32_t to, uint32_t from)
    {
        const Mat4 m = call.mem<Mat4>(from & ~15u);
        call.mem<Mat4>(to & ~15u) = m;
        for (int i = 0; i < 4; ++i)
            call.leaveQuad(6 + i, &m.row[i]);
    }
    // A float result the VU0 code moves to f0 through v0 (cfc2 v0, Q; mtc1 v0, f0).
    inline void retThroughV0(const decomp::Call &call, float f)
    {
        call.retFloat(f);
        call.leave(2, decomp::ps2::bits(f));
    }

    // From a to b, x, y, z.
    inline float distance(const Vec4 &a, const Vec4 &b)
    {
        return length({vu::sub(b.x, a.x), vu::sub(b.y, a.y), vu::sub(b.z, a.z), 0.0f});
    }
}
