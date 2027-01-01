// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_kernel.h: the calls of the kernel of the Switch, with no library and no header of the system. Each call goes
// through the instruction svc with its number, as https://switchbrew.org/wiki/SVC gives the registers. An answer of 0
// is a success. Any other answer is a result, with its module in the low 9 bits and its number in the 13 bits above
// them
#ifndef SWITCH_KERNEL_H
#define SWITCH_KERNEL_H

#include "../posix_kernel.h"
#include "embed_atomic.h"

#if defined(KERNEL_SWITCH)

typedef embed_u32 SwitchHandle;

// the handles that name the thread that calls and the process, which no call gives back
#define SWITCH_THREAD_OWN 0xFFFF8000u
#define SWITCH_PROCESS_OWN 0xFFFF8001u

// the result of a wait whose time ended
#define SWITCH_TIME_ENDED 0xEA01u

// the facts that GetInfo gives: the bytes of memory that the process can have, and those that it uses
#define SWITCH_INFO_MEMORY_ALL 6u
#define SWITCH_INFO_MEMORY_USED 7u

// the ticks of the counter of the system in a second
#define SWITCH_TICKS 19200000ULL

// one span of memory, as QueryMemory gives it. Bit 0 of `rights` is a read
typedef struct
{
    embed_u64 at;
    embed_u64 bytes;
    embed_u32 kind;
    embed_u32 marks;
    embed_u32 rights;
    embed_u32 shared;
    embed_u32 mapped;
    embed_u32 spare;
} SwitchMemory;

// The one form of each call: the number, up to six registers in, and up to two out. The kernel keeps none of the
// registers x0 to x17, and x18 is its own
typedef struct
{
    embed_u64 x[6];
} SwitchRegisters;

#define SWITCH_CALL(number_, registers_)                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        register embed_u64 x0 __asm__("x0") = (registers_)->x[0];                                                      \
        register embed_u64 x1 __asm__("x1") = (registers_)->x[1];                                                      \
        register embed_u64 x2 __asm__("x2") = (registers_)->x[2];                                                      \
        register embed_u64 x3 __asm__("x3") = (registers_)->x[3];                                                      \
        register embed_u64 x4 __asm__("x4") = (registers_)->x[4];                                                      \
        register embed_u64 x5 __asm__("x5") = (registers_)->x[5];                                                      \
        __asm__ volatile("svc %6"                                                                                      \
                         : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5)                                  \
                         : "i"(number_)                                                                                \
                         : "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x18",      \
                           "memory", "cc");                                                                            \
        (registers_)->x[0] = x0;                                                                                       \
        (registers_)->x[1] = x1;                                                                                       \
    } while (0)

