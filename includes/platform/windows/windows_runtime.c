// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_runtime.c: what a program of Windows takes from the compiler, with no C runtime. It holds the entry of the
// image, the thread storage of the image, and the probe of a large frame. MMgr's string shim gives the calls of memory
// that a compiler emits (config/mmgr_string_shim.c).
//
// A program links this file and that one with -nostdlib and -NODEFAULTLIB. A library of the system can name a C runtime
// as one that it needs, and the second word keeps that out. A program with the C runtime, as a sanitized one, links
// neither file.
//
// Both files compile with no link-time optimization (-fno-lto). The code generator names __chkstk, memcpy and the rest after
// the optimizer chose what to keep. An optimizer that saw no call of them drops them
#if defined(_WIN32)

#include "embed_types.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// the entry that the platform gives each program (platform_process.c), which reads the command line itself
int main(int argc, char **argv);

// ---- the names that the compiler reads ----

// a word that the compiler names in each object with a float, which the C runtime has for its loader of formats
extern const int _fltused;
__attribute__((used)) const int _fltused = 1;

// The index of the thread storage of this image, which the loader of the system writes, and which the compiler reads for
// each _Thread_local. The template lies between the two marks: the linker sorts the sections of one name by what follows
// the dollar sign
extern ULONG _tls_index;
__attribute__((used)) ULONG _tls_index = 0u;
__attribute__((used, section(".tls"))) static char s_storage_first = 0;
__attribute__((used, section(".tls$ZZZ"))) static char s_storage_last = 0;

// The calls that the loader makes as a thread starts and ends: none, thus the list is its terminator alone
__attribute__((used, section(".CRT$XLZ"))) static const PIMAGE_TLS_CALLBACK s_storage_calls = EMBED_NULL;

// The directory of the thread storage, which the linker finds by this name and puts in the header of the image. Explicit
// casts give each address as the number that the directory holds
extern const IMAGE_TLS_DIRECTORY64 _tls_used;
__attribute__((used, section(".rdata$T"))) const IMAGE_TLS_DIRECTORY64 _tls_used = {
    .StartAddressOfRawData = (ULONGLONG)&s_storage_first,
    .EndAddressOfRawData = (ULONGLONG)&s_storage_last,
    .AddressOfIndex = (ULONGLONG)&_tls_index,
    .AddressOfCallBacks = (ULONGLONG)&s_storage_calls,
};

// The probe of a frame past one page, which the compiler calls before it moves the stack. Windows gives a stack its pages
// one at a time, each as a read touches the guard page below it. The probe thus reads each page of the frame in order. It
// changes no register but those that its convention leaves to it
#if defined(__x86_64__)
// The probe keeps rax, which holds the bytes of the frame. The first line says that the assembly is in the form of AT&T,
// since clang-cl reads the form of Intel
__asm__(".att_syntax prefix\n"
        ".text\n"
        ".globl __chkstk\n"
        "__chkstk:\n"
        "    movq %rax, %r10\n"
        "    leaq 8(%rsp), %r11\n"
        "1:  cmpq $4096, %r10\n"
        "    jbe 2f\n"
        "    subq $4096, %r11\n"
        "    testb $0, (%r11)\n"
        "    subq $4096, %r10\n"
        "    jmp 1b\n"
        "2:  subq %r10, %r11\n"
        "    testb $0, (%r11)\n"
        "    retq\n");
#elif defined(__aarch64__)
// x15 holds the bytes of the frame over 16, and stays as it is
__asm__(".text\n"
        ".globl __chkstk\n"
        "__chkstk:\n"
        "    lsl x16, x15, #4\n"
        "    mov x17, sp\n"
        "1:  cmp x16, #4096\n"
        "    b.ls 2f\n"
        "    sub x17, x17, #4096\n"
        "    ldr xzr, [x17]\n"
        "    sub x16, x16, #4096\n"
        "    b 1b\n"
        "2:  sub x17, x17, x16\n"
        "    ldr xzr, [x17]\n"
        "    ret\n");
#else
#error "windows_runtime.c: this processor has no probe of a frame here"
#endif

// ---- the entry ----

// The entry of a program of the console and that of a program with windows, under the names that the linker takes for each.
// The process ends with the answer of the program, whatever thread still runs
__attribute__((noreturn, used)) void mainCRTStartup(void);
void mainCRTStartup(void)
{
    // Explicit cast carries the code of the program as the unsigned code of the system
    ExitProcess((UINT)main(0, EMBED_NULL));
}

__attribute__((noreturn, used)) void WinMainCRTStartup(void);
void WinMainCRTStartup(void)
{
    mainCRTStartup();
}

#endif
