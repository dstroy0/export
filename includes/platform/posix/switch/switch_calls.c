// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_calls.c: the memory, the time, the threads and the process of posix_kernel.h on the Switch, each from the
// calls of its kernel (switch_kernel.h). The kernel gives a process one heap, and no map of pages at a free address.
// This file gives out the heap in units of 64 KiB, with one bit for each unit.
//
// A claim of a run of units sets its bits with no lock. Where another thread has one of them, the claim gives back what
// it set and looks again. The platform sees a unit as the page of the system.
//
// The sockets of the Switch belong to a service that this file does not speak to, and each call of a socket refuses
#include "switch_kernel.h"

#if defined(KERNEL_SWITCH)
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"

// the units of the heap, 4 GiB of them at most, and what the kernel takes as the size of the heap
#define SWITCH_UNIT_BYTES 65536u
#define SWITCH_UNITS 65536u
#define SWITCH_UNIT_WORDS (SWITCH_UNITS / 64u)
#define SWITCH_HEAP_STEP 0x200000ULL
#define SWITCH_HEAP_MOST 0x100000000ULL

// the guard below the stack of a thread, one page of the kernel
#define SWITCH_GUARD_BYTES 4096u

// the mask of the processors of the process among the facts of GetInfo
#define SWITCH_INFO_PROCESSORS 0u

// The bit of a unit is 1 in the first table where something has it. It is 1 in the second where its bytes can be other
// than 0, and the next claim clears it
static embed_atomic_u64 s_units_held[SWITCH_UNIT_WORDS];
static embed_atomic_u64 s_units_used[SWITCH_UNIT_WORDS];
static embed_u64 s_heap;
static embed_u32 s_heap_units;

static _Thread_local int t_error;

int kernel_error_last(void)
{
    return t_error;
}

void kernel_error_set(int number)
{
    t_error = number;
}

// ---- one make for all threads ----

// the states of a make that one thread does: none yet, one thread at it, and its two ends
#define SWITCH_ONCE_BUSY 1u
#define SWITCH_ONCE_FAILED 2u
#define SWITCH_ONCE_MADE 3u

int switch_once(embed_atomic_u32 *state, int (*make)(void))
{
    embed_u32 found = 0u;
    if (EMBED_ATOMIC_CAS_32(state, &found, SWITCH_ONCE_BUSY))
    {
        found = make() ? SWITCH_ONCE_MADE : SWITCH_ONCE_FAILED;
        EMBED_ATOMIC_STORE(state, found);
        kernel_word_wake((volatile embed_u32 *)(embed_address)&state->value, 0x7FFFFFFFu);
    }
    while (found == SWITCH_ONCE_BUSY)
    {
        (void)kernel_word_wait((volatile embed_u32 *)(embed_address)&state->value, SWITCH_ONCE_BUSY, -1LL);
        found = EMBED_ATOMIC_LOAD(state);
    }
    return found == SWITCH_ONCE_MADE;
}

// ---- memory ----

int switch_heap_begun(embed_u64 given, embed_u64 given_bytes)
{
    embed_u64 bytes = given_bytes;
    s_heap = given;
    if (given == 0u)
    {
        embed_u64 all = 0u;
        embed_u64 used = 0u;
        // the heap takes the memory of the process, less one step that the system and its services use for it
        if ((switch_info(&all, SWITCH_INFO_MEMORY_ALL, SWITCH_PROCESS_OWN, 0u) != 0u) ||
            (switch_info(&used, SWITCH_INFO_MEMORY_USED, SWITCH_PROCESS_OWN, 0u) != 0u) ||
            (all < (used + (2u * SWITCH_HEAP_STEP))))
        {
            return 0;
        }
        bytes = (all - used - SWITCH_HEAP_STEP) & ~(SWITCH_HEAP_STEP - 1u);
        bytes = (bytes < SWITCH_HEAP_MOST) ? bytes : SWITCH_HEAP_MOST;
        if (switch_heap_set(bytes, &s_heap) != 0u)
        {
            return 0;
        }
    }
    else
    {
        // a loader gives memory that can hold the bytes of another program, from the start of a unit
        const embed_u64 first = (given + SWITCH_UNIT_BYTES - 1u) & ~(embed_u64)(SWITCH_UNIT_BYTES - 1u);
        bytes = (given_bytes > (first - given)) ? (given_bytes - (first - given)) : 0u;
        s_heap = first;
        for (embed_u32 word = 0u; word < SWITCH_UNIT_WORDS; word += 1u)
        {
            EMBED_ATOMIC_STORE(&s_units_used[word], ~0ULL);
        }
    }
    const embed_u64 units = bytes / SWITCH_UNIT_BYTES;
    s_heap_units = (units < SWITCH_UNITS) ? (embed_u32)units : SWITCH_UNITS;
    return s_heap_units != 0u;
}