// the heap of the process made `bytes` long, a multiple of 2 MiB: its start into `*at`
static inline embed_u32 switch_heap_set(embed_u64 bytes, embed_u64 *at)
{
    SwitchRegisters call = {{0u, bytes}};
    SWITCH_CALL(0x01, &call);
    *at = call.x[1];
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_memory_rights(embed_u64 at, embed_u64 bytes, embed_u32 rights)
{
    SwitchRegisters call = {{at, bytes, rights}};
    SWITCH_CALL(0x02, &call);
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_memory_read(SwitchMemory *found, embed_u64 at)
{
    SwitchRegisters call = {{(embed_address)found, 0u, at}};
    SWITCH_CALL(0x06, &call);
    return (embed_u32)call.x[0];
}

static inline void switch_process_ended(void)
{
    SwitchRegisters call = {{0u}};
    SWITCH_CALL(0x07, &call);
}

// a thread made on `entry` with `context`, its stack down from `top`, at `priority` on the processor `processor`
static inline embed_u32 switch_thread_made(SwitchHandle *made, embed_u64 entry, embed_u64 context, embed_u64 top,
                                           embed_u32 priority, embed_u32 processor)
{
    SwitchRegisters call = {{0u, entry, context, top, priority, processor}};
    SWITCH_CALL(0x08, &call);
    *made = (SwitchHandle)call.x[1];
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_thread_begun(SwitchHandle thread)
{
    SwitchRegisters call = {{thread}};
    SWITCH_CALL(0x09, &call);
    return (embed_u32)call.x[0];
}

static inline void switch_thread_ended(void)
{
    SwitchRegisters call = {{0u}};
    SWITCH_CALL(0x0A, &call);
}

// a sleep of `nanoseconds`. 0 gives the processor to another thread of it, and -1 to any other
static inline void switch_slept(embed_i64 nanoseconds)
{
    SwitchRegisters call = {{(embed_u64)nanoseconds}};
    SWITCH_CALL(0x0B, &call);
}

// the priority of a thread, from 0, the first to run, to 63
static inline embed_u32 switch_thread_priority(embed_u32 *priority, SwitchHandle thread)
{
    SwitchRegisters call = {{0u, thread}};
    SWITCH_CALL(0x0C, &call);
    *priority = (embed_u32)call.x[1];
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_thread_priority_set(SwitchHandle thread, embed_u32 priority)
{
    SwitchRegisters call = {{thread, priority}};
    SWITCH_CALL(0x0D, &call);
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_closed(SwitchHandle handle)
{
    SwitchRegisters call = {{handle}};
    SWITCH_CALL(0x16, &call);
    return (embed_u32)call.x[0];
}

// a wait for `handle`, as for the end of a thread. A time below 0 has no end
static inline embed_u32 switch_waited(SwitchHandle handle, embed_i64 nanoseconds)
{
    SwitchRegisters call = {{0u, (embed_address)&handle, 1u, (embed_u64)nanoseconds}};
    SWITCH_CALL(0x18, &call);
    return (embed_u32)call.x[0];
}

// a session with the port `name` of the system
static inline embed_u32 switch_port_opened(SwitchHandle *session, const char *name)
{
    SwitchRegisters call = {{0u, (embed_address)name}};
    SWITCH_CALL(0x1F, &call);
    *session = (SwitchHandle)call.x[1];
    return (embed_u32)call.x[0];
}

// the message of the thread's own buffer sent on `session`, with the answer in the same buffer
static inline embed_u32 switch_asked(SwitchHandle session)
{
    SwitchRegisters call = {{session}};
    SWITCH_CALL(0x21, &call);
    return (embed_u32)call.x[0];
}

static inline embed_u32 switch_thread_number(embed_u64 *number)
{
    SwitchRegisters call = {{0u, SWITCH_THREAD_OWN}};
    SWITCH_CALL(0x25, &call);
    *number = call.x[1];
    return (embed_u32)call.x[0];
}

static inline void switch_text_given(const char *text, embed_u64 bytes)
{
    SwitchRegisters call = {{(embed_address)text, bytes}};
    SWITCH_CALL(0x27, &call);
}

static inline embed_u32 switch_info(embed_u64 *value, embed_u32 kind, SwitchHandle handle, embed_u64 part)
{
    SwitchRegisters call = {{0u, kind, handle, part}};
    SWITCH_CALL(0x29, &call);
    *value = call.x[1];
    return (embed_u32)call.x[0];
}

// a wait where the word at `word` is `value`, and a wake of `count` waits on it, each below 0 with no bound
static inline embed_u32 switch_word_waited(volatile embed_u32 *word, embed_u32 value, embed_i64 nanoseconds)
{
    SwitchRegisters call = {{(embed_address)word, 2u, value, (embed_u64)nanoseconds}};
    SWITCH_CALL(0x34, &call);
    return (embed_u32)call.x[0];
}

static inline void switch_word_woken(volatile embed_u32 *word, embed_i32 count)
{
    SwitchRegisters call = {{(embed_address)word, 0u, 0u, (embed_u32)count}};
    SWITCH_CALL(0x35, &call);
}

// the counter of the system, which each program can read
static inline embed_u64 switch_ticks(void)
{
    embed_u64 ticks = 0u;
    __asm__ volatile("isb\n\tmrs %0, cntpct_el0" : "=r"(ticks));
    return ticks;
}

// the buffer of the messages of the thread that calls, 256 bytes
static inline embed_u32 *switch_message(void)
{
    embed_u32 *message = EMBED_NULL;
    __asm__("mrs %0, tpidrro_el0" : "=r"(message));
    return message;
}

// ---- what the files of the Switch give each other ----

// -1 with the error of POSIX that the result `result` stands for
int switch_failed(embed_u32 result);
// -1 with the error `error`
int switch_refused(int error);

// the first word of the program, which names its file where a loader gives one, or a text of no bytes
const char *switch_program_word(void);

// The work `make` done once by the first caller. Each other caller waits for its end. Its answer, 1 or 0, on
// every call. `state` starts at 0
int switch_once(embed_atomic_u32 *state, int (*make)(void));

// The heap made from the memory of the process, or from `given` of `given_bytes` where a loader keeps one for the
// program: 1, or 0. The start calls it with no thread storage yet
int switch_heap_begun(embed_u64 given, embed_u64 given_bytes);

// The bytes that the thread storage of a thread takes, as a count. The second call lays the storage in
// `area` of that many bytes, and it answers the pointer that the processor takes for it (switch_runtime.c)
embed_word switch_storage_bytes(void);
void *switch_storage_laid(void *area);
// the end of the process with `code`, back to the loader where one started it
__attribute__((noreturn)) void switch_ended(int code);

// random bytes of the system: 1, or 0. The seconds since 1970 into `*seconds`: 1, or 0 (switch_services.c)
int switch_random(void *bytes, embed_word count);
int switch_seconds(embed_u64 *seconds);

#endif
#endif
