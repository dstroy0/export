// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_kernel_shared.c: the cases of the environment of a process
// (includes/platform/posix/posix_kernel_shared.c). Threads read the environment while other threads set it, and each
// read must give a whole value
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"

// The threads that read and the threads that set. The platform has four records for threads that it lets go. Then the
// sets of each thread
#define READERS 2u
#define SETTERS 2u
#define SETS 40u

static embed_atomic_u32 s_wrong;
static embed_atomic_u32 s_setting;
static embed_atomic_u32 s_left;

// the text of `number` after `head` into `out`, `capacity` bytes
static void numbered(char *out, embed_word capacity, const char *head, unsigned int number)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, head);
    mmgr_line_decimal(&line, number, 1u);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

// a name that is always there keeps its value, and each entry of the list is whole
static void reader_ran(void *context)
{
    (void)context;
    while (EMBED_ATOMIC_LOAD(&s_setting) != 0u)
    {
        const char *const value = kernel_getenv("SUITE_FIXED");
        const int holds = (value != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "fixed", .cap = 6u});
        (void)EMBED_ATOMIC_ADD_32(&s_wrong, holds ? 0u : 1u);
        for (unsigned int at = 0u; kernel_environment_entry(at) != EMBED_NULL; at += 1u)
        {
            const char *const sign =
                cellul.chr(&(CatenaFinitaCfg){.src = kernel_environment_entry(at), .cap = POOL_BYTES, .byte = '='});
            (void)EMBED_ATOMIC_ADD_32(&s_wrong, (sign != EMBED_NULL) ? 0u : 1u);
        }
    }
    (void)EMBED_ATOMIC_ADD_32(&s_left, ~0u);
}

// names of its own, and one name that both threads set
static void setter_ran(void *context)
{
    const char *const head = (const char *)context;
    for (unsigned int at = 0u; at < SETS; at += 1u)
    {
        char name[32];
        char value[32];
        numbered(name, sizeof(name), head, at);
        numbered(value, sizeof(value), "value ", at);
        const int whole = (kernel_setenv(name, value) == 0) && (kernel_setenv("SUITE_SHARED", value) == 0);
        const char *const back = kernel_getenv(name);
        const int holds =
            whole && (back != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = back, .other = value, .cap = 32u});
        (void)EMBED_ATOMIC_ADD_32(&s_wrong, holds ? 0u : 1u);
    }
    (void)EMBED_ATOMIC_ADD_32(&s_setting, ~0u);
    (void)EMBED_ATOMIC_ADD_32(&s_left, ~0u);
}
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_set_name_gives_its_value(void)
{
#if !defined(_WIN32)
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ABSENT"));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_ONE", "first"));
    TEST_ASSERT_EQUAL_STRING("first", kernel_getenv("SUITE_ONE"));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_ONE", ""));
    TEST_ASSERT_EQUAL_STRING("", kernel_getenv("SUITE_ONE"));
    // the start of a name is another name
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ON"));
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ONE_MORE"));
    // the list that the kernel reads has the same entries, and ends at 0
    char **const list = kernel_environment();
    unsigned int count = 0u;
    while (kernel_environment_entry(count) != EMBED_NULL)
    {
        TEST_ASSERT_EQUAL_PTR(kernel_environment_entry(count), list[count]);
        count += 1u;
    }
    TEST_ASSERT_TRUE(count > 0u);
    TEST_ASSERT_NULL(list[count]);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_name_or_a_value_out_of_range_refuses(void)
{
#if !defined(_WIN32)
    static char s_long[4096];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv("", "value"));
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv("SUITE_LONG", s_long));
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv(s_long, "value"));
    TEST_ASSERT_NULL(kernel_getenv("SUITE_LONG"));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_threads_read_whole_entries_while_others_set(void)
{
#if !defined(_WIN32)
    static char s_first[] = "SUITE_FIRST_";
    static char s_second[] = "SUITE_SECOND_";
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_FIXED", "fixed"));
    EMBED_ATOMIC_STORE(&s_setting, SETTERS);
    EMBED_ATOMIC_STORE(&s_left, READERS + SETTERS);
    unsigned int started = 0u;
    for (unsigned int each = 0u; each < READERS; each += 1u)
    {
        started += platform_thread_started(reader_ran, EMBED_NULL) ? 1u : 0u;
    }
    started += platform_thread_started(setter_ran, s_first) ? 1u : 0u;
    started += platform_thread_started(setter_ran, s_second) ? 1u : 0u;
    TEST_ASSERT_EQUAL_UINT(READERS + SETTERS, started);
    for (unsigned int turn = 0u; (EMBED_ATOMIC_LOAD(&s_left) != 0u) && (turn < 20000u); turn += 1u)
    {
        platform_paused(1u);
    }
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_left));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_wrong));
    // the list has each set of both threads
    for (unsigned int at = 0u; at < SETS; at += 1u)
    {
        char name[32];
        numbered(name, sizeof(name), s_first, at);
        TEST_ASSERT_NOT_NULL(kernel_getenv(name));
        numbered(name, sizeof(name), s_second, at);
        TEST_ASSERT_NOT_NULL(kernel_getenv(name));
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}