// the bits of the word `word` that the run of `count` units from `first` has
static embed_u64 switch_run_bits(embed_u32 first, embed_u32 count, embed_u32 word)
{
    const embed_u32 start = word * 64u;
    const embed_u32 from = (first > start) ? (first - start) : 0u;
    const embed_u32 to = ((first + count) < (start + 64u)) ? ((first + count) - start) : 64u;
    const embed_u64 below = (to < 64u) ? ((1ULL << to) - 1u) : ~0ULL;
    return below & ~((1ULL << from) - 1u);
}

// the bits of a run in `table` set or cleared
static void switch_run_marked(embed_atomic_u64 *table, embed_u32 first, embed_u32 count, int set)
{
    for (embed_u32 word = first / 64u; word <= ((first + count - 1u) / 64u); word += 1u)
    {
        const embed_u64 bits = switch_run_bits(first, count, word);
        if (set)
        {
            (void)EMBED_ATOMIC_OR_64(&table[word], bits);
        }
        else
        {
            (void)EMBED_ATOMIC_AND_64(&table[word], ~bits);
        }
    }
}

// the run claimed for the thread that calls: 1, or 0 with each of its bits given back where another thread has one
static int switch_run_claimed(embed_u32 first, embed_u32 count)
{
    for (embed_u32 word = first / 64u; word <= ((first + count - 1u) / 64u); word += 1u)
    {
        const embed_u64 bits = switch_run_bits(first, count, word);
        const embed_u64 found = EMBED_ATOMIC_OR_64(&s_units_held[word], bits);
        if ((found & bits) != 0u)
        {
            (void)EMBED_ATOMIC_AND_64(&s_units_held[word], ~(bits & ~found));
            const embed_u32 before = (word * 64u > first) ? ((word * 64u) - first) : 0u;
            if (before != 0u)
            {
                switch_run_marked(s_units_held, first, before, 0);
            }
            return 0;
        }
    }
    return 1;
}

// the first run of `count` free units at or past `from`, or SWITCH_UNITS where the heap has none
static embed_u32 switch_run_found(embed_u32 count, embed_u32 from)
{
    embed_u32 run = 0u;
    embed_u32 at = from;
    while ((at < s_heap_units) && (run < count))
    {
        const embed_u64 word = EMBED_ATOMIC_LOAD(&s_units_held[at / 64u]);
        const int whole = ((at % 64u) == 0u) && ((at + 64u) <= s_heap_units);
        if (whole && (word == ~0ULL))
        {
            run = 0u;
            at += 64u;
        }
        else if (whole && (word == 0u) && ((count - run) >= 64u))
        {
            run += 64u;
            at += 64u;
        }
        else
        {
            run = (((word >> (at % 64u)) & 1u) == 0u) ? (run + 1u) : 0u;
            at += 1u;
        }
    }
    return (run >= count) ? (at - run) : SWITCH_UNITS;
}

// The span `at` of `bytes` given the rights `rights`, and its bytes cleared first where `clear` is 1: 1, or 0. The
// kernel changes one span of equal rights at a time
static int switch_span_set(embed_u64 at, embed_u64 bytes, embed_u32 rights, int clear)
{
    const embed_u64 end = at + bytes;
    embed_u64 place = at;
    while (place < end)
    {
        SwitchMemory found;
        if (switch_memory_read(&found, place) != 0u)
        {
            return 0;
        }
        const embed_u64 stop = ((found.at + found.bytes) < end) ? (found.at + found.bytes) : end;
        const int opened = (found.rights == 3u) ||
                           ((clear || (rights == 3u)) && (switch_memory_rights(place, stop - place, 3u) == 0u));
        if ((clear || (rights == 3u)) && !opened)
        {
            return 0;
        }
        if (clear)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = (void *)(embed_address)place, .val = 0, .bytes = stop - place);
        }
        if ((rights != 3u) && (switch_memory_rights(place, stop - place, rights) != 0u))
        {
            return 0;
        }
        place = stop;
    }
    return 1;
}

