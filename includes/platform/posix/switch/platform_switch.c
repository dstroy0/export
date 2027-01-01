// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// platform_switch.c: the calls of the platform that the Switch has in a way of its own (../platform_posix.h,
// ../posix_systems.h). Those that each console has in the same way are in ../platform_console.c
#include "../platform_posix.h"
#include "../posix_systems.h"
#include "switch_kernel.h"

#if defined(KERNEL_SWITCH)

// the priority of a thread that gives way to the others, the last of those that a program has
#define SWITCH_PRIORITY_IDLE 0x3Bu

// the low half of a word of 64 bits, which the wait of the kernel reads
static volatile embed_u32 *switch_word_low(embed_atomic_word *word)
{
    // Explicit casts step from the word to its low half, which comes first here
    return (volatile embed_u32 *)(embed_address)&word->value;
}

void platform_word_slept(embed_atomic_word *word, embed_atomic_word_value old_value, embed_word nanoseconds)
{
    // the sleeper tests the whole word again after the wake
    (void)kernel_word_wait(switch_word_low(word), (embed_u32)old_value,
                           (nanoseconds == EMBED_WAIT_INFINITE) ? -1LL : (long long)nanoseconds);
}

void platform_word_woken(embed_atomic_word *word)
{
    kernel_word_wake(switch_word_low(word), 0x7FFFFFFFu);
}

embed_word platform_thread_id(void)
{
    return (embed_word)kernel_thread_id();
}

void platform_thread_priority(unsigned int level)
{
    // a thread of the run level keeps the priority that it started with
    if ((level == PLATFORM_PRIORITY_GUEST) || (level == PLATFORM_PRIORITY_IDLE))
    {
        (void)switch_thread_priority_set(SWITCH_THREAD_OWN, SWITCH_PRIORITY_IDLE);
    }
}

// a program has its fonts on the memory card
static const SystemFolder s_font_folders[3] = {
    {EMBED_NULL, "/switch/fonts"}, {EMBED_NULL, "/fonts"}, {EMBED_NULL, "/switch"}};
static const SystemFacts s_facts = POSIX_SYSTEM_FACTS("switch", "", 0, s_font_folders, "switch", "", 0);

const SystemFacts *system_facts(void)
{
    return &s_facts;
}
#endif
