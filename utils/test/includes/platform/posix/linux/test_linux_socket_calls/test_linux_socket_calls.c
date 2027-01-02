// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_socket_calls.c: the cases of the calls of a socket on Linux
// (includes/platform/posix/linux/linux_socket_calls.c). A message carries descriptors, and the reader takes as many as it
// has room for
#include "utils/test/support/suite.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"

// the option of a socket that adds the process of the sender to each message, on each processor of the suites but PowerPC
#if defined(__powerpc64__)
#define SUITE_SO_PASSCRED 20
#else
#define SUITE_SO_PASSCRED 16
#endif
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_reader_closes_the_descriptors_that_it_has_no_room_for(void)
{
#if defined(__linux__)
    int ends[2];
    int pipes[2];
    int taken[2] = {-1, -1};
    unsigned int received = 9u;
    char byte = '\0';
    TEST_ASSERT_EQUAL_INT(0, kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, ends));
    TEST_ASSERT_EQUAL_INT(0, kernel_pipe2(pipes, KERNEL_O_CLOEXEC));
    // the last one is the end that writes the pipe. A read of the pipe ends once no copy of that end is open
    const int sent[3] = {ends[0], ends[0], pipes[1]};
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_send_descriptors(ends[0], "x", 1u, sent, 3u, 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pipes[1]));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_receive_descriptors(ends[1], &byte, 1u, taken, 2u, &received));
    TEST_ASSERT_EQUAL_CHAR('x', byte);
    TEST_ASSERT_EQUAL_UINT(2u, received);
    TEST_ASSERT_EQUAL_INT(0, (int)kernel_read(pipes[0], &byte, 1u));
    // each one that the reader took is a descriptor of its own
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        TEST_ASSERT_TRUE((taken[at] >= 0) && (taken[at] != ends[0]));
        TEST_ASSERT_EQUAL_INT(0, kernel_close(taken[at]));
    }
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pipes[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[1]));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_message_with_no_descriptor_and_one_with_too_many(void)
{
#if defined(__linux__)
    int ends[2];
    int taken = -1;
    unsigned int received = 9u;
    char byte = '\0';
    TEST_ASSERT_EQUAL_INT(0, kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, ends));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_send_descriptors(ends[0], "y", 1u, EMBED_NULL, 0u, 0));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_receive_descriptors(ends[1], &byte, 1u, &taken, 1u, &received));
    TEST_ASSERT_EQUAL_CHAR('y', byte);
    TEST_ASSERT_EQUAL_UINT(0u, received);
    int many[17];
    for (unsigned int at = 0u; at < 17u; at += 1u)
    {
        many[at] = ends[0];
    }
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_send_descriptors(ends[0], "z", 1u, many, 17u, 0));
    TEST_ASSERT_EQUAL_INT(KERNEL_EINVAL, kernel_error_last());
    // the process of the sender comes as a part of its own beside the descriptor
    const int on = 1;
    TEST_ASSERT_EQUAL_INT(0, kernel_setsockopt(ends[1], KERNEL_SOL_SOCKET, SUITE_SO_PASSCRED, &on, sizeof(on)));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_send_descriptors(ends[0], "w", 1u, ends, 1u, 0));
    TEST_ASSERT_EQUAL_INT(1, (int)kernel_receive_descriptors(ends[1], &byte, 1u, &taken, 1u, &received));
    TEST_ASSERT_EQUAL_UINT(1u, received);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(taken));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[1]));
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_receive_descriptors(-1, &byte, 1u, &taken, 1u, &received));
    TEST_ASSERT_EQUAL_INT(KERNEL_EBADF, kernel_error_last());
    TEST_ASSERT_EQUAL_UINT(0u, received);
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_an_accept_gives_the_address_of_the_other_end(void)
{
#if defined(__linux__)
    KernelAddressIp bound;
    KernelAddressIp other;
    kernel_socklen length = sizeof(bound);
    TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 0u, &bound));
    const int waiting = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, KERNEL_IPPROTO_TCP);
    TEST_ASSERT_TRUE(waiting >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(waiting, &bound, sizeof(bound)));
    TEST_ASSERT_EQUAL_INT(0, kernel_listen(waiting, 1));
    TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(waiting, &bound, &length));
    const int joined = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, KERNEL_IPPROTO_TCP);
    TEST_ASSERT_TRUE(joined >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_connect(joined, &bound, sizeof(bound)));
    length = sizeof(other);
    const int accepted = kernel_accept(waiting, &other, &length);
    TEST_ASSERT_TRUE(accepted >= 0);
    TEST_ASSERT_EQUAL_UINT(sizeof(other), length);
    KernelAddressIp own;
    TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(joined, &own, &length));
    TEST_ASSERT_EQUAL_HEX32(own.sin_addr.s_addr, other.sin_addr.s_addr);
    TEST_ASSERT_EQUAL_HEX16(own.sin_port, other.sin_port);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(accepted));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(joined));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(waiting));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_watch_of_a_folder_goes_once(void)
{
#if defined(__linux__)
    char folder[PATH_MAX_LEN];
    cli_unity_folder("linux_watch", folder);
    const int notice = kernel_inotify_init1(KERNEL_IN_CLOEXEC | KERNEL_IN_NONBLOCK);
    TEST_ASSERT_TRUE(notice >= 0);
    const int watch = kernel_inotify_add_watch(notice, folder, KERNEL_IN_MODIFY);
    TEST_ASSERT_TRUE(watch >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_inotify_rm_watch(notice, watch));
    TEST_ASSERT_EQUAL_INT(-1, kernel_inotify_rm_watch(notice, watch));
    TEST_ASSERT_EQUAL_INT(KERNEL_EINVAL, kernel_error_last());
    TEST_ASSERT_EQUAL_INT(0, kernel_close(notice));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}
