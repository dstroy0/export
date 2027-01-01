// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notices.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/command_line/notices.c
//
// Its cases come from the first suite test_notices.
//
// The notice of a command shows at once for five seconds, and a failure shows for fifteen with its first line. Each
// other notice waits until the keys rest or until a break. Do Not Disturb stops all notices until it ends. Silence puts
// a type away until a call shows it again
#include "program/command_line/command_line.h"
#include "program/machine/state.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"

#include "program/command_line/notices_internal.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the clock let run `milliseconds`
static void clock_passes(unsigned long long milliseconds)
{
    const unsigned long long until = clock_milliseconds() + milliseconds;
    while (clock_milliseconds() < until)
    {
    }
}

// the key `name` pressed in the editor, where a key with a modifier gives a command
static void key_pressed(const char *name)
{
    notices_key(&(NoticesCfg){.name = name, .editing = 1});
}

// the notices at rest: Do Not Disturb off, the timers whose time came taken, and the notice displayed taken away
static void notices_rested(void)
{
    notices_focus(&(NoticesCfg){.on = 0});
    (void)notices_step();
    if (notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}))
    {
        notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
    }
}

// whether the status bar shows `text`
static int showing(const char *text)
{
    char notice[PATH_MAX_LEN] = "";
    const int noticed = notice_displayed(&(NoticesCfg){.text_out = notice});
    return noticed &&
           cellul.eq(&(CatenaFinitaCfg){.src = notice, .cap = POOL_BYTES, .other = text, .other_cap = POOL_BYTES});
}

void test_a_notice_answering_a_command_shows_at_once_and_is_five_seconds(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 3 places.", .failed = 0});
    TEST_ASSERT_TRUE(showing("Formatted 3 places."));
    TEST_ASSERT_FALSE(command_line_notice_failed());
    const unsigned long long deadline = notices_due_ms();
    const unsigned long long now = clock_milliseconds();
    TEST_ASSERT_TRUE_MESSAGE((deadline > now + NOTICES_DISPLAYED_MS - 500ULL) &&
                                 (deadline <= now + NOTICES_DISPLAYED_MS),
                             "the word is five seconds");
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_NOTICE});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a press on the word takes it away");
}

void test_a_failure_is_fifteen_seconds_and_shows_its_first_line(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "saved.txt: it could not be written\nAccess is denied.", .failed = 1});
    TEST_ASSERT_TRUE(showing("saved.txt: it could not be written"));
    TEST_ASSERT_TRUE(command_line_notice_failed());
    TEST_ASSERT_TRUE(notices_due_ms() > clock_milliseconds() + NOTICES_DISPLAYED_MS);
    notices_rested();
}

void test_a_notice_of_a_long_command_shows_at_once(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notice_post(&(NoticesCfg){.text = "The save ended.", .failed = 1});
    TEST_ASSERT_TRUE_MESSAGE(showing("The save ended."), "the command still runs, and its notice answers it");
    notices_commanded();
    notices_rested();
}

void test_a_notice_after_a_long_command_shows_at_once(void)
{
    notices_rested();
    key_pressed("Ctrl+S");
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_commanded();
    notice_post(&(NoticesCfg){.text = "The job ended.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("The job ended."), "the time of an answer starts as the command ends");
    notices_rested();
}

void test_a_notice_of_a_command_of_the_command_line_shows_at_once(void)
{
    notices_rested();
    notices_commanded();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_command();
    notice_post(&(NoticesCfg){.text = "No comment has it.", .failed = 1});
    TEST_ASSERT_TRUE(showing("No comment has it."));
    notices_commanded();
    notices_rested();
}

void test_a_notice_answering_nothing_waits_for_the_keys_to_rest(void)
{
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "The run ended.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "typing goes on, and the notice waits");
    clock_passes(NOTICES_REST_MS + 100ULL);
    (void)notices_step();
    TEST_ASSERT_TRUE_MESSAGE(showing("The run ended."), "the keys at rest, it shows");
    notices_rested();
}

void test_a_break_shows_the_last_notice_waiting(void)
{
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "First.", .failed = 0});
    notice_post(&(NoticesCfg){.text = "Second.", .failed = 0});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    command_line_notices_break();
    TEST_ASSERT_TRUE(showing("Second."));
    notices_rested();
}

