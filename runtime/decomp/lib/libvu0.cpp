// SPDX-License-Identifier: MIT
// libvu0 and the vector helpers DC links with it (VU0 macro code on 4-float vectors): shared decomp routines
// (docs/specs/shared-decomp.md), written from DC's hand-written copies (DC_Recomp's decomp/src/vector.cpp), every
// address of DC's turned into a reference (call.ref, hi, lo, callee, tailCallRef, at). Each routine names the DC
// function it was written from and the TMB and VP2S functions whose signature it matches (docs/shared-decomp-
// matches.md).
//
// DC's notes:
//   The game's vector helpers (0x122ff0-0x123800 in SCUS_971.11): VU0 macro code on 4-float vectors. The bounding-box
//   helpers here take the field-wise largest and smallest of their vectors (all four fields, w included).

#include "vector.h"
#include "bozo/decomp/shared.h"
#include "bozo/decomp/ps2float.h"
#include "bozo/recomp.h"

namespace bozo::decomp::lib
{
    // void sceVu0CopyVector(float *to, float *from) (libvu0): 16 bytes.
    // From DC 0x121830 sceVu0CopyVector.
    SHARED_ROUTINE(sceVu0CopyVector, SHARED_SIG(0xfe11c5387e624908ull, 0xc), leaf, none, "") { copyVector(call, call.arg(0), call.arg(1)); }

    // void sceVu0SubVector(float *out, float *a, float *b) (libvu0): a - b, all four fields.
    // From DC 0x1217b8 sceVu0SubVector.
    SHARED_ROUTINE(sceVu0SubVector, SHARED_SIG(0x39bf9717f826248cull, 0x14), leaf, none, "") { *call.quad(0) = sub(*call.quad(1), *call.quad(2)); }

    // void sceVu0AddVector(float *out, float *a, float *b): a + b, all four fields.
    // From DC 0x1217a0 sceVu0AddVector.
    SHARED_ROUTINE(sceVu0AddVector, SHARED_SIG(0xbfbcbb53a5ebb448ull, 0x14), leaf, none, "") { *call.quad(0) = add(*call.quad(1), *call.quad(2)); }

    // void sceVu0ScaleVector(float *out, float *v, float s): v * s, all four fields.
    // From DC 0x1217e8 sceVu0ScaleVector.
    SHARED_ROUTINE(sceVu0ScaleVector, SHARED_SIG(0x73e98887cfe06199ull, 0x18), leaf, none, "")
    {
        const float s = call.farg(0);
        *call.quad(0) = scale(*call.quad(1), s);
        call.leave(8, ps2::bits(s)); // t0: s, moved to VU0 through it (mfc1 t0, f12; qmtc2 t0, vf5)
    }

    // float sceVu0InnerProduct(float *a, float *b): a . b (x, y, z).
    // From DC 0x121620 sceVu0InnerProduct.
    SHARED_ROUTINE(sceVu0InnerProduct, SHARED_SIG(0x6f0b90e12d749617ull, 0x24), leaf, f0, "")
    {
        const Vec4 a = *call.quad(0), b = *call.quad(1);
        const float product = dot(a, b);
        call.retFloat(product);
        // v0: the whole VU0 register the sum was made in (qmfc2), the products' y and z and b's w left in it.
        const Vec4 left{product, vu::mul(a.y, b.y), vu::mul(a.z, b.z), b.w};
        call.leaveQuad(2, &left);
    }

    // void sceVu0OuterProduct(float *out, float *a, float *b): a x b, w 0.
    // From DC 0x121600 sceVu0OuterProduct.
    SHARED_ROUTINE(sceVu0OuterProduct, SHARED_SIG(0x999d3a0b64156d30ull, 0x1c), leaf, none, "") { *call.quad(0) = cross(*call.quad(1), *call.quad(2)); }

    // void sceVu0Normalize(float *out, float *v): v / |v|, w 0.
    // From DC 0x121648 sceVu0Normalize.
    SHARED_ROUTINE(sceVu0Normalize, SHARED_SIG(0xcd6f48329c4afb76ull, 0x34), leaf, none, "") { *call.quad(0) = normalize(*call.quad(1)); }

    // void sceVu0ApplyMatrix(float *out, sceVu0FMATRIX m, float *p): p through m (all four fields).
    // From DC 0x121588 sceVu0ApplyMatrix.
    SHARED_ROUTINE(sceVu0ApplyMatrix, SHARED_SIG(0x607f6053890641e8ull, 0x2c), leaf, none, "")
    {
        *call.quad(0) = apply(*decomp::Ptr<Mat4>{call.ram, call.arg(1) & ~15u}, *call.quad(2));
    }

    // void sceVu0CopyMatrix(sceVu0FMATRIX to, sceVu0FMATRIX from), through a2, a3, t0, t1 (left holding the rows).
    // From DC 0x121840 sceVu0CopyMatrix.
    SHARED_ROUTINE(sceVu0CopyMatrix, SHARED_SIG(0x85da155ec9e18c40ull, 0x24), leaf, none, "")
    {
        copyMatrix(call, call.arg(0), call.arg(1));
    }

    // void MulMatrix(float out[4][4], float a[4][4], float b[4][4]): every row of b through a (out may be a or b).
    // From DC 0x1235d0 MulMatrix__FPA4_fPA4_fPA4_f.
    SHARED_ROUTINE(MulMatrix__FPA4_fPA4_fPA4_f, SHARED_SIG(0x33a54af0bb5eb314ull, 0x78), leaf, none, "")
    {
        const Mat4 a = *decomp::Ptr<Mat4>{call.ram, call.arg(1) & ~15u}, b = *decomp::Ptr<Mat4>{call.ram, call.arg(2) & ~15u};
        const Mat4 out = multiply(a, b);
        *decomp::Ptr<Mat4>{call.ram, call.arg(0) & ~15u} = out;
        // The original works in VU0 registers and leaves them: a's rows in vf1-vf4, b's in vf5-vf8, the product's in
        // vf20-vf23. A later routine stores vf22 whole after a partial write (trance_normal's normal takes its w): the
        // product's third row's w reaches the collision polygons (the gallery25 scenario's ten words at 0x3C + 0x50 i).
        for (int i = 0; i < 4; ++i)
        {
            call.leaveVf(1 + i, &a.row[i]);
            call.leaveVf(5 + i, &b.row[i]);
            call.leaveVf(20 + i, &out.row[i]);
        }
    }

