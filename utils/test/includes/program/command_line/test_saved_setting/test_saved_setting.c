// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_saved_setting.c: the cases of a setting saved in the folder of the program
// (includes/program/command_line/saved_setting.c). The setting saved last is new until a view takes it
#include "platform/platform.h"
#include "program/command_line/command_line.h"
#include "program/command_line/saved_setting.h"
#include "program/program_names.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"

static char s_home[PATH_MAX_LEN];
static char s_key[NAME_MAX_LEN];
static char s_value[PATH_MAX_LEN];

static int taken(void)
{
    s_key[0] = '\0';
    s_value[0] = '\0';
    return saved_setting_taken(&(SavedSettingCfg){.key_out = s_key, .value_out = s_value});
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("saved_setting", s_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_home));
    saved_setting_passed();
}

void tearDown(void)
{
}

void test_a_setting_is_saved_and_is_new_one_time(void)
{
    saved_setting_save(&(SavedSettingCfg){.key = "suite-on", .value = "true"});
    TEST_ASSERT_EQUAL_INT(1, saved_setting_on(&(SavedSettingCfg){.key = "suite-on"}));
    TEST_ASSERT_EQUAL_INT(1, taken());
    TEST_ASSERT_EQUAL_STRING("suite-on", s_key);
    TEST_ASSERT_EQUAL_STRING("true", s_value);
    TEST_ASSERT_EQUAL_INT(0, taken());
}

void test_a_setting_with_another_value_or_with_none_is_not_on(void)
{
    TEST_ASSERT_EQUAL_INT(0, saved_setting_on(&(SavedSettingCfg){.key = "suite-on"}));
    saved_setting_save(&(SavedSettingCfg){.key = "suite-on", .value = "no"});
    TEST_ASSERT_EQUAL_INT(0, saved_setting_on(&(SavedSettingCfg){.key = "suite-on"}));
    saved_setting_save(&(SavedSettingCfg){.key = "suite-on", .value = EMBED_NULL});
    TEST_ASSERT_EQUAL_INT(0, saved_setting_on(&(SavedSettingCfg){.key = "suite-on"}));
    TEST_ASSERT_EQUAL_INT(1, taken());
    TEST_ASSERT_EQUAL_STRING("", s_value);
}

void test_a_language_with_no_catalog_leaves_english(void)
{
    saved_setting_save(&(SavedSettingCfg){.key = "language", .value = "xx"});
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    TEST_ASSERT_EQUAL_INT(1, saved_setting_language(&(SavedSettingCfg){.err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_STRING("en", messages_tag());
}

void test_a_setting_that_another_program_saved_is_new_until_it_is_passed(void)
{
    saved_setting_given(&(SavedSettingCfg){.key = "given", .value = "value"});
    saved_setting_passed();
    TEST_ASSERT_EQUAL_INT(0, taken());
    // a key past its room becomes empty
    static char s_long[NAME_MAX_LEN + 1];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'k', .bytes = NAME_MAX_LEN});
    saved_setting_given(&(SavedSettingCfg){.key = s_long, .value = "value"});
    TEST_ASSERT_EQUAL_INT(1, taken());
    TEST_ASSERT_EQUAL_STRING("", s_key);
    TEST_ASSERT_EQUAL_STRING("value", s_value);
}

void test_a_save_that_fails_leaves_no_new_setting(void)
{
    // the home is a file, and no folder goes under it
    char path[PATH_MAX_LEN];
    cli_unity_file(s_home, "file", "text");
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_home);
    mmgr_line_put(&line, "/file");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", path));
    saved_setting_save(&(SavedSettingCfg){.key = "suite-on", .value = "true"});
    TEST_ASSERT_EQUAL_INT(0, taken());
}

#if defined(__linux__)
// a program with no folder of its own saves no setting, and has none
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    saved_setting_save(&(SavedSettingCfg){.key = "suite-on", .value = "true"});
    if (taken() || saved_setting_on(&(SavedSettingCfg){.key = "suite-on"}))
    {
        return 1;
    }
    // the notice tells of the setting
    char notice[PATH_MAX_LEN] = "";
    (void)notices_step();
    return (notice_displayed(&(NoticesCfg){.text_out = notice}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = notice, .other = command_line_message("window-notice.cannot-save-setting"), .cap = 64u}))
               ? 0
               : 2;
}
#endif

void test_a_program_with_no_folder_saves_no_setting(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}