void test_focus_stops_every_notice_until_it_ends(void)
{
    notices_rested();
    notices_focus(&(NoticesCfg){.on = 1});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Stopped by Do Not Disturb.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "Do Not Disturb stops a notice that answers a command");
    TEST_ASSERT_TRUE(notices_focused());
    TEST_ASSERT_EQUAL_UINT(1u, notices_waiting());
    command_line_notices_break();
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a break does not end Do Not Disturb");
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_FOCUS});
    TEST_ASSERT_FALSE_MESSAGE(notices_focused(), "a press on Do Not Disturb ends it");
    TEST_ASSERT_TRUE(showing("Stopped by Do Not Disturb."));
    TEST_ASSERT_EQUAL_UINT(0u, notices_waiting());
    notices_rested();
}

void test_silence_puts_a_type_away_for_good_and_show_again_brings_it_back(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 3 places.", .failed = 0});
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 12 places.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "the type, its counts any, is put away");
    notice_post(&(NoticesCfg){.text = "Already formatted.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("Already formatted."), "another type still shows");
    notices_show_again(&(NoticesCfg){.type = "Formatted # places."});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Formatted 4 places.", .failed = 0});
    TEST_ASSERT_TRUE(showing("Formatted 4 places."));
    notices_rested();
}

void test_the_types_put_away_are_listed_one_a_line_and_none_where_none_is(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    notices_show_again(&(NoticesCfg){.type = "Formatted # places."});
    notices_show_again(&(NoticesCfg){.type = "Saved # files."});
    char *away = notices_away_alloc();
    if (away != EMBED_NULL)
    {
        notices_away_end(&(NoticesCfg){.away = away});
    }
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Saved 2 files.", .failed = 0});
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    CLI_TEST_ASSERT_CONTAINS("Saved # files.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    notices_show_again(&(NoticesCfg){.type = "Saved # files."});
    notices_rested();
}

void test_the_types_put_away_are_restored_from_the_folders_entries(void)
{
    static const char s_changes[] = "{\"notices-away\":\"Restored # times.\\n\"}";
    char folder[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    cli_unity_folder("notices_state", folder);
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = folder, .changes = s_changes,
                                .length = EMBED_SIZEOF(s_changes) - 1u, .err_msg = &err_msg));
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    notices_restore(&(NoticesCfg){.entries = &entries});
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
    char *const away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    CLI_TEST_ASSERT_CONTAINS("Restored # times.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "Restored 3 times.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a type restored as put away stays away");
    notices_show_again(&(NoticesCfg){.type = "Restored # times."});
    notices_rested();
}

void test_a_pointer_press_is_answered_at_once_and_the_notices_end_takes_every_notice_away(void)
{
    notices_rested();
    notices_pointer();
    notice_post(&(NoticesCfg){.text = "Pressed.", .failed = 0});
    TEST_ASSERT_TRUE_MESSAGE(showing("Pressed."), "a notice answering a pointer press shows at once");
    notices_rested();
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "Nothing answered.", .failed = 0});
    TEST_ASSERT_FALSE_MESSAGE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}),
                              "a notice answering no command waits after input");
    notices_end();
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(0u, notices_waiting());
}

// the types put away contain `type`
static int put_away(const char *type)
{
    char *const away = notices_away_alloc();
    const int found =
        (away != EMBED_NULL) &&
        (cellul.find(&(CatenaFinitaCfg){.src = away, .cap = POOL_BYTES, .other = type, .other_cap = POOL_BYTES}) !=
         EMBED_NULL);
    notices_away_end(&(NoticesCfg){.away = away});
    return found;
}

// a notice `text` posted as the answer to a key, and its type put away
static void silenced(const char *text)
{
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = text, .failed = 0});
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
}

