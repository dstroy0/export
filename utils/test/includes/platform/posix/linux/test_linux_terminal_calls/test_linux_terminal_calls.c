// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_terminal_calls.c: the cases of the calls of a terminal and of the module on Linux
// (includes/platform/posix/linux/linux_terminal_calls.c)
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

#if defined(__linux__)
// The lowest descriptor that is free, which a call that leaves one open moves. -1 where the kernel refused the copy
static int lowest_free(void)
{
    const int lowest = kernel_dup(KERNEL_STDIN);
    if (lowest >= 0)
    {
        (void)kernel_close(lowest);
    }
    return lowest;
}

// A terminal opened and closed, where the kernel can refuse a call. The answer is 1 where a descriptor stays open, or
// where the call says that it opened and gives no terminal
static int terminal_opened(void)
{
    const KernelWindow size = {24u, 80u, 0u, 0u};
    const int before = lowest_free();
    int control = -1;
    int terminal = -1;
    int wrong = 0;
    if (kernel_openpty(&control, &terminal, &size) == 0)
    {
        wrong = (control < 0) || (terminal < 0) || (control == terminal);
        (void)kernel_close(control);
        (void)kernel_close(terminal);
    }
    const int after = lowest_free();
    return wrong || ((before >= 0) && (after >= 0) && (after != before));
}

// the terminal of this child made the one that controls it, on the streams of the child
static int terminal_taken(void)
{
    int control = -1;
    int terminal = -1;
    if (kernel_openpty(&control, &terminal, EMBED_NULL) != 0)
    {
        return 0;
    }
    const int answer = kernel_login_tty(terminal);
    return (answer == 0) || (answer == -1) ? 0 : 1;
}

// The same with no refusal. The child writes to its terminal. It leads a session by then, and cannot start another one
static int terminal_written(void)
{
    int control = -1;
    int terminal = -1;
    int waiting = 0;
    char held[8];
    if ((kernel_openpty(&control, &terminal, EMBED_NULL) != 0) || (kernel_login_tty(terminal) != 0))
    {
        return 1;
    }
    KernelWait wait = {.fd = control, .events = KERNEL_POLLIN};
    if (!kernel_isatty(KERNEL_STDIN) || (kernel_write(KERNEL_STDOUT, "text", 4u) != 4) ||
        (kernel_poll(&wait, 1u, 5000) != 1) || (kernel_bytes_ready(control, &waiting) != 0) || (waiting != 4) ||
        (kernel_read(control, held, 8u) != 4))
    {
        return 2;
    }
    return (kernel_login_tty(KERNEL_STDIN) == -1) ? 0 : 3;
}

// the terminal is the stream of the errors already, and it stays open
static int terminal_of_the_errors(void)
{
    int control = -1;
    int terminal = -1;
    if ((kernel_openpty(&control, &terminal, EMBED_NULL) != 0) ||
        (kernel_dup2(terminal, KERNEL_STDERR) != KERNEL_STDERR))
    {
        return 1;
    }
    return ((kernel_login_tty(KERNEL_STDERR) == 0) && kernel_isatty(KERNEL_STDERR) && kernel_isatty(KERNEL_STDIN)) ? 0
                                                                                                                     : 2;
}
#endif

void test_a_terminal_opens_with_its_size_or_leaves_nothing_open(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, terminal_opened());
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, terminal_opened);
#endif
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_child_takes_a_terminal_for_its_streams(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, terminal_written));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, terminal_of_the_errors));
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, terminal_taken);
#endif
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_the_path_of_the_program_and_of_its_module(void)
{
#if defined(__linux__)
    char path[PATH_MAX_LEN];
    char module[PATH_MAX_LEN];
    embed_u64 base = 1ULL;
    const embed_word length = kernel_program_path(path, sizeof(path));
    TEST_ASSERT_TRUE(length != 0u);
    TEST_ASSERT_EQUAL_CHAR('/', path[0]);
    // Explicit cast takes the address of a function of the program
    const void *const inside = (const void *)(embed_address)&kernel_program_path;
    TEST_ASSERT_EQUAL_UINT64(length, kernel_module_path(inside, module, sizeof(module), &base));
    TEST_ASSERT_EQUAL_STRING(path, module);
    TEST_ASSERT_TRUE((base != 1ULL) && (base <= (embed_u64)(embed_address)inside));
    TEST_ASSERT_EQUAL_UINT64(1ULL, kernel_module_path(inside, EMBED_NULL, 0u, EMBED_NULL));
    // a room that the path does not fit, and an address that no file has
    TEST_ASSERT_EQUAL_UINT64(0ULL, kernel_program_path(path, length));
    TEST_ASSERT_EQUAL_UINT64(0ULL, kernel_module_path(inside, module, length, &base));
    TEST_ASSERT_EQUAL_UINT64(0ULL, kernel_module_path(EMBED_NULL, module, sizeof(module), &base));
    TEST_ASSERT_EQUAL_UINT64(0ULL, kernel_module_path(path, module, sizeof(module), &base));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

#if CLI_UNITY_CALLS_SWEPT
// the paths of the program and of its module where the kernel can refuse a call: each is whole or none
static int paths_read(void)
{
    char path[PATH_MAX_LEN];
    char module[PATH_MAX_LEN];
    const embed_word own = kernel_program_path(path, sizeof(path));
    const embed_word of = kernel_module_path((const void *)(embed_address)&kernel_program_path, module, sizeof(module),
                                             EMBED_NULL);
    return ((own != 0u) && (path[0] != '/')) || ((of != 0u) && (module[0] != '/'));
}
#endif

void test_a_path_that_the_kernel_refuses_is_none(void)
{
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, paths_read);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

void test_a_page_is_a_power_of_two(void)
{
#if defined(__linux__)
    const embed_word page = kernel_page_bytes();
    TEST_ASSERT_TRUE(page >= 4096u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, page & (page - 1u));
    // the numbers of the processor stay the same for the life of the process
    TEST_ASSERT_EQUAL_UINT64(kernel_hardware_caps(), kernel_hardware_caps());
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}
