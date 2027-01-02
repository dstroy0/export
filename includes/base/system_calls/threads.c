// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// threads.c: the command line's threads on every system. A thread starts on the platform's start and runs at its
// priority. Its waits go through the wakes (wake.c)
#include "../job_ring/job_workers.h"
#include "../pool/pool.h"
#include "command_line_base.h"

// what the platform's thread runs: the thread put at its priority, its call, and its place of the pool given back
static void thread_entered(void *supplied)
{
    // Explicit cast takes the context that the starter gave as the thread that it retains for the thread's life
    const Thread *const thread = (const Thread *)supplied;
    EMBED_CALL(words_err_msg_internal.priority_own, WordsErrMsgCtx, .priority = thread->priority);
    thread->run(thread->context);
    platform_thread_place_released();
}

void command_line_priority_own(const WordsErrMsgCtx *args)
{
    platform_thread_priority(args->priority);
}

int system_calls_thread_start(const ThreadCtx *args)
{
    args->thread->started = (PlatformThread){thread_entered, args->thread};
    return platform_thread_let_go(&args->thread->started);
}

// The bounded jobs run on the workers of job rings. Each priority has a ring, as a thread can lose its priority and
// not take it back. A ring has 2^8 places. A worker starts where each one before it has a job. Thus no job of these
// waits for another one, which can wait for it
#define THREAD_JOBS_SHIFT 8u
#define THREAD_JOBS_LEVELS (PLATFORM_PRIORITY_IDLE + 1u)
static int thread_job_ran(void *job);
static EmbedTicketRingSlot s_job_slots[THREAD_JOBS_LEVELS][1u << THREAD_JOBS_SHIFT];
static JobWorkers s_job_workers[THREAD_JOBS_LEVELS] = {
    JOB_WORKERS_INIT(thread_job_ran, s_job_slots[PLATFORM_PRIORITY_WORK], THREAD_JOBS_SHIFT),
    JOB_WORKERS_INIT(thread_job_ran, s_job_slots[PLATFORM_PRIORITY_RUN], THREAD_JOBS_SHIFT),
    JOB_WORKERS_INIT(thread_job_ran, s_job_slots[PLATFORM_PRIORITY_GUEST], THREAD_JOBS_SHIFT),
    JOB_WORKERS_INIT(thread_job_ran, s_job_slots[PLATFORM_PRIORITY_IDLE], THREAD_JOBS_SHIFT)};
// the jobs of each ring that a caller gave and that did not end
static embed_atomic_u32 s_jobs_going[THREAD_JOBS_LEVELS];

// the ring of the priority `priority`, which is one of PLATFORM_PRIORITY_WORK and the rest
EMBED_INLINE unsigned int thread_job_level(unsigned int priority)
{
    return (priority < THREAD_JOBS_LEVELS) ? priority : PLATFORM_PRIORITY_WORK;
}

// a job run by a worker: its priority, its call, and its place of the pool given back. The worker then releases the
// ticket, and it touches nothing of the state of the job after that
static int thread_job_ran(void *job)
{
    // Explicit cast reads the job as the record that its starter holds until the release
    const Thread *const thread = (const Thread *)job;
    const unsigned int level = thread_job_level(thread->priority);
    EMBED_CALL(words_err_msg_internal.priority_own, WordsErrMsgCtx, .priority = thread->priority);
    thread->run(thread->context);
    platform_thread_place_released();
    (void)EMBED_ATOMIC_ADD_32(&s_jobs_going[level], (embed_u32)-1);
    return 1;
}

int thread_job_start(const ThreadCtx *args)
{
    Thread *const thread = args->thread;
    const unsigned int level = thread_job_level(thread->priority);
    JobWorkers *const workers = &s_job_workers[level];
    const embed_u32 going = EMBED_ATOMIC_ADD_32(&s_jobs_going[level], 1u) + 1u;
    if ((going > JOB_WORKERS_MOST) || (job_workers_started(workers, going) < going))
    {
        // no worker is free for the job, and the caller runs it itself
        (void)EMBED_ATOMIC_ADD_32(&s_jobs_going[level], (embed_u32)-1);
        return 0;
    }
    thread->ticket = job_workers_push(workers, thread);
    return 1;
}

void thread_job_waited(const ThreadCtx *args)
{
    job_workers_waited(&s_job_workers[thread_job_level(args->thread->priority)], args->thread->ticket);
}