// the units of a span of the heap: the first into `*first` and their count, or 0 where the span is none of the heap's
static embed_u32 switch_span_units(const void *address, embed_word bytes, embed_u32 *first)
{
    const embed_u64 at = (embed_address)address;
    const embed_u64 end = s_heap + ((embed_u64)s_heap_units * SWITCH_UNIT_BYTES);
    if ((at < s_heap) || (((at - s_heap) % SWITCH_UNIT_BYTES) != 0u) || (bytes == 0u) || (at >= end) ||
        (bytes > (end - at)))
    {
        kernel_error_set(KERNEL_EINVAL);
        return 0u;
    }
    *first = (embed_u32)((at - s_heap) / SWITCH_UNIT_BYTES);
    return (embed_u32)((bytes + SWITCH_UNIT_BYTES - 1u) / SWITCH_UNIT_BYTES);
}

// the bytes of `descriptor` from `offset` read into the map at `at`, with zeros after its end: 1, or 0
static int switch_map_read(unsigned char *at, embed_word bytes, int descriptor, kernel_offset offset)
{
    embed_word done = 0u;
    while (done < bytes)
    {
        const kernel_ssize got = kernel_pread(descriptor, at + done, bytes - done, offset + (kernel_offset)done);
        if (got <= 0)
        {
            return got == 0;
        }
        done += (embed_word)got;
    }
    return 1;
}

void *kernel_mmap(void *address, embed_word bytes, int protection, int flags, int descriptor, kernel_offset offset)
{
    // the rights to read and to write have the numbers of the kernel. Code that a program writes does not run here
    const embed_u32 rights = (embed_u32)protection;
    embed_u32 first = 0u;
    const int from_file = (flags & KERNEL_MAP_ANONYMOUS) == 0;
    if (((protection & KERNEL_PROT_EXEC) != 0) || (bytes == 0u) ||
        (from_file && ((flags & KERNEL_MAP_SHARED) != 0) && ((protection & KERNEL_PROT_WRITE) != 0)))
    {
        (void)switch_refused((bytes == 0u) ? KERNEL_EINVAL : KERNEL_ENOSYS);
        return KERNEL_MAP_FAILED;
    }
    if ((flags & KERNEL_MAP_FIXED) != 0)
    {
        // a new map over a span that the program has: its bytes cleared, and its rights set
        const int set = !from_file && (switch_span_units(address, bytes, &first) != 0u) &&
                        switch_span_set((embed_address)address, bytes, rights, 1);
        return set ? address : KERNEL_MAP_FAILED;
    }
    if (bytes > ((embed_u64)s_heap_units * SWITCH_UNIT_BYTES))
    {
        (void)switch_refused(KERNEL_ENOMEM);
        return KERNEL_MAP_FAILED;
    }
    const embed_u32 count = (embed_u32)((bytes + SWITCH_UNIT_BYTES - 1u) / SWITCH_UNIT_BYTES);
    do
    {
        first = switch_run_found(count, 0u);
        if (first == SWITCH_UNITS)
        {
            (void)switch_refused(KERNEL_ENOMEM);
            return KERNEL_MAP_FAILED;
        }
    } while (!switch_run_claimed(first, count));
    unsigned char *const at = (unsigned char *)(embed_address)(s_heap + ((embed_u64)first * SWITCH_UNIT_BYTES));
    for (embed_u32 unit = 0u; unit < count; unit += 1u)
    {
        const embed_u32 place = first + unit;
        if (((EMBED_ATOMIC_LOAD(&s_units_used[place / 64u]) >> (place % 64u)) & 1u) != 0u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = at + ((embed_word)unit * SWITCH_UNIT_BYTES), .val = 0,
                       .bytes = SWITCH_UNIT_BYTES);
        }
    }
    if ((from_file && !switch_map_read(at, bytes, descriptor, offset)) ||
        ((rights != 3u) && !switch_span_set((embed_address)at, (embed_u64)count * SWITCH_UNIT_BYTES, rights, 0)))
    {
        const int error = from_file ? kernel_error_last() : KERNEL_ENOMEM;
        (void)kernel_munmap(at, bytes);
        (void)switch_refused(error);
        return KERNEL_MAP_FAILED;
    }
    return at;
}

