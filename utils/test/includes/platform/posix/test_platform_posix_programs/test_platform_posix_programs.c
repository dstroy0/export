// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_posix_programs.c: the cases of a program that starts on the POSIX systems, and of a start that fails
// (includes/platform/posix/platform_posix_programs.c). A start that fails gives its reason, and no exit code
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"

// the rounds of the race between a script that a thread writes and the forks of another thread
#define RACE_ROUNDS 60u

static char s_folder[PATH_MAX_LEN];
static char s_script[PATH_MAX_LEN];
static char s_why[256];
static embed_atomic_u32 s_racing;
static embed_atomic_u32 s_raced;

// the script `name` of the folder of the suite with `text`, which each user can run: its path in s_script
static void script_written(const char *name, const char *text)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = s_script);
    const embed_word bytes = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 4096u});
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_script, text, bytes));
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode_set(s_script, 0755u));
}

// The program of `words` in `folder` run to its end: 1 with its exit code in `code`, or 0 with the reason in s_why and its
// error in `refusal`
static int program_ran(const char *const *words, const char *folder, long long *code, PlatformRefusal *refusal)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    PlatformStart start = {.words = words, .folder = folder, .output = PLATFORM_OUTPUT_NONE, .err_msg = &why};
    start.refusal = refusal;
    PlatformProgram program;
    const int started = platform_program_started(&start, &program);
    (void)mmgr_line_finish(&why);
    if (started)
    {
        *code = platform_program_waited(&program);
        platform_program_closed(&program);
    }
    return started;
}

// A process that holds the script open to write for `milliseconds`: its number. A fork that another thread makes as this
// process writes the script holds it in the same way
static kernel_pid holder_started(unsigned long long milliseconds)
{
    const int held = kernel_open(s_script, KERNEL_O_WRONLY | KERNEL_O_CLOEXEC, 0u);
    TEST_ASSERT_TRUE(held >= 0);
    const kernel_pid holder = kernel_fork();
    if (holder == 0)
    {
        platform_paused(milliseconds);
        kernel_exit(0);
    }
    TEST_ASSERT_TRUE(holder > 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(held));
    return holder;
}

// programs that start one after another, each through a fork that has each descriptor of this process for a moment
static void forks_ran(void *context)
{
    (void)context;
    static const char *const s_words[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    while (EMBED_ATOMIC_LOAD(&s_racing) != 0u)
    {
        (void)platform_program_run(s_words, "/dev/null");
    }
    EMBED_ATOMIC_STORE(&s_raced, 1u);
}

static void thread_awaited(void)
{
    while (EMBED_ATOMIC_LOAD(&s_raced) == 0u)
    {
        platform_paused(1ULL);
    }
}

static char s_said[4096];

// the program of `start` started, with its reason in s_why where it does not
static int begun(PlatformStart *start, PlatformProgram *program)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    start->err_msg = &why;
    const int started = platform_program_started(start, program);
    (void)mmgr_line_finish(&why);
    return started;
}

// the pipe end `handle` read to its end into s_said
static const char *said(unsigned long long handle)
{
    unsigned long long at = 0ULL;
    unsigned long long got = 1ULL;
    while ((got != 0ULL) && (at < (sizeof(s_said) - 1u)))
    {
        got = platform_program_read(handle, s_said + at, sizeof(s_said) - 1u - at);
        at += got;
    }
    s_said[at] = '\0';
    return s_said;
}

// the output of `program` read until it has `text`, or to its end: 1 where the text came
static int said_until(const PlatformProgram *program, const char *text)
{
    unsigned long long at = 0ULL;
    unsigned long long got = 1ULL;
    int found = 0;
    while (!found && (got != 0ULL) && (at < (sizeof(s_said) - 1u)))
    {
        got = platform_program_read(program->out, s_said + at, sizeof(s_said) - 1u - at);
        at += got;
        s_said[at] = '\0';
        found =
            cellul.find(&(CatenaFinitaCfg){.src = s_said, .cap = sizeof(s_said), .other = text, .other_cap = 64u}) !=
            EMBED_NULL;
    }
    return found;
}

// the program of `start` run to its end with its output in s_said: its exit code
static long long code_of(PlatformStart *start)
{
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, begun(start, &program), s_why);
    (void)said(program.out);
    const long long code = platform_program_waited(&program);
    platform_program_closed(&program);
    return code;
}
#endif

void setUp(void)
{
    cli_unity_begun();
#if !defined(_WIN32)
    cli_unity_folder("programs", s_folder);
#endif
}

void tearDown(void)
{
}

