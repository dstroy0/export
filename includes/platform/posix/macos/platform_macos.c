// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_macos.c: the platform's calls that macOS and iOS alone have (../platform_posix.h). The pages give up their
// bytes at once, a wait goes to the address of a word, and a thread has a quality of service. A daemon of macOS takes
// the socket that launchd made for it
#include "../platform_posix.h"

#if defined(__APPLE__)
#include "macos_library.h"

// The pages' bytes given up at once. A new mapping of no bytes goes over the span, and the next touch of a page reads
// zeros. MADV_FREE leaves the pages in the footprint until the system needs the memory. MADV_FREE_REUSABLE asks for
// MADV_FREE_REUSE before each reuse, and the pool writes into its pages with no call first
void platform_pages_discarded(void *at, unsigned long long bytes)
{
    (void)kernel_mmap(at, (embed_word)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                      KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS | KERNEL_MAP_FIXED, -1, 0);
}

unsigned long long platform_stat_changed_milliseconds(const KernelFacts *found)
{
    // a file's change since 1970 is not negative here
    return ((unsigned long long)found->st_mtim.tv_sec * 1000ULL) +
           ((unsigned long long)found->st_mtim.tv_nsec / 1000000ULL);
}

unsigned long long platform_process_start_time(unsigned long long pid)
{
    MacosProcess found;
    embed_word size = EMBED_SIZEOF(found);
    // Explicit cast takes the number as the int that the system gives each process
    int name[4] = {MACOS_CTL_KERNEL, MACOS_KERNEL_PROCESS, MACOS_PROCESS_BY_ID, (int)pid};
    // the call succeeds with no bytes where no process has the number
    if ((pid > 0x7fffffffULL) || (sysctl(name, 4u, &found, &size, EMBED_NULL, 0u) != 0) ||
        (size != EMBED_SIZEOF(found)) || (found.state == MACOS_PROCESS_ENDED))
    {
        return 0ULL;
    }
    // Explicit casts take a time after 1970, which is not negative
    return ((unsigned long long)found.started.seconds * 1000000ULL) + (unsigned long long)found.started.microseconds;
}

int platform_socket_peer(int fd, unsigned int *peer)
{
    // LOCAL_PEERPID of SOL_LOCAL gives the process
    int pid = 0;
    kernel_socklen length = EMBED_SIZEOF(pid);
    const int read_well = (kernel_getsockopt(fd, MACOS_SOL_LOCAL, MACOS_PEER_PROCESS, &pid, &length) == 0);
    // a process number that the system reports is positive, which an unsigned int holds
    *peer = read_well ? (unsigned int)pid : 0u;
    return read_well;
}

int platform_socket_peer_user(int fd, unsigned int *user)
{
    // getpeereid of libSystem gives the user of the far end of a local socket, as macOS has no SO_PEERCRED
    embed_u32 uid = 0u;
    embed_u32 gid = 0u;
    const int read_well = (getpeereid(fd, &uid, &gid) == 0);
    *user = read_well ? uid : 0u;
    return read_well;
}

#if !defined(KERNEL_IOS)
int platform_socket_handed(int *listening)
{
    // launchd made the sockets of the entry Listeners of the daemon's plist, and hands them over on the first ask. A
    // process that launchd did not start errs with ESRCH. The daemon listens on one, and closes any more
    int *descriptors = EMBED_NULL;
    embed_word count = 0u;
    const int handed = (launch_activate_socket("Listeners", &descriptors, &count) == 0) && (count >= 1u);
    *listening = handed ? descriptors[0] : -1;
    if (handed)
    {
        // the manager leaves the socket open at an exec
        (void)kernel_fcntl(descriptors[0], KERNEL_F_SETFD, KERNEL_FD_CLOEXEC);
    }
    for (embed_word at = 1u; handed && (at < count); at += 1u)
    {
        (void)kernel_close(descriptors[at]);
    }
    // the list is libSystem's, made for this call
    free(descriptors);
    return handed;
}

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    // the limit in microseconds, rounded up, and 0 for no end
    const embed_u32 timeout_us =
        (nanoseconds == EMBED_WAIT_INFINITE) ? 0u : (embed_u32)(((embed_u64)nanoseconds + 999ULL) / 1000ULL);
    (void)__ulock_wait(
        ((EMBED_SIZEOF(old_value) == 8u) ? MACOS_ULOCK_COMPARE_AND_WAIT64 : MACOS_ULOCK_COMPARE_AND_WAIT) |
            MACOS_ULOCK_NO_ERRNO,
        (void *)(embed_address)&word->value, (embed_u64)old_value, timeout_us);
}

void platform_word_woken(embed_atomic_word *word)
{
    const embed_u32 operation =
        (EMBED_SIZEOF(embed_atomic_word_value) == 8u) ? MACOS_ULOCK_COMPARE_AND_WAIT64 : MACOS_ULOCK_COMPARE_AND_WAIT;
    (void)__ulock_wake(operation | MACOS_ULOCK_WAKE_ALL | MACOS_ULOCK_NO_ERRNO, (void *)(embed_address)&word->value,
                       0u);
}

#else
void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    void *const address = (void *)(embed_address)&word->value;
    if (nanoseconds == EMBED_WAIT_INFINITE)
    {
        (void)os_sync_wait_on_address(address, (embed_u64)old_value, EMBED_SIZEOF(old_value), MACOS_ADDRESS_PRIVATE);
        return;
    }
    // the call refuses a limit of 0
    const embed_u64 limit = (nanoseconds == 0u) ? 1u : (embed_u64)nanoseconds;
    (void)os_sync_wait_on_address_with_timeout(address, (embed_u64)old_value, EMBED_SIZEOF(old_value),
                                               MACOS_ADDRESS_PRIVATE, MACOS_ADDRESS_CLOCK, limit);
}

void platform_word_woken(embed_atomic_word *word)
{
    (void)os_sync_wake_by_address_all((void *)(embed_address)&word->value, EMBED_SIZEOF(embed_atomic_word_value),
                                      MACOS_ADDRESS_PRIVATE);
}
#endif

embed_word platform_thread_id(void)
{
    // the handle of a thread read as the integer that it is, which names the thread for its life
    return (embed_word)(embed_address)pthread_self();
}

// A thread of Apple's systems has a quality of service. A thread of the run level keeps the level that it started at. A
// rise takes a right that the program does not ask for
void platform_thread_priority(unsigned int level)
{
    if ((level != PLATFORM_PRIORITY_GUEST) && (level != PLATFORM_PRIORITY_IDLE))
    {
        return;
    }
    (void)pthread_set_qos_class_self_np(
        (level == PLATFORM_PRIORITY_IDLE) ? MACOS_QUALITY_BACKGROUND : MACOS_QUALITY_UTILITY, 0);
}
#endif