int kernel_munmap(void *address, embed_word bytes)
{
    embed_u32 first = 0u;
    const embed_u32 count = switch_span_units(address, bytes, &first);
    if (count == 0u)
    {
        return -1;
    }
    // Each thread can read and write a free unit. Where the kernel does not open a unit again, its bit stays at 1,
    // as no claim can use it
    if (!switch_span_set((embed_address)address, (embed_u64)count * SWITCH_UNIT_BYTES, 3u, 0))
    {
        return switch_refused(KERNEL_EINVAL);
    }
    switch_run_marked(s_units_used, first, count, 1);
    switch_run_marked(s_units_held, first, count, 0);
    return 0;
}

int kernel_mprotect(void *address, embed_word bytes, int protection)
{
    const embed_u64 whole = (bytes + SWITCH_GUARD_BYTES - 1u) & ~(embed_u64)(SWITCH_GUARD_BYTES - 1u);
    return (((protection & KERNEL_PROT_EXEC) == 0) &&
            switch_span_set((embed_address)address, whole, (embed_u32)protection, 0))
               ? 0
               : switch_refused(KERNEL_EINVAL);
}

int kernel_madvise(void *address, embed_word bytes, int advice)
{
    return ((advice == KERNEL_MADV_DONTNEED) && switch_span_set((embed_address)address, bytes, 3u, 1))
               ? 0
               : switch_refused(KERNEL_EINVAL);
}

embed_word kernel_page_bytes(void)
{
    return SWITCH_UNIT_BYTES;
}

int kernel_frame_readable(const void *at)
{
    SwitchMemory found;
    return (switch_memory_read(&found, (embed_address)at) == 0u) && ((found.rights & 1u) != 0u);
}

// ---- time ----

int kernel_clock_gettime(int clock, KernelTime *now)
{
    const embed_u64 ticks = switch_ticks();
    embed_u64 seconds = ticks / SWITCH_TICKS;
    if ((clock == KERNEL_CLOCK_REALTIME) && !switch_seconds(&seconds))
    {
        return switch_refused(KERNEL_ENODEV);
    }
    now->tv_sec = (kernel_time)seconds;
    // 1000000000 over 19200000 is 625 over 12. The clock of the day counts whole seconds
    now->tv_nsec = (clock == KERNEL_CLOCK_REALTIME) ? 0L : (long)(((ticks % SWITCH_TICKS) * 625u) / 12u);
    return 0;
}

int kernel_nanosleep(const KernelTime *span)
{
    const embed_i64 nanoseconds = (span->tv_sec * 1000000000LL) + span->tv_nsec;
    if (nanoseconds > 0)
    {
        switch_slept(nanoseconds);
    }
    return 0;
}

// ---- the process ----

kernel_pid kernel_getpid(void)
{
    // one program runs, and no other reads its number
    return 1;
}

unsigned int kernel_getuid(void)
{
    return 0u;
}

int kernel_kill(kernel_pid process, int signal)
{
    (void)process;
    (void)signal;
    return kernel_refused();
}

void kernel_exit(int code)
{
    switch_ended(code);
}

int kernel_getpriority(int which, unsigned int who)
{
    (void)which;
    (void)who;
    return kernel_refused();
}

int kernel_setpriority(int which, unsigned int who, int priority)
{
    (void)which;
    (void)who;
    (void)priority;
    return kernel_refused();
}

// the mask of the processors that the process can run on, with the first one alone where the kernel gives none
static embed_u64 switch_processors(void)
{
    embed_u64 processors = 0u;
    return ((switch_info(&processors, SWITCH_INFO_PROCESSORS, SWITCH_PROCESS_OWN, 0u) == 0u) && (processors != 0u))
               ? processors
               : 1u;
}

unsigned int kernel_processors(void)
{
    return (unsigned int)__builtin_popcountll(switch_processors());
}

KernelHandler kernel_signal(int number, KernelHandler handler)
{
    // the system sends a program no signals
    (void)number;
    (void)handler;
    return KERNEL_SIG_DFL;
}

embed_word kernel_program_path(char *path, embed_word capacity)
{
    // a loader names the file as the first word of the program, with the name of the card before its path
    const char *word = switch_program_word();
    const char *const colon =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = word, .cap = KERNEL_PATH_BYTES, .byte = ':');
    word = (colon != EMBED_NULL) ? (colon + 1) : word;
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = KERNEL_PATH_BYTES);
    if (length >= capacity)
    {
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = path, .src = word, .bytes = length + 1u);
    return length;
}