void test_a_program_gives_its_exit_code(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    long long code = -5LL;
    const char *const words[] = {s_script, EMBED_NULL};
    script_written("whole", "#!/bin/sh\nexit 0\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, program_ran(words, EMBED_NULL, &code, EMBED_NULL), s_why);
    TEST_ASSERT_EQUAL_INT64(0LL, code);
    script_written("seven", "#!/bin/sh\nexit 7\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, program_ran(words, s_folder, &code, EMBED_NULL), s_why);
    TEST_ASSERT_EQUAL_INT64(7LL, code);
    script_written("signal", "#!/bin/sh\nkill -9 $$\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, program_ran(words, EMBED_NULL, &code, EMBED_NULL), s_why);
    TEST_ASSERT_EQUAL_INT64(-1LL, code);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_that_cannot_run_gives_the_error_and_no_code(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    long long code = -5LL;
    PlatformRefusal refusal = {0};
    // no file of the name, with the refusal asked for and without it
    const char *const absent[] = {"/none/of/this/name", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, program_ran(absent, EMBED_NULL, &code, &refusal));
    TEST_ASSERT_EQUAL_UINT64(KERNEL_ENOENT, refusal.code);
    TEST_ASSERT_EQUAL_INT(0, program_ran(absent, EMBED_NULL, &code, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("the program could not be run, error 2", s_why);
    const char *const unnamed[] = {"no_program_of_this_name", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, program_ran(unnamed, EMBED_NULL, &code, &refusal));
    TEST_ASSERT_EQUAL_UINT64(KERNEL_ENOENT, refusal.code);
    // a folder that is not there
    const char *const words[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, program_ran(words, "/none/of/this/name", &code, &refusal));
    TEST_ASSERT_EQUAL_UINT64(KERNEL_ENOENT, refusal.code);
    // a file that no user can run, by its path and along PATH, where a later folder has no such file
    script_written("closed", "#!/bin/sh\nexit 0\n");
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode_set(s_script, 0644u));
    const char *const closed[] = {s_script, EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, program_ran(closed, EMBED_NULL, &code, &refusal));
    TEST_ASSERT_EQUAL_UINT64(KERNEL_EACCES, refusal.code);
    char before[4096];
    TEST_ASSERT_TRUE(platform_environment("PATH", before, sizeof(before)) != 0ULL);
    char folders[PATH_MAX_LEN + 32u];
    VerbaLinea line = mmgr_line_over(folders, sizeof(folders));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, ":/none/of/this/name");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("PATH", folders));
    const char *const named[] = {"closed", EMBED_NULL};
    const int started = program_ran(named, EMBED_NULL, &code, &refusal);
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("PATH", before));
    TEST_ASSERT_EQUAL_INT(0, started);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_EACCES, refusal.code);
    TEST_ASSERT_EQUAL_INT64(-5LL, code);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_script_that_is_open_to_write_runs_once_it_closes(void)
{
#if defined(__linux__)
    long long code = -5LL;
    PlatformRefusal refusal = {0};
    const char *const words[] = {s_script, EMBED_NULL};
    script_written("held", "#!/bin/sh\nexit 0\n");
    int status = 0;
    kernel_pid holder = holder_started(60ULL);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, program_ran(words, EMBED_NULL, &code, &refusal), s_why);
    TEST_ASSERT_EQUAL_INT64(0LL, code);
    TEST_ASSERT_EQUAL_INT((int)holder, (int)kernel_waitpid(holder, &status, 0));
    // one that stays open is a start that failed, with the reason of the kernel
    holder = holder_started(60000ULL);
    const int started = program_ran(words, EMBED_NULL, &code, &refusal);
    TEST_ASSERT_EQUAL_INT(0, kernel_kill(holder, KERNEL_SIGKILL));
    TEST_ASSERT_EQUAL_INT((int)holder, (int)kernel_waitpid(holder, &status, 0));
    TEST_ASSERT_EQUAL_INT(0, started);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_ETXTBSY, refusal.code);
#else
    TEST_IGNORE_MESSAGE("a kernel that runs a file that is open to write");
#endif
}

