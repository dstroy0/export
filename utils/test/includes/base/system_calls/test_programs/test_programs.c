// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_programs.c: the cases of the programs that a run starts (includes/base/system_calls/programs.c). They are the
// box of a program, its pipes, its end, its terminal, and the folders of the PATH
#include "base/system_calls/command_line_base.h"
#include "platform/platform.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

static char s_folder[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg;
static PlatformProgram s_program;
static SystemCallsBox s_box;

static void path_named(char path[PATH_MAX_LEN], const char *name)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
}

// the words of a program that waits, and of one that writes its input back
static const char *const *words_of_wait(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"ping", "-n", "30", "127.0.0.1", EMBED_NULL};
#else
    static const char *const s_words[3] = {"sleep", "30", EMBED_NULL};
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

static WordsErrMsgCtx start_of(const char *const *words)
{
    const WordsErrMsgCtx start = {.words = words, .err_msg = &s_err_msg, .spawned = &s_program};
    return start;
}

// the program of a case waited for and closed: its code
static long long program_ended(void)
{
    const long long code = command_line_spawn_wait(&(SpawnedCtx){.spawned = &s_program});
    command_line_spawn_close(&(SpawnedCtx){.spawned = &s_program});
    return code;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("programs", s_folder);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_folder));
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    memor.set(&(MemoriaCfg){.dst = &s_program, .val = 0, .bytes = sizeof(s_program)});
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

// ---- the box of a program ----

void test_a_box_has_the_folders_of_its_program_and_those_given(void)
{
    static const char *const s_reads[1] = {"/more/reads"};
    static const char *const s_writes[1] = {"/more/writes"};
    static const char *const s_runs[1] = {"/more/runs"};
    const PlatformBox more = {s_reads, 1u, s_writes, 1u, s_runs, 1u};
    char program[PATH_MAX_LEN];
    cli_unity_file(s_folder, "tool", "text");
    path_named(program, "tool");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, box_made(s_folder, program, "suite", &more, &s_box, &s_err_msg), s_why);
    // the tree, the folder of the program and that of its real file, and then the one given
    TEST_ASSERT_EQUAL_UINT(4u, s_box.box.read_count);
    TEST_ASSERT_EQUAL_STRING(s_folder, s_box.box.reads[0]);
    TEST_ASSERT_EQUAL_STRING("/more/reads", s_box.box.reads[3]);
    TEST_ASSERT_EQUAL_UINT(3u, s_box.box.write_count);
    CLI_TEST_ASSERT_CONTAINS("/build", s_box.box.writes[0]);
    CLI_TEST_ASSERT_CONTAINS("/plugin_cache/suite", s_box.box.writes[1]);
    TEST_ASSERT_EQUAL_STRING("/more/writes", s_box.box.writes[2]);
    TEST_ASSERT_EQUAL_UINT(3u, s_box.box.run_count);
    TEST_ASSERT_EQUAL_STRING("/more/runs", s_box.box.runs[2]);
    // the kernel takes a folder that is there alone
    TEST_ASSERT_TRUE(platform_folder_is(s_box.built));
    TEST_ASSERT_TRUE(platform_folder_is(s_box.cache));
}

void test_a_box_of_a_bare_name_runs_no_folder(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, box_made(s_folder, "tool", "suite", EMBED_NULL, &s_box, &s_err_msg), s_why);
    TEST_ASSERT_EQUAL_UINT(1u, s_box.box.read_count);
    TEST_ASSERT_EQUAL_UINT(2u, s_box.box.write_count);
    TEST_ASSERT_EQUAL_UINT(0u, s_box.box.run_count);
}

void test_a_box_that_does_not_fit_says_why(void)
{
    static char s_long[PATH_MAX_LEN];
    const char *folders[BOX_MORE + 1u] = {"a", "b", "c", "d", "e"};
    const PlatformBox lists[3] = {{.reads = folders, .read_count = BOX_MORE + 1u},
                                  {.writes = folders, .write_count = BOX_MORE + 1u},
                                  {.runs = folders, .run_count = BOX_MORE + 1u}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
        TEST_ASSERT_EQUAL_INT(0, box_made(s_folder, "tool", "suite", &lists[at], &s_box, &s_err_msg));
        TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    }
    // a tree, or a name, that leaves no room for what comes after it
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(0, box_made(s_long, "tool", "suite", EMBED_NULL, &s_box, &s_err_msg));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(0, box_made(s_folder, "tool", s_long, EMBED_NULL, &s_box, &s_err_msg));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
}

