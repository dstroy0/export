// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// run_result.c: a program run, and what it gave, read. Its errors go on a thread of their own while the code reads its
// output. Thus neither waits on a pipe that the other fills. The code reads each a piece at a time into a movable text.
// Once the pipe ends, it copies the text into one cell the size of what came, and gives the text back
#include "../../text/messages/messages.h"
#include "../pool/pool.h"
#include "command_line_base.h"

// the bytes that the code reads one piece of what a run gives into, and the most bytes of all of them
#define RUN_RESULT_PIECE (8u << 10u)
#define RUN_RESULT_MOST (1ULL << 40u)

// what the jobs of a run wait for: the program runs, or none started and they end
#define RUN_RESULT_WAITS 0u
#define RUN_RESULT_RUNS 1u
#define RUN_RESULT_NONE 2u

// A work state that a run takes: the process, and the jobs that read its errors, write its input and watch its time.
// The run waits on their tickets. Also the input. Then the milliseconds that it can run, and 1 in `finished` once its
// output ended. The run wakes the watcher on `ended` as it sets `finished`.
//
// `begun` is one of RUN_RESULT_*, and the run wakes its jobs on `began` as it sets it. Last, what it gave
typedef struct
{
    PlatformProgram spawned;
    Thread reader;
    Thread writer;
    Thread watcher;
    const char *input;
    unsigned long long length;
    unsigned long long limit;
    embed_atomic_u32 finished;
    Wake ended;
    embed_atomic_u32 begun;
    Wake began;
    RunResult run_result;
} RunResultWorkState;

// the empty text that a run that gave nothing points at. Also the run passed out where the cells cannot meet a run,
// which every run refuses
static char s_nothing[1];
static RunResult s_refused = {s_nothing, 0ULL, s_nothing, 0ULL, 1, -1LL, 0};

RunResult *run_result_alloc(void)
{
    // the result is its caller's call's own, given back as the call ends
    RunResultWorkState *const work_state =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work_state), g_runs_owner);
    if (work_state == EMBED_NULL)
    {
        return &s_refused;
    }
    work_state->run_result = (RunResult){s_nothing, 0ULL, s_nothing, 0ULL, 1, -1LL, 0};
    return &work_state->run_result;
}

typedef struct
{
    RunResult *run_result;
    unsigned long long pipe;
    char **text;
    unsigned long long *size;
    int *whole;
} RanCtx;
// the work state that contains `run_result`, one run_result_alloc took from the cells
EMBED_INLINE RunResultWorkState *capacity_get(const RanCtx *args)
{
    return (RunResultWorkState *)(void *)((char *)args->run_result - EMBED_OFFSETOF(RunResultWorkState, run_result));
}

void runner_run_result_free(const WordsCtx *args)
{
    if (args->run_result != &s_refused)
    {
        if (args->run_result->out != s_nothing)
        {
            g_platform_guard->buf_release(args->run_result->out, g_runs_owner);
        }
        if (args->run_result->err != s_nothing)
        {
            g_platform_guard->buf_release(args->run_result->err, g_runs_owner);
        }
        args->run_result->out = s_nothing;
        args->run_result->err = s_nothing;
        args->run_result->out_size = 0ULL;
        args->run_result->err_size = 0ULL;
        g_platform_guard->buf_release(EMBED_CALL(capacity_get, RanCtx, .run_result = args->run_result), g_runs_owner);
    }
}

// what remains in `pipe`, read into a piece of the stack's and dropped. Thus the program does not stay blocked on a
// full pipe
EMBED_INLINE void pipe_drain(const RanCtx *args)
{
    char reserve[4096];
    while (EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = args->pipe,
                      .piece = reserve, .capacity = EMBED_SIZEOF(reserve)) != 0ULL)
    {
        // the code drops each read piece
    }
}

