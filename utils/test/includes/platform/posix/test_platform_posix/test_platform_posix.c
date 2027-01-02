// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_posix.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/platform/posix/platform_posix.c
//
// Its cases come from the first suite test_mapped.
//
// test_mapped.c: memory-mapped file reads. A mapped file reads as its bytes across page sizes. An empty file maps to
// no bytes, and a path with no file does not map
#include "embed_turnstile.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"
#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"
#endif
#include "utils/test/support/suite.h"

static char s_folder[PATH_MAX_LEN];

static unsigned char s_bytes[(1u << 20u) + 4099u];

// a file of `length` patterned bytes written and mapped: the mapping holds exactly those bytes
static void assert_maps_as_written(unsigned long long length)
{
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "bytes.txt", .joined = full);
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the remainder of a division by 251 is a byte
        s_bytes[at] = (unsigned char)(at % 251ULL);
    }
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = full,
                                .bytes = s_bytes, .size = length));
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = platform_file_mapped(full, &size);
    TEST_ASSERT_NOT_NULL(mapped);
    TEST_ASSERT_EQUAL_UINT64(length, size);
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, mapped, length);
    platform_file_unmapped(mapped, size);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("mapped", s_folder);
}

void tearDown(void)
{
}

void test_a_file_of_many_pages_maps_as_written(void)
{
    assert_maps_as_written(70000ULL);
}

void test_a_file_end_a_mebibyte_maps_as_written(void)
{
    assert_maps_as_written((1ULL << 20u) + 4099ULL);
}

void test_an_empty_file_maps_to_no_bytes(void)
{
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "empty.txt", .joined = full);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = full,
                                .bytes = "", .size = 0ULL));
    unsigned long long size = 1ULL;
    const unsigned char *const mapped = platform_file_mapped(full, &size);
    TEST_ASSERT_NOT_NULL(mapped);
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    platform_file_unmapped(mapped, size);
}

void test_a_missing_file_does_not_map(void)
{
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "absent.txt", .joined = full);
    unsigned long long size = 0ULL;
    TEST_ASSERT_NULL(platform_file_mapped(full, &size));
}

// the milliseconds that a sleep on `word` takes where the sleeper saw `old`, with a limit of 300
static unsigned long long slept_for(embed_atomic_word *word, embed_atomic_word_value old)
{
    const unsigned long long began = platform_clock_ns();
    (void)EMBED_CALL(embed_word_wait, EmbedWordWaitCfg, .word = word, .old_value = old, .nanoseconds = 300000000u);
    return (platform_clock_ns() - began) / 1000000ULL;
}

void test_a_sleep_on_a_word_that_changed_returns_at_once(void)
{
    // a wake that comes before the sleep leaves the word changed in its low bits alone, and the sleep must see that
    embed_atomic_word word = EMBED_ATOMIC_INIT(1u);
    TEST_ASSERT_LESS_THAN_UINT64(200ULL, slept_for(&word, 0u));
    // a word that holds the value of the sleeper, in its low bits and in all of them, lets it sleep to its limit
    TEST_ASSERT_GREATER_THAN_UINT64(200ULL, slept_for(&word, 1u));
    EMBED_ATOMIC_STORE(&word, 0u);
    TEST_ASSERT_GREATER_THAN_UINT64(200ULL, slept_for(&word, 0u));
}

void test_a_process_has_one_start_time_and_no_process_has_none(void)
{
    const unsigned long long own = platform_process_start_time(platform_process_id());
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, own);
    TEST_ASSERT_EQUAL_UINT64(own, platform_process_start_time(platform_process_id()));
    // no system here gives a number this large to a process
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time(0x7ffffffcULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time(0x1000000000ULL + platform_process_id()));
}

void test_a_process_that_ended_has_no_start_time(void)
{
    CLI_UNITY_NEEDS_PROGRAMS();
#if !defined(_WIN32)
    int gate[2];
    TEST_ASSERT_EQUAL_INT(0, kernel_pipe2(gate, 0));
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        // the child waits for the close of the gate, and then ends
        char none;
        (void)kernel_close(gate[1]);
        (void)kernel_read(gate[0], &none, 1u);
        kernel_exit(0);
    }
    TEST_ASSERT_TRUE(child > 0);
    // Explicit cast takes the number of the child, which is positive
    const unsigned long long number = (unsigned long long)child;
    const unsigned long long started = platform_process_start_time(number);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, started);
    TEST_ASSERT_TRUE(started >= platform_process_start_time(platform_process_id()));
    (void)kernel_close(gate[0]);
    (void)kernel_close(gate[1]);
    // the child ended, and this process has not read its end yet
    for (unsigned int turn = 0u; (platform_process_start_time(number) != 0ULL) && (turn < 500u); turn += 1u)
    {
        platform_paused(10ULL);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time(number));
    int status = 1;
    TEST_ASSERT_EQUAL_INT((int)child, (int)kernel_waitpid(child, &status, 0));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time(number));
#else
    TEST_IGNORE_MESSAGE("a fork of POSIX");
#endif
}

void test_a_send_to_an_end_that_closed_fails_and_ends_nothing(void)
{
#if !defined(_WIN32)
    // the signal at its default, which ends the process
    (void)kernel_signal(KERNEL_SIGPIPE, KERNEL_SIG_DFL);
    int pair[2];
    TEST_ASSERT_EQUAL_INT(0, kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, pair));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_send(pair[0], "a", 1u, 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[1]));
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_send(pair[0], "b", 1u, 0));
    TEST_ASSERT_EQUAL_INT(KERNEL_EPIPE, kernel_error_last());
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_send_descriptors(pair[0], "c", 1u, &pair[0], 1u, 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[0]));
    // a connection of the internet, whose far end closed with a byte that it did not read
    KernelAddressIp address;
    TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 0u, &address));
    const int listening = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(listening, &address, sizeof(address)));
    TEST_ASSERT_EQUAL_INT(0, kernel_listen(listening, 1));
    kernel_socklen length = sizeof(address);
    TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(listening, &address, &length));
    const int calling = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_connect(calling, &address, sizeof(address)));
    const int accepted = kernel_accept(listening, EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_TRUE(accepted >= 0);
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_send(calling, "a", 1u, 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(accepted));
    // the first send after the close can go out, and one after it meets the answer of the far end
    int sent = 1;
    for (unsigned int turn = 0u; (sent == 1) && (turn < 200u); turn += 1u)
    {
        platform_paused(5ULL);
        sent = (int)kernel_send(calling, "b", 1u, 0);
    }
    TEST_ASSERT_EQUAL_INT(-1, sent);
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_send(calling, "c", 1u, 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(calling));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(listening));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if !defined(_WIN32)
static int s_signal;

static void signal_taken(int number)
{
    s_signal = number;
}
#endif

void test_a_signal_goes_to_its_handler_and_the_one_before_comes_back(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a signal of POSIX");
#else
    const PlatformSignalHandler before = platform_signal_handled(KERNEL_SIGINT, signal_taken);
    s_signal = 0;
    TEST_ASSERT_EQUAL_INT(0, kernel_kill(kernel_getpid(), KERNEL_SIGINT));
    TEST_ASSERT_EQUAL_INT(KERNEL_SIGINT, s_signal);
    TEST_ASSERT_TRUE(platform_signal_handled(KERNEL_SIGINT, before) == signal_taken);
    // the entry of the program gives the words, and this call gives none
    int count = 99;
    TEST_ASSERT_NULL(platform_arguments_read(&count));
    TEST_ASSERT_EQUAL_INT(0, count);
#endif
}
