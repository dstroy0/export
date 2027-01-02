// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_folder_watch.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/folder_watch.c
//
// Its cases come from the first suite test_watch.
//
// test_watch.c: the checks of the watch. A batch reports which folders and files changed. On Windows and on Linux, the
// system reports a written file and a new one. A poll of the tree finds what changed since the last poll. An entry that
// the patterns of the watch hide still marks its folder changed as it comes or goes. The watch leaves out the whole
// write of a hidden file
#include "base/callback_cfg/callback_cfg.h"
#include "base/job_ring/job_ring.h"
#include "platform/folder_watch.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

static char s_root[PATH_MAX_LEN];

// the tree `name`, its src/a.rs written, into s_root
static void tree_written(const char *name)
{
    char src[PATH_MAX_LEN];
    cli_unity_folder(name, s_root);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "src", .joined = src);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src));
    cli_unity_file(s_root, "src/a.rs", "one");
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the ring of the jobs that read and write the counts that the threads of the watches add to
static JobRing s_counts_jobs = JOB_RING_INIT(s_counts_jobs);

// One job on a count: the count, and the value to set or the value as the job ends
typedef struct
{
    unsigned int *count;
    unsigned int value;
} WatchJobCount;

// the job that adds 1 to the count
static void count_added_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    const WatchJobCount *const call = (const WatchJobCount *)context;
    *call->count += 1u;
}

// the job that reads the count
static void count_read_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    WatchJobCount *const call = (WatchJobCount *)context;
    call->value = *call->count;
}

// the job that sets the count to the value
static void count_set_job(void *context)
{
    // Explicit cast reads the context as the job on the count
    const WatchJobCount *const call = (const WatchJobCount *)context;
    *call->count = call->value;
}

// 1 added to `count`
static void count_added(unsigned int *count)
{
    WatchJobCount call = {count, 0u};
    job_ring_run(&s_counts_jobs, count_added_job, &call);
}

// the value of `count`
static unsigned int count_read(unsigned int *count)
{
    WatchJobCount call = {count, 0u};
    job_ring_run(&s_counts_jobs, count_read_job, &call);
    return call.value;
}

// `count` set to `value`
static void count_set(unsigned int *count, unsigned int value)
{
    WatchJobCount call = {count, value};
    job_ring_run(&s_counts_jobs, count_set_job, &call);
}

static unsigned int s_folder_calls;

static void folder_changed(void)
{
    count_added(&s_folder_calls);
}

// the calls of the folder watch counted while `milliseconds` pass or until `calls` came
static void folder_calls_waited(unsigned int calls, unsigned long long milliseconds)
{
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while ((count_read(&s_folder_calls) < calls) && (clock_milliseconds() < until))
    {
        Wake pause = WAKE_INIT;
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 20ULL);
    }
}

#if defined(__linux__)
// a watch in a child that gets no thread. Its place comes back, and thus more starts fail in the same way
static int child_without_a_thread(void)
{
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (folder_watch_start(&(FolderWatchCtx){.folder = s_root, .changed = folder_changed}))
        {
            return 1;
        }
    }
    folder_watch_stop();
    return (count_read(&s_folder_calls) == 0u) ? 0 : 2;
}
#endif