// ---- threads ----

int kernel_word_wait(volatile embed_u32 *word, embed_u32 expected, long long nanoseconds)
{
    const embed_u32 result = switch_word_waited(word, expected, nanoseconds);
    return (result == 0u) ? 0 : switch_refused((result == SWITCH_TIME_ENDED) ? KERNEL_ETIMEDOUT : KERNEL_EAGAIN);
}

void kernel_word_wake(volatile embed_u32 *word, unsigned int count)
{
    // a count that is not above 0 wakes each of them
    switch_word_woken(word, (count > 0x7FFFFFFEu) ? -1 : (embed_i32)count);
}

// the record of a thread, which lies above its stack in the same span
struct KernelThread
{
    void (*run)(void *context);
    void *context;
    void *span;
    embed_word bytes;
    KernelThread *next;
    embed_atomic_u32 handle;
    int detached;
};

// the detached threads at their end, whose spans the next start of a thread gives back
static embed_atomic_u64 s_threads_ended;

// the first call of a thread, on its own stack and with its own storage
__attribute__((noreturn, used)) static void switch_thread_run(KernelThread *thread)
{
    thread->run(thread->context);
    if (thread->detached != 0)
    {
        embed_u64 first = EMBED_ATOMIC_LOAD(&s_threads_ended);
        do
        {
            thread->next = (KernelThread *)(embed_address)first;
        } while (!EMBED_ATOMIC_CAS_64(&s_threads_ended, &first, (embed_address)thread));
    }
    for (;;)
    {
        switch_thread_ended();
    }
}

// The entry of a thread. The kernel gives the record in x0. The storage of the thread follows the record, and its
// pointer goes to the processor before any code that reads it
void switch_thread_entry(void);
__asm__(".text\n"
        ".global switch_thread_entry\n"
        ".type switch_thread_entry, %function\n"
        "switch_thread_entry:\n"
        "    mov x29, #0\n"
        "    mov x30, #0\n"
        "    ldr x1, [x0, #-16]\n"
        "    msr tpidr_el0, x1\n"
        "    bl switch_thread_run\n"
        "    brk #0\n"
        ".size switch_thread_entry, . - switch_thread_entry\n");

// the end of a thread waited for, and its span and its handle given back
static void switch_thread_given_back(KernelThread *thread)
{
    embed_u32 handle = EMBED_ATOMIC_LOAD(&thread->handle);
    while (handle == 0u)
    {
        // the thread can end before its start writes the handle
        kernel_yield();
        handle = EMBED_ATOMIC_LOAD(&thread->handle);
    }
    (void)switch_waited(handle, -1);
    (void)switch_closed(handle);
    (void)kernel_munmap(thread->span, thread->bytes);
}

// the processor of the next thread, each of the mask in its turn
static embed_u32 switch_processor_next(void)
{
    static embed_atomic_u32 s_turn = EMBED_ATOMIC_INIT(1u);
    embed_u64 processors = switch_processors();
    const embed_u32 count = (embed_u32)__builtin_popcountll(processors);
    for (embed_u32 left = EMBED_ATOMIC_ADD_32(&s_turn, 1u) % count; left != 0u; left -= 1u)
    {
        processors &= processors - 1u;
    }
    return (embed_u32)__builtin_ctzll(processors);
}

