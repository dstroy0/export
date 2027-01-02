// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pool.c: the cases of the pool of a program (includes/base/pool/pool.c). They are the budget that the settings
// give it, its reports, and the pages that it gives back
#include "base/pool/pool.h"
#include "platform/platform.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"

static char s_home[PATH_MAX_LEN];
static char s_text[1u << 16u];

// the budget that the settings `settings` give
static unsigned long long budget_of(const char *settings)
{
    cli_unity_file(s_home, "settings.json", settings);
    return pool_budget_bytes();
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("pool_home", s_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_home));
}

void tearDown(void)
{
}

void test_the_budget_goes_up_to_the_next_step(void)
{
    TEST_ASSERT_EQUAL_UINT64(1024ULL << 20u, budget_of("{\"memory-budget\": 1000}"));
    TEST_ASSERT_EQUAL_UINT64(1024ULL << 20u, budget_of("{\"memory-budget\" : \"1024\"}"));
}

void test_a_budget_out_of_its_bounds_is_the_pool_of_every_program(void)
{
    static const char *const s_settings[5] = {"{}", "{\"memory-budget\": 1}", "{\"memory-budget\": 99999999}",
                                              "{\"memory-budget\": much}", ""};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64_MESSAGE(POOL_BYTES, budget_of(s_settings[at]), s_settings[at]);
    }
}

void test_settings_that_are_not_there_give_the_pool_of_every_program(void)
{
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", "/no/such/folder"));
    TEST_ASSERT_EQUAL_UINT64(POOL_BYTES, pool_budget_bytes());
}

void test_the_report_of_the_pool_has_its_bytes_first(void)
{
    unsigned long long pool = 0ULL;
    unsigned long long persistent = 0ULL;
    unsigned long long temporary = 0ULL;
    char expected[32];
    pool_report(&pool, &persistent, &temporary);
    TEST_ASSERT_TRUE(pool != 0ULL);
    VerbaLinea line = mmgr_line_over(expected, sizeof(expected));
    mmgr_line_decimal(&line, pool, 1u);
    mmgr_line_ch(&line, ' ');
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    line = mmgr_line_over(s_text, sizeof(s_text));
    pool_usage_write(&line);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_MEMORY(expected, s_text, CLI_UNITY_LENGTH(expected));
    line = mmgr_line_over(s_text, sizeof(s_text));
    pool_owner_usage_write(g_platform_owner, &line);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_MEMORY(expected, s_text, CLI_UNITY_LENGTH(expected));
}

void test_each_owner_has_a_line_with_its_bytes(void)
{
    void *const cell = g_platform_guard->temporary_buf_alloc(4096u, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    pool_owners_write(&line);
    // the telemetry goes to the errors: a line for each owner whose bytes moved, and none for it the second time
    pool_telemetry_log();
    pool_telemetry_log();
    g_platform_guard->buf_release(cell, g_checks_owner);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    CLI_TEST_ASSERT_CONTAINS("\t", s_text);
}

void test_the_pool_works_after_it_gives_its_idle_pages_back(void)
{
    unsigned char *const cell = (unsigned char *)g_platform_guard->temporary_buf_alloc(1u << 20u, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0x5A, .bytes = 1u << 20u});
    pool_compacted();
    pool_idle_released();
    TEST_ASSERT_EQUAL_UINT8(0x5Au, cell[0]);
    TEST_ASSERT_EQUAL_UINT8(0x5Au, cell[(1u << 20u) - 1u]);
    g_platform_guard->buf_release(cell, g_checks_owner);
    void *const next = g_platform_guard->temporary_buf_alloc(1u << 20u, g_checks_owner);
    TEST_ASSERT_NOT_NULL(next);
    g_platform_guard->buf_release(next, g_checks_owner);
}

#if defined(__linux__)
// a program with no folder has no settings, and the pool of every program
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    return (pool_budget_bytes() == POOL_BYTES) ? 0 : 1;
}
#endif

void test_a_program_with_no_folder_has_the_pool_of_every_program(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}
