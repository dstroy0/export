// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_run_result.c: the cases of a program run to its end, with what it wrote
// (includes/base/system_calls/run_result.c). The run gives the program its input, reads its output and its errors at
// the same time, and ends it past its time
#include "base/system_calls/command_line_base.h"
#include "platform/platform.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"
#if defined(__linux__) && defined(__x86_64__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

// more bytes than one piece of the store holds, and more than a pipe holds
#define BIG_BYTES 300000u

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_big[BIG_BYTES + 1u];
static char s_why[ERR_MSG_MAX_LEN];
static RunResult *s_run;

// The words of four programs. The first writes the file at s_path, and the second writes its input. The third writes to
// its errors and ends with 3. The last one waits
static const char *const *words_of_file(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"cmd", "/c", "type", s_path, EMBED_NULL};
#else
    static const char *const s_words[3] = {"cat", s_path, EMBED_NULL};
#endif
    return s_words;
}

static const char *const *words_of_input(void)
{
#if defined(_WIN32)
    static const char *const s_words[2] = {"sort", EMBED_NULL};
#else
    static const char *const s_words[2] = {"cat", EMBED_NULL};
#endif
    return s_words;
}

static const char *const *words_of_errors(void)
{
#if defined(_WIN32)
    static const char *const s_words[4] = {"cmd", "/c", s_path, EMBED_NULL};
    cli_unity_file(s_folder, "run.cmd", "@echo bad 1>&2\r\n@exit 3\r\n");
    VerbaLinea line = mmgr_line_over(s_path, sizeof(s_path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/run.cmd");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
#else
    static const char *const s_words[4] = {"sh", "-c", "echo bad >&2; exit 3", EMBED_NULL};
#endif
    return s_words;
}

static const char *const *words_of_wait(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"ping", "-n", "30", "127.0.0.1", EMBED_NULL};
#else
    static const char *const s_words[3] = {"sleep", "30", EMBED_NULL};
#endif
    return s_words;
}

static int run_within(const char *const *words, const char *input, unsigned long long milliseconds)
{
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    const int ran =
        runner_run_result_within(&(WordsCtx){.words = words,
                                             .run_result = s_run,
                                             .input = input,
                                             .length = (input != EMBED_NULL) ? CLI_UNITY_LENGTH(input) : 0ULL,
                                             .milliseconds_u64 = milliseconds,
                                             .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return ran;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("run_result", s_folder);
    for (unsigned int at = 0u; at < BIG_BYTES; at += 1u)
    {
        s_big[at] = (char)('a' + (at % 26u));
    }
    s_big[BIG_BYTES] = '\0';
    cli_unity_file(s_folder, "big.txt", s_big);
    VerbaLinea line = mmgr_line_over(s_path, sizeof(s_path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, (platform_list_separator() == ';') ? "\\big.txt" : "/big.txt");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    s_why[0] = '\0';
    s_run = run_result_alloc();
    TEST_ASSERT_NOT_NULL(s_run);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
    runner_run_result_free(&(WordsCtx){.run_result = s_run});
}

#if defined(__linux__) && defined(__x86_64__)
// the flags of a clone that is a thread, the first argument of the call. A clone that is a process has others
#define THREAD_CLONE 0x003D0F00u

// A run whose program gives back each byte of its input, in a child that gets no thread. A program with no writer of
// its input waits on a full pipe, and the run must not start one
static int child_without_a_thread(void)
{
    static const unsigned long long s_limits[2] = {0ULL, 20000ULL};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (run_within(words_of_input(), s_big, s_limits[at]) ||
            !cellul.eq(&(CatenaFinitaCfg){
                .src = s_why, .other = command_line_message("ran.not-enough-memory-run"), .cap = sizeof(s_why)}))
        {
            return 1;
        }
        if (run_within(words_of_file(), EMBED_NULL, s_limits[at]))
        {
            return 2;
        }
    }
    return 0;
}
#endif

// The first case, as the threads of the jobs stay for each later run
void test_a_run_with_no_thread_for_its_jobs_starts_no_program(void)
{
#if defined(__linux__) && defined(__x86_64__)
    const CliUnityRefusal refused = {
        .call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN, .argument = 1u, .value = THREAD_CLONE};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_without_a_thread));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_an_output_of_many_pieces_is_whole(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, run_within(words_of_file(), EMBED_NULL, 0ULL), s_why);
    TEST_ASSERT_EQUAL_INT(1, s_run->whole);
    TEST_ASSERT_EQUAL_INT64(0LL, s_run->code);
    TEST_ASSERT_EQUAL_UINT64(BIG_BYTES, s_run->out_size);
    TEST_ASSERT_EQUAL_MEMORY(s_big, s_run->out, BIG_BYTES);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_run->err_size);
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(1, on_run(&(WordsCtx){.words = words_of_file(), .run_result = s_run, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_UINT64(BIG_BYTES, s_run->out_size);
}

void test_the_errors_and_the_code_of_a_program_come_back(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    // the second run gives back the cells of the first one
    for (unsigned int round = 0u; round < 2u; round += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, run_within(words_of_errors(), EMBED_NULL, 0ULL), s_why);
        TEST_ASSERT_EQUAL_INT64(3LL, s_run->code);
        TEST_ASSERT_EQUAL_UINT64(0ULL, s_run->out_size);
        TEST_ASSERT_TRUE(s_run->err_size >= 4ULL);
        TEST_ASSERT_EQUAL_MEMORY("bad", s_run->err, 3u);
    }
}

void test_a_program_gets_its_input_to_its_end(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(1, runner_run_result_feed(&(WordsCtx){.words = words_of_input(),
                                                                .run_result = s_run,
                                                                .input = "one line\n",
                                                                .length = 9ULL,
                                                                .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(s_run->out_size >= 9ULL);
    TEST_ASSERT_EQUAL_MEMORY("one line", s_run->out, 8u);
}

void test_a_program_past_its_time_is_ended(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    const unsigned long long start = clock_milliseconds();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, run_within(words_of_wait(), EMBED_NULL, 200ULL), s_why);
    TEST_ASSERT_EQUAL_INT(1, s_run->stopped);
    TEST_ASSERT_TRUE((clock_milliseconds() - start) < 20000ULL);
}

void test_a_program_within_its_time_is_not_ended(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, run_within(words_of_input(), "text", 60000ULL), s_why);
    TEST_ASSERT_EQUAL_INT(0, s_run->stopped);
    TEST_ASSERT_EQUAL_MEMORY("text", s_run->out, 4u);
}

void test_a_program_that_is_not_there_does_not_run(void)
{
    static const char *const s_none[2] = {"no-such-program-of-the-suite", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, run_within(s_none, EMBED_NULL, 0ULL));
    TEST_ASSERT_TRUE(s_why[0] != '\0');
}

void test_an_output_with_no_cell_is_not_whole(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the start of a program of Windows takes cells of its own");
#else
    cli_unity_pool_filled(g_runs_owner);
    const int ran = run_within(words_of_file(), EMBED_NULL, 0ULL);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ran, s_why);
    TEST_ASSERT_EQUAL_INT(0, s_run->whole);
    TEST_ASSERT_EQUAL_INT64(0LL, s_run->code);
#endif
}

void test_a_run_with_no_cell_says_so(void)
{
    RunResult *const kept = s_run;
    cli_unity_pool_filled(g_runs_owner);
    s_run = run_result_alloc();
    cli_unity_pool_emptied();
    const int ran = run_within(words_of_input(), EMBED_NULL, 0ULL);
    runner_run_result_free(&(WordsCtx){.run_result = s_run});
    s_run = kept;
    TEST_ASSERT_EQUAL_INT(0, ran);
    TEST_ASSERT_TRUE(s_why[0] != '\0');
}

void test_a_run_after_one_that_did_not_start_is_whole(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    static const char *const s_none[2] = {"no-such-program-here", EMBED_NULL};
    for (unsigned int turn = 0u; turn < 40u; turn += 1u)
    {
        // more runs than there are threads for the jobs, each with its three jobs
        TEST_ASSERT_EQUAL_INT(0, run_within(s_none, s_big, 20000ULL));
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, run_within(words_of_file(), EMBED_NULL, 20000ULL), s_why);
    TEST_ASSERT_TRUE(s_run->whole);
    TEST_ASSERT_EQUAL_UINT64(BIG_BYTES, s_run->out_size);
}
