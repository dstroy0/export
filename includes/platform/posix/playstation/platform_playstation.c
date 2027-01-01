// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_playstation.c: the calls of the platform that PlayStation 4 and 5 have in a way of their own
// (../platform_posix.h, ../posix_systems.h). Those that each console has in the same way are in ../platform_console.c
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

// ---- the facts of the system ----

// the system mounts the folder of the program at /app0, and a program has its fonts in it
static const SystemFolder s_font_folders[3] = {
    {EMBED_NULL, "/app0/fonts"}, {EMBED_NULL, "/app0/font"}, {EMBED_NULL, "/app0"}};
static const SystemFacts s_facts = POSIX_SYSTEM_FACTS("playstation", "", 0, s_font_folders, "freebsd", "", 0);

const SystemFacts *system_facts(void)
{
    return &s_facts;
}
#endif
