/*
 * vu0_round: how the EE's FPU and the VU0 (macro mode) round add, sub and mul.
 * Each case runs on both units; the results are printed on screen as hex words.
 * Compare them with expected.md (written by cases.py): which column each unit matches.
 */
#include <kernel.h>
#include <debug.h>
#include <stdio.h>
#include <string.h>

enum { OP_ADD, OP_SUB, OP_MUL };
typedef struct { int op; u32 a, b; } Case;
static const Case cases[] = {
#include "cases.h"
};

static u32 fpu(int op, u32 a, u32 b)
{
    u32 r;
    switch (op) {
    case OP_ADD: __asm__ volatile("mtc1 %1, $f0\n mtc1 %2, $f1\n add.s $f2, $f0, $f1\n mfc1 %0, $f2" : "=r"(r) : "r"(a), "r"(b) : "$f0", "$f1", "$f2"); break;
    case OP_SUB: __asm__ volatile("mtc1 %1, $f0\n mtc1 %2, $f1\n sub.s $f2, $f0, $f1\n mfc1 %0, $f2" : "=r"(r) : "r"(a), "r"(b) : "$f0", "$f1", "$f2"); break;
    default:     __asm__ volatile("mtc1 %1, $f0\n mtc1 %2, $f1\n mul.s $f2, $f0, $f1\n mfc1 %0, $f2" : "=r"(r) : "r"(a), "r"(b) : "$f0", "$f1", "$f2"); break;
    }
    return r;
}

/* The four lanes get the same operands; *same is cleared if the lanes disagree. */
static u32 vu0(int op, u32 a, u32 b, int *same)
{
    u32 va[4] __attribute__((aligned(16))) = { a, a, a, a };
    u32 vb[4] __attribute__((aligned(16))) = { b, b, b, b };
    u32 vr[4] __attribute__((aligned(16)));
    switch (op) {
    case OP_ADD: __asm__ volatile("lqc2 $vf1, 0(%0)\n lqc2 $vf2, 0(%1)\n vadd.xyzw $vf3, $vf1, $vf2\n sqc2 $vf3, 0(%2)" :: "r"(va), "r"(vb), "r"(vr) : "memory"); break;
    case OP_SUB: __asm__ volatile("lqc2 $vf1, 0(%0)\n lqc2 $vf2, 0(%1)\n vsub.xyzw $vf3, $vf1, $vf2\n sqc2 $vf3, 0(%2)" :: "r"(va), "r"(vb), "r"(vr) : "memory"); break;
    default:     __asm__ volatile("lqc2 $vf1, 0(%0)\n lqc2 $vf2, 0(%1)\n vmul.xyzw $vf3, $vf1, $vf2\n sqc2 $vf3, 0(%2)" :: "r"(va), "r"(vb), "r"(vr) : "memory"); break;
    }
    *same = vr[0] == vr[1] && vr[0] == vr[2] && vr[0] == vr[3];
    return vr[0];
}

static void out(const char *s)
{
    scr_printf("%s", s);
    printf("%s", s);
}

int main(void)
{
    static const char *name[] = { "add", "sub", "mul" };
    char line[96];
    unsigned n;
    init_scr();
    out("vu0_round 1\n\n #  op   a        b         FPU       VU0\n");
    for (n = 0; n < sizeof cases / sizeof cases[0]; n++) {
        const Case *c = &cases[n];
        int same;
        u32 f = fpu(c->op, c->a, c->b), v = vu0(c->op, c->a, c->b, &same);
        snprintf(line, sizeof line, "%2u  %s  %08x %08x  %08x  %08x%s\n", n + 1, name[c->op], (unsigned)c->a,
                 (unsigned)c->b, (unsigned)f, (unsigned)v, same ? "" : " (lanes differ)");
        out(line);
    }
    out("\ndone\n");
    SleepThread();
    return 0;
}
