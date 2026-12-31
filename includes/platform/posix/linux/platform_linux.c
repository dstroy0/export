// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_linux.c: the platform's calls that Linux alone has (../platform_posix.h). The pages give up their bytes at
// once, and an address wait is a futex. A thread has an id and a nice value of its own, and an idle thread takes the
// idle policy
#include "../platform_posix.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "verba_scribo/verba_linea.h"

#if defined(__linux__)
#include "../posix_kernel.h"

// the pages' bytes given up at once: the next touch of a page reads zeros
void platform_pages_discarded(void *at, unsigned long long bytes)
{
    (void)kernel_madvise(at, (embed_word)bytes, KERNEL_MADV_DONTNEED);
}

unsigned long long platform_stat_changed_milliseconds(const KernelFacts *found)
{
    // a file's change since 1970 is not negative here
    return ((unsigned long long)found->st_mtim.tv_sec * 1000ULL) +
           ((unsigned long long)found->st_mtim.tv_nsec / 1000000ULL);
}

int platform_socket_peer(int fd, unsigned int *peer)
{
    KernelCredentials credentials;
    kernel_socklen length = EMBED_SIZEOF(credentials);
    const int read_well = (kernel_getsockopt(fd, KERNEL_SOL_SOCKET, KERNEL_SO_PEERCRED, &credentials, &length) == 0);
    // a process number that the system reports is positive, which an unsigned int holds
    *peer = read_well ? (unsigned int)credentials.pid : 0u;
    return read_well;
}

int platform_socket_peer_user(int fd, unsigned int *user)
{
    KernelCredentials credentials;
    kernel_socklen length = EMBED_SIZEOF(credentials);
    const int read_well = (kernel_getsockopt(fd, KERNEL_SOL_SOCKET, KERNEL_SO_PEERCRED, &credentials, &length) == 0);
    *user = read_well ? (unsigned int)credentials.uid : 0u;
    return read_well;
}

// the decimal number that `text` holds whole, or 0 where it holds anything else
static unsigned long long platform_decimal_read(const char *text)
{
    unsigned long long value = 0ULL;
    unsigned int at = 0u;
    for (; (text[at] >= '0') && (text[at] <= '9') && (at < 20u); at += 1u)
    {
        value = (value * 10ULL) + (unsigned long long)(text[at] - '0');
    }
    return ((at == 0u) || (text[at] != '\0')) ? 0ULL : value;
}

int platform_socket_handed(int *listening)
{
    // systemd passes the sockets that listen from fd 3 on. It names the process that they are for in LISTEN_PID, and
    // their count in LISTEN_FDS. A child inherits both variables, and the pid keeps the socket from the child
    char pid_text[PLATFORM_ENVIRONMENT_BYTES];
    char count_text[PLATFORM_ENVIRONMENT_BYTES];
    const int handed = (platform_environment("LISTEN_PID", pid_text, EMBED_SIZEOF(pid_text)) != 0ULL) &&
                       (platform_environment("LISTEN_FDS", count_text, EMBED_SIZEOF(count_text)) != 0ULL) &&
                       (platform_decimal_read(pid_text) == platform_process_id()) &&
                       (platform_decimal_read(count_text) == 1ULL) &&
                       // the manager leaves the socket open at an exec. The mark fails where nothing is open there
                       (kernel_fcntl(3, KERNEL_F_SETFD, KERNEL_FD_CLOEXEC) == 0);
    *listening = handed ? 3 : -1;
    return handed;
}

// the bytes of the stat file of a process that the read holds: about 50 numbers and a name of 64 bytes at most
#define PLATFORM_STAT_BYTES 1536u

// the fields from the state of a process to its start in its stat file, each after one space
#define PLATFORM_STAT_FIELDS 19u

unsigned long long platform_process_start_time(unsigned long long pid)
{
    char path[64];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, "/proc/");
    mmgr_line_decimal(&line, pid, 1u);
    mmgr_line_put(&line, "/stat");
    (void)mmgr_line_finish(&line);
    char text[PLATFORM_STAT_BYTES];
    unsigned long long read = 0ULL;
    if (!platform_file_read_at(path, 0ULL, text, EMBED_SIZEOF(text) - 1u, &read))
    {
        return 0ULL;
    }
    text[read] = '\0';
    // The name of the program stands between brackets, and it can hold a bracket and a space. The state follows the last
    // bracket: Z where the process ended and its parent has not read the end, and X where it goes away
    const char *field = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = text, .cap = EMBED_SIZEOF(text), .byte = ')');
    if ((field == EMBED_NULL) || (field[1] != ' ') || (field[2] == 'Z') || (field[2] == 'X'))
    {
        return 0ULL;
    }
    field += 2;
    for (unsigned int passed = 0u; (field != EMBED_NULL) && (passed < PLATFORM_STAT_FIELDS); passed += 1u)
    {
        field = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = field, .cap = PLATFORM_STAT_BYTES, .byte = ' ');
        field = (field != EMBED_NULL) ? (field + 1) : EMBED_NULL;
    }
    return (field != EMBED_NULL)
               ? EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = field, .end = EMBED_NULL, .base = 10)
               : 0ULL;
}

// The low half of the word, which a futex compares and a wake names. A futex has 32 bits, and the bits that a sleeper
// watches lie in the low half. That half is the first one in memory on a little-endian processor, and the last one on a
// big-endian processor. The wait and the wake must have one address
static volatile embed_u32 *platform_word_low(embed_atomic_word *word)
{
    // Explicit casts step from the word to its low half
    return (volatile embed_u32 *)((embed_address)&word->value +
                                  (EMBED_BIG_ENDIAN ? (EMBED_SIZEOF(embed_atomic_word_value) - 4u) : 0u));
}

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    KernelTime span;
    // the seconds and the nanoseconds of the limit, each in the range of its field
    span.tv_sec = (kernel_time)((embed_u64)nanoseconds / 1000000000ULL);
    span.tv_nsec = (long)((embed_u64)nanoseconds % 1000000000ULL);
    // The sleeper tests the whole word again after the wake. Explicit casts take the low half of the old value, and the
    // nanoseconds of the limit as signed, below 2^63
    (void)span;
    (void)kernel_word_wait(platform_word_low(word), (embed_u32)old_value,
                           (nanoseconds == EMBED_WAIT_INFINITE) ? -1LL : (long long)nanoseconds);
}

void platform_word_woken(embed_atomic_word *word)
{
    // every sleeper wakes
    kernel_word_wake(platform_word_low(word), 0x7FFFFFFFu);
}

embed_word platform_thread_id(void)
{
    // the id of a thread on Linux is a small positive count
    return (embed_word)kernel_thread_id();
}

// A thread on Linux has a nice value of its own, and an idle thread the idle policy. A thread of the run level keeps
// the level that it started at. A rise takes a right that the program does not ask for
void platform_thread_priority(unsigned int level)
{
    if ((level != PLATFORM_PRIORITY_GUEST) && (level != PLATFORM_PRIORITY_IDLE))
    {
        return;
    }
    // the thread's own id, which setpriority takes as a process's on Linux
    const int self = (int)kernel_thread_id();
    (void)kernel_setpriority(KERNEL_PRIO_PROCESS, (kernel_id)self, (level == PLATFORM_PRIORITY_IDLE) ? 19 : 9);
    if (level == PLATFORM_PRIORITY_IDLE)
    {
        (void)kernel_sched_policy(0L, KERNEL_SCHED_IDLE);
    }
}
#endif