int kernel_thread_started(KernelThread **thread, void (*run)(void *context), void *context, embed_word stack_bytes,
                          int detached)
{
    KernelThread *ended = (KernelThread *)(embed_address)EMBED_ATOMIC_EXCHANGE_64(&s_threads_ended, 0u);
    while (ended != EMBED_NULL)
    {
        KernelThread *const next = ended->next;
        switch_thread_given_back(ended);
        ended = next;
    }
    // the guard, the stack, the pointer of the storage, the record and the storage, in this order
    const embed_word stack = (stack_bytes + 15u) & ~(embed_word)15u;
    const embed_word bytes = SWITCH_GUARD_BYTES + stack + 16u + EMBED_SIZEOF(KernelThread) + switch_storage_bytes();
    unsigned char *const span = (unsigned char *)kernel_mmap(EMBED_NULL, bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                                             KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    if (span == KERNEL_MAP_FAILED)
    {
        return -1;
    }
    unsigned char *const top = span + SWITCH_GUARD_BYTES + stack;
    KernelThread *const record = (KernelThread *)(void *)(top + 16u);
    record->run = run;
    record->context = context;
    record->span = span;
    record->bytes = bytes;
    record->detached = detached;
    *(void **)(void *)top = switch_storage_laid(record + 1);
    embed_u32 priority = 0u;
    SwitchHandle handle = 0u;
    embed_u32 result = switch_memory_rights((embed_address)span, SWITCH_GUARD_BYTES, 0u);
    result = (result == 0u) ? switch_thread_priority(&priority, SWITCH_THREAD_OWN) : result;
    result = (result == 0u) ? switch_thread_made(&handle, (embed_address)switch_thread_entry, (embed_address)record,
                                                 (embed_address)top, priority, switch_processor_next())
                            : result;
    if (result == 0u)
    {
        result = switch_thread_begun(handle);
        if (result == 0u)
        {
            // a detached thread has its span until this store, and the caller does not read the record after it
            *thread = record;
            EMBED_ATOMIC_STORE(&record->handle, handle);
            return 0;
        }
        (void)switch_closed(handle);
    }
    (void)kernel_munmap(span, bytes);
    return switch_refused(KERNEL_EAGAIN);
}

void kernel_thread_joined(KernelThread *thread)
{
    switch_thread_given_back(thread);
}

long kernel_thread_id(void)
{
    embed_u64 number = 0u;
    (void)switch_thread_number(&number);
    return (long)number;
}

void kernel_yield(void)
{
    switch_slept(-1);
}

// ---- sockets and waits ----

int kernel_socket(int family, int kind, int protocol)
{
    (void)family;
    (void)kind;
    (void)protocol;
    return kernel_refused();
}

int kernel_socketpair(int family, int kind, int protocol, int ends[2])
{
    (void)ends;
    return kernel_socket(family, kind, protocol);
}

int kernel_bind(int socket, const void *address, kernel_socklen length)
{
    (void)socket;
    (void)address;
    (void)length;
    return kernel_refused();
}

int kernel_connect(int socket, const void *address, kernel_socklen length)
{
    return kernel_bind(socket, address, length);
}

int kernel_listen(int socket, int backlog)
{
    (void)socket;
    (void)backlog;
    return kernel_refused();
}

int kernel_shutdown(int socket, int how)
{
    return kernel_listen(socket, how);
}

int kernel_getsockname(int socket, void *address, kernel_socklen *length)
{
    (void)length;
    return kernel_bind(socket, address, 0u);
}

int kernel_accept(int socket, void *address, kernel_socklen *length)
{
    return kernel_getsockname(socket, address, length);
}

int kernel_setsockopt(int socket, int level, int name, const void *value, kernel_socklen length)
{
    (void)level;
    (void)name;
    return kernel_bind(socket, value, length);
}

int kernel_getsockopt(int socket, int level, int name, void *value, kernel_socklen *length)
{
    (void)length;
    return kernel_setsockopt(socket, level, name, value, 0u);
}

kernel_ssize kernel_send(int socket, const void *bytes, embed_word count, int flags)
{
    (void)count;
    (void)flags;
    return kernel_bind(socket, bytes, 0u);
}

kernel_ssize kernel_recv(int socket, void *bytes, embed_word count, int flags)
{
    return kernel_send(socket, bytes, count, flags);
}

kernel_ssize kernel_send_descriptors(int socket, const void *bytes, embed_word count, const int *descriptors,
                                     unsigned int descriptor_count, int flags)
{
    (void)descriptors;
    (void)descriptor_count;
    return kernel_send(socket, bytes, count, flags);
}

kernel_ssize kernel_receive_descriptors(int socket, void *bytes, embed_word count, int *descriptors,
                                        unsigned int capacity, unsigned int *received)
{
    (void)descriptors;
    (void)capacity;
    *received = 0u;
    return kernel_send(socket, bytes, count, 0);
}

int kernel_poll(KernelWait *waits, unsigned int count, int milliseconds)
{
    (void)waits;
    (void)count;
    (void)milliseconds;
    return kernel_refused();
}

int kernel_bytes_ready(int descriptor, int *count)
{
    return kernel_ioctl(descriptor, 0u, count);
}
#endif
