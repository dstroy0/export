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