void test_a_script_runs_beside_a_thread_that_starts_programs(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    EMBED_ATOMIC_STORE(&s_racing, 1u);
    EMBED_ATOMIC_STORE(&s_raced, 0u);
    TEST_ASSERT_EQUAL_INT(1, platform_thread_started(forks_ran, EMBED_NULL));
    unsigned int whole = 0u;
    for (unsigned int round = 0u; round < RACE_ROUNDS; round += 1u)
    {
        long long code = -5LL;
        const char *const words[] = {s_script, EMBED_NULL};
        script_written("raced", "#!/bin/sh\nexit 0\n");
        whole += (program_ran(words, EMBED_NULL, &code, EMBED_NULL) && (code == 0LL)) ? 1u : 0u;
    }
    EMBED_ATOMIC_STORE(&s_racing, 0u);
    thread_awaited();
    TEST_ASSERT_EQUAL_UINT(RACE_ROUNDS, whole);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_gets_its_input_its_output_and_its_errors_alone(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    // a file, a file of a stream, a second number of it, a folder, a socket that listens and one that it accepted
    script_written("open", "text");
    KernelAddressIp address;
    TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 0u, &address));
    const int listening = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(listening, &address, sizeof(address)));
    TEST_ASSERT_EQUAL_INT(0, kernel_listen(listening, 1));
    kernel_socklen length = sizeof(address);
    TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(listening, &address, &length));
    const int calling = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_connect(calling, &address, sizeof(address)));
    PlatformFile *const stream = platform_file_open(s_script, "r+");
    TEST_ASSERT_NOT_NULL(stream);
    const int plain = kernel_open(s_script, KERNEL_O_RDWR, 0u);
    const int held[] = {plain, kernel_dup(plain), kernel_open(s_folder, KERNEL_O_RDONLY, 0u), listening, calling,
                        kernel_accept(listening, EMBED_NULL, EMBED_NULL)};
    for (unsigned int each = 0u; each < (sizeof(held) / sizeof(held[0])); each += 1u)
    {
        TEST_ASSERT_TRUE(held[each] > KERNEL_STDERR);
        TEST_ASSERT_EQUAL_INT(KERNEL_FD_CLOEXEC, kernel_fcntl(held[each], KERNEL_F_GETFD, 0L));
    }
    // The shell exits with the first number past 2 that it can read from, and with 0 where it has none. A shell keeps
    // numbers of its own from 10 on
    static const char *const s_words[] = {
        "/bin/sh", "-c", "for n in 3 4 5 6 7 8 9; do if ( : <&$n ) 2>/dev/null; then exit $n; fi; done; exit 0", EMBED_NULL};
    static const unsigned int s_outputs[] = {PLATFORM_OUTPUT_APART, PLATFORM_OUTPUT_JOINED, PLATFORM_OUTPUT_ALONE,
                                             PLATFORM_OUTPUT_NONE, PLATFORM_OUTPUT_OWN};
    for (unsigned int each = 0u; each < ((sizeof(s_outputs) / sizeof(s_outputs[0])) * 2u); each += 1u)
    {
        VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
        const PlatformStart start = {.words = s_words,
                                     .output = s_outputs[each / 2u],
                                     .input_piped = (int)(each % 2u),
                                     .suspended = (each == 3u) ? 1 : 0,
                                     .err_msg = &why};
        PlatformProgram program;
        TEST_ASSERT_EQUAL_INT(1, platform_program_started(&start, &program));
        platform_program_resumed(&program);
        const long long code = platform_program_waited(&program);
        platform_program_closed(&program);
        TEST_ASSERT_EQUAL_INT64(0LL, code);
    }
    TEST_ASSERT_EQUAL_INT(0, (int)platform_program_run(s_words, "/dev/null"));
    long long code = -5LL;
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const PlatformStart shared = {.words = s_words, .err_msg = &why};
    TEST_ASSERT_EQUAL_INT(1, platform_program_shared(&shared, &code));
    TEST_ASSERT_EQUAL_INT64(0LL, code);
    TEST_ASSERT_EQUAL_INT(0, platform_file_close(stream));
    for (unsigned int each = 0u; each < (sizeof(held) / sizeof(held[0])); each += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, kernel_close(held[each]));
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_descriptor_given_to_itself_goes_to_a_program(void)
{
#if !defined(_WIN32)
    script_written("same", "text");
    const int file = kernel_open(s_script, KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_EQUAL_INT(KERNEL_FD_CLOEXEC, kernel_fcntl(file, KERNEL_F_GETFD, 0L));
    TEST_ASSERT_EQUAL_INT(file, kernel_dup2(file, file));
    TEST_ASSERT_EQUAL_INT(0, kernel_fcntl(file, KERNEL_F_GETFD, 0L));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(file));
    TEST_ASSERT_EQUAL_INT(-1, kernel_dup2(file, file));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_that_ended_before_it_was_let_go_ends_nothing_else(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    // the signal at its default, which ends the process
    (void)kernel_signal(KERNEL_SIGPIPE, KERNEL_SIG_DFL);
    static const char *const s_words[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE, .suspended = 1, .err_msg = &why};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(1, platform_program_started(&start, &program));
    platform_program_killed(&program);
    // the kernel closes the pipe of the child as the child ends
    platform_paused(100ULL);
    platform_program_resumed(&program);
    TEST_ASSERT_EQUAL_INT64(-1LL, platform_program_waited(&program));
    platform_program_closed(&program);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_socket_that_the_service_manager_handed_goes_to_no_program(void)
{
#if defined(__linux__)
    // this process as systemd starts one: the socket at 3 with no mark, and the two variables that name the process
    const int before = kernel_fcntl(3, KERNEL_F_GETFD, 0L);
    const int kept = (before >= 0) ? kernel_dup(3) : -1;
    const int made = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    TEST_ASSERT_TRUE(made >= 0);
    TEST_ASSERT_EQUAL_INT(3, kernel_dup2(made, 3));
    char own[32];
    VerbaLinea line = mmgr_line_over(own, sizeof(own));
    mmgr_line_decimal(&line, platform_process_id(), 1u);
    (void)mmgr_line_finish(&line);
    static const char *const s_words[] = {"/bin/sh", "-c", "if ( : <&3 ) 2>/dev/null; then exit 3; fi; exit 0", EMBED_NULL};
    int listening = 0;
    // a socket for another process, and more than one, are not for this one
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_PID", "1"));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_FDS", "1"));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_handed(&listening));
    TEST_ASSERT_EQUAL_INT(-1, listening);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_PID", own));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_FDS", "2"));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_handed(&listening));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_FDS", "1"));
    // with no mark, the shell reads from the socket that it got
    TEST_ASSERT_EQUAL_INT(3, (int)platform_program_run(s_words, "/dev/null"));
    TEST_ASSERT_EQUAL_INT(1, platform_socket_handed(&listening));
    TEST_ASSERT_EQUAL_INT(3, listening);
    TEST_ASSERT_EQUAL_INT(KERNEL_FD_CLOEXEC, kernel_fcntl(3, KERNEL_F_GETFD, 0L));
    TEST_ASSERT_EQUAL_INT(0, (int)platform_program_run(s_words, "/dev/null"));
    // the variables with nothing open at 3
    TEST_ASSERT_EQUAL_INT(0, kernel_close(3));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_handed(&listening));
    TEST_ASSERT_EQUAL_INT(-1, listening);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_PID", ""));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("LISTEN_FDS", ""));
    if (made != 3)
    {
        TEST_ASSERT_EQUAL_INT(0, kernel_close(made));
    }
    if (kept >= 0)
    {
        TEST_ASSERT_EQUAL_INT(3, kernel_dup2(kept, 3));
        TEST_ASSERT_EQUAL_INT(0, kernel_fcntl(3, KERNEL_F_SETFD, (long)before));
        TEST_ASSERT_EQUAL_INT(0, kernel_close(kept));
    }