// ---- a program and its end ----

void test_a_program_gets_its_input_and_gives_its_output(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    char held[32];
    unsigned long long size = 0ULL;
    WordsErrMsgCtx start = start_of(words_of_input());
    start.priority = PLATFORM_PRIORITY_RUN;
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(
            1, (way == 0u) ? command_line_spawn_feed(&start) : command_line_spawn_piped_as(&start), s_why);
        TEST_ASSERT_EQUAL_INT(1, command_line_spawn_write(&(PipeHandleCtx){
                                     .pipe_handle = s_program.in, .bytes = "one line\n", .size = 9ULL}));
        command_line_spawn_input_close(&(SpawnedCtx){.spawned = &s_program});
        size = 0ULL;
        for (unsigned long long read = 1ULL; (read != 0ULL) && (size < sizeof(held)); size += read)
        {
            read = command_line_spawn_read(&(CapacityPipeHandleCtx){
                .pipe_handle = s_program.out, .piece = held + size, .capacity = sizeof(held) - size});
        }
        TEST_ASSERT_TRUE(size >= 9ULL);
        TEST_ASSERT_EQUAL_MEMORY("one line", held, 8u);
        TEST_ASSERT_EQUAL_INT64(0LL, program_ended());
    }
}

void test_a_program_that_waits_is_still_there_until_it_is_ended(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    long long code = 7LL;
    WordsErrMsgCtx start = start_of(words_of_wait());
    start.priority = PLATFORM_PRIORITY_GUEST;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_spawn_as(&start), s_why);
    TEST_ASSERT_EQUAL_INT(0, command_line_spawn_poll(&(SpawnedCtx){.spawned = &s_program, .code = &code}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, command_line_spawn_waiting(&(CapacityPipeHandleCtx){.pipe_handle = s_program.out}));
    system_calls_spawn_kill(&(ColsCtx){.spawned_read = &s_program});
    TEST_ASSERT_TRUE(program_ended() != 0LL);
}

void test_a_group_of_programs_ends_as_one(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    WordsErrMsgCtx start = start_of(words_of_wait());
    start.detached = 1;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_spawn(&start), s_why);
    system_calls_spawn_group_kill(&(ColsCtx){.spawned_read = &s_program});
    TEST_ASSERT_TRUE(program_ended() != 0LL);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_spawn(&start), s_why);
    command_line_spawn_group_end(&(GroupCtx){.group = s_program.group});
    // the end of a group asks on one system and forces on another. The kill after it ends the program on each
    system_calls_spawn_kill(&(ColsCtx){.spawned_read = &s_program});
    TEST_ASSERT_TRUE(program_ended() != 0LL);
}

void test_a_program_is_interrupted(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("an interrupt of Windows goes to each program of the console, the suite among them");
#else
    WordsErrMsgCtx start = start_of(words_of_wait());
    start.detached = 1;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_spawn(&start), s_why);
    TEST_ASSERT_EQUAL_INT(1, system_calls_spawn_interrupt(&(ColsCtx){.spawned_read = &s_program}));
    TEST_ASSERT_TRUE(program_ended() != 0LL);
#endif
}

void test_a_program_shares_the_console_of_the_suite(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if defined(_WIN32)
    static const char *const s_words[5] = {"cmd", "/c", "exit", "5", EMBED_NULL};
#else
    static const char *const s_words[4] = {"sh", "-c", "exit 5", EMBED_NULL};
#endif
    static const char *const s_none[2] = {"no-such-program-of-the-suite", EMBED_NULL};
    long long code = 0LL;
    TEST_ASSERT_EQUAL_INT_MESSAGE(
        1, command_line_spawn_share(&(WordsErrMsgSettingsCtx){.words = s_words, .err_msg = &s_err_msg, .code = &code}),
        s_why);
    TEST_ASSERT_EQUAL_INT64(5LL, code);
    TEST_ASSERT_EQUAL_INT(
        0, command_line_spawn_share(&(WordsErrMsgSettingsCtx){.words = s_none, .err_msg = &s_err_msg, .code = &code}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    PlatformStart start = {.words = s_words, .folder = s_folder, .err_msg = &s_err_msg};
    TEST_ASSERT_EQUAL_INT(1, platform_program_shared(&start, &code));
    start.folder = "/no/such/folder";
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&start, &code));
    unsigned int id = 0u;
    TEST_ASSERT_EQUAL_INT(0, system_calls_started_outside(&(WordsIdCtx){.words = s_none, .id = &id}));
}