void test_a_cell_that_the_pool_refuses_takes_no_type_out_of_the_types_put_away(void)
{
#if defined(__linux__)
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    silenced("Kept 1 type.");
    TEST_ASSERT_TRUE(put_away("Kept # type."));
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        cli_unity_take_refused(at);
        silenced("Swept 2 types.");
        notices_show_again(&(NoticesCfg){.type = "Swept # types."});
        refused = cli_unity_take_ended();
        // a failure gives the number of the take
        TEST_ASSERT_EQUAL_UINT(at, put_away("Kept # type.") ? at : 0u);
        notices_rested();
    }
    TEST_ASSERT_FALSE(put_away("Swept # types."));
    // the same for a type shown again
    at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        silenced("Shown 3 types.");
        cli_unity_take_refused(at);
        notices_show_again(&(NoticesCfg){.type = "Shown # types."});
        refused = cli_unity_take_ended();
        TEST_ASSERT_EQUAL_UINT(at, put_away("Kept # type.") ? at : 0u);
    }
    TEST_ASSERT_FALSE(put_away("Shown # types."));
    notices_show_again(&(NoticesCfg){.type = "Kept # type."});
    notices_rested();
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_key_with_a_modifier_and_a_function_key_give_commands(void)
{
    static const char *const s_commands[5] = {"Alt+X", "Meta+X", "Mod+X", "F5", "F12"};
    // no name at all is a key that types
    static const char *const s_types[5] = {"a", "F", "Fx", "Left", EMBED_NULL};
    notices_rested();
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        key_pressed(s_commands[at]);
        notice_post(&(NoticesCfg){.text = "Answers a command.", .failed = 0});
        TEST_ASSERT_TRUE_MESSAGE(showing("Answers a command."), s_commands[at]);
        notices_rested();
    }
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        key_pressed(s_types[at]);
        notice_post(&(NoticesCfg){.text = "Answers no command.", .failed = 0});
        TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    }
    command_line_notices_break();
    notices_rested();
    // a key that the editor does not take gives a command
    notices_key(&(NoticesCfg){.name = "a", .editing = 0});
    notice_post(&(NoticesCfg){.text = "Answers a command.", .failed = 0});
    TEST_ASSERT_TRUE(showing("Answers a command."));
    notices_rested();
}

void test_the_timers_show_the_notice_that_waits_and_take_the_one_on_show_away(void)
{
    notices_rested();
    TEST_ASSERT_EQUAL_UINT64(0ULL, notices_due_ms());
    TEST_ASSERT_EQUAL_INT(0, notices_step());
    key_pressed("Ctrl+S");
    const unsigned long long began = clock_milliseconds();
    notice_post(&(NoticesCfg){.text = "On show.", .failed = 0});
    TEST_ASSERT_TRUE(notices_due_ms() >= (began + NOTICES_DISPLAYED_MS));
    clock_passes(NOTICES_ANSWERS_MS + 100ULL);
    notices_input();
    notice_post(&(NoticesCfg){.text = "Waits.", .failed = 0});
    // the keys rest before the notice on show goes, and thus the rest is the next timer
    TEST_ASSERT_TRUE(notices_due_ms() < (began + NOTICES_DISPLAYED_MS));
    TEST_ASSERT_EQUAL_INT(0, notices_step());
    TEST_ASSERT_TRUE(showing("On show."));
    clock_passes(NOTICES_DISPLAYED_MS - NOTICES_REST_MS - NOTICES_ANSWERS_MS);
    notices_input();
    // input again, and the notice on show goes first
    TEST_ASSERT_TRUE(notices_due_ms() >= (began + NOTICES_DISPLAYED_MS));
    while (clock_milliseconds() < notices_due_ms())
    {
    }
    TEST_ASSERT_EQUAL_INT(1, notices_step());
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    // the notice that waits is the next timer alone
    while (clock_milliseconds() < notices_due_ms())
    {
    }
    TEST_ASSERT_EQUAL_INT(1, notices_step());
    TEST_ASSERT_TRUE(showing("Waits."));
    notices_rested();
}

void test_a_full_list_lets_its_oldest_notice_go(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    silenced("Quiet 1 type.");
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "The oldest.", .failed = 0});
    // the notices of a type put away go to the list and change nothing on the status bar
    for (unsigned int at = 1u; at < NOTICES_LISTED; at += 1u)
    {
        notice_post(&(NoticesCfg){.text = "Quiet 2 type.", .failed = 0});
    }
    TEST_ASSERT_TRUE(showing("The oldest."));
    notice_post(&(NoticesCfg){.text = "Quiet 3 type.", .failed = 0});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    notices_show_again(&(NoticesCfg){.type = "Quiet # type."});
    // and as many wait at most
    notices_focus(&(NoticesCfg){.on = 1});
    for (unsigned int at = 0u; at < (NOTICES_LISTED + 3u); at += 1u)
    {
        notice_post(&(NoticesCfg){.text = "One that waits.", .failed = 0});
    }
    TEST_ASSERT_EQUAL_UINT(NOTICES_LISTED, notices_waiting());
    TEST_ASSERT_EQUAL_UINT64(0ULL, notices_due_ms());
    TEST_ASSERT_EQUAL_INT(0, notices_step());
    notices_rested();
}

