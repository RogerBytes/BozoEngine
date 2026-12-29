// SPDX-License-Identifier: MIT
// The bench IOP processor: a loop with a branch delay slot, a store, and a load delay slot (the old value read by the
// instruction right after the load, the new one by the next).
#include "iop_bus.h"
#include "iop_cpu.h"
#include <cstdio>
using namespace bozo::bench_iop;
static uint32_t I(uint32_t op,uint32_t rs,uint32_t rt,uint32_t imm){return (op<<26)|(rs<<21)|(rt<<16)|(imm&0xFFFF);}
static uint32_t R(uint32_t rs,uint32_t rt,uint32_t rd,uint32_t sa,uint32_t fn){return (rs<<21)|(rt<<16)|(rd<<11)|(sa<<6)|fn;}
int main(){
 MemoryBus bus; bus.log=nullptr;
 uint32_t prog[]={
  I(9,0,1,5),          // addiu r1,r0,5
  I(9,0,2,0),          // addiu r2,r0,0
  R(2,1,2,0,0x21),     // loop: addu r2,r2,r1
  I(9,1,1,0xFFFF),     // addiu r1,r1,-1
  I(5,1,0,(uint32_t)-3),// bne r1,r0,loop (offset -3 from delay slot)
  0,                   // nop
  I(0x2B,0,2,0),       // sw r2,0(r0) -> 15
  I(9,0,3,7),          // addiu r3,r0,7
  I(0x23,0,3,0),       // lw r3,0(r0)   (15 arrives after next)
  R(3,0,4,0,0x21),     // addu r4,r3,r0  -> old 7
  R(3,0,5,0,0x21),     // addu r5,r3,r0  -> 15
  0x0000000Du};        // break
 for(unsigned i=0;i<sizeof(prog)/4;i++) for(int b=0;b<4;b++) bus.rom[i*4+b]=(prog[i]>>(8*b))&0xFF;
 Cpu c(bus);
 for(int i=0;i<60 && c.pc!=0xBFC00180u;i++) c.step();
 uint32_t m=bus.ram[0]|bus.ram[1]<<8;
 printf("ram0=%u r4=%u r5=%u pc=%08x cause=%08x\n",m,c.gpr[4],c.gpr[5],c.pc,c.cop0[13]);
}