#elif defined(__APPLE__)
    // launchd did not start this process with a socket
    int listening = 0;
    TEST_ASSERT_EQUAL_INT(0, platform_socket_handed(&listening));
    TEST_ASSERT_EQUAL_INT(-1, listening);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_the_output_and_the_errors_go_where_the_start_sends_them(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_words[] = {"/bin/sh", "-c", "echo one; echo two >&2", EMBED_NULL};
    PlatformProgram program;
    PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_APART};
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_EQUAL_STRING("one\n", said(program.out));
    TEST_ASSERT_EQUAL_STRING("two\n", said(program.err));
    TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
    platform_program_closed(&program);
    start.output = PLATFORM_OUTPUT_JOINED;
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    TEST_ASSERT_EQUAL_STRING("one\ntwo\n", s_said);
    start.output = PLATFORM_OUTPUT_ALONE;
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    TEST_ASSERT_EQUAL_STRING("one\n", s_said);
    script_written("output", "before, and longer than what comes");
    start.output = PLATFORM_OUTPUT_FILE;
    start.output_path = s_script;
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    const int file = kernel_open(s_script, KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_EQUAL_INT(8, (int)kernel_read(file, s_said, sizeof(s_said)));
    TEST_ASSERT_EQUAL_MEMORY("one\ntwo\n", s_said, 8u);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(file));
    // a file that no start can make, and none
    PlatformRefusal refusal = {0};
    start.refusal = &refusal;
    start.output_path = "/none/of/this/name";
    TEST_ASSERT_EQUAL_INT(0, begun(&start, &program));
    TEST_ASSERT_EQUAL_UINT(PLATFORM_REFUSED_ENDS, refusal.stage);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_ENOENT, refusal.code);
    start.output_path = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, begun(&start, &program));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_the_input_of_a_program_comes_from_its_pipe(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_words[] = {"/bin/cat", EMBED_NULL};
    PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_ALONE, .input_piped = 1};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    char piece[16];
    int ended = 1;
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_waiting(program.out));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_read_ready(program.out, piece, sizeof(piece), &ended));
    TEST_ASSERT_EQUAL_INT(0, ended);
    TEST_ASSERT_EQUAL_INT(1, platform_program_written(program.in, "words", 5ULL));
    unsigned long long got = 0ULL;
    for (unsigned int tried = 0u; (got == 0ULL) && (tried < 5000u); tried += 1u)
    {
        platform_paused(1ULL);
        got = platform_program_waiting(program.out);
    }
    TEST_ASSERT_EQUAL_UINT64(5ULL, got);
    TEST_ASSERT_EQUAL_UINT64(5ULL, platform_program_read_ready(program.out, piece, sizeof(piece), &ended));
    TEST_ASSERT_EQUAL_MEMORY("words", piece, 5u);
    platform_program_input_closed(&program);
    platform_program_input_closed(&program);
    TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
    // the end of a pipe is ready to read, and the read then tells it
    TEST_ASSERT_TRUE(platform_program_waiting(program.out) != 0ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_read_ready(program.out, piece, sizeof(piece), &ended));
    TEST_ASSERT_EQUAL_INT(1, ended);
    platform_program_closed(&program);
    // no end is at its end, and it takes nothing
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_read_ready(0ULL, piece, sizeof(piece), &ended));
    TEST_ASSERT_EQUAL_INT(1, ended);
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_read(0ULL, piece, sizeof(piece)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_waiting(0ULL));
    TEST_ASSERT_EQUAL_INT(0, platform_program_written(0ULL, "words", 5ULL));
    // a program that reads nothing and ended takes no more
    static const char *const s_ends[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    start.words = s_ends;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
    TEST_ASSERT_EQUAL_INT(0, platform_program_written(program.in, "words", 5ULL));
    platform_program_closed(&program);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_has_the_settings_the_folder_and_the_priority_of_its_start(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_words[] = {"/bin/sh", "-c", "echo \"$EXPORT_ONE ${EXPORT_GONE-none}\"; pwd", EMBED_NULL};
    static const PlatformSetting s_settings[] = {{"EXPORT_ONE", "two"}, {"EXPORT_GONE", EMBED_NULL}};
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("EXPORT_ONE", "one"));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("EXPORT_GONE", "here"));
    PlatformStart start = {.words = s_words, .folder = "/", .output = PLATFORM_OUTPUT_ALONE};
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    TEST_ASSERT_EQUAL_STRING("one here\n/\n", s_said);
    start.settings = s_settings;
    start.setting_count = 2u;
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    TEST_ASSERT_EQUAL_STRING("two none\n/\n", s_said);
    // a start that answers has its level, and the program waits for its input while the suite reads the level
    static const char *const s_waits[] = {"/bin/cat", EMBED_NULL};
    PlatformStart level = {.words = s_waits, .output = PLATFORM_OUTPUT_NONE, .input_piped = 1, .processor_mask = 1ULL};
    static const unsigned int s_levels[] = {PLATFORM_PRIORITY_IDLE, PLATFORM_PRIORITY_GUEST, PLATFORM_PRIORITY_WORK};
    int nice[3] = {0, 0, 0};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        PlatformProgram program;
        level.priority = s_levels[at];
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, begun(&level, &program), s_why);
        nice[at] = kernel_getpriority(KERNEL_PRIO_PROCESS, (int)program.process);
        platform_program_input_closed(&program);
        TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
        platform_program_closed(&program);
    }
    // the suite can have a level of its own, which its programs take, and a start lowers it and raises it never
    const int own = kernel_getpriority(KERNEL_PRIO_PROCESS, 0);
    TEST_ASSERT_EQUAL_INT(19, nice[0]);
    TEST_ASSERT_EQUAL_INT((own > 10) ? own : 10, nice[1]);
    TEST_ASSERT_EQUAL_INT(own, nice[2]);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_start_with_no_words_refuses(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_none[] = {EMBED_NULL};
    PlatformRefusal refusal = {0};
    PlatformStart start = {.words = s_none, .refusal = &refusal};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(0, begun(&start, &program));
    TEST_ASSERT_EQUAL_UINT(PLATFORM_REFUSED_START, refusal.stage);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_EINVAL, refusal.code);
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    start.err_msg = &why;
    long long code = -5LL;
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&start, &code));
    TEST_ASSERT_EQUAL_INT64(-5LL, code);
    // a program that is not there, and a folder that is not there
    static const char *const s_absent[] = {"/none/of/this/name", EMBED_NULL};
    start.words = s_absent;
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&start, &code));
    TEST_ASSERT_EQUAL_INT64(-5LL, code);
    start.folder = "/none/of/this/name";
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&start, &code));
    TEST_ASSERT_EQUAL_INT64(-5LL, code);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_the_end_of_a_program_is_there_to_read_once(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_waits[] = {"/bin/sleep", "60", EMBED_NULL};
    static const char *const s_five[] = {"/bin/sh", "-c", "exit 5", EMBED_NULL};
    PlatformStart start = {.words = s_waits, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    PlatformEnding ending = {0};
    long long code = -5LL;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_EQUAL_INT(0, platform_program_polled(&program, &code));
    TEST_ASSERT_EQUAL_INT(0, platform_program_ended_within(&program, 2000ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_program_interrupted(&program));
    TEST_ASSERT_EQUAL_INT(1, platform_program_ended_within(&program, PLATFORM_WAIT_FOREVER));
    TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
    TEST_ASSERT_EQUAL_INT(1, ending.signaled);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_SIGINT, ending.code);
    TEST_ASSERT_EQUAL_INT(1, platform_program_ended_within(&program, 0ULL));
    TEST_ASSERT_EQUAL_INT(0, platform_program_ending(&program, &ending));
    TEST_ASSERT_EQUAL_INT64(-1LL, platform_program_waited(&program));
    TEST_ASSERT_EQUAL_INT(1, platform_program_polled(&program, &code));
    TEST_ASSERT_EQUAL_INT64(-1LL, code);
    platform_program_closed(&program);
    start.words = s_five;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
    TEST_ASSERT_EQUAL_INT(0, ending.signaled);
    TEST_ASSERT_EQUAL_UINT64(5ULL, ending.code);
    platform_program_closed(&program);
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    for (unsigned int tried = 0u; !platform_program_polled(&program, &code) && (tried < 5000u); tried += 1u)
    {
        platform_paused(1ULL);
    }
    TEST_ASSERT_EQUAL_INT64(5LL, code);
    platform_program_closed(&program);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_let_go_before_its_end_leaves_no_child(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_short[] = {"/bin/sleep", "0.05", EMBED_NULL};
    PlatformStart start = {.words = s_short, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    const kernel_pid child = (kernel_pid)program.process;
    platform_program_closed(&program);
    TEST_ASSERT_EQUAL_UINT64(0ULL, program.process);
    KernelChild ended;
    for (unsigned int tried = 0u; (kernel_kill(child, 0) == 0) && (tried < 5000u); tried += 1u)
    {
        platform_paused(1ULL);
        // a record of no program lets each child that ended go
        platform_program_closed(&program);
    }
    TEST_ASSERT_EQUAL_INT(
        -1, kernel_waitid(KERNEL_P_PID, (kernel_id)child, &ended, KERNEL_WEXITED | KERNEL_WNOHANG | KERNEL_WNOWAIT));
    platform_program_group_ended(0ULL);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_tree_of_programs_ends_whole(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_tree[] = {"/bin/sh", "-c", "sleep 60 & echo up; wait", EMBED_NULL};
    static const char *const s_deaf[] = {"/bin/sh", "-c", "trap '' TERM; sleep 60 & echo up; while :; do wait; done",
                                         EMBED_NULL};
    PlatformStart start = {.words = s_tree, .output = PLATFORM_OUTPUT_ALONE, .detached = 1};
    PlatformProgram program;
    PlatformEnding ending = {0};
    // its group asked to end, and its group ended
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
        TEST_ASSERT_TRUE(said_until(&program, "up\n"));
        platform_program_tree_ended(0ULL);
        if (way == 0u)
        {
            platform_program_tree_ended(program.id);
        }
        else
        {
            platform_program_group_killed(&program);
        }
        // the pipe ends once the sleep that holds it ends too
        (void)said(program.out);
        TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
        TEST_ASSERT_EQUAL_INT(1, ending.signaled);
        TEST_ASSERT_EQUAL_UINT64((way == 0u) ? KERNEL_SIGTERM : KERNEL_SIGKILL, ending.code);
        platform_program_closed(&program);
    }
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_TRUE(said_until(&program, "up\n"));
    unsigned long long microseconds = ~0ULL;
    const int timed = platform_program_processor_time(&program, &microseconds);
    const unsigned long long forced = platform_program_tree_stopped(&program, 5000000ULL, 1u);
    (void)said(program.out);
    TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
    platform_program_closed(&program);
    start.words = s_deaf;
    TEST_ASSERT_EQUAL_INT(1, begun(&start, &program));
    TEST_ASSERT_TRUE(said_until(&program, "up\n"));
    const unsigned long long forced_deaf = platform_program_tree_stopped(&program, 150000ULL, 1u);
    (void)said(program.out);
    TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
    TEST_ASSERT_EQUAL_INT(1, ending.signaled);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_SIGKILL, ending.code);
    platform_program_closed(&program);
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(1, timed);
    TEST_ASSERT_TRUE(microseconds < 60000000ULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, forced);
    TEST_ASSERT_EQUAL_UINT64(2ULL, forced_deaf);
#else
    (void)timed;
    (void)forced;
    (void)forced_deaf;
#endif
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_program_has_a_terminal_of_the_size_that_it_gets(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_words[] = {"/bin/sh", "-c", "stty size; read line; stty size; echo \"got $line\"",
                                          EMBED_NULL};
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    PlatformStart start = {.words = s_words, .folder = "/", .err_msg = &why};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(1, platform_program_terminal(&start, 80u, 24u, &program));
    TEST_ASSERT_TRUE(said_until(&program, "24 80"));
    // a terminal has two columns and two rows at least, and what a short counts at most
    TEST_ASSERT_EQUAL_INT(1, platform_program_terminal_sized(&program, 0u, 100000u));
    TEST_ASSERT_EQUAL_INT(1, platform_program_written(program.in, "word\n", 5ULL));
    TEST_ASSERT_TRUE(said_until(&program, "got word"));
    TEST_ASSERT_NOT_NULL(
        cellul.find(&(CatenaFinitaCfg){.src = s_said, .cap = sizeof(s_said), .other = "32767 2", .other_cap = 16u}));
    TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
    platform_program_terminal_closed(&program);
    platform_program_closed(&program);
    TEST_ASSERT_EQUAL_INT(0, platform_program_terminal_sized(&program, 80u, 24u));
    // the shell of a terminal that hangs up ends
    static const char *const s_waits[] = {"/bin/sh", "-c", "echo up; sleep 60", EMBED_NULL};
    PlatformEnding ending = {0};
    start.words = s_waits;
    TEST_ASSERT_EQUAL_INT(1, platform_program_terminal(&start, 80u, 24u, &program));
    TEST_ASSERT_TRUE(said_until(&program, "up"));
    platform_program_terminal_hung_up(&program);
    TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
    TEST_ASSERT_EQUAL_INT(1, ending.signaled);
    TEST_ASSERT_EQUAL_UINT64(KERNEL_SIGHUP, ending.code);
    platform_program_closed(&program);
    // a program that is not there, and a folder that is not there
    static const char *const s_absent[] = {"/none/of/this/name", EMBED_NULL};
    start.words = s_absent;
    TEST_ASSERT_EQUAL_INT(1, platform_program_terminal(&start, 80u, 24u, &program));
    TEST_ASSERT_EQUAL_INT64(127LL, platform_program_waited(&program));
    platform_program_closed(&program);
    start.folder = "/none/of/this/name";
    TEST_ASSERT_EQUAL_INT(1, platform_program_terminal(&start, 80u, 24u, &program));
    TEST_ASSERT_EQUAL_INT64(127LL, platform_program_waited(&program));
    platform_program_closed(&program);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_process_in_the_remote_mode_starts_its_link_alone(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    // the mode has no end, and a child of the suite takes it
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        static const char *const s_words[] = {"/bin/sh", "-c", "exit 0", EMBED_NULL};
        VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
        PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE, .err_msg = &why};
        PlatformProgram program;
        long long code = -5LL;
        platform_programs_closed();
        int refused = !platform_programs_open() && !platform_program_started(&start, &program);
        refused = refused && !platform_program_shared(&start, &code) &&
                  !platform_program_terminal(&start, 80u, 24u, &program);
        refused = refused && (platform_program_run(s_words, "/dev/null") == -1L);
        start.link = 1;
        const int linked = platform_program_started(&start, &program) && (platform_program_waited(&program) == 0LL);
        kernel_exit((refused ? 1 : 0) + (linked ? 2 : 0));
    }
    int status = 0;
    TEST_ASSERT_EQUAL_INT((int)child, (int)kernel_waitpid(child, &status, 0));
    TEST_ASSERT_TRUE(KERNEL_WIFEXITED(status));
    TEST_ASSERT_EQUAL_INT(3, KERNEL_WEXITSTATUS(status));
    TEST_ASSERT_EQUAL_INT(1, platform_programs_open());
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if defined(__linux__) && CLI_UNITY_CALLS_SWEPT
// The output and the code of a child that ended, read where a signal can break each call once. The child runs no other
// program, as the filter of the calls would end that one
static int broken_read(void)
{
    static const char s_bytes[] = "the whole output";
    const unsigned long long size = sizeof(s_bytes) - 1u;
    int ends[2];
    if (kernel_pipe2(ends, KERNEL_O_CLOEXEC) != 0)
    {
        return 0;
    }
    const unsigned long long written =
        platform_program_written((unsigned long long)ends[1] + 1ULL, s_bytes, size) ? 1ULL : 0ULL;
    (void)kernel_close(ends[1]);
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(7);
    }
    PlatformProgram program = {.process = (unsigned long long)child, .id = (unsigned long long)child};
    program.out = (unsigned long long)ends[0] + 1ULL;
    char held[64];
    const unsigned long long got = platform_program_read(program.out, held, sizeof(held));
    const unsigned long long past = platform_program_read(program.out, held + got, sizeof(held) - got);
    const long long code = platform_program_waited(&program);
    platform_program_closed(&program);
    return !written || (got != size) || (past != 0ULL) || (code != 7LL) ||
           (memor.cmp(&(MemoriaCfg){.src = held, .other = s_bytes, .bytes = (embed_word)size}) != 0);
}
#endif

void test_a_signal_cuts_no_output_of_a_program_short(void)
{
#if defined(__linux__) && CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EINTR, broken_read);
#else
    TEST_IGNORE_MESSAGE("the suites break one call on Linux on x86-64 alone");
#endif
}

void test_a_program_whose_settings_do_not_fit_does_not_start(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    static const char *const s_words[] = {"/bin/sh", "-c", "echo ${#EXPORT_A} ${#EXPORT_B}", EMBED_NULL};
    static char s_value[30001];
    memor.set(&(MemoriaCfg){.dst = s_value, .val = 'v', .bytes = sizeof(s_value) - 1u});
    const PlatformSetting settings[3] = {{"EXPORT_A", s_value}, {"EXPORT_B", s_value}, {"EXPORT_C", s_value}};
    // two of them fit the 64 KiB of the settings, and the program has both whole
    PlatformStart start = {
        .words = s_words, .output = PLATFORM_OUTPUT_ALONE, .settings = settings, .setting_count = 2u};
    TEST_ASSERT_EQUAL_INT64(0LL, code_of(&start));
    TEST_ASSERT_EQUAL_STRING("30000 30000\n", s_said);
    // three of them do not, and no program starts with a part of its settings
    PlatformProgram program;
    PlatformRefusal refusal = {0};
    start.setting_count = 3u;
    start.refusal = &refusal;
    TEST_ASSERT_EQUAL_INT(0, begun(&start, &program));
    TEST_ASSERT_EQUAL_UINT64(KERNEL_E2BIG, refusal.code);
    start.refusal = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, begun(&start, &program));
    TEST_ASSERT_EQUAL_STRING("the program could not be run, error 7", s_why);
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    long long code = -5LL;
    start.err_msg = &why;
    TEST_ASSERT_EQUAL_INT(0, platform_program_shared(&start, &code));
    TEST_ASSERT_EQUAL_INT64(-5LL, code);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if defined(__linux__)
// more entries than the environment of a program has places for, in a child of their own
static int child_of_many_entries(void)
{
    static const char *const s_words[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    static char s_one[] = "EXPORT_MANY=1";
    static char *s_list[4098];
    for (unsigned int at = 0u; at < 4097u; at += 1u)
    {
        s_list[at] = s_one;
    }
    if (!kernel_environment_started(s_list))
    {
        return 1;
    }
    PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    PlatformRefusal refusal = {0};
    start.refusal = &refusal;
    if (begun(&start, &program) || (refusal.code != KERNEL_E2BIG))
    {
        return 2;
    }
    // one entry less fits
    s_list[4096] = EMBED_NULL;
    return (kernel_environment_started(s_list) && (code_of(&start) == 0LL)) ? 0 : 3;
}
#endif

void test_a_program_of_more_entries_than_places_does_not_start(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_of_many_entries));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

#if !defined(_WIN32)
// the file `name` of the folder of the suite there with its text within 20 seconds
static int file_came(const char *name)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    int there = 0;
    for (unsigned int turn = 0u; !there && (turn < 400u); turn += 1u)
    {
        platform_paused(50ULL);
        there = platform_file_size(path, &size) && (size != 0ULL);
    }
    return there;
}

// 1 where the process whose number the file `name` has ends within 20 seconds
static int process_ends(const char *name)
{
    char path[PATH_MAX_LEN];
    char text[32];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    const unsigned long long size = platform_file_sized_read(path, (unsigned char *)text, sizeof(text) - 1u);
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    text[size] = '\0';
    const char *end = EMBED_NULL;
    const unsigned long long number = cellul.to_ulong_in(&(TransfiguroCfg){.src = text, .end = &end, .base = 10u});
    TEST_ASSERT_TRUE(number > 1ULL);
    int gone = 0;
    for (unsigned int turn = 0u; !gone && (turn < 400u); turn += 1u)
    {
        gone = kernel_kill((kernel_pid)number, 0) != 0;
        platform_paused(gone ? 0ULL : 50ULL);
    }
    return gone;
}
#endif

void test_a_stop_ends_each_process_that_the_program_leaves(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    // The first program ends as the stop asks it to, and its child does not. The second one starts such a child as the
    // stop asks it to end, and it waits for that child
    static const char *const s_scripts[2] = {
        "( trap '' TERM; echo up > \"$1/ready0\"; exec sleep 60 ) &\necho $! > \"$1/child0\"\nwait\n",
        "trap '( trap \"\" TERM; exec sleep 60 ) & echo $! > \"$1/child1\"; wait' TERM\necho up > \"$1/ready1\"\n"
        "while :; do sleep 0.1; done\n"};
    static const char *const s_ready[2] = {"ready0", "ready1"};
    static const char *const s_child[2] = {"child0", "child1"};
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        const char *const words[] = {"/bin/sh", "-c", s_scripts[way], "stop", s_folder, EMBED_NULL};
        const PlatformStart start = {.words = words, .output = PLATFORM_OUTPUT_NONE, .detached = 1};
        PlatformProgram program;
        PlatformEnding ending = {0};
        TEST_ASSERT_EQUAL_INT(1, platform_program_started(&start, &program));
        TEST_ASSERT_TRUE(file_came(s_ready[way]));
        if (way == 0u)
        {
            TEST_ASSERT_TRUE(file_came(s_child[way]));
        }
        const unsigned long long forced = platform_program_tree_stopped(&program, 1500000ULL, 1u);
        TEST_ASSERT_EQUAL_INT(1, platform_program_ending(&program, &ending));
        platform_program_closed(&program);
        TEST_ASSERT_TRUE(forced >= 1ULL);
        TEST_ASSERT_TRUE(process_ends(s_child[way]));
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if !defined(_WIN32)
// one read of the pipe `handle` of a program is `text`
static int pipe_says(unsigned long long handle, const char *text)
{
    char piece[32];
    const embed_word length = CLI_UNITY_LENGTH(text);
    return (platform_program_read(handle, piece, sizeof(piece)) == length) &&
           (memor.cmp(&(MemoriaCfg){.src = piece, .other = text, .bytes = length}) == 0);
}

// The programs that a process with no standard streams starts. 0, or the number of the step that is wrong
static int streamless_run(void)
{
    static const char *const s_none[] = {"/no/such/program", EMBED_NULL};
    static const char *const s_code[] = {"/bin/sh", "-c", "exit 7", EMBED_NULL};
    static const char *const s_says[] = {"/bin/sh", "-c", "read word; echo \"$word\"; echo err >&2", EMBED_NULL};
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "streamless", .joined = path);
    for (int stream = 0; stream < 3; stream += 1)
    {
        (void)kernel_close(stream);
    }
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    PlatformProgram program;
    PlatformStart start = {.words = s_none, .output = PLATFORM_OUTPUT_FILE, .output_path = path, .err_msg = &why};
    unsigned long long size = 0ULL;
    // the error of a start goes to this process, and not to the file of the output
    if (platform_program_started(&start, &program))
    {
        return 1;
    }
    if (!platform_file_size(path, &size) || (size != 0ULL))
    {
        return 2;
    }
    start = (PlatformStart){.words = s_code, .output = PLATFORM_OUTPUT_NONE, .suspended = 1, .err_msg = &why};
    if (!platform_program_started(&start, &program))
    {
        return 3;
    }
    platform_program_resumed(&program);
    if (platform_program_waited(&program) != 7LL)
    {
        return 4;
    }
    platform_program_closed(&program);
    start = (PlatformStart){.words = s_says, .output = PLATFORM_OUTPUT_APART, .input_piped = 1, .err_msg = &why};
    if (!platform_program_started(&start, &program))
    {
        return 5;
    }
    const int written = platform_program_written(program.in, "word\n", 5ULL);
    platform_program_input_closed(&program);
    const int same = written && pipe_says(program.out, "word\n") && pipe_says(program.err, "err\n");
    const long long code = platform_program_waited(&program);
    platform_program_closed(&program);
    if (!same || (code != 0LL))
    {
        return 6;
    }
    // the run of a program with its output and its errors in two files
    static const char *const s_apart[] = {"/bin/sh", "-c", "echo out; echo err >&2; exit 3", EMBED_NULL};
    char errors[PATH_MAX_LEN];
    char text[16];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "streamless_errors", .joined = errors);
    if (platform_program_run_in(s_none, EMBED_NULL, path, errors, 0) != -1L)
    {
        return 7;
    }
    if (platform_program_run_in(s_apart, EMBED_NULL, path, errors, 0) != 3L)
    {
        return 8;
    }
    const int out_there = (platform_file_sized_read(path, (unsigned char *)text, sizeof(text)) == 4ULL) &&
                          (memor.cmp(&(MemoriaCfg){.src = text, .other = "out\n", .bytes = 4u}) == 0);
    const int err_there = (platform_file_sized_read(errors, (unsigned char *)text, sizeof(text)) == 4ULL) &&
                          (memor.cmp(&(MemoriaCfg){.src = text, .other = "err\n", .bytes = 4u}) == 0);
    return (out_there && err_there) ? 0 : 9;
}
#endif