    // void StretchBind2(float *a, float *b, float *k): pulls a and b toward a set distance from each other, as a
    // spring: with d = a - b and s = k.x / |d| (x, y, z), the stretch e = d - d * s; then a -= e * k.y and
    // b += e * k.z (x, y, z; the w fields stay). Hair and cloth chains (2.7 million calls in the dungeon walk).
    // From DC 0x13b3e0 StretchBind2__FPfPfPf.
    SHARED_ROUTINE(StretchBind2__FPfPfPf, SHARED_SIG(0xd801845e516a190cull, 0x64), leaf, none, "")
    {
        Vec4 &a = *call.quad(0), &b = *call.quad(1);
        const Vec4 k = *call.quad(2);
        const Vec4 d = sub(a, b);
        // |d|^2 in VU0's accumulator: x*x, then + y*y, then + z*z.
        const float length2 = vu::madd(vu::madd(vu::mul(d.x, d.x), vu::add(0.0f, d.y), d.y), vu::add(0.0f, d.z), d.z);
        const float s = vu::rsqrt(k.x, length2);
        for (int i = 0; i < 3; ++i)
        {
            const float stretch = vu::msub(vu::add(d[i], 0.0f), d[i], s);
            a[i] = vu::msub(vu::add(a[i], 0.0f), stretch, k.y);
            b[i] = vu::madd(vu::add(b[i], 0.0f), stretch, k.z);
        }
    }

    namespace
    {
        uint64_t sx(uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); }
        int64_t sd(uint64_t v) { return static_cast<int64_t>(v); }
        uint32_t &word(const Call &call, uint32_t a) { return *Ptr<uint32_t>{call.ram, a}; }
        uint64_t &dword(const Call &call, uint32_t a) { return *Ptr<uint64_t>{call.ram, a}; }
        Mat4 &matrix(const Call &call, int arg) { return *Ptr<Mat4>{call.ram, call.arg(arg) & ~15u}; }