void test_a_type_shown_again_leaves_the_others_away(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    silenced("First type.");
    silenced("Second type.");
    silenced("Third type.");
    notices_show_again(&(NoticesCfg){.type = "Second type."});
    notices_show_again(&(NoticesCfg){.type = "No such type."});
    char *const away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    CLI_TEST_ASSERT_CONTAINS("First type.\nThird type.", away);
    CLI_TEST_ASSERT_NOT_CONTAINS("Second type.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    notices_show_again(&(NoticesCfg){.type = "First type."});
    notices_show_again(&(NoticesCfg){.type = "Third type."});
    // with no notice on show, a press on Silence puts nothing away
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    TEST_ASSERT_FALSE(put_away("type."));
    notices_rested();
}

void test_a_restore_that_the_pool_refuses_keeps_the_types_put_away(void)
{
#if defined(__linux__)
    static const char s_changes[] = "{\"notices-away\":\"From the folder.\"}";
    char folder[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    notices_rested();
    cli_unity_folder("notices_restored", folder);
    StateEntries none = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_text_owner});
    silenced("Kept type.");
    // a folder with no such entry changes nothing
    notices_restore(&(NoticesCfg){.entries = &none});
    TEST_ASSERT_TRUE(put_away("Kept type."));
    state_entries_release(&(StateEntriesCfg){.entries = &none, .owner = g_text_owner});
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = folder, .changes = s_changes,
                                .length = sizeof(s_changes) - 1u, .err_msg = &err_msg));
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_text_owner});
    unsigned int at = 1u;
    for (int refused = 1; refused; at += 1u)
    {
        cli_unity_take_refused(at);
        notices_restore(&(NoticesCfg){.entries = &entries});
        refused = cli_unity_take_ended();
        TEST_ASSERT_EQUAL_UINT(at, put_away(refused ? "Kept type." : "From the folder.") ? at : 0u);
    }
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
    notices_show_again(&(NoticesCfg){.type = "From the folder."});
    notices_rested();
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

#if defined(__linux__)
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    silenced("Silenced with no folder.");
    return put_away("Silenced with no folder.") ? 0 : 1;
}
#endif

void test_a_type_is_put_away_for_the_run_where_the_program_has_no_folder(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_types_restored_after_the_end_of_the_notices_are_put_away(void)
{
    static const char s_changes[] = "{\"notices-away\":\"From the folder.\"}";
    char folder[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SETTING "_HOME",
                                .value = "build/harness/notices_home"));
    // the second end has no list and no types to let go
    notices_end();
    notices_end();
    TEST_ASSERT_NULL(notices_away_alloc());
    cli_unity_folder("notices_ended", folder);
    TEST_ASSERT_TRUE(EMBED_CALL(state_folder.save, StateFolderCfg, .folder = folder, .changes = s_changes,
                                .length = sizeof(s_changes) - 1u, .err_msg = &err_msg));
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_text_owner});
    key_pressed("Ctrl+S");
    notice_post(&(NoticesCfg){.text = "From the folder.", .failed = 0});
    notices_restore(&(NoticesCfg){.entries = &entries});
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
    // a press on no part of the notice leaves it, and one on Silence puts a type away once
    notices_press(&(NoticesCfg){.part = 0u});
    TEST_ASSERT_TRUE(showing("From the folder."));
    notices_press(&(NoticesCfg){.part = NOTICES_PRESS_SILENCE});
    TEST_ASSERT_FALSE(notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}));
    char *const away = notices_away_alloc();
    TEST_ASSERT_NOT_NULL(away);
    TEST_ASSERT_EQUAL_STRING("From the folder.", away);
    notices_away_end(&(NoticesCfg){.away = away});
    notices_end();
    TEST_ASSERT_NULL(notices_away_alloc());
}
