// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_playstation.c: the calls of the platform that PlayStation 4 and 5 have in a way of their own
// (../platform_posix.h, ../posix_systems.h). One program runs there. Thus it has no other program to list, to start, to
// stop or to share memory with, and each such call refuses. It has no terminal and no picker of files either
#include "../platform_posix.h"
#include "../posix_systems.h"

#if defined(KERNEL_PLAYSTATION)

// the wait on a word of 64 bits in libkernel, and its wake (playstation_calls.c declares the same call)
extern int _umtx_op(void *word, int operation, unsigned long value, void *one, void *two);
extern void *pthread_self(void);
#define PLAYSTATION_LONG_WAIT 2
#define PLAYSTATION_LONG_WAKE 3
#define PLAYSTATION_SLEEPERS_ALL 0x7FFFFFFFUL

// ---- pages, files and threads ----

void platform_pages_discarded(void *at, unsigned long long bytes)
{
    // a new mapping of no bytes goes over the span, and the next touch of a page reads zeros
    (void)kernel_mmap(at, (embed_word)bytes, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                      KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS | KERNEL_MAP_FIXED, -1, 0);
}

unsigned long long platform_stat_changed_milliseconds(const KernelFacts *found)
{
    // a file's change since 1970 is not negative here
    return ((unsigned long long)found->st_mtim.tv_sec * 1000ULL) +
           ((unsigned long long)found->st_mtim.tv_nsec / 1000000ULL);
}

EMBED_STATIC_ASSERT(EMBED_SIZEOF(embed_atomic_word_value) == 8u, "the wait of libkernel reads a word of 64 bits");

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    KernelTime span = {(kernel_time)(nanoseconds / 1000000000ULL), (long)(nanoseconds % 1000000000ULL)};
    (void)_umtx_op((void *)(embed_address)&word->value, PLAYSTATION_LONG_WAIT, (unsigned long)old_value, EMBED_NULL,
                   (nanoseconds == EMBED_WAIT_INFINITE) ? EMBED_NULL : &span);
}

void platform_word_woken(embed_atomic_word *word)
{
    (void)_umtx_op((void *)(embed_address)&word->value, PLAYSTATION_LONG_WAKE, PLAYSTATION_SLEEPERS_ALL, EMBED_NULL,
                   EMBED_NULL);
}

embed_word platform_thread_id(void)
{
    // the address of the record of the thread names it for its life
    return (embed_word)(embed_address)pthread_self();
}

void platform_thread_priority(unsigned int level)
{
    // the system gives the priorities of its own range to the program alone, and each thread keeps the one it has
    (void)level;
}

// ---- other processes ----

unsigned long long platform_process_start_time(unsigned long long pid)
{
    (void)pid;
    return 0ULL;
}

int platform_socket_peer(int fd, unsigned int *peer)
{
    (void)fd;
    *peer = 0u;
    return 0;
}

int platform_socket_peer_user(int fd, unsigned int *user)
{
    (void)fd;
    *user = 0u;
    return 0;
}

int platform_socket_handed(int *listening)
{
    *listening = -1;
    return 0;
}

int platform_pipe_made(int ends[2])
{
    const int made = kernel_pipe2(ends, KERNEL_O_CLOEXEC) == 0;
    ends[0] = made ? ends[0] : -1;
    ends[1] = made ? ends[1] : -1;
    return made;
}

void platform_child_placed(const PlatformStart *start)
{
    (void)start;
}

int platform_child_confined(const PlatformStart *start)
{
    (void)start;
    kernel_error_set(KERNEL_ENOSYS);
    return 0;
}

int platform_child_watched(kernel_pid child, unsigned long long microseconds)
{
    (void)child;
    (void)microseconds;
    return 0;
}

int platform_terminal_pair(int *leader, int *follower, KernelWindow *size)
{
    return kernel_openpty(leader, follower, size) == 0;
}

int platform_terminal_led(int follower)
{
    return kernel_login_tty(follower) == 0;
}

unsigned long long platform_program_tree_stopped(PlatformProgram *program, unsigned long long grace, unsigned int code)
{
    (void)program;
    (void)grace;
    (void)code;
    return 0ULL;
}

int platform_program_processor_time(const PlatformProgram *program, unsigned long long *microseconds)
{
    (void)program;
    (void)microseconds;
    return 0;
}

unsigned int platform_processes_list(const CapacityProcessesCtx *args)
{
    (void)args;
    return 0u;
}

int platform_program_own(const PathCapacityCtx *args)
{
    return kernel_program_path(args->path_out, args->capacity_bytes) != 0u;
}

unsigned int arguments_own_read(const char **words, unsigned int capacity)
{
    // main gets the words of the program, and the system keeps no list of them
    (void)words;
    (void)capacity;
    return 0u;
}

int raised_run(const RaisedRunCtx *args)
{
    mmgr_line_put(args->err_msg, PLATFORM_PROGRAMS_CLOSED);
    return 0;
}

int platform_file_pick(const PathCapacityCtx *args)
{
    args->path_out[0] = '\0';
    return 0;
}

// ---- memory that processes share ----

int transfer_memory_opened(VerbaLinea *err_msg)
{
    kernel_error_set(KERNEL_ENOSYS);
    transfer_failed(err_msg, "");
    return -1;
}

void *transfer_region_sealed(int fd, void *view, unsigned long long capacity, VerbaLinea *err_msg)
{
    (void)fd;
    (void)capacity;
    (void)err_msg;
    return view;
}

const void *transfer_region_taken(int fd, unsigned long long length, unsigned long long capacity, VerbaLinea *err_msg,
                                  int *section)
{
    (void)fd;
    (void)length;
    (void)capacity;
    (void)section;
    kernel_error_set(KERNEL_ENOSYS);
    transfer_failed(err_msg, "");
    return EMBED_NULL;
}

// ---- the facts of the system ----

unsigned long long booted_seconds(void)
{
    return 0ULL;
}

void command_line_logon_by_name(const CapacityLogonCtx *args)
{
    VerbaLinea named = {args->logon, args->capacity_bytes, 0ULL};
    (void)mmgr_line_finish(&named);
}

// the system mounts the folder of the program at /app0, and a program has its fonts in it
static const SystemFolder s_font_folders[3] = {
    {EMBED_NULL, "/app0/fonts"}, {EMBED_NULL, "/app0/font"}, {EMBED_NULL, "/app0"}};
static const SystemFacts s_facts = POSIX_SYSTEM_FACTS("playstation", "", 0, s_font_folders, "freebsd", "", 0);

const SystemFacts *system_facts(void)
{
    return &s_facts;
}
#endif
