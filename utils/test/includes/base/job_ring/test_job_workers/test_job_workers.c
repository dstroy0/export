// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_job_workers.c: the cases of the workers of a job ring (includes/base/job_ring/job_workers.c). The jobs run in the
// order of their tickets. A push waits while the ring is full
#include "base/job_ring/job_workers.h"
#include "base/system_calls/system_calls.h"
#include "utils/test/support/suite.h"

#define JOBS 12u

static unsigned int s_numbers[JOBS];
static unsigned int s_order[JOBS];
static embed_atomic_u32 s_ran;
static embed_atomic_u32 s_gate;
static embed_atomic_u32 s_pushed;

void setUp(void)
{
    cli_unity_begun();
    EMBED_ATOMIC_STORE(&s_ran, 0u);
    EMBED_ATOMIC_STORE(&s_gate, 0u);
    EMBED_ATOMIC_STORE(&s_pushed, 0u);
}

void tearDown(void)
{
}

// 1 where the count at `word` gets to `count` within some seconds
static int count_reached(embed_atomic_u32 *word, unsigned int count)
{
    for (unsigned int waits = 0u; (EMBED_ATOMIC_LOAD(word) < count) && (waits < 2000u); waits += 1u)
    {
        platform_paused(5u);
    }
    return EMBED_ATOMIC_LOAD(word) >= count;
}

// a job that waits for the gate, and then notes its number
static int job_noted(void *job)
{
    const unsigned int *const number = job;
    (void)count_reached(&s_gate, 1u);
    s_order[EMBED_ATOMIC_ADD_32(&s_ran, 1u)] = *number;
    return 1;
}

static EmbedTicketRingSlot s_slots[2];
static JobWorkers s_workers = JOB_WORKERS_INIT(job_noted, s_slots, 1u);

// each job pushed from a thread of its own, as a push into a full ring waits
static void jobs_pushed(void *context)
{
    (void)context;
    for (unsigned int at = 0u; at < JOBS; at += 1u)
    {
        s_numbers[at] = at;
        const embed_u32 ticket = job_workers_push(&s_workers, &s_numbers[at]);
        (void)EMBED_ATOMIC_ADD_32(&s_pushed, (ticket == at) ? 1u : 0u);
    }
}

void test_jobs_past_the_ring_wait_and_run_in_their_order(void)
{
    static Thread s_pusher = {.run = jobs_pushed};
    TEST_ASSERT_TRUE(job_workers_idle(&s_workers));
    TEST_ASSERT_EQUAL_UINT32(1u, job_workers_started(&s_workers, 1u));
    TEST_ASSERT_EQUAL_UINT32(1u, job_workers_started(&s_workers, 1u));
    TEST_ASSERT_TRUE(system_calls_thread_start(&(ThreadCtx){.thread = &s_pusher}));
    // the ring has two places, and no job ends before the gate opens
    TEST_ASSERT_TRUE(count_reached(&s_pushed, 2u));
    platform_paused(50u);
    TEST_ASSERT_EQUAL_UINT32(2u, EMBED_ATOMIC_LOAD(&s_pushed));
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_ran));
    TEST_ASSERT_FALSE(job_workers_idle(&s_workers));
    EMBED_ATOMIC_STORE(&s_gate, 1u);
    TEST_ASSERT_TRUE(count_reached(&s_pushed, JOBS));
    job_workers_waited(&s_workers, JOBS - 1u);
    TEST_ASSERT_EQUAL_UINT32(JOBS, EMBED_ATOMIC_LOAD(&s_ran));
    for (unsigned int at = 0u; at < JOBS; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(at, s_order[at]);
    }
    // the worker counts the end of a job after it gives the place back
    for (unsigned int waits = 0u; !job_workers_idle(&s_workers) && (waits < 2000u); waits += 1u)
    {
        platform_paused(5u);
    }
    TEST_ASSERT_TRUE(job_workers_idle(&s_workers));
}

static EmbedTicketRingSlot s_many_slots[64];
static JobWorkers s_many = JOB_WORKERS_INIT(job_noted, s_many_slots, 6u);

void test_no_more_workers_start_than_the_most(void)
{
    // the gate is open for each job
    EMBED_ATOMIC_STORE(&s_gate, 1u);
    TEST_ASSERT_EQUAL_UINT32(3u, job_workers_started(&s_many, 3u));
    TEST_ASSERT_EQUAL_UINT32(JOB_WORKERS_MOST, job_workers_started(&s_many, JOB_WORKERS_MOST + 9u));
    TEST_ASSERT_EQUAL_UINT32(JOB_WORKERS_MOST, job_workers_started(&s_many, 1u));
    embed_u32 tickets[JOBS];
    for (unsigned int at = 0u; at < JOBS; at += 1u)
    {
        s_numbers[at] = at;
        tickets[at] = job_workers_push(&s_many, &s_numbers[at]);
    }
    for (unsigned int at = 0u; at < JOBS; at += 1u)
    {
        job_workers_waited(&s_many, tickets[at]);
    }
    TEST_ASSERT_EQUAL_UINT32(JOBS, EMBED_ATOMIC_LOAD(&s_ran));
}