// What `pipe` gives, read until it ends, a piece at a time, into a movable text, as it grows with no bound known
// before. Then the whole goes into one temporary cell of its size with a 0 after, which the call of the run gives back.
// That text goes into `text`, the empty one where nothing came, and its size into `size`. 0 goes into `whole` where the
// pool could not give a cell and the code did not store all that came
static void pipe_read(const RanCtx *args)
{
    PlatformText came;
    platform_text_begun(&came, RUN_RESULT_MOST, platform_place_g_runs_owner, PLATFORM_TIER_MOVABLE);
    unsigned long long got = 1ULL;
    while ((got != 0ULL) && mmgr_line_ok(&came.line))
    {
        char piece[RUN_RESULT_PIECE];
        got = EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = args->pipe,
                         .piece = piece, .capacity = EMBED_SIZEOF(piece));
        mmgr_line_put_n(&came.line, piece, (embed_word)got);
    }
    int whole = mmgr_line_ok(&came.line);
    if (!whole)
    {
        EMBED_CALL(pipe_drain, RanCtx, .pipe = args->pipe);
    }
    const unsigned long long total = platform_text_size(&came);
    char *const joined =
        (total != 0ULL) ? g_platform_guard->temporary_buf_alloc(total + 1ULL, g_runs_owner) : EMBED_NULL;
    if (joined != EMBED_NULL)
    {
        (void)platform_text_read(&came, 0ULL, joined, total);
        joined[total] = '\0';
    }
    platform_text_ended(&came);
    whole = whole && ((total == 0ULL) || (joined != EMBED_NULL));
    *args->whole = *args->whole && whole;
    *args->text = (joined != EMBED_NULL) ? joined : s_nothing;
    *args->size = (joined != EMBED_NULL) ? total : 0ULL;
}

// the wait of a job until the program runs: 1, or 0 where none started
static int run_begun(RunResultWorkState *work_state)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &work_state->began);
        const embed_u32 begun = EMBED_ATOMIC_LOAD(&work_state->begun);
        if (begun != RUN_RESULT_WAITS)
        {
            return begun == RUN_RESULT_RUNS;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &work_state->began, .seen = seen);
    }
}

// what the program reports went wrong read until it ends
static void errors_read(void *context)
{
    RunResultWorkState *const work_state = (RunResultWorkState *)context;
    if (!run_begun(work_state))
    {
        return;
    }
    RunResult *const run_result = &work_state->run_result;
    int whole = 1;
    EMBED_CALL(pipe_read, RanCtx, .pipe = work_state->spawned.err, .text = &run_result->err,
               .size = &run_result->err_size, .whole = &whole);
    run_result->whole = run_result->whole && whole;
}

// the run's input written whole and its pipe closed, which the program reads as its input's end
static void input_write(void *context)
{
    RunResultWorkState *const work_state = (RunResultWorkState *)context;
    if (!run_begun(work_state))
    {
        return;
    }
    EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = work_state->spawned.in,
               .bytes = work_state->input, .size = work_state->length);
    EMBED_CALL(spawned_internal.spawn_input_close, SpawnedCtx, .spawned = &work_state->spawned);
}

// The run's time watched on the wake `ended` until its output ends. Where it runs past its limit first, the code ends
// the run with every process under it
static void on_watch(void *context)
{
    RunResultWorkState *const work_state = (RunResultWorkState *)context;
    if (!run_begun(work_state))
    {
        return;
    }
    const unsigned long long until = clock_milliseconds() + work_state->limit;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &work_state->ended);
        if (EMBED_ATOMIC_LOAD(&work_state->finished) != 0u)
        {
            return;
        }
        const unsigned long long now = clock_milliseconds();
        if (now >= until)
        {
            work_state->run_result.stopped = 1;
            EMBED_CALL(id_internal.spawn_tree_end, IdCtx, .id_u64 = work_state->spawned.id);
            return;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &work_state->ended, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
}

int on_run(const WordsCtx *args)
{
    return EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = args->words, .folder = args->folder,
                      .settings = args->settings, .count = args->count, .input = EMBED_NULL, .length = 0ULL,
                      .milliseconds_u64 = 0ULL, .run_result = args->run_result, .err_msg = args->err_msg);
}

int runner_run_result_feed(const WordsCtx *args)
{
    return EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = args->words, .folder = args->folder,
                      .settings = args->settings, .count = args->count, .input = args->input, .length = args->length,
                      .milliseconds_u64 = 0ULL, .run_result = args->run_result, .err_msg = args->err_msg);
}

