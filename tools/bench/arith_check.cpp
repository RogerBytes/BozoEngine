// arith_check (22/12): the port's own arithmetic (the engine's runtime: the functions the recompiled code calls for
// each FPU and VU0 instruction, as recompiler/src/emitter.cpp emits them) run on the operands PCSX2's instruction
// trace logged, its result set beside PCSX2's. Built in the VM against the engine the port is built from
// (arith_check.py), so a difference is the port's code, not a model of it.
// Input, one case a line (hex): F pc op a b acc want | V pc op dest s0..s3 t0..t3 acc0..acc3 want0..want3 | Q pc op a b want
// Output: a line per field apart, then "checked N apart M".
#include "bozo/recomp.h"
#include "bozo/ops_vu0.h"

#include <cstdio>
#include <cstring>
#include <string>

int main()
{
    R5900Context ctx{};
    char line[1024];
    long checked = 0, apart = 0;
    while (std::fgets(line, sizeof line, stdin))
    {
        char kind = 0, op[16] = {};
        unsigned pc = 0;
        if (std::sscanf(line, " %c %x %15s", &kind, &pc, op) != 3)
            continue;
        const char *rest = line;
        for (int k = 0; k < 3; ++k) // past the three fields read
        {
            while (*rest == ' ')
                ++rest;
            while (*rest && *rest != ' ')
                ++rest;
        }
        const std::string o(op);
        if (kind == 'F' || kind == 'Q')
        {
            unsigned a = 0, b = 0, acc = 0, want = 0;
            if (kind == 'F' ? std::sscanf(rest, "%x %x %x %x", &a, &b, &acc, &want) != 4
                            : std::sscanf(rest, "%x %x %x", &a, &b, &want) != 3)
                continue;
            uint32_t got = 0;
            if (kind == 'F')
            {
                if (o == "add") got = bozo::fadd(&ctx, a, b);
                else if (o == "sub") got = bozo::fsub(&ctx, a, b);
                else if (o == "mul") got = bozo::fmul(&ctx, a, b);
                else if (o == "div") got = bozo::fdiv(&ctx, a, b);
                else if (o == "sqrt") got = bozo::fsqrt(&ctx, b);
                else if (o == "rsqrt") got = bozo::frsqrt(&ctx, a, b);
                else if (o == "madd") got = bozo::fmadd(&ctx, acc, a, b);
                else if (o == "msub") got = bozo::fmsub(&ctx, acc, a, b);
                else if (o == "cvtsw") got = bozo::ps2f::fromInt(a);
                else if (o == "cvtws") got = bozo::ps2f::toInt(a);
                else continue;
            }
            else
            {
                if (o == "div") got = bozo::vu0::div(&ctx, a, b);
                else if (o == "sqrt") got = bozo::vu0::sqrt(&ctx, b);
                else if (o == "rsqrt") got = bozo::vu0::rsqrt(&ctx, a, b);
                else continue;
            }
            ++checked;
            if (got != want)
            {
                ++apart;
                std::printf("APART %c %08x %s %08x %08x %08x port %08x pcsx2 %08x\n", kind, pc, op, a, b, acc, got, want);
            }
            continue;
        }
        if (kind != 'V')
            continue;
        unsigned dest = 0, v[16] = {};
        if (std::sscanf(rest, "%x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x", &dest, &v[0], &v[1], &v[2], &v[3],
                        &v[4], &v[5], &v[6], &v[7], &v[8], &v[9], &v[10], &v[11], &v[12], &v[13], &v[14], &v[15]) != 17)
            continue;
        Vu0Vector s{}, t{}, acc{}, d{};
        for (int c = 0; c < 4; ++c)
        {
            s.u[c] = v[c];
            t.u[c] = v[4 + c];
            acc.u[c] = v[8 + c];
            d.u[c] = v[12 + c] ^ 0x5A5A5A5Au; // not the answer before the operation writes it
        }
        if (o == "add") bozo::vu0::add(&ctx, d, s, t, dest);
        else if (o == "sub") bozo::vu0::sub(&ctx, d, s, t, dest);
        else if (o == "mul") bozo::vu0::mul(&ctx, d, s, t, dest);
        else if (o == "madd") bozo::vu0::madd(&ctx, d, acc, s, t, dest);
        else if (o == "msub") bozo::vu0::msub(&ctx, d, acc, s, t, dest);
        else if (o == "opmula") { d = acc; bozo::vu0::opmula(&ctx, d, s, t); dest = 0xE; }
        else if (o == "opmsub") { bozo::vu0::opmsub(&ctx, d, acc, s, t); dest = 0xE; }
        else continue;
        for (int c = 0; c < 4; ++c)
        {
            if (!((dest >> (3 - c)) & 1u))
                continue;
            ++checked;
            if (d.u[c] != v[12 + c])
            {
                ++apart;
                std::printf("APART V %08x %s field %c s %08x t %08x acc %08x port %08x pcsx2 %08x\n", pc, op, "xyzw"[c],
                            s.u[c], t.u[c], acc.u[c], d.u[c], v[12 + c]);
            }
        }
    }
    std::printf("checked %ld apart %ld\n", checked, apart);
    return 0;
}