void test_a_process_with_no_standard_streams_starts_programs(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(streamless_run());
    }
    int status = 0;
    TEST_ASSERT_TRUE(child > 0);
    TEST_ASSERT_EQUAL_INT((int)child, (int)kernel_waitpid(child, &status, 0));
    TEST_ASSERT_TRUE(KERNEL_WIFEXITED(status));
    TEST_ASSERT_EQUAL_INT(0, KERNEL_WEXITSTATUS(status));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if !defined(_WIN32)
// The starts of a process with no descriptor left, and then with room for one pipe more each time. A start needs four
// pipes here. 0, or the number of the step that is wrong
static int descriptorless_run(void)
{
    static const char *const s_words[] = {"/bin/sh", "-c", ":", EMBED_NULL};
    static int s_held[1u << 16u];
    unsigned int held = 0u;
    int descriptor = 0;
    while ((descriptor >= 0) && (held < (sizeof(s_held) / sizeof(s_held[0]))))
    {
        descriptor = kernel_open("/dev/null", KERNEL_O_RDONLY | KERNEL_O_CLOEXEC, 0u);
        s_held[held] = descriptor;
        held += (descriptor >= 0) ? 1u : 0u;
    }
    // a process that can have more descriptors than the case holds tells nothing
    if (descriptor >= 0)
    {
        return 0;
    }
    PlatformRefusal refusal = {0};
    PlatformProgram program;
    PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_FILE, .output_path = "/dev/null"};
    start.refusal = &refusal;
    if (begun(&start, &program) || (refusal.stage != PLATFORM_REFUSED_ENDS) || (refusal.code != KERNEL_EMFILE))
    {
        return 1;
    }
    start.output = PLATFORM_OUTPUT_APART;
    start.input_piped = 1;
    start.suspended = 1;
    for (unsigned int pipes = 0u; pipes < 4u; pipes += 1u)
    {
        refusal = (PlatformRefusal){0};
        if (begun(&start, &program) || (refusal.stage != PLATFORM_REFUSED_ENDS) || (refusal.code != KERNEL_EMFILE))
        {
            return 2 + (int)pipes;
        }
        // the start gave back each pipe that it made, and the next one has room for one more
        (void)kernel_close(s_held[held - 1u]);
        (void)kernel_close(s_held[held - 2u]);
        held -= 2u;
    }
    return 0;
}
#endif

