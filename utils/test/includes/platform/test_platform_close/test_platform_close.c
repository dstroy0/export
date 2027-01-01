// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_close.c: the cases of the close of the pool and of its open (includes/platform/platform_pool.c). Each
// case closes the pool of this process and opens it again. Thus no other suite has these cases
#include "base/system_calls/system_calls.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "platform/platform_pool.h"
#include "utils/test/support/suite.h"

// the order in which the hooks ran, each by its letter
static char s_ran[PLATFORM_CLOSE_HOOKS + 1u];
static unsigned int s_ran_count;
static int s_placed_in_hook;

static void hook_first(void)
{
    s_ran[s_ran_count] = 'a';
    s_ran_count += 1u;
}

static void hook_other(void)
{
    s_ran[s_ran_count] = 'b';
    s_ran_count += 1u;
    s_placed_in_hook = platform_pool_placed();
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_open(0ULL));
}

void test_a_close_runs_its_hooks_from_the_last_to_the_first_and_one_time(void)
{
    memor.set(&(MemoriaCfg){.dst = s_ran, .val = 0, .bytes = sizeof(s_ran)});
    s_ran_count = 0u;
    TEST_ASSERT_EQUAL_INT(0, platform_at_close(EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, platform_at_close(hook_first));
    unsigned int hooks = 1u;
    while ((hooks < PLATFORM_CLOSE_HOOKS) && platform_at_close(hook_other))
    {
        hooks += 1u;
    }
    TEST_ASSERT_EQUAL_INT(0, platform_at_close(hook_other));
    platform_close();
    TEST_ASSERT_EQUAL_INT(0, platform_pool_placed());
    TEST_ASSERT_EQUAL_INT(1, s_placed_in_hook);
    TEST_ASSERT_EQUAL_UINT(hooks, s_ran_count);
    TEST_ASSERT_EQUAL_CHAR('b', s_ran[0]);
    TEST_ASSERT_EQUAL_CHAR('a', s_ran[hooks - 1u]);
    // a second close has no pool and no hook
    platform_close();
    TEST_ASSERT_EQUAL_UINT(hooks, s_ran_count);
}

void test_a_closed_pool_takes_nothing_back_and_an_open_one_gives_cells_again(void)
{
    void *const cell = platform_cell_taken(100ULL, platform_place_g_checks_owner, 0);
    const void *const movable = platform_movable_taken(100ULL, platform_place_g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    TEST_ASSERT_NOT_NULL(movable);
    platform_close();
    platform_cell_released(cell, platform_place_g_checks_owner);
    platform_movable_released(movable, platform_place_g_checks_owner);
    platform_pool_compacted();
    platform_pool_idle_released();
    TEST_ASSERT_EQUAL_INT(0, platform_pool_emptied(1ULL));
    // more bytes than the system has, and then the least
    TEST_ASSERT_EQUAL_INT(0, platform_open(1ULL << 60u));
    TEST_ASSERT_EQUAL_INT(0, platform_pool_placed());
    TEST_ASSERT_EQUAL_INT(1, platform_open(1ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_open(1ULL));
    void *const again = platform_cell_taken(PLATFORM_POOL_BYTES_LEAST / 2ULL, platform_place_g_checks_owner, 0);
    TEST_ASSERT_NOT_NULL(again);
    platform_cell_released(again, platform_place_g_checks_owner);
}

void test_a_pass_enters_an_open_pool_alone(void)
{
    PlatformPoolPass pass;
    TEST_ASSERT_EQUAL_INT(1, platform_pool_pass_entered(&pass));
    platform_pool_pass_left(&pass);
    platform_close();
    TEST_ASSERT_EQUAL_INT(0, platform_pool_pass_entered(&pass));
    TEST_ASSERT_EQUAL_INT(1, platform_open(0ULL));
    TEST_ASSERT_EQUAL_INT(1, platform_pool_pass_entered(&pass));
    platform_pool_pass_left(&pass);
}

// the place that a thread has
static unsigned int s_place;

static void place_read(void *context)
{
    (void)context;
    s_place = embed_thread_place();
}

void test_the_place_of_a_thread_that_ended_goes_to_the_next_one(void)
{
    const unsigned int own = embed_thread_place();
    unsigned int first = 0u;
    for (unsigned int each = 0u; each < 4u; each += 1u)
    {
        Thread thread = {0};
        thread.run = place_read;
        TEST_ASSERT_EQUAL_INT(1, thread_job_start(&(ThreadCtx){.thread = &thread}));
        // the thread gives its place back before the wait for it ends
        thread_job_waited(&(ThreadCtx){.thread = &thread});
        first = (each == 0u) ? s_place : first;
        TEST_ASSERT_EQUAL_UINT(first, s_place);
        TEST_ASSERT_NOT_EQUAL(own, s_place);
    }
    TEST_ASSERT_EQUAL_UINT(own, embed_thread_place());
}

void test_the_pages_of_a_pool_that_a_device_writes_stay_after_the_close(void)
{
    // the mark has no end, and thus this case is the last one
    unsigned char *const cell = (unsigned char *)platform_cell_taken(100ULL, platform_place_g_checks_owner, 0);
    TEST_ASSERT_NOT_NULL(cell);
    memor.set(&(MemoriaCfg){.dst = cell, .val = 7, .bytes = 100u});
    platform_pool_pages_kept();
    platform_close();
    TEST_ASSERT_EQUAL_INT(0, platform_pool_placed());
    TEST_ASSERT_EACH_EQUAL_UINT8(7u, cell, 100u);
}
