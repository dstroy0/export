// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_loader_program.c: a program that names a driver in its link, and a program that names none (linux_loader.sh). It
// exits with 0, or with the number of the first step that failed. Its first word is the name of the library. Its second is
// what it finds there: 0 for no library, 1 for a driver that it does not call, and 2 for the driver of the check
#include "base/job_ring/job_ring.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"

typedef int (*DriverGiven)(int value);
typedef int (*DriverAnswer)(void);

// what the two threads share, which only a job of the ring reads or writes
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

static void thread_run(void *context)
{
    job_ring_run(&s_jobs, ran_written, context);
}

static int thread_ran(void)
{
    static int s_mark = 42;
    if (platform_thread_started(thread_run, &s_mark) == 0)
    {
        return 0;
    }
    int answer = 0;
    for (unsigned int turn = 0u; (answer == 0) && (turn < 1000u); turn += 1u)
    {
        platform_paused(10ULL);
        job_ring_run(&s_jobs, ran_read, &answer);
    }
    return answer == s_mark;
}

int program_main(int count, char **words)
{
    if (count != 3)
    {
        return 1;
    }
    void *const library = platform_library_opened(words[1]);
    if (words[2][0] == '0')
    {
        return (library == EMBED_NULL) ? (thread_ran() ? 0 : 2) : 3;
    }
    if ((library == EMBED_NULL) || (platform_library_opened("libnone_of_this_name.so.1") != EMBED_NULL) ||
        (platform_library_symbol(library, "no_call_of_this_name") != EMBED_NULL))
    {
        return 4;
    }
    if (words[2][0] == '1')
    {
        // the program finds a call of the driver of the machine, and does not call it
        return (platform_library_symbol(library, "cuInit") != EMBED_NULL) ? (thread_ran() ? 0 : 5) : 6;
    }
    // Explicit casts take the address of each call as the function that the library has under the name
    const DriverGiven given = (DriverGiven)platform_library_symbol(library, "driver_given");
    const DriverAnswer answer = (DriverAnswer)platform_library_symbol(library, "driver_answer");
    if ((given == EMBED_NULL) || (answer == EMBED_NULL) || (given(41) != 0) || (answer() != 42))
    {
        return 7;
    }
    platform_library_closed(library);
    return thread_ran() ? 0 : 8;
}