void test_a_start_with_no_descriptor_left_gives_back_those_that_it_made(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(descriptorless_run());
    }
    int status = 0;
    TEST_ASSERT_TRUE(child > 0);
    TEST_ASSERT_EQUAL_INT((int)child, (int)kernel_waitpid(child, &status, 0));
    TEST_ASSERT_TRUE(KERNEL_WIFEXITED(status));
    TEST_ASSERT_EQUAL_INT(0, KERNEL_WEXITSTATUS(status));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_suspended_program_that_is_let_go_runs_nothing(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    char made[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "made", .joined = made);
    const char *const words[] = {"/bin/sh", "-c", ": > \"$1\"", "suspended", made, EMBED_NULL};
    PlatformStart start = {.words = words, .output = PLATFORM_OUTPUT_NONE, .suspended = 1};
    PlatformProgram program;
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, begun(&start, &program), s_why);
    platform_program_closed(&program);
    platform_paused(300ULL);
    TEST_ASSERT_FALSE(platform_file_size(made, &size));
    // the same start runs where the caller lets it go on
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, begun(&start, &program), s_why);
    platform_program_resumed(&program);
    platform_program_resumed(&program);
    TEST_ASSERT_EQUAL_INT64(0LL, platform_program_waited(&program));
    TEST_ASSERT_TRUE(platform_file_size(made, &size));
    // a program that a wait read already is at its end, and its group has nothing to end
    TEST_ASSERT_EQUAL_INT(1, platform_program_ended_within(&program, 0ULL));
    platform_program_group_killed(&program);
    PlatformProgram gone = program;
    gone.waited = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_program_ended_within(&gone, 0ULL));
    platform_program_closed(&program);
    // no pipe, and one that this process does not have, have no byte that waits
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_waiting(0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_program_waiting(1ULL << 20u));
    // the input of this process goes to the program where the start says so
    static const char *const s_code[] = {"/bin/sh", "-c", "exit 3", EMBED_NULL};
    PlatformStart own = {.words = s_code, .output = PLATFORM_OUTPUT_ALONE, .input_own = 1};
    TEST_ASSERT_EQUAL_INT64(3LL, code_of(&own));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}