void test_a_program_runs_in_a_terminal_until_its_end(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
    TEST_ASSERT_EQUAL_INT_MESSAGE(
        1,
        command_line_spawn_terminal(&(WordsErrMsgSpawnedCtx){
            .words = words_of_wait(), .err_msg = &s_err_msg, .spawned = &s_program, .cols = 80u, .rows = 24u}),
        s_why);
    TEST_ASSERT_EQUAL_INT(
        1, system_calls_spawn_terminal_resize(&(ColsCtx){.cols = 100u, .rows = 30u, .spawned_read = &s_program}));
    system_calls_spawn_terminal_hung_up(&(ColsCtx){.spawned_read = &s_program});
    system_calls_spawn_kill(&(ColsCtx){.spawned_read = &s_program});
    (void)command_line_spawn_wait(&(SpawnedCtx){.spawned = &s_program});
    command_line_spawn_terminal_close(&(SpawnedCtx){.spawned = &s_program});
}

// ---- the folders of the PATH ----

void test_the_folders_of_the_path_split_and_join(void)
{
    static char s_kept[QUERY_ENVIRONMENT_MAX_LEN];
    static char s_folders[3][PATH_MAX_LEN];
    static char s_long[PATH_MAX_LEN + 8];
    char joined[64];
    char value[64];
    const char separator = platform_list_separator();
    TEST_ASSERT_TRUE(platform_environment("PATH", s_kept, sizeof(s_kept)) != 0ULL);
    // an empty part between two separators is no folder
    VerbaLinea line = mmgr_line_over(value, sizeof(value));
    mmgr_line_put(&line, "one");
    mmgr_line_ch(&line, separator);
    mmgr_line_ch(&line, separator);
    mmgr_line_put(&line, "two");
    mmgr_line_ch(&line, separator);
    mmgr_line_put(&line, "three");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", value));
    const unsigned int all = command_line_path_folders(&(CapacityFoldersCtx){.capacity_u32 = 3u, .folders = s_folders});
    const unsigned int two = command_line_path_folders(&(CapacityFoldersCtx){.capacity_u32 = 2u, .folders = s_folders});
    command_line_path_join(&(PathCountSizeCtx){.path_out = joined,
                                               .count = 3u,
                                               .size = sizeof(joined),
                                               .folders_callback = (const char (*)[PATH_MAX_LEN])s_folders});
    const int parted = cellul.eq(&(CatenaFinitaCfg){.src = s_folders[0], .other = "one", .cap = 8u}) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = s_folders[2], .other = "three", .cap = 8u});
    cli_unity_pool_filled(g_platform_owner);
    const unsigned int none =
        command_line_path_folders(&(CapacityFoldersCtx){.capacity_u32 = 3u, .folders = s_folders});
    cli_unity_pool_emptied();
    // the list leaves out a folder past the room of a path
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", s_long));
    const unsigned int past =
        command_line_path_folders(&(CapacityFoldersCtx){.capacity_u32 = 3u, .folders = s_folders});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", ""));
    const unsigned int empty =
        command_line_path_folders(&(CapacityFoldersCtx){.capacity_u32 = 3u, .folders = s_folders});
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", s_kept));
    TEST_ASSERT_EQUAL_UINT(3u, all);
    TEST_ASSERT_TRUE(parted);
    TEST_ASSERT_EQUAL_UINT(2u, two);
    TEST_ASSERT_EQUAL_UINT(0u, none);
    TEST_ASSERT_EQUAL_UINT(0u, past);
    TEST_ASSERT_EQUAL_UINT(0u, empty);
    line = mmgr_line_over(value, sizeof(value));
    mmgr_line_put(&line, "one");
    mmgr_line_ch(&line, separator);
    mmgr_line_put(&line, "two");
    mmgr_line_ch(&line, separator);
    mmgr_line_put(&line, "three");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_STRING(value, joined);
}

#if defined(__linux__)
static int child_without_a_shared_program(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    long long code = 0LL;
    const PlatformStart start = {.words = s_words, .err_msg = &s_err_msg};
    return platform_program_shared(&start, &code) ? 1 : 0;
}
#endif

