// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_library_host.c: a program with the entry of the system, which loads the platform as a shared library
// (linux_library.sh). It exits with 0, or with the number of the first step that failed. With no words, the library names no
// driver. With two, the first is the driver that the library names in its link, and the second is a call there. The program
// finds that call and does not make it
#include "base/job_ring/job_ring.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform_internal.h"

// the mark that the thread of the platform gives back
#define HOST_MARK 42
#define HOST_BYTES 100000u

// what the two threads share. Only a job of the ring reads or writes it
static JobRing s_jobs = JOB_RING_INIT(s_jobs);
static int s_ran;

static void ran_written(void *context)
{
    // Explicit cast reads the context as the answer of the thread
    s_ran = *(const int *)context;
}

static void ran_read(void *context)
{
    // Explicit cast writes the answer to the word of the caller
    *(int *)context = s_ran;
}

// The thread, whose stack holds the bytes that it sets. The ring keeps a mark for each thread in the storage of the library
static void thread_run(void *context)
{
    unsigned char room[HOST_BYTES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room, .val = 5, .bytes = EMBED_SIZEOF(room));
    int answer = (room[HOST_BYTES - 1u] == 5u) ? *(const int *)context : -1;
    job_ring_run(&s_jobs, ran_written, &answer);
}

static int thread_answer(void)
{
    int answer = 0;
    job_ring_run(&s_jobs, ran_read, &answer);
    return answer;
}

// 1 where the platform finds the driver and the call that the words of the program name, and finds no other
static int driver_as_said(int count, char **words)
{
    if (platform_library_opened("libnone_of_this_name.so.1") != EMBED_NULL)
    {
        return 0;
    }
    if (count == 1)
    {
        return platform_library_opened("libcuda.so.1") == EMBED_NULL;
    }
    void *const driver = platform_library_opened(words[1]);
    return (driver != EMBED_NULL) && (platform_library_symbol(driver, words[2]) != EMBED_NULL) &&
           (platform_library_symbol(driver, "no_call_of_this_name") == EMBED_NULL);
}

int main(int count, char **words)
{
    if (platform_open(0ULL) == 0)
    {
        return 1;
    }
    char value[64];
    if ((platform_environment("LINUX_LIBRARY_WORD", value, EMBED_SIZEOF(value)) != 5ULL) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = value, .other = "given", .cap = EMBED_SIZEOF(value)))
    {
        return 2;
    }
    if (((count != 1) && (count != 3)) || !driver_as_said(count, words))
    {
        return 5;
    }
    static int s_mark = HOST_MARK;
    if (platform_thread_started(thread_run, &s_mark) == 0)
    {
        return 3;
    }
    for (unsigned int turn = 0u; (thread_answer() == 0) && (turn < 1000u); turn += 1u)
    {
        platform_paused(10ULL);
    }
    if (thread_answer() != HOST_MARK)
    {
        return 4;
    }
    platform_close();
    return 0;
}
