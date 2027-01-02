// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// library_link_check.c: the platform inside a shared library of Linux, and the program that loads it.
//
// library_link_check.sh compiles the first part into the library. The second part, with LIBRARY_LINK_HOST, is a program
// with the entry and the C library of the system. The programs that load a library of base are of that kind. It exits
// with 0, or with the number of the first step that failed.
unsigned long long library_link_sum(unsigned long long bytes);
int library_link_begun(void);
void library_link_ended(void);

#if defined(LIBRARY_LINK_HOST)

int main(void)
{
    if (library_link_begun() == 0)
    {
        return 1;
    }
    // the sum of the bytes 0 to 255, again and again: 16 rounds of 32640
    if (library_link_sum(4096ULL) != 522240ULL)
    {
        return 2;
    }
    library_link_ended();
    return 0;
}

#else

#include "embed_atomic.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_pool.h"

// what the worker of the library sums: the bytes of a cell of the pool
typedef struct
{
    const unsigned char *bytes;
    unsigned long long count;
    unsigned long long sum;
} LibraryLinkWork;

static void library_link_worked(void *context)
{
    LibraryLinkWork *const work = (LibraryLinkWork *)context;
    for (unsigned long long at = 0ULL; at < work->count; at += 1ULL)
    {
        work->sum += work->bytes[at];
    }
}

int library_link_begun(void)
{
    return platform_open(0ULL);
}

// The sum of `bytes` bytes that a cell holds, from a worker of the platform. 0 where the pool or the system gave none
unsigned long long library_link_sum(unsigned long long bytes)
{
    // Explicit cast takes the bytes of one small cell
    unsigned char *const cell =
        platform_cell_taken((embed_word)bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        return 0ULL;
    }
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        cell[at] = (unsigned char)(at & 0xFFULL);
    }
    LibraryLinkWork work = {cell, bytes, 0ULL};
    PlatformWorker worker = {.running = 0};
    if (platform_worker_started(&worker, library_link_worked, &work) != 0)
    {
        platform_worker_joined(&worker);
    }
    platform_cell_released(cell, platform_place_g_program_owner);
    return work.sum;
}

void library_link_ended(void)
{
    platform_close();
}

#endif
