// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite_jump.h: the jump that takes Unity out of a failed test or an ignored test, with no C library
// (suite.c). Clang has no __builtin_setjmp on AArch64. Thus the support code saves and restores the registers that
// the convention of the calls keeps. That is AAPCS64 5.1.1 and 5.1.2 on AArch64, the System V ABI on x86-64, and the ABI
// of ELF on PowerPC of 64 bits.
//
// harness_unity.py gives this header to every file of a suite through -include. It defines UNITY_TEST_PROTECT and
// UNITY_TEST_ABORT on these two calls
#ifndef SUITE_JUMP_H
#define SUITE_JUMP_H

// the registers of the frame that a test runs in: 22 words hold AArch64's 13 and its 8 of floating point, and x86-64's 8
#if defined(__powerpc64__)
// PowerPC has 40 words, and 12 vectors of two words
#define CLI_UNITY_FRAME_WORDS 64
#else
#define CLI_UNITY_FRAME_WORDS 22
#endif

// a suite of CUDA and its runner compile as C++, and the names of these calls are those of C
#ifdef __cplusplus
extern "C"
{
#endif

// one character of Unity's report onto the output line of the platform
void cli_unity_output_char(int character);

// the frame of the test that runs, of CLI_UNITY_FRAME_WORDS words
unsigned long long *cli_unity_jump_frame(void);

// The registers saved into `frame`: 0. A jump to `frame` comes back here a second time, with the value of the jump
__attribute__((returns_twice)) int cli_unity_setjmp(unsigned long long *frame);

// the registers of `frame` restored, and the call of cli_unity_setjmp that saved them answers `value`, 1 where it is 0
__attribute__((noreturn)) void cli_unity_longjmp(unsigned long long *frame, int value);

#ifdef __cplusplus
}
#endif

#endif
