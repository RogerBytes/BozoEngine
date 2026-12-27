// The host frame of the translated functions, and the registers the pieces agree on (stencils.cpp).
//
//   push rbx, rbp, r12, r13 (Windows: rsi, rdi too); sub rsp; lea rbp; rdram in r12, ctx in rbx, rt in r13
//
// A piece is compiled as a function of its own, entered with rsp 8 below a multiple of 16: the frame leaves rsp so, and
// on Windows with the 32 bytes above the (absent) return address that a callee may write to. The locals follow, from
// rbp - 8. A stop unwinds or jumps over these frames, out of a piece: pieces use no register the caller expects back but
// those saved here (rsi and rdi are for that, on Windows).
#pragma once

#include <cstdint>

namespace bozo::fastcode
{
#ifdef _WIN32
    constexpr bool kWindows = true;
    constexpr uint8_t kPrologue[] = {0x53, 0x55, 0x41, 0x54, 0x41, 0x55, 0x56, 0x57,       // push rbx, rbp, r12, r13, rsi, rdi
                                     0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x6C, 0x24, 0x30, // sub rsp,40h; lea rbp,[rsp+30h]
                                     0x49, 0x89, 0xCC, 0x48, 0x89, 0xD3, 0x4D, 0x89, 0xC5}; // mov r12,rcx; mov rbx,rdx; mov r13,r8
    constexpr uint8_t kEpilogue[] = {0x48, 0x83, 0xC4, 0x40, 0x5F, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x5D, 0x5B, 0xC3};
#else
    constexpr bool kWindows = false;
    constexpr uint8_t kPrologue[] = {0x53, 0x55, 0x41, 0x54, 0x41, 0x55, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x6C, 0x24, 0x10, // push x4; sub rsp,20h; lea rbp,[rsp+10h]
                                     0x49, 0x89, 0xFC, 0x48, 0x89, 0xF3, 0x49, 0x89, 0xD5};                                     // mov r12,rdi; mov rbx,rsi; mov r13,rdx
    constexpr uint8_t kEpilogue[] = {0x48, 0x83, 0xC4, 0x20, 0x41, 0x5D, 0x41, 0x5C, 0x5D, 0x5B, 0xC3};
#endif
    // Windows: UNWIND_INFO, frame register rbp = rsp + 30h.
    constexpr uint8_t kUnwindCodes[] = {0x01, 17, 8, 0x35, 17, 0x03, 12, 0x72, 8, 0x70, 7, 0x60, 6, 0xD0, 4, 0xC0, 2, 0x50, 1, 0x30};
    // Linux: the CIE of .eh_frame, true from the end of the prologue on (no exception passes earlier): the caller's
    // frame is rbp + 56, its registers just below it.
    constexpr uint8_t kFrameDescription[] = {28, 0, 0, 0, 0, 0, 0, 0, 1, 'z', 'R', 0, 1, 0x78, 16, 1, 0x1B, // PC-relative
                                             0x0C, 6, 56,                                                 // CFA rbp + 56
                                             0x90, 1, 0x83, 2, 0x86, 3, 0x8C, 4, 0x8D, 5, 0, 0};          // ra, rbx, rbp, r12, r13
}