void test_a_shared_program_needs_a_pipe_and_a_process(void)
{
#if defined(__linux__)
    const CliUnityRefusal pipes = {.call = LINUX_CALL_PIPE2, .error = KERNEL_EMFILE};
    const CliUnityRefusal forks[2] = {{.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN},
#if defined(LINUX_CALL_FORK)
                                      {.call = LINUX_CALL_FORK, .error = KERNEL_EAGAIN}};
#else
                                      {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN}};
#endif
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&pipes, 1u, child_without_a_shared_program));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(forks, 2u, child_without_a_shared_program));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

#if defined(__linux__)
// 0 where no start of a program goes through, and each says why
static int child_without_a_start(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .err_msg = &s_err_msg};
    return (platform_program_started(&start, &s_program) || (s_err_msg.at == 0u)) ? 1 : 0;
}

static int child_without_a_terminal(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .err_msg = &s_err_msg};
    return (platform_program_terminal(&start, 80u, 24u, &s_program) || (s_err_msg.at == 0u)) ? 1 : 0;
}

// a terminal whose program cannot lead it: the program ends with 127
static int child_with_no_leader(void)
{
    static const char *const s_words[2] = {"true", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .err_msg = &s_err_msg};
    if (!platform_program_terminal(&start, 80u, 24u, &s_program))
    {
        return 1;
    }
    return (platform_program_waited(&s_program) == 127LL) ? 0 : 2;
}
#endif

void test_a_start_says_what_the_kernel_did_not_give(void)
{
#if defined(__linux__)
    static const CliUnityRefusal s_forks[2] = {{.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN},
#if defined(LINUX_CALL_FORK)
                                               {.call = LINUX_CALL_FORK, .error = KERNEL_EAGAIN}};
#else
                                               {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN}};
#endif
    // a program with no input of its own opens /dev/null, and a terminal opens its two ends and copies one of them
    static const CliUnityRefusal s_open = {.call = LINUX_CALL_OPENAT, .error = KERNEL_EMFILE};
    static const CliUnityRefusal s_copy = {.call = LINUX_CALL_FCNTL, .error = KERNEL_EMFILE};
    static const CliUnityRefusal s_lead = {.call = LINUX_CALL_SETSID, .error = KERNEL_EPERM};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(s_forks, 2u, child_without_a_start));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_open, 1u, child_without_a_start));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(s_forks, 2u, child_without_a_terminal));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_open, 1u, child_without_a_terminal));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_copy, 1u, child_without_a_terminal));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_lead, 1u, child_with_no_leader));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_process_gives_its_output_a_piece_at_a_time(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if defined(_WIN32)
    static const char *const s_words[] = {"cmd", "/c", "echo out", EMBED_NULL};
#else
    static const char *const s_words[] = {"/bin/sh", "-c", "echo out", EMBED_NULL};
#endif
    const PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_ALONE};
    PlatformProgram program;
    char piece[3] = "";
    TEST_ASSERT_EQUAL_INT(1, platform_program_started(&start, &program));
    unsigned long long got = 1ULL;
    unsigned long long total = 0ULL;
    while ((got != 0ULL) && (total < sizeof(piece)))
    {
        got = query_process_read(&(QueryProcessPieceCtx){
            .process = &program, .piece = piece + total, .capacity_u64 = sizeof(piece) - total});
        total += got;
    }
    const long long code = platform_program_waited(&program);
    platform_program_closed(&program);
    TEST_ASSERT_EQUAL_UINT64(3ULL, total);
    TEST_ASSERT_EQUAL_MEMORY("out", piece, 3u);
    (void)code;
}

void test_the_clock_has_one_time_in_each_of_its_units(void)
{
    const unsigned long long first = clock_milliseconds();
    const unsigned long long between = clock_microseconds();
    const unsigned long long last = clock_milliseconds();
    TEST_ASSERT_TRUE((first <= (between / 1000ULL)) && ((between / 1000ULL) <= last));
}

#if defined(__linux__)
// a program with no folder of its own has no box for the programs that it starts
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    const int made = box_made(s_folder, "/bin/sh", "suite", EMBED_NULL, &s_box, &err_msg);
    return (!made && (mmgr_line_finish(&err_msg) != 0ULL)) ? 0 : 1;
}
#endif

void test_a_program_with_no_folder_makes_no_box(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}