        // libvu0's 4x4 transposition through the MMI (pextlw, pextuw, pcpyld, pcpyud on a0's rows in t0-t3, the
        // interleaved halves in t4-t7): what it leaves in t0-t7, given the four rows it read.
        Mat4 transposeLeaving(const Call &call, const Mat4 &m, bool lastRow)
        {
            const Mat4 t{{{m.row[0].x, m.row[1].x, m.row[2].x, m.row[3].x},
                          {m.row[0].y, m.row[1].y, m.row[2].y, m.row[3].y},
                          {m.row[0].z, m.row[1].z, m.row[2].z, m.row[3].z},
                          {m.row[0].w, m.row[1].w, m.row[2].w, m.row[3].w}}};
            const Vec4 low01{m.row[0].x, m.row[1].x, m.row[0].y, m.row[1].y}, high01{m.row[0].z, m.row[1].z, m.row[0].w, m.row[1].w};
            const Vec4 low23{m.row[2].x, m.row[3].x, m.row[2].y, m.row[3].y}, high23{m.row[2].z, m.row[3].z, m.row[2].w, m.row[3].w};
            for (int i = 0; i < 3; ++i)
                call.leaveQuad(8 + i, &t.row[i]);
            if (lastRow)
                call.leaveQuad(11, &t.row[3]);
            else
                call.leaveQuad(11, &m.row[3]);
            call.leaveQuad(12, &low01), call.leaveQuad(13, &high01), call.leaveQuad(14, &low23), call.leaveQuad(15, &high23);
            return t;
        }
    }

    // void sceVu0UnitMatrix(sceVu0FMATRIX m): the identity.
    // From DC 0x1218a8 sceVu0UnitMatrix.
    SHARED_ROUTINE(sceVu0UnitMatrix, SHARED_SIG(0x29a8546a05a03e5eull, 0x28), leaf, none, "")
    {
        matrix(call, 0) = Mat4{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    }

    // void sceVu0TransposeMatrix(sceVu0FMATRIX out, sceVu0FMATRIX m).
    // From DC 0x121680 sceVu0TransposeMatrix.
    SHARED_ROUTINE(sceVu0TransposeMatrix, SHARED_SIG(0x1ada0827553fabdcull, 0x44), leaf, none, "")
    {
        const Mat4 m = matrix(call, 1);
        matrix(call, 0) = transposeLeaving(call, m, true);
    }

    // void sceVu0InversMatrix(sceVu0FMATRIX out, sceVu0FMATRIX m): the inverse of a rotation and translation: the
    // 3x3 part transposed (its fourth column 0), the translation -t through it; w of the last row kept.
    // From DC 0x1216c8 sceVu0InversMatrix.
    SHARED_ROUTINE(sceVu0InversMatrix, SHARED_SIG(0xd5df57267c7801b7ull, 0x6c), leaf, none, "") { inverseMatrix(call, call.arg(0), call.arg(1)); }
    void inverseMatrix(const Call &call, uint32_t outAddress, uint32_t mAddress)
    {
        Mat4 m = *Ptr<Mat4>{call.ram, mAddress & ~15u};
        const Vec4 t = m.row[3];
        m.row[3] = {0.0f, 0.0f, 0.0f, t.w};
        const Mat4 r = transposeLeaving(call, m, false);
        Vec4 last;
        for (int i = 0; i < 3; ++i)
            last[i] = vu::sub(0.0f, vu::madd(vu::madd(vu::mul(r.row[0][i], t.x), r.row[1][i], t.y), r.row[2][i], t.z));
        last.w = t.w;
        Mat4 &out = *Ptr<Mat4>{call.ram, outAddress & ~15u};
        out.row[0] = r.row[0], out.row[1] = r.row[1], out.row[2] = r.row[2], out.row[3] = last;
    }

    // void sceVu0TransMatrix(sceVu0FMATRIX out, sceVu0FMATRIX m, float *t): m moved by t (x, y, z), through t0-t2
    // (left holding the first three rows).
    // From DC 0x121800 sceVu0TransMatrix.
    SHARED_ROUTINE(sceVu0TransMatrix, SHARED_SIG(0x6089d9d6ef124bceull, 0x2c), leaf, none, "")
    {
        const Mat4 m = matrix(call, 1);
        const Vec4 t = *call.quad(2);
        Mat4 &out = matrix(call, 0);
        out.row[0] = m.row[0], out.row[1] = m.row[1], out.row[2] = m.row[2];
        out.row[3] = {vu::add(m.row[3].x, t.x), vu::add(m.row[3].y, t.y), vu::add(m.row[3].z, t.z), m.row[3].w};
        for (int i = 0; i < 3; ++i)
            call.leaveQuad(7 + i, &m.row[i]);
    }

    // void ApplyMatrixN(float out[][4], float m[4][4], float in[][4], int n): n points through m (one at least).
    // Its loop (label 0x123804, a checkpoint of 32 cycles at each turn back) keeps m in vf10-vf13 and the next point
    // in vf16, a3 counting down; a0, a2 and a3 are left past the end.
    // From DC 0x1237e0 ApplyMatrixN__FPA4_fPA4_fPA4_fi.
    SHARED_ROUTINE(ApplyMatrixN__FPA4_fPA4_fPA4_fi, SHARED_SIG(0x26c50e913779d4ccull, 0x60), leaf, none, "")
    {
        Mat4 m;
        Vec4 p;
        if (call.from == call.at(0x24)) // run on at the loop's head: m in vf10-vf13, the point in vf16
        {
            for (int i = 0; i < 4; ++i)
                call.readVf(10 + i, &m.row[i]);
            call.readVf(16, &p);
        }
        else
        {
            m = matrix(call, 1);
            for (int i = 0; i < 4; ++i)
                call.leaveVf(10 + i, &m.row[i]);
            call.leave(7, call.arg(3) - 1);
            p = *Ptr<Vec4>{call.ram, call.arg(2) & ~15u};
            call.leaveVf(16, &p);
        }
        for (;;)
        {
            const Vec4 q = apply(m, p);
            call.leaveVf(17, &q);
            const uint32_t left = call.arg(3) - 1, out = call.arg(0) + 16, in = call.arg(2) + 16;
            call.leave(7, left), call.leave(4, out), call.leave(6, in);
            *Ptr<Vec4>{call.ram, (out - 16) & ~15u} = q;
            p = *Ptr<Vec4>{call.ram, in & ~15u};
            call.leaveVf(16, &p);
            if (static_cast<int32_t>(left) < 0)
                break;
            if (call.checkpoint(32, call.at(0x24)))
                return;
        }
    }
    SHARED_RESUMES(ApplyMatrixN__FPA4_fPA4_fPA4_fi, 0x24);

    // void sceVu0CopyVectorXYZ(float *to, float *from): x, y, z (through f0, f1).
    // From DC 0x1220c8 sceVu0CopyVectorXYZ. Matches TMB 0x1daf88 mathfCopyVector__FP8_fvectorT0.
    SHARED_ROUTINE(sceVu0CopyVectorXYZ, SHARED_SIG(0x6ba7363327ae79b8ull, 0x1c), leaf, none, "")
    {
        const float *from = reinterpret_cast<const float *>(at(call.ram, call.arg(1), 12));
        float *to = reinterpret_cast<float *>(at(call.ram, call.arg(0), 12));
        const float x = from[0], y = from[1], z = from[2];
        to[0] = x, to[1] = y, to[2] = z;
        call.leaveF(0, z), call.leaveF(1, y);
    }

    // void sceVu0ScaleVectorXYZ(float *out, float *v, float s): v * s (x, y, z; w kept).
    // From DC 0x122118 sceVu0ScaleVectorXYZ.
    SHARED_ROUTINE(sceVu0ScaleVectorXYZ, SHARED_SIG(0x5139604bd5d0edfbull, 0x18), leaf, none, "")
    {
        const float s = call.farg(0);
        const Vec4 v = *call.quad(1);
        *call.quad(0) = {vu::mul(v.x, s), vu::mul(v.y, s), vu::mul(v.z, s), v.w};
        call.leave(8, ps2::bits(s));
    }

    // void sceVu0InterVectorXYZ(float *out, float *a, float *b, float t): a * t + b * (1 - t) (x, y, z; w a's).
    // From DC 0x1220e8 sceVu0InterVectorXYZ.
    SHARED_ROUTINE(sceVu0InterVectorXYZ, SHARED_SIG(0xae206109fbf18c5dull, 0x2c), leaf, none, "")
    {
        const float t = call.farg(0);
        const Vec4 a = *call.quad(1), b = *call.quad(2);
        const float u = vu::sub(vu::add(0.0f, 1.0f), t);
        *call.quad(0) = {vu::madd(vu::mul(a.x, t), b.x, u), vu::madd(vu::mul(a.y, t), b.y, u), vu::madd(vu::mul(a.z, t), b.z, u), a.w};
        call.leave(8, ps2::bits(t));
    }

    // void pre_trance_normal(float m[4][4]): loads m into VU0 (vf10-vf13) for trance_normal: VU0 state that lives
    // between two routines.
    // From DC 0x12a300 pre_trance_normal__FPA4_f.
    SHARED_ROUTINE(pre_trance_normal__FPA4_f, SHARED_SIG(0xad24bf61e2031d3cull, 0x18), leaf, none, "")
    {
        const Mat4 &m = matrix(call, 0);
        for (int i = 0; i < 4; ++i)
            call.leaveVf(10 + i, &m.row[i]);
    }

    // void trance_normal(float *a, float *b, float *c, float *normal): a triangle through pre_trance_normal's matrix
    // (in place), and its normal (b - a) x (c - a), not normalized. The normal's w is whatever VU0's vf22 held (the
    // outer product writes x, y, z only, and the whole register is stored): kept.
    // From DC 0x12a320 trance_normal__FPfPfPfPf.
    SHARED_ROUTINE(trance_normal__FPfPfPfPf, SHARED_SIG(0xa2494d22a82b133eull, 0x68), leaf, none, "")
    {
        Mat4 m;
        for (int i = 0; i < 4; ++i)
            call.readVf(10 + i, &m.row[i]);
        const Vec4 a = apply(m, *call.quad(0)), b = apply(m, *call.quad(1)), c = apply(m, *call.quad(2));
        *call.quad(0) = a, *call.quad(1) = b, *call.quad(2) = c;
        Vec4 normal = cross(sub(b, a), sub(c, a)), stale;
        call.readVf(22, &stale);
        normal.w = stale.w;
        *call.quad(3) = normal;
        call.leaveVf(22, &normal);
    }

    // float DistVector(float *v): the length of v (x, y, z).
    // From DC 0x123560 DistVector__FPf.
    SHARED_ROUTINE(DistVector__FPf, SHARED_SIG(0x6dc7ac0c05e30956ull, 0x30), leaf, f0, "") { retThroughV0(call, length(*call.quad(0))); }

    // float DistVector(float *a, float *b): the distance from a to b.
    // From DC 0x123590 DistVector__FPfPf.
    SHARED_ROUTINE(DistVector__FPfPf, SHARED_SIG(0x120eca284e2ce383ull, 0x38), leaf, f0, "") { retThroughV0(call, distance(*call.quad(0), *call.quad(1))); }

    // vuabs__FPf (DC 0x13b450): the same code as DistVector__FPf (one shared routine binds both).


    // void VectorMax(float *out, float *a, float *b, float *c, float *d).
    // From DC 0x122ff0 VectorMax__FPfPfPfPfPf.
    SHARED_ROUTINE(VectorMax__FPfPfPfPfPf, SHARED_SIG(0xb427c3a8a94353c1ull, 0x28), leaf, none, "")
    {
        *call.quad(0) = max(max(max(*call.quad(1), *call.quad(2)), *call.quad(3)), *call.quad(4));
    }

    // void VectorMin(float *out, float *a, float *b, float *c, float *d).
    // From DC 0x123040 VectorMin__FPfPfPfPfPf.
    SHARED_ROUTINE(VectorMin__FPfPfPfPfPf, SHARED_SIG(0x917d0156f01e9a05ull, 0x28), leaf, none, "")
    {
        *call.quad(0) = min(min(min(*call.quad(1), *call.quad(2)), *call.quad(3)), *call.quad(4));
    }

    // void VectorMaxMin(float *max, float *min, float *a, float *b).
    // From DC 0x123070 VectorMaxMin__FPfPfPfPf.
    SHARED_ROUTINE(VectorMaxMin__FPfPfPfPf, SHARED_SIG(0x2f095497b0b31956ull, 0x20), leaf, none, "")
    {
        const Vec4 a = *call.quad(2), b = *call.quad(3);
        *call.quad(0) = max(a, b);
        *call.quad(1) = min(a, b);
    }

    // void VectorMaxMin(float *max, float *min, float *a, float *b, float *c).
    // From DC 0x123090 VectorMaxMin__FPfPfPfPfPf.
    SHARED_ROUTINE(VectorMaxMin__FPfPfPfPfPf, SHARED_SIG(0x1ff5ea476e18903bull, 0x2c), leaf, none, "")
    {
        const Vec4 a = *call.quad(2), b = *call.quad(3), c = *call.quad(4);
        *call.quad(0) = max(max(a, b), c);
        *call.quad(1) = min(min(a, b), c);
    }

    // void VectorMaxMin(float *max, float *min, float *a, float *b, float *c, float *d).
    // From DC 0x1230c0 VectorMaxMin__FPfPfPfPfPfPf.
    SHARED_ROUTINE(VectorMaxMin__FPfPfPfPfPfPf, SHARED_SIG(0x262d6ee936a6ff01ull, 0x38), leaf, none, "")
    {
        const Vec4 a = *call.quad(2), b = *call.quad(3), c = *call.quad(4), d = *call.quad(5);
        *call.quad(0) = max(max(max(a, b), c), d);
        *call.quad(1) = min(min(min(a, b), c), d);
    }

    // void sceVu0CameraMatrix(m, p, zd, yd): the view matrix of an eye at p looking along zd with yd up, through the
    // library's own steps (guest code each: UnitMatrix, OuterProduct, Normalize twice, OuterProduct, TransMatrix,
    // InversMatrix) on a matrix at the frame's bottom and two rows of it (+ 0x40, + 0x20). The library saves and moves
    // the registers 64 bits at a time (sd, daddu): s4 m, s3 p, s2 zd, s1 yd, s0 the row being built.
    // From DC 0x121bb8 sceVu0CameraMatrix.
    SHARED_ROUTINE(sceVu0CameraMatrix, SHARED_SIG(0x3866ee510911cc73ull, 0xb0), calls, none, "ccccccc")
    {
        auto &r = call.ctx->r;
        auto d = [&](int to, uint64_t v) { r[to].ud[0] = v; };
        auto sx = [](uint32_t v) { return static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(v))); };
        auto at64 = [&](uint32_t o) -> uint64_t & { return *Ptr<uint64_t>{call.ram, call.sp() + o}; };
        auto sp = [&] { return r[29].ud[0]; };
        switch (call.fromOffset())
        {
        case 0x34: goto unit;
        case 0x48: goto across;
        case 0x54: goto normal1;
        case 0x64: goto normal2;
        case 0x74: goto up;
        case 0x84: goto moved;
        case 0x90: goto done;
        default: break;
        }
        d(29, sx(call.sp() - 0xb0));
        at64(0x90) = r[20].ud[0], d(20, r[4].ud[0]);
        at64(0x80) = r[19].ud[0];
        at64(0x70) = r[18].ud[0], d(19, r[5].ud[0]);
        at64(0x60) = r[17].ud[0], d(18, r[6].ud[0]);
        d(17, r[7].ud[0]);
        at64(0x50) = r[16].ud[0];
        at64(0xa0) = r[31].ud[0];
        d(4, sp());
        if (call.callGuest(8, call.callee(0), call.at(0x34))) // sceVu0UnitMatrix(work)
            return;
    unit:
        d(16, sx(call.sp() + 0x40));
        d(5, r[17].ud[0]), d(4, r[16].ud[0]), d(6, r[18].ud[0]);
        if (call.callGuest(8, call.callee(1), call.at(0x48))) // sceVu0OuterProduct(work + 0x40, yd, zd)
            return;
    across:
        d(5, r[16].ud[0]), d(4, sp());
        if (call.callGuest(8, call.callee(2), call.at(0x54))) // sceVu0Normalize(work, work + 0x40)
            return;
    normal1:
        d(16, sx(call.sp() + 0x20));
        d(5, r[18].ud[0]), d(4, r[16].ud[0]);
        if (call.callGuest(8, call.callee(3), call.at(0x64))) // sceVu0Normalize(work + 0x20, zd)
            return;
    normal2:
        d(5, r[16].ud[0]), d(4, sx(call.sp() + 0x10)), d(6, sp());
        if (call.callGuest(8, call.callee(4), call.at(0x74))) // sceVu0OuterProduct(work + 0x10, work + 0x20, work)
            return;
    up:
        d(6, r[19].ud[0]), d(4, sp()), d(5, sp());
        if (call.callGuest(8, call.callee(5), call.at(0x84))) // sceVu0TransMatrix(work, work, p)
            return;
    moved:
        d(4, r[20].ud[0]), d(5, sp());
        if (call.callGuest(8, call.callee(6), call.at(0x90))) // sceVu0InversMatrix(m, work)
            return;
    done:
        d(31, at64(0xa0));
        d(20, at64(0x90)), d(19, at64(0x80)), d(18, at64(0x70)), d(17, at64(0x60)), d(16, at64(0x50));
        d(29, sx(call.sp() + 0xb0));
    }
    SHARED_RESUMES(sceVu0CameraMatrix, 0x34, 0x48, 0x54, 0x64, 0x74, 0x84, 0x90);

    // void sceVu0RotMatrixY(float out[4][4], float m[4][4], float angle): m turned about y. The angle goes to
    // _sceVu0ecossin as pi/2 - angle (pi/2 + angle when negative, a3 1), which leaves cos and sin in vf5's fields; the
    // rotation's rows are built in vf6-vf9 (vf4's z, w zeroed) and every row of m goes through them as ApplyMatrix
    // does. Registers as the original's: ra kept in a2 across the call, t0/vf6 the angle's bits, a3 the rows left, a0
    // and a1 past the end; the loop's head 0x121B10.
    // From DC 0x121a98 sceVu0RotMatrixY.
    SHARED_ROUTINE(sceVu0RotMatrixY, SHARED_SIG(0x73cbf003b30bf268ull, 0xa8), calls, none, "glc")
    {
        auto &r = call.ctx->r;
        auto &vf = call.ctx->vu0_vf;
        switch (call.fromOffset())
        {
        case 0x44: goto rotation;
        case 0x78: goto row;
        default: break;
        }
        {
            call.ctx->fu[0] = 0;
            const bool negative = ps2::less(call.farg(0), 0.0f);
            call.leaveCondition(negative);
            r[1].ud[0] = sx(call.ref(0));
            call.ctx->fu[0] = call.ref(0);
            const float quarter = ps2::value(call.ref(0));
            if (negative)
                call.leaveF(12, ps2::add(quarter, call.farg(0))), r[7].ud[0] = 1;
            else
                call.leaveF(12, ps2::sub(quarter, call.farg(0))), r[7].ud[0] = 0;
            r[8].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(call.ctx->fu[12])));
            std::memcpy(&vf[6], &r[8], 16);
            r[6].ud[0] = r[31].ud[0];
            if (call.callGuest(8, call.callee(2), call.at(0x44))) // _sceVu0ecossin
                return;
        }
    rotation:
        r[31].ud[0] = r[6].ud[0];
        vf[6] = vf[5], vf[7] = vf[5], vf[8] = vf[5], vf[9] = vf[5];
        vf[7].f[1] = vu::add(vf[5].f[1], 1.0f);
        vf[9].f[3] = vu::add(vf[5].f[3], 1.0f);
        vf[4].f[2] = vu::sub(vf[4].f[2], vf[4].f[2]);
        vf[4].f[3] = vu::sub(vf[4].f[3], vf[4].f[3]);
        vf[6].f[2] = vu::sub(vf[5].f[2], vf[4].f[0]);
        vf[6].f[0] = vu::add(vf[5].f[0], vf[4].f[1]);
        vf[8].f[0] = vu::add(vf[5].f[0], vf[4].f[0]);
        vf[8].f[2] = vu::add(vf[5].f[2], vf[4].f[1]);
        r[7].ud[0] = 4;
    row:
        {
            Mat4 m;
            for (int i = 0; i < 4; ++i)
                std::memcpy(&m.row[i], &vf[6 + i], 16);
            Vec4 p = *Ptr<Vec4>{call.ram, r[5].uw[0] & ~15u};
            call.leaveVf(4, &p);
            const Vec4 q = apply(m, p);
            call.leaveVf(5, &q);
            *Ptr<Vec4>{call.ram, r[4].uw[0] & ~15u} = q;
        }
        r[7].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(r[7].uw[0] - 1)));
        r[5].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(r[5].uw[0] + 16)));
        r[4].ud[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(r[4].uw[0] + 16)));
        if (r[7].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x78)))
                return;
            goto row;
        }
    }
    SHARED_RESUMES(sceVu0RotMatrixY, 0x44, 0x78);

    // mwInit(): it calls __initialize_cpp_rts.
    // From DC 0x122da0 mwInit.
    SHARED_ROUTINE(mwInit, SHARED_SIG(0x47ae56b6856111fdull, 0x40), calls, v0, "ggggc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0}};
        switch (call.fromOffset())
        {
        case 0x30: goto L_0030;
        default: break;
        }
        call.open(0x10, saves);
        r[2].ud[0] = sx(call.hi(0));
        r[4].ud[0] = sx(call.ref(0));
        r[2].ud[0] = sx(call.hi(1));
        r[5].ud[0] = sx(call.ref(1));
        r[2].ud[0] = sx(call.hi(2));
        r[6].ud[0] = sx(call.ref(2));
        r[2].ud[0] = sx(call.hi(3));
        r[7].ud[0] = sx(call.ref(3));
        if (call.callGuest(8, call.callee(4), call.at(0x30))) // __initialize_cpp_rts
            return;
    L_0030:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(mwInit, 0x30);

    // mwOverlayInit(): it calls FlushCache, memset, __initialize_cpp_rts.
    // From DC 0x122de0 mwOverlayInit.
    SHARED_ROUTINE(mwOverlayInit, SHARED_SIG(0x64091ac7fd66e2b9ull, 0x8c), calls, v0, "ccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x40}, {19, 0x30}, {18, 0x20}, {17, 0x10},
                                                                    {16, 0}};
        switch (call.fromOffset())
        {
        case 0x34: goto L_0034;
        case 0x54: goto L_0054;
        case 0x6c: goto L_006c;
        default: break;
        }
        call.open(0x50, saves);
        r[19] = r[5];
        r[16] = r[4];
        r[17] = r[4];
        r[18].ud[0] = sx(word(call, r[4].uw[0] + 0x14));
        r[4].ud[0] = 2;
        if (call.callGuest(8, call.callee(0), call.at(0x34))) // FlushCache
            return;
    L_0034:
        if (r[18].ud[0] == 0)
            goto L_0054;
        r[16].ud[0] = sx(r[16].uw[0] + r[19].uw[0]);
        r[4] = r[16];
        r[5] = {};
        r[6] = r[18];
        if (call.callGuest(8, call.callee(1), call.at(0x54))) // memset
            return;
    L_0054:
        r[4].ud[0] = sx(word(call, r[17].uw[0] + 0x18));
        r[5].ud[0] = sx(word(call, r[17].uw[0] + 0x1c));
        r[6] = {};
        r[7] = {};
        if (call.callGuest(8, call.callee(2), call.at(0x6c))) // __initialize_cpp_rts
            return;
    L_006c:
        goto out;
    out:
        call.close(0x50, saves);
    }
    SHARED_RESUMES(mwOverlayInit, 0x34, 0x54, 0x6c);

    // MWNotifyOverlayLoaded (DC 0x122e70): the same code as __unwinding_cleanup (one shared routine binds both).


    // mwBload(): it calls sceOpen, sceLseek, sceRead, sceClose.
    // From DC 0x122e80 mwBload.
    SHARED_ROUTINE(mwBload, SHARED_SIG(0x2b317dbef9bed588ull, 0xb4), calls, v0, "ccccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x30}, {18, 0x20}, {17, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x48: goto L_0048;
        case 0x60: goto L_0060;
        case 0x7c: goto L_007c;
        case 0x94: goto L_0094;
        default: break;
        }
        call.open(0x40, saves);
        r[18] = r[5];
        r[17] = {};
        r[5].ud[0] = 1;
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // sceOpen
            return;
    L_0028:
        r[16] = r[2];
        if (sd(r[16].ud[0]) < 0)
            goto L_0060;
        r[4] = r[16];
        r[5] = {};
        r[6].ud[0] = 2;
        if (call.callGuest(8, call.callee(1), call.at(0x48))) // sceLseek
            return;
    L_0048:
        r[17] = r[2];
        r[4] = r[16];
        r[5] = {};
        r[6] = {};
        if (call.callGuest(8, call.callee(2), call.at(0x60))) // sceLseek
            return;
    L_0060:
        if (sd(r[17].ud[0]) <= 0)
            goto L_0080;
        r[4] = r[16];
        r[5] = r[18];
        r[6] = r[17];
        if (call.callGuest(8, call.callee(3), call.at(0x7c))) // sceRead
            return;
    L_007c:
        r[17] = r[2];
    L_0080:
        if (sd(r[16].ud[0]) < 0)
            goto L_0094;
        r[4] = r[16];
        if (call.callGuest(8, call.callee(4), call.at(0x94))) // sceClose
            return;
    L_0094:
        r[2] = r[17];
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(mwBload, 0x28, 0x48, 0x60, 0x7c, 0x94);

    // mwLoadOverlay(): it calls mwBload, MWNotifyOverlayLoaded, mwOverlayInit.
    // From DC 0x122f40 mwLoadOverlay.
    SHARED_ROUTINE(mwLoadOverlay, SHARED_SIG(0xcf412e40e0088f98ull, 0x70), calls, v0, "ccc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x30}, {18, 0x20}, {17, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x24: goto L_0024;
        case 0x3c: goto L_003c;
        case 0x4c: goto L_004c;
        default: break;
        }
        call.open(0x40, saves);
        r[18] = r[5];
        r[17] = {};
        if (call.callGuest(8, call.callee(0), call.at(0x24))) // mwBload
            return;
    L_0024:
        r[16] = r[2];
        if (sd(r[16].ud[0]) <= 0)
            goto L_0050;
        r[4] = r[18];
        if (call.callGuest(8, call.callee(1), call.at(0x3c))) // MWNotifyOverlayLoaded
            return;
    L_003c:
        r[4] = r[18];
        r[5] = r[16];
        if (call.callGuest(8, call.callee(2), call.at(0x4c))) // mwOverlayInit
            return;
    L_004c:
        r[17].ud[0] = 1;
    L_0050:
        r[2] = r[17];
        goto out;
    out:
        call.close(0x40, saves);
    }
    SHARED_RESUMES(mwLoadOverlay, 0x24, 0x3c, 0x4c);

    // VectorMax(float *, float *, float *): a leaf (no calls).
    // From DC 0x122fb0 VectorMax__FPfPfPf.
    SHARED_ROUTINE(VectorMax__FPfPfPf, SHARED_SIG(0xd1d440d6dec829f3ull, 0x18), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[15]);
        lq(call.ram, r[6].uw[0], &vf[16]);
        bozo::vu0::max(vf[18], vf[15], vf[16], 15);
        sq(call.ram, r[4].uw[0], &vf[18]);
        return;
    }

    // VectorMax(float *, float *, float *, float *): a leaf (no calls).
    // From DC 0x122fd0 VectorMax__FPfPfPfPf.
    SHARED_ROUTINE(VectorMax__FPfPfPfPf, SHARED_SIG(0x57f2cde72e0ded44ull, 0x20), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[15]);
        lq(call.ram, r[6].uw[0], &vf[16]);
        lq(call.ram, r[7].uw[0], &vf[17]);
        bozo::vu0::max(vf[18], vf[15], vf[16], 15);
        bozo::vu0::max(vf[19], vf[18], vf[17], 15);
        sq(call.ram, r[4].uw[0], &vf[19]);
        return;
    }

    // VectorMin(float *, float *, float *): a leaf (no calls).
    // From DC 0x123020 VectorMin__FPfPfPf.
    SHARED_ROUTINE(VectorMin__FPfPfPf, SHARED_SIG(0xfeb48848464cd1afull, 0x18), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[15]);
        lq(call.ram, r[6].uw[0], &vf[16]);
        bozo::vu0::mini(vf[18], vf[15], vf[16], 15);
        sq(call.ram, r[4].uw[0], &vf[18]);
        return;
    }

    // PlaneNormal(float *, float *, float *, float *): a leaf (no calls).
    // From DC 0x123100 PlaneNormal__FPfPfPfPf.
    SHARED_ROUTINE(PlaneNormal__FPfPfPfPf, SHARED_SIG(0x05fdee57c8e97658ull, 0x28), leaf, v0, "")
    {
        auto &vf = call.ctx->vu0_vf;
        auto &acc = call.ctx->vu0_acc;
        auto &r = call.ctx->r;
        lq(call.ram, r[5].uw[0], &vf[15]);
        lq(call.ram, r[6].uw[0], &vf[16]);
        lq(call.ram, r[7].uw[0], &vf[17]);
        bozo::vu0::sub(call.ctx, vf[10], vf[16], vf[15], 15);
        bozo::vu0::sub(call.ctx, vf[11], vf[17], vf[15], 15);
        bozo::vu0::opmula(call.ctx, acc, vf[10], vf[11]);
        bozo::vu0::opmsub(call.ctx, vf[12], acc, vf[11], vf[10]);
        sq(call.ram, r[4].uw[0], &vf[12]);
        return;
    }

    // DistPlanePoint(float *, float *, float *): it calls sceVu0SubVector, sceVu0InnerProduct.
    // From DC 0x123130 DistPlanePoint__FPfPfPf.
    SHARED_ROUTINE(DistPlanePoint__FPfPfPf, SHARED_SIG(0xa3c5b376e3632878ull, 0x4c), calls, v0, "cc")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x10}, {16, 0}};
        switch (call.fromOffset())
        {
        case 0x28: goto L_0028;
        case 0x38: goto L_0038;
        default: break;
        }
        call.open(0x30, saves);
        r[16] = r[4];
        r[2] = r[5];
        r[4].ud[0] = sx(call.sp() + 0x20);
        r[5] = r[6];
        r[6] = r[2];
        if (call.callGuest(8, call.callee(0), call.at(0x28))) // sceVu0SubVector
            return;
    L_0028:
        r[4] = r[16];
        r[5].ud[0] = sx(call.sp() + 0x20);
        if (call.callGuest(8, call.callee(1), call.at(0x38))) // sceVu0InnerProduct
            return;
    L_0038:
        goto out;
    out:
        call.close(0x30, saves);
    }
    SHARED_RESUMES(DistPlanePoint__FPfPfPf, 0x28, 0x38);

    // VectorInterpolate(float *, float *, float *, float, int): it calls sceVu0SubVector.
    // From DC 0x123840 VectorInterpolate__FPfPfPffi.
    SHARED_ROUTINE(VectorInterpolate__FPfPfPffi, SHARED_SIG(0x6ae76ed867c43e6dull, 0x18c), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0x50}, {19, 0x40}, {18, 0x30}, {17, 0x20},
                                                                    {16, 0x10}};
        switch (call.fromOffset())
        {
        case 0x44: goto L_0044;
        case 0x6c: goto L_006c;
        case 0x134: goto L_0134;
        default: break;
        }
        call.open(0x70, saves);
        word(call, call.sp()) = f[20];
        r[18] = r[4];
        r[17] = r[5];
        r[16] = r[6];
        f[20] = f[12];
        r[19] = r[7];
        r[4].ud[0] = sx(call.sp() + 0x60);
        r[5] = r[16];
        r[6] = r[17];
        if (call.callGuest(8, call.callee(0), call.at(0x44))) // sceVu0SubVector
            return;
    L_0044:
        r[3].ud[0] = 1;
        if (r[19].ud[0] == r[3].ud[0])
            goto L_0128;
        if (r[19].ud[0] == 0)
            goto L_0060;
        goto L_0168;
    L_0060:
        r[4] = {};
        goto L_0114;
    L_006c:
        r[5].ud[0] = sx(r[4].uw[0] << 2);
        r[3].ud[0] = sx(r[5].uw[0] + call.sp());
        f[2] = word(call, r[3].uw[0] + 0x60);
        f[1] = f[2];
        f[0] = 0;
        {
            const bool c = bozo::ps2f::lt(f[2], f[0]);
            call.leaveCondition(c);
            if (!c)
                goto L_00a0;
        }
        f[1] = f[2] ^ 0x80000000;
        goto L_00a0;
    L_00a0:
        {
            const bool c = bozo::ps2f::lt(f[1], f[20]);
            call.leaveCondition(c);
            if (!c)
                goto L_00c8;
        }
        r[3].ud[0] = sx(r[16].uw[0] + r[5].uw[0]);
        f[0] = word(call, r[3].uw[0]);
        r[3].ud[0] = sx(r[18].uw[0] + r[5].uw[0]);
        word(call, r[3].uw[0]) = f[0];
        goto L_0110;
    L_00c8:
        f[0] = 0;
        {
            const bool c = bozo::ps2f::lt(f[2], f[0]);
            call.leaveCondition(c);
            if (!c)
                goto L_00fc;
        }
        r[3].ud[0] = sx(r[17].uw[0] + r[5].uw[0]);
        f[0] = word(call, r[3].uw[0]);
        f[0] = bozo::fsub(call.ctx, f[0], f[20]);
        r[3].ud[0] = sx(r[18].uw[0] + r[5].uw[0]);
        word(call, r[3].uw[0]) = f[0];
        goto L_0110;
    L_00fc:
        r[3].ud[0] = sx(r[17].uw[0] + r[5].uw[0]);
        f[0] = word(call, r[3].uw[0]);
        f[0] = bozo::fadd(call.ctx, f[20], f[0]);
        r[3].ud[0] = sx(r[18].uw[0] + r[5].uw[0]);
        word(call, r[3].uw[0]) = f[0];
    L_0110:
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
    L_0114:
        r[3].ud[0] = sd(r[4].ud[0]) < 3 ? 1 : 0;
        if (r[3].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x6c)))
                return;
            goto L_006c;
        }
        goto L_0168;
    L_0128:
        r[4] = {};
        goto L_015c;
    L_0134:
        r[5].ud[0] = sx(r[4].uw[0] << 2);
        r[3].ud[0] = sx(r[17].uw[0] + r[5].uw[0]);
        f[1] = word(call, r[3].uw[0]);
        r[3].ud[0] = sx(r[5].uw[0] + call.sp());
        f[0] = word(call, r[3].uw[0] + 0x60);
        f[0] = bozo::fdiv(call.ctx, f[0], f[20]);
        f[0] = bozo::fadd(call.ctx, f[1], f[0]);
        r[3].ud[0] = sx(r[18].uw[0] + r[5].uw[0]);
        word(call, r[3].uw[0]) = f[0];
        r[4].ud[0] = sx(r[4].uw[0] + 0x1);
    L_015c:
        r[3].ud[0] = sd(r[4].ud[0]) < 3 ? 1 : 0;
        if (r[3].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0x134)))
                return;
            goto L_0134;
        }
    L_0168:
        f[20] = word(call, call.sp());
        goto out;
    out:
        call.close(0x70, saves);
    }
    SHARED_RESUMES(VectorInterpolate__FPfPfPffi, 0x44, 0x6c, 0x134);

    // AngleInterpolate(float, float, float, int): a leaf (no calls).
    // From DC 0x1239d0 AngleInterpolate__Ffffi.
    SHARED_ROUTINE(AngleInterpolate__Ffffi, SHARED_SIG(0xb5cc13068c89859dull, 0x160), leaf, v0, "pppppppp")
    {
        auto &r = call.ctx->r;
        auto &f = call.ctx->fu;
        f[1] = bozo::fsub(call.ctx, f[13], f[12]);
        f[0] = word(call, call.ref(0));
        {
            const bool c = bozo::ps2f::le(f[1], f[0]);
            call.leaveCondition(c);
            if (c)
                goto L_0020;
        }
        f[0] = word(call, call.ref(1));
        f[1] = bozo::fsub(call.ctx, f[1], f[0]);
    L_0020:
        f[0] = word(call, call.ref(2));
        {
            const bool c = bozo::ps2f::le(f[1], f[0]);
            call.leaveCondition(c);
            if (!c)
                goto L_003c;
        }
        f[0] = word(call, call.ref(3));
        f[1] = bozo::fadd(call.ctx, f[1], f[0]);
    L_003c:
        f[2] = 0;
        if (r[4].ud[0] != 0)
            goto L_0084;
        {
            const bool c = bozo::ps2f::lt(f[1], f[2]);
            call.leaveCondition(c);
            if (!c)
                goto L_0064;
        }
        f[0] = f[1] ^ 0x80000000;
        goto L_0068;
    L_0064:
        f[0] = f[1];
    L_0068:
        {
            const bool c = bozo::ps2f::lt(f[0], f[14]);
            call.leaveCondition(c);
            if (!c)
                goto L_0084;
        }
        f[0] = f[13];
        goto L_0158;
    L_0084:
        r[2].ud[0] = 1;
        if (r[4].ud[0] == r[2].ud[0])
            goto L_0118;
        if (r[4].ud[0] == 0)
            goto L_00a0;
        goto L_011c;
    L_00a0:
        f[0] = 0;
        {
            const bool c = bozo::ps2f::lt(f[1], f[0]);
            call.leaveCondition(c);
            if (!c)
                goto L_00d8;
        }
        {
            const bool c = bozo::ps2f::lt(f[14], f[1]);
            call.leaveCondition(c);
            if (!c)
                goto L_00d4;
        }
        f[0] = f[13];
        goto L_0158;
    L_00d4:
        f[2] = bozo::fsub(call.ctx, f[2], f[14]);
    L_00d8:
        f[0] = 0;
        {
            const bool c = bozo::ps2f::lt(f[1], f[0]);
            call.leaveCondition(c);
            if (c)
                goto L_011c;
        }
        {
            const bool c = bozo::ps2f::le(f[14], f[1]);
            call.leaveCondition(c);
            if (c)
                goto L_010c;
        }
        f[0] = f[13];
        goto L_0158;
    L_010c:
        f[2] = bozo::fadd(call.ctx, f[2], f[14]);
        goto L_011c;
    L_0118:
        f[2] = bozo::fdiv(call.ctx, f[1], f[14]);
    L_011c:
        f[0] = bozo::fadd(call.ctx, f[12], f[2]);
        f[1] = word(call, call.ref(4));
        {
            const bool c = bozo::ps2f::le(f[0], f[1]);
            call.leaveCondition(c);
            if (c)
                goto L_013c;
        }
        f[1] = word(call, call.ref(5));
        f[0] = bozo::fsub(call.ctx, f[0], f[1]);
    L_013c:
        f[1] = word(call, call.ref(6));
        {
            const bool c = bozo::ps2f::le(f[0], f[1]);
            call.leaveCondition(c);
            if (!c)
                goto L_0158;
        }
        f[1] = word(call, call.ref(7));
        f[0] = bozo::fadd(call.ctx, f[0], f[1]);
    L_0158:
        return;
    }

    // CCharacter::StopCloth(int): a leaf (no calls).
    // From DC 0x13b390 StopCloth__10CCharacterFi.
    SHARED_ROUTINE(StopCloth__10CCharacterFi, SHARED_SIG(0x41a06b2f47a299faull, 0x44), leaf, v0, "")
    {
        auto &r = call.ctx->r;
        switch (call.fromOffset())
        {
        case 0xc: goto L_000c;
        default: break;
        }
        r[6] = {};
        goto L_0030;
    L_000c:
        r[5].ud[0] = sx(r[6].uw[0] << 2);
        r[3].ud[0] = sx(word(call, r[4].uw[0] + 0xc74));
        r[3].ud[0] = sx(r[3].uw[0] + r[5].uw[0]);
        r[5].ud[0] = sx(word(call, r[3].uw[0]));
        if (r[5].ud[0] == 0)
            goto L_002c;
        r[3].ud[0] = 1;
        word(call, r[5].uw[0] + 0x38) = r[3].uw[0];
    L_002c:
        r[6].ud[0] = sx(r[6].uw[0] + 0x1);
    L_0030:
        r[3].ud[0] = sd(r[6].ud[0]) < 4 ? 1 : 0;
        if (r[3].ud[0] != 0)
        {
            if (call.checkpoint(32, call.at(0xc)))
                return;
            goto L_000c;
        }
        return;
    }
    SHARED_RESUMES(StopCloth__10CCharacterFi, 0xc);

    // CWind::SetDir(float *): it calls sceVu0Normalize.
    // From DC 0x13b480 SetDir__5CWindFPf.
    SHARED_ROUTINE(SetDir__5CWindFPf, SHARED_SIG(0x86782016936cc089ull, 0x24), calls, v0, "c")
    {
        auto &r = call.ctx->r;
        static constexpr std::initializer_list<Call::Save> saves = {{31, 0}};
        switch (call.fromOffset())
        {
        case 0x14: goto L_0014;
        default: break;
        }
        call.open(0x10, saves);
        r[4].ud[0] = sx(r[4].uw[0] + 0x10);
        if (call.callGuest(8, call.callee(0), call.at(0x14))) // sceVu0Normalize
            return;
    L_0014:
        goto out;
    out:
        call.close(0x10, saves);
    }
    SHARED_RESUMES(SetDir__5CWindFPf, 0x14);

    // PickUpNearPoly__6CFrameFP6CCPolyRC7CBoxVu0 (DC 0x12a390): not shared (DC's own CFrame code, not libvu0: it calls itself through DC's Call::recursedReturn and recursionReturned, which the shared Call does not have; it matches no other game).

}