int runner_run_result_within(const WordsCtx *args)
{
    const char *input = args->input;
    unsigned long long length = args->length;
    if (args->run_result == &s_refused)
    {
        mmgr_line_put(args->err_msg, command_line_message("ran.not-enough-memory-run"));
        return 0;
    }
    RunResultWorkState *const work_state = EMBED_CALL(capacity_get, RanCtx, .run_result = args->run_result);
    if (args->run_result->out != s_nothing)
    {
        g_platform_guard->buf_release(args->run_result->out, g_runs_owner);
    }
    if (args->run_result->err != s_nothing)
    {
        g_platform_guard->buf_release(args->run_result->err, g_runs_owner);
    }
    args->run_result->out = s_nothing;
    args->run_result->err = s_nothing;
    args->run_result->out_size = 0ULL;
    args->run_result->err_size = 0ULL;
    args->run_result->whole = 1;
    args->run_result->code = -1LL;
    args->run_result->stopped = 0;
    work_state->input = input;
    work_state->length = length;
    work_state->reader = (Thread){errors_read, work_state};
    work_state->writer = (Thread){input_write, work_state};
    work_state->limit = args->milliseconds_u64;
    EMBED_ATOMIC_STORE(&work_state->finished, 0u);
    EMBED_ATOMIC_STORE(&work_state->begun, RUN_RESULT_WAITS);
    // each wake starts at its first generation before any job of the run reads it
    memor.set(&(MemoriaCfg){.dst = &work_state->ended, .val = 0, .bytes = EMBED_SIZEOF(work_state->ended)});
    memor.set(&(MemoriaCfg){.dst = &work_state->began, .val = 0, .bytes = EMBED_SIZEOF(work_state->began)});
    work_state->watcher = (Thread){on_watch, work_state};
    // The reader, the writer and the watcher run as jobs of their own, and they start before the program. A program
    // with no job for its errors or its input can wait on a full pipe with no end. One with no watcher has no limit.
    // Thus no program starts where one of the jobs does not. The run waits on their tickets before it gives the work
    // state back
    const int limited = args->milliseconds_u64 != 0ULL;
    const int reading = EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &work_state->reader);
    const int writing = reading && (input != EMBED_NULL) &&
                        EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &work_state->writer);
    const int fed = reading && (writing || (input == EMBED_NULL));
    const int watching =
        fed && limited && EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &work_state->watcher);
    const int ready = fed && (watching || !limited);
    if (!ready)
    {
        mmgr_line_put(args->err_msg, command_line_message("ran.not-enough-memory-run"));
    }
    const int started =
        ready &&
        ((input != EMBED_NULL)
             ? EMBED_CALL(words_err_msg_internal.spawn_piped_as, WordsErrMsgCtx, .spawned = &work_state->spawned,
                          .words = args->words, .folder = args->folder, .settings = args->settings,
                          .count = args->count, .detached = 1, .priority = args->priority, .err_msg = args->err_msg)
             : EMBED_CALL(words_err_msg_internal.spawn_as, WordsErrMsgCtx, .spawned = &work_state->spawned,
                          .words = args->words, .folder = args->folder, .settings = args->settings,
                          .count = args->count, .detached = 1, .priority = args->priority, .err_msg = args->err_msg));
    EMBED_ATOMIC_STORE(&work_state->begun, started ? RUN_RESULT_RUNS : RUN_RESULT_NONE);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &work_state->began);
    int whole = 1;
    char *out = s_nothing;
    unsigned long long out_size = 0ULL;
    if (started)
    {
        EMBED_CALL(pipe_read, RanCtx, .pipe = work_state->spawned.out, .text = &out, .size = &out_size,
                   .whole = &whole);
    }
    EMBED_ATOMIC_STORE(&work_state->finished, 1u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &work_state->ended);
    if (reading)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &work_state->reader);
    }
    if (writing)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &work_state->writer);
    }
    if (watching)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &work_state->watcher);
    }
    if (!started)
    {
        return 0;
    }
    args->run_result->out = out;
    args->run_result->out_size = out_size;
    args->run_result->whole = args->run_result->whole && whole;
    args->run_result->code = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &work_state->spawned);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &work_state->spawned);
    return 1;
}
