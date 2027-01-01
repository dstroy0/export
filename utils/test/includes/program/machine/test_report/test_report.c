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
#if defined(__linux__)
#include "platform/posix/platform_posix.h"
#include "platform/posix/posix_kernel.h"
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_run_with_no_error_has_none_to_list(void)
{
    char recent[64];
    VerbaLinea line = mmgr_line_over(recent, sizeof(recent));
    report_recent(&(ReportRootOutCfg){.out = &line});
    TEST_ASSERT_EQUAL_UINT64(0ULL, line.at);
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

#if defined(__linux__)
// the text that the reporter types at the question, and the answer that the settings then have
static const char *s_typed;

// the descriptors of the child that are no terminal, a bit for each
static unsigned int s_closed;

// The question put at a terminal. The child has it as its input, its output and its errors. The answer is 0 for none
// in the settings, 1 for no, and 2 for yes
static int child_at_a_terminal(void)
{
    int leader = -1;
    int follower = -1;
    KernelWindow size = {0};
    const int nothing = kernel_open("/dev/null", KERNEL_O_RDWR, 0);
    if (!platform_terminal_pair(&leader, &follower, &size))
    {
        return 100;
    }
    for (int descriptor = 0; descriptor < 3; descriptor += 1)
    {
        (void)kernel_dup2(((s_closed >> (unsigned int)descriptor) & 1u) ? nothing : follower, descriptor);
    }
    (void)kernel_write(leader, s_typed, CLI_UNITY_LENGTH(s_typed));
    report_prompt_once();
    return report_prompt() ? (report_auto() ? 2 : 1) : 0;
}

static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    VerbaLinea err_msg = mmgr_line_over(s_answer_why, sizeof(s_answer_why));
    const int saved = report_set_auto(&(ReportOnCfg){.on = 1, .err_msg = &err_msg});
    return (!saved && (err_msg.at != 0ULL) && !report_prompt() && !report_auto()) ? 0 : 1;
}
#endif

void test_the_question_is_put_once_at_a_terminal(void)
{
#if defined(__linux__)
    static const struct
    {
        const char *typed;
        int answer;
    } s_answers[6] = {{"y\n", 2}, {"\n", 2}, {"n\n", 1}, {"  No\n", 1}, {"\x04", 0}, {"n\n", 1}};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        cli_unity_folder("report_question", s_answer_home);
        TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_answer_home));
        s_typed = s_answers[at].typed;
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_answers[at].answer, cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal),
                                      s_typed);
    }
    // the answer is there, and the question does not come again
    s_typed = "y\n";
    TEST_ASSERT_EQUAL_INT(1, cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal));
    // settings that do not read take no answer
    cli_unity_file(s_answer_home, "settings.json", "{\"zoom\": ");
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal));
    TEST_ASSERT_EQUAL_STRING("{\"zoom\": ", settings_left());
    // nor does the question come where the reporter turned the reports off
    cli_unity_folder("report_question", s_answer_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_NO_REPORTS", "1"));
    const int off = cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal);
    const int automatic = report_auto();
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_NO_REPORTS", ""));
    TEST_ASSERT_EQUAL_INT(0, off);
    TEST_ASSERT_EQUAL_INT(0, automatic);
    // and with no answer no report goes out
    TEST_ASSERT_EQUAL_INT(0, report_auto());
    // the question needs a terminal for its answer and a terminal for its text
    s_closed = 1u;
    const int no_input = cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal);
    s_closed = 4u;
    const int no_errors = cli_unity_refused(EMBED_NULL, 0u, child_at_a_terminal);
    s_closed = 0u;
    TEST_ASSERT_EQUAL_INT(0, no_input);
    TEST_ASSERT_EQUAL_INT(0, no_errors);
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_a_program_with_no_folder_stores_no_answer(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_a_root_of_two_characters_strikes_nothing(void)
{
    char scrubbed[64];
    VerbaLinea line = mmgr_line_over(scrubbed, sizeof(scrubbed));
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "at a/b", .root = "a/", .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("at a/b", scrubbed);
    line = mmgr_line_over(scrubbed, sizeof(scrubbed));
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "at a/b", .root = EMBED_NULL, .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("at a/b", scrubbed);
}

void test_a_report_that_the_pool_refuses_shows_no_path(void)
{
#if defined(__linux__)
    static char s_recent[1u << 16u];
    char scrubbed[256];
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(scrubbed, sizeof(scrubbed));
        cli_unity_take_refused(at);
        EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "at /home/reader/tree/x.c",
                   .root = "/home/reader/tree", .out = &line);
        refused = cli_unity_take_ended();
        (void)mmgr_line_finish(&line);
        CLI_TEST_ASSERT_NOT_CONTAINS("reader", scrubbed);
    }
    at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_recent, sizeof(s_recent));
        cli_unity_take_refused(at);
        report_save(&(ReportTextCfg){.text = "at /home/reader/tree/y.c", .root = "/home/reader/tree"});
        report_recent(&(ReportRootOutCfg){.out = &line});
        refused = cli_unity_take_ended();
        (void)mmgr_line_finish(&line);
        CLI_TEST_ASSERT_NOT_CONTAINS("reader", s_recent);
    }
    CLI_TEST_ASSERT_CONTAINS("<project>/y.c", s_recent);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_an_answer_that_the_pool_refuses_keeps_the_settings(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(1, answered("{\"zoom\": 2}", 0));
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        VerbaLinea err_msg = mmgr_line_over(s_answer_why, sizeof(s_answer_why));
        cli_unity_take_refused(at);
        (void)report_set_auto(&(ReportOnCfg){.on = 1, .err_msg = &err_msg});
        refused = cli_unity_take_ended();
        TEST_ASSERT_EQUAL_UINT(
            at, (cellul.find(&(CatenaFinitaCfg){
                     .src = settings_left(), .cap = 1024u, .other = "\"zoom\": 2", .other_cap = 16u}) != EMBED_NULL)
                    ? at
                    : 0u);
    }
    TEST_ASSERT_EQUAL_INT(1, report_auto());
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}
