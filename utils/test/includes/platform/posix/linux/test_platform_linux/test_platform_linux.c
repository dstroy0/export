// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_linux.c: the cases of the calls of a process and of a socket that Linux alone answers so
// (includes/platform/posix/linux/platform_linux.c)
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_socket_knows_the_process_and_the_user_at_its_other_end(void)
{
#if defined(__linux__)
    int ends[2];
    unsigned int found = 99u;
    TEST_ASSERT_EQUAL_INT(0, kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, ends));
    TEST_ASSERT_EQUAL_INT(1, platform_socket_peer(ends[0], &found));
    TEST_ASSERT_EQUAL_UINT(process_own(), found);
    TEST_ASSERT_EQUAL_INT(1, platform_socket_peer_user(ends[0], &found));
    TEST_ASSERT_EQUAL_UINT(kernel_getuid(), found);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[1]));
    // a descriptor that is no socket has no other end
    found = 99u;
    TEST_ASSERT_EQUAL_INT(0, platform_socket_peer(-1, &found));
    TEST_ASSERT_EQUAL_UINT(0u, found);
    found = 99u;
    TEST_ASSERT_EQUAL_INT(0, platform_socket_peer_user(-1, &found));
    TEST_ASSERT_EQUAL_UINT(0u, found);
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_process_has_a_start_until_it_ends(void)
{
#if defined(__linux__)
    const unsigned long long own = platform_process_start_time(process_own());
    TEST_ASSERT_TRUE(own != 0ULL);
    TEST_ASSERT_EQUAL_UINT64(own, platform_process_start_time(process_own()));
    int go[2];
    TEST_ASSERT_EQUAL_INT(0, kernel_pipe2(go, KERNEL_O_CLOEXEC));
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        char word = '\0';
        (void)kernel_close(go[1]);
        (void)kernel_read(go[0], &word, 1u);
        kernel_exit(0);
    }
    TEST_ASSERT_TRUE(child > 0);
    TEST_ASSERT_TRUE(platform_process_start_time((unsigned long long)child) >= own);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(go[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(go[1]));
    // the child ended, and this process did not read its end yet. It has no start from then on
    const unsigned long long until = platform_clock_ns() + 5000000000ULL;
    while ((platform_process_start_time((unsigned long long)child) != 0ULL) && (platform_clock_ns() < until))
    {
        platform_paused(1u);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time((unsigned long long)child));
    int status = 0;
    TEST_ASSERT_EQUAL_INT(child, kernel_waitpid(child, &status, 0));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time((unsigned long long)child));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_process_start_time(0ULL));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

#if defined(__linux__)
// The level of the one thread of this child goes down, and a level above it changes nothing. The kernel gives 20 less the
// nice value of the thread
static int level_lowered(void)
{
    const unsigned int self = (unsigned int)kernel_thread_id();
    const int before = kernel_getpriority(KERNEL_PRIO_PROCESS, self);
    platform_thread_priority(PLATFORM_PRIORITY_WORK);
    if (kernel_getpriority(KERNEL_PRIO_PROCESS, self) != before)
    {
        return 1;
    }
    platform_thread_priority(PLATFORM_PRIORITY_GUEST);
    const int guest = kernel_getpriority(KERNEL_PRIO_PROCESS, self);
    platform_thread_priority(PLATFORM_PRIORITY_IDLE);
    const int idle = kernel_getpriority(KERNEL_PRIO_PROCESS, self);
    // the answer of the call is the nice value, 9 and then 19
    return ((guest == 9) && (idle == 19)) ? 0 : 2;
}

// the sockets that a service manager hands over are for one process, and one of them alone goes in
static int none_handed(void)
{
    static const char *const s_wrong[][2] = {{"", "1"}, {"own", ""}, {"1", "1"}, {"own", "2"}, {"own", "1x"}, {"x", "1"},
                                             {"own", "111111111111111111111111"}};
    char own[32];
    VerbaLinea line = mmgr_line_over(own, sizeof(own));
    mmgr_line_decimal(&line, process_own(), 1u);
    (void)mmgr_line_finish(&line);
    for (int at = 0; at < (int)(sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1)
    {
        int listening = 5;
        const int is_own = s_wrong[at][0][0] == 'o';
        (void)platform_environment_set("LISTEN_PID", is_own ? own : s_wrong[at][0]);
        (void)platform_environment_set("LISTEN_FDS", s_wrong[at][1]);
        if (platform_socket_handed(&listening) || (listening != -1))
        {
            return at + 1;
        }
    }
    return 0;
}
#endif

void test_a_thread_goes_down_to_the_level_that_it_gets(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, level_lowered));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_socket_of_another_process_is_not_taken(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, none_handed));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}
