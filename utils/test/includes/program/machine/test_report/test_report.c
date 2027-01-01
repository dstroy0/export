// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_report.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/report.c
//
// The scrub of a path takes any case. The recent list has the newest twenty, and a fingerprint ignores numbers
#include "platform/platform.h"
#include "program/machine/report.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_path_is_scrubbed_whatever_its_case(void)
{
    char scrubbed[256];
    VerbaLinea line = {scrubbed, EMBED_SIZEOF(scrubbed), 0ULL};
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "at D:\\Git\\Tree\\x.rs", .root = "d:\\git\\tree",
               .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("at <project>\\x.rs", scrubbed);
}

void test_the_recent_list_holds_the_newest_twenty_errors_scrubbed(void)
{
    for (unsigned int at = 0u; at < 21u; at += 1u)
    {
        char error[64];
        VerbaLinea error_line = {error, EMBED_SIZEOF(error), 0ULL};
        mmgr_line_put(&error_line, "error ");
        mmgr_line_decimal(&error_line, at, 2u);
        mmgr_line_put(&error_line, " in D:\\Git\\Tree\\x.rs");
        (void)mmgr_line_finish(&error_line);
        EMBED_CALL(machine_report_text.save, ReportTextCfg, .text = error, .root = "d:\\git\\tree");
    }
    char recent[4096];
    VerbaLinea line = {recent, EMBED_SIZEOF(recent), 0ULL};
    EMBED_CALL(report_root_out.recent, ReportRootOutCfg, .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = recent, .cap = POOL_BYTES, .other = "error 00", .other_cap = POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("error 01 in <project>\\x.rs\n\nerror 02", recent);
    CLI_TEST_ASSERT_CONTAINS("error 20", recent);
}

void test_a_fingerprint_ignores_numbers(void)
{
    char one[17];
    char other[17];
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js:12:3 broke",
               .out_capacity = one);
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js:40:9 broke",
               .out_capacity = other);
    TEST_ASSERT_EQUAL_STRING(one, other);
}

void test_a_fingerprint_differs_by_category(void)
{
    char one[17];
    char other[17];
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js broke",
               .out_capacity = one);
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "cli", .text = "edit.js broke",
               .out_capacity = other);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = POOL_BYTES}));
}

void test_a_category_is_one_the_template_names_and_the_reporters_answer_is_stored(void)
{
    char home[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("report_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME", .value = home));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "cli"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "library"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "unknown"));
    TEST_ASSERT_FALSE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "gui"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_on.set_auto, ReportOnCfg, .on = 1, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(report_auto());
    TEST_ASSERT_TRUE(EMBED_CALL(report_on.set_auto, ReportOnCfg, .on = 0, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(report_auto());
}

void test_a_root_past_the_room_of_a_path_lets_the_text_go(void)
{
    static char s_root[PATH_MAX_LEN + 40u];
    memor.set(&(MemoriaCfg){.dst = s_root, .val = 'r', .bytes = sizeof(s_root) - 1u});
    char scrubbed[256];
    VerbaLinea line = mmgr_line_over(scrubbed, sizeof(scrubbed));
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "a text with a name in it", .root = s_root,
               .out = &line);
    (void)mmgr_line_finish(&line);
    // the code cannot strike such a root, and thus nothing of the text goes out
    TEST_ASSERT_EQUAL_STRING("", scrubbed);
    // a root with the last length that fits is no fault
    s_root[PATH_MAX_LEN - 1u] = '\0';
    line = mmgr_line_over(scrubbed, sizeof(scrubbed));
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "plain", .root = s_root, .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("plain", scrubbed);
}

static char s_answer_home[PATH_MAX_LEN];
static char s_answer_why[ERR_MSG_MAX_LEN];

// settings.json of a home of its own with `settings`, and then the answer `on`: what the call gives
static int answered(const char *settings, int on)
{
    cli_unity_folder("report_answer", s_answer_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_answer_home));
    if (settings != EMBED_NULL)
    {
        cli_unity_file(s_answer_home, "settings.json", settings);
    }
    VerbaLinea err_msg = mmgr_line_over(s_answer_why, sizeof(s_answer_why));
    const int saved = report_set_auto(&(ReportOnCfg){.on = on, .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return saved;
}

// the text of settings.json after the answer
static const char *settings_left(void)
{
    static char s_left[1024];
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_answer_home, .relative = "settings.json", .joined = path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_read(path, s_left, sizeof(s_left) - 1u, &size));
    s_left[size] = '\0';
    return s_left;
}

void test_the_answer_of_the_reporter_keeps_the_settings(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, answered("{\"zoom\": 2, \"auto_report\": false}", 1), s_answer_why);
    CLI_TEST_ASSERT_CONTAINS("\"zoom\": 2", settings_left());
    CLI_TEST_ASSERT_CONTAINS("\"auto_report\": true", settings_left());
    TEST_ASSERT_EQUAL_INT(1, report_auto());
    TEST_ASSERT_EQUAL_INT(1, report_prompt());
    // the settings can have comments, and a comma after the last of them
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, answered("{ // mine\n  \"zoom\": 2, /* and */ \"theme\": \"Night\",\n}\n", 0),
                                  s_answer_why);
    CLI_TEST_ASSERT_CONTAINS("\"zoom\": 2", settings_left());
    CLI_TEST_ASSERT_CONTAINS("\"theme\": \"Night\"", settings_left());
    TEST_ASSERT_EQUAL_INT(0, report_auto());
    TEST_ASSERT_EQUAL_INT(1, report_prompt());
}

void test_settings_that_do_not_read_are_not_written_over(void)
{
    static const char s_fault[] = "{\"zoom\": 2, \"theme\": ";
    TEST_ASSERT_EQUAL_INT(0, answered(s_fault, 1));
    CLI_TEST_ASSERT_CONTAINS("settings.json", s_answer_why);
    TEST_ASSERT_EQUAL_STRING(s_fault, settings_left());
    TEST_ASSERT_EQUAL_INT(0, report_prompt());
    // with no settings there, the answer makes the file
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, answered(EMBED_NULL, 1), s_answer_why);
    CLI_TEST_ASSERT_CONTAINS("\"auto_report\": true", settings_left());
}
