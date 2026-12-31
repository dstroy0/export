// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_runtime_program.c: a program of Windows with no C runtime (windows_runtime.sh). It exits with 17, or with the
// number of the first step that failed. The script gives it the words "one" and "\u00e9 two"
#include "base/job_ring/job_ring.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"

// the frame of the probe, larger than the pages that a stack has at its start, and the depth of its calls
#define PROBE_BYTES 70000u
#define PROBE_DEPTH 10u

// words that each thread has for itself, one with a start of its own and one that starts at 0
static _Thread_local int t_own = 7;
static _Thread_local double t_zero;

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

// Each call takes a large frame, and the sum of its two ends comes back through each of them
__attribute__((noinline)) static unsigned int probed(unsigned int depth)
{
    volatile unsigned char room[PROBE_BYTES];
    room[0] = 1u;
    room[PROBE_BYTES - 1u] = 2u;
    const unsigned int below = (depth == 0u) ? 0u : probed(depth - 1u);
    return below + room[0] + room[PROBE_BYTES - 1u];
}

// a record too large for the compiler to copy or to clear in its own instructions
typedef struct
{
    unsigned char bytes[5000];
} LargeRecord;

// the calls that a compiler emits, under the names that it gives them. MMgr's string shim defines them
embed_address strlen(const char *text);
void *memmove(void *into, const void *from, embed_address bytes);

__attribute__((noinline)) static void record_copied(LargeRecord *into, const LargeRecord *from)
{
    *into = *from;
}

__attribute__((noinline)) static void record_cleared(LargeRecord *record)
{
    *record = (LargeRecord){{0u}};
}

static int memory_whole(const char *word)
{
    static LargeRecord s_from;
    static LargeRecord s_into;
    s_from.bytes[0] = 3u;
    s_from.bytes[4999] = 4u;
    record_copied(&s_into, &s_from);
    const int copied = (s_into.bytes[0] == 3u) && (s_into.bytes[4999] == 4u);
    (void)memmove(s_into.bytes + 1u, s_into.bytes, 4999u);
    const int moved = (s_into.bytes[1] == 3u) && (s_into.bytes[4999] == 0u);
    record_cleared(&s_from);
    return copied && moved && (s_from.bytes[0] == 0u) && (s_from.bytes[4999] == 0u) && (strlen(word) == 3u);
}

static int storage_whole(void)
{
    t_own += 1;
    t_zero += 0.5;
    return (t_own == 8) && (t_zero == 0.5) && (probed(PROBE_DEPTH) == (3u * (PROBE_DEPTH + 1u)));
}

static void thread_run(void *context)
{
    int answer = storage_whole() ? *(const int *)context : -1;
    job_ring_run(&s_jobs, ran_written, &answer);
}

static int thread_answer(void)
{
    int answer = 0;
    job_ring_run(&s_jobs, ran_read, &answer);
    return answer;
}

static int word_is(const char *word, const char *wanted)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = word, .other = wanted, .cap = 64u) != 0;
}

int program_main(int count, char **words)
{
    if (count != 3)
    {
        return 1;
    }
    if (!word_is(words[1], "one") || !word_is(words[2], "\xc3\xa9 two") || (words[3] != EMBED_NULL))
    {
        return 2;
    }
    if (!storage_whole())
    {
        return 3;
    }
    if (!memory_whole(words[1]))
    {
        return 6;
    }
    static int s_mark = 42;
    if (platform_thread_started(thread_run, &s_mark) == 0)
    {
        return 4;
    }
    for (unsigned int turn = 0u; (thread_answer() == 0) && (turn < 1000u); turn += 1u)
    {
        platform_paused(10ULL);
    }
    return (thread_answer() == s_mark) ? 17 : 5;
}