// The first case, as the thread of a watch stays for the next watch of its place
void test_a_watch_with_no_thread_does_not_start(void)
{
#if defined(__linux__)
    const CliUnityRefusal refused = {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN};
    tree_written("watch_no_thread");
    count_set(&s_folder_calls, 0u);
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_without_a_thread));
    // the system gives no watch, and then no event for the stop
    const CliUnityRefusal watches = {.call = LINUX_CALL_INOTIFY_INIT1, .error = KERNEL_EMFILE};
    const CliUnityRefusal events = {.call = LINUX_CALL_EVENTFD2, .error = KERNEL_EMFILE};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&watches, 1u, child_without_a_thread));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&events, 1u, child_without_a_thread));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_folder_held_open_calls_on_a_change_under_it_and_calls_none_once_stopped(void)
{
    tree_written("watch_folder");
    cli_unity_file(s_root, "src/plugin.json", "{}");
    count_set(&s_folder_calls, 0u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(folder_watch_internal.start, FolderWatchCtx, .folder = s_root, .changed = folder_changed));
    cli_unity_file(s_root, "src/plugin.json", "{\"id\": \"one\"}");
    // a system with no change notice reads the folder every two seconds: the wait spans several readings
    folder_calls_waited(1u, 10000ULL);
    TEST_ASSERT_NOT_EQUAL(0u, count_read(&s_folder_calls));
    folder_watch_stop();
    const unsigned int before = count_read(&s_folder_calls);
    cli_unity_file(s_root, "src/other.json", "{}");
    folder_calls_waited(before + 1u, 500ULL);
    TEST_ASSERT_EQUAL_UINT(before, count_read(&s_folder_calls));
}

void test_a_burst_of_writes_under_a_folder_held_open_calls_once(void)
{
    tree_written("watch_burst");
    count_set(&s_folder_calls, 0u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(folder_watch_internal.start, FolderWatchCtx, .folder = s_root, .changed = folder_changed));
    cli_unity_file(s_root, "src/plugin.json", "{}");
    cli_unity_file(s_root, "src/sample.txt", "a");
    cli_unity_file(s_root, "src/other.json", "{}");
    folder_calls_waited(1u, 10000ULL);
    folder_calls_waited(2u, 1000ULL);
    folder_watch_stop();
    TEST_ASSERT_EQUAL_UINT(1u, count_read(&s_folder_calls));
}

void test_no_more_watches_start_than_there_are_places(void)
{
    static char s_long[PATH_MAX_LEN * 2u];
    unsigned int started = 0u;
    tree_written("watch_places");
    // a deep folder, past the depth that a watch walks
    char deep[PATH_MAX_LEN];
    machine_full(&(JupyterRootCtx){.root = s_root, .relative = "1/2/3/4/5/6/7/8/9/10", .joined = deep});
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = deep));
    while ((started < 64u) && folder_watch_start(&(FolderWatchCtx){.folder = s_root, .changed = folder_changed}))
    {
        started += 1u;
    }
    TEST_ASSERT_TRUE((started > 0u) && (started < 64u));
    folder_watch_stop();
    // the places come back, and a folder that is none takes no place
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_FALSE(folder_watch_start(&(FolderWatchCtx){.folder = s_long, .changed = folder_changed}));
    TEST_ASSERT_FALSE(folder_watch_start(&(FolderWatchCtx){.folder = "", .changed = folder_changed}));
    TEST_ASSERT_TRUE(folder_watch_start(&(FolderWatchCtx){.folder = s_root, .changed = folder_changed}));
    folder_watch_stop();
    folder_watch_stop();
}

void test_a_watch_tells_whether_its_stop_came(void)
{
    static FolderWatch s_watch;
    TEST_ASSERT_EQUAL_INT(0, folder_watch_stopping(&s_watch));
    s_watch.stop = 1;
    TEST_ASSERT_EQUAL_INT(1, folder_watch_stopping(&s_watch));
}

void test_a_stop_ends_a_watch_while_its_changes_rest(void)
{
    tree_written("watch_stopped");
    for (unsigned int turn = 0u; turn < 5u; turn += 1u)
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(folder_watch_internal.start, FolderWatchCtx, .folder = s_root, .changed = folder_changed));
        cli_unity_file(s_root, "src/plugin.json", "{}");
        platform_paused(40ULL);
        // the changes rest for 150 ms, and the stop comes before that
        folder_watch_stop();
    }
    count_set(&s_folder_calls, 0u);
    cli_unity_file(s_root, "src/plugin.json", "{\"id\": 1}");
    folder_calls_waited(1u, 400ULL);
    TEST_ASSERT_EQUAL_UINT(0u, count_read(&s_folder_calls));
}
