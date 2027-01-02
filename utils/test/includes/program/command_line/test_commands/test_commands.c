// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_commands.c: the cases of the commands and of the menus that open in a window
// (includes/program/command_line/commands.c, commands_keys.c, commands_reader.c). The list is
// utils/test/support/commands.json. The program holds it, and each suite reads the same one
#include "base/system_calls/query_calls.h"
#include "program/command_line/commands.h"
#include "program/command_line/reader_menus.h"
#include "program/machine/settings_internal.h"
#include "program/program_names.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"

// the menus of the list, and the titles that the bar shows: File, Edit, Preferences and Help
#define MENUS 7u
#define TITLES 4u
#define POPUP "view.do-not-disturb"

static CommandLineItem s_item;
static char s_home[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];
static const char *s_disabled_needs;

// the reader cannot choose an item that needs what s_disabled_needs names
static int item_disabled(const CommandLineItem *item)
{
    return (item->needs != EMBED_NULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = item->needs, .other = s_disabled_needs, .cap = 64u});
}

static int item_checked(const CommandLineItem *item)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = item->checks, .other = "quiet", .cap = 64u});
}

// the window's rows for the list that names `name`
static void rows_filled(const char *name)
{
    TEST_ASSERT_EQUAL_STRING("recent", name);
    CommandLineItem item = {
        .label = "a.txt", .command = "open", .keys = "", .args = "a.txt", .needs = "", .checks = ""};
    menus_own_row(&(MenusCfg){.item = &item});
}

static unsigned int menu_of(const char *word)
{
    unsigned int menu = 99u;
    TEST_ASSERT_EQUAL_INT_MESSAGE(
        1, command_line_menu_by_name(&(CommandsWordCfg){.word_text = word, .menu_pointer = &menu}), word);
    return menu;
}

// the command of the row with the mark in the menu open last, or "-" where no row has it
static const char *marked(void)
{
    const unsigned int level = menus_levels() - 1u;
    const int at = menus_level_pointed(&(MenusCfg){.level = level});
    if ((at < 0) || !menus_row(&(MenusCfg){.level = level, .at = (unsigned int)at, .item = &s_item}))
    {
        return "-";
    }
    return (s_item.command[0] != '\0') ? s_item.command : s_item.label;
}

// the key `name` given to the menus: 1 where it was theirs, with 1 in `chose` where the key chose a row into s_item
static int key(const char *name, int *chose)
{
    return command_line_menus_key(&(MenusCfg){.name = name, .chosen = &s_item, .chose = chose});
}

static void pressed(const char *name)
{
    int chose = 0;
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, key(name, &chose), name);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, chose, name);
}

// menus.json of the reader with `text`, read: the answer, with the reason in s_why and the change in `changed`
static int reader_read(const char *text, int *changed)
{
    cli_unity_file(s_home, "menus.json", text);
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int read = reader_menus_read(&(ReaderMenusCfg){.err_msg = &why, .changed_out = changed});
    (void)mmgr_line_finish(&why);
    return read;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("commands_home", s_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_home));
    int changed = 0;
    TEST_ASSERT_EQUAL_INT(1, reader_menus_read(&(ReaderMenusCfg){.err_msg = EMBED_NULL, .changed_out = &changed}));
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_commands_read(&(CommandsCfg){.err_msg = &why}), s_why);
    menus_close(&(MenusCfg){.level = 0u});
    menus_bar(&(MenusCfg){.displayed = TITLES, .folded = 0});
    s_disabled_needs = "never";
    menus_answers(&(MenusOpenCfg){.disabled = item_disabled, .checked = item_checked, .fill = rows_filled});
}

void tearDown(void)
{
}

// another list of the same form takes the place of the first, with its menus and its keys, and the first one comes back
void test_another_list_takes_the_place_of_the_first(void)
{
    static const char s_list[] =
        "{\"line\":[],\"menus\":[{\"title\":\"menu.edit\",\"items\":["
        "{\"label\":\"menu.edit\",\"command\":\"other\",\"keys\":\"Alt+K\",\"also\":\"F3\"}]}]}";
    menus_title_open(&(MenusCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const CommandsCfg other = {.err_msg = &why, .text = s_list, .size = sizeof(s_list) - 1u};
    for (unsigned int turn = 0u; turn < 3u; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_commands_read(&other), s_why);
        TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
        TEST_ASSERT_EQUAL_UINT(1u, command_line_menus());
        TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Alt+K", .item = &s_item}));
        TEST_ASSERT_EQUAL_STRING("other", s_item.command);
        TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "F3", .item = &s_item}));
        // a read that names no list keeps the one that stands
        TEST_ASSERT_EQUAL_INT(1, command_line_commands_read(&(CommandsCfg){.err_msg = EMBED_NULL}));
        TEST_ASSERT_EQUAL_UINT(1u, command_line_menus());
        const CommandsCfg first = {
            .err_msg = &why, .text = (const char *)bundled_commands_json(), .size = bundled_commands_json_size()};
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, command_line_commands_read(&first), s_why);
        TEST_ASSERT_EQUAL_UINT(MENUS, command_line_menus());
        TEST_ASSERT_EQUAL_INT(0, menus_named(&(MenusCfg){.name = "other", .item = &s_item}));
    }
}

void test_the_list_gives_its_menus(void)
{
    // a second read of the list changes nothing
    TEST_ASSERT_EQUAL_INT(1, command_line_commands_read(&(CommandsCfg){.err_msg = EMBED_NULL}));
    TEST_ASSERT_EQUAL_UINT(MENUS, command_line_menus());
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT('{', command_line_commands_text(&(CommandsSizeCfg){.size = &size})[0]);
    TEST_ASSERT_EQUAL_UINT64(bundled_commands_json_size(), size);
    static const char *const s_words[MENUS] = {"file", "edit", "preferences", "preferences.opacity", "preferences.zoom",
                                               POPUP,  "help"};
    static const unsigned int s_items[MENUS] = {6u, 2u, 2u, 0u, 1u, 2u, 2u};
    static const int s_shown[MENUS] = {1, 1, 1, 0, 0, 0, 1};
    for (unsigned int menu = 0u; menu < MENUS; menu += 1u)
    {
        char word[LABEL_MAX_LEN];
        char title[LABEL_MAX_LEN];
        command_line_menu_word(&(CommandsMenuWordCfg){.menu = menu, .word_out = word});
        TEST_ASSERT_EQUAL_STRING(s_words[menu], word);
        TEST_ASSERT_EQUAL_UINT(menu, menu_of(word));
        command_line_menu_title(&(CommandsMenuTitleCfg){.menu = menu, .title = title});
        TEST_ASSERT_EQUAL_STRING(title, menu_title_text(&(MenusCfg){.menu = menu}));
        // the commands of a menu are those of its groups too, and an item with a command keeps the items under it
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_items[menu] + ((menu == 0u) ? 1u : 0u),
                                       menu_items_count(&(MenusCfg){.menu = menu}), word);
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_shown[menu], menu_displayed(&(MenusCfg){.menu = menu}), word);
    }
    TEST_ASSERT_EQUAL_STRING("", menu_title_text(&(MenusCfg){.menu = MENUS}));
    unsigned int none = 0u;
    TEST_ASSERT_EQUAL_INT(0, command_line_menu_by_name(&(CommandsWordCfg){.word_text = "none", .menu_pointer = &none}));
    char split[LABEL_MAX_LEN];
    command_line_menu_split(&(CommandsMenuSplitCfg){.menu = menu_of("edit"), .split = split});
    TEST_ASSERT_EQUAL_STRING("lane", split);
    command_line_menu_split(&(CommandsMenuSplitCfg){.menu = menu_of("file"), .split = split});
    TEST_ASSERT_EQUAL_STRING("", split);
    static char s_groups[4][LABEL_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(2u, command_line_menu_groups(&(CommandsMenuGroupsCfg){
                                   .menu = menu_of("edit"), .groups = s_groups, .capacity = 4u}));
    TEST_ASSERT_EQUAL_STRING("build", s_groups[0]);
    TEST_ASSERT_EQUAL_STRING("test", s_groups[1]);
    TEST_ASSERT_EQUAL_UINT(1u, command_line_menu_groups(&(CommandsMenuGroupsCfg){
                                   .menu = menu_of("edit"), .groups = s_groups, .capacity = 1u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_groups(&(CommandsMenuGroupsCfg){
                                   .menu = menu_of("file"), .groups = s_groups, .capacity = 4u}));
}

void test_a_menu_gives_its_items_and_its_rows(void)
{
    const unsigned int file = menu_of("file");
    const unsigned int count = menu_items_count(&(MenusCfg){.menu = file});
    CommandLineItem *items = command_line_items_alloc(&(MenusCfg){.count = count});
    TEST_ASSERT_NOT_NULL(items);
    TEST_ASSERT_EQUAL_UINT(
        count, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = file, .capacity = count, .items = items}));
    static const char *const s_commands[] = {"save", "quiet", "one", "deepest", "deep", "secret", "zoom"};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(s_commands[at], items[at].command);
    }
    TEST_ASSERT_EQUAL_STRING("Mod+S", items[0].keys);
    TEST_ASSERT_EQUAL_STRING("Save", items[0].label);
    TEST_ASSERT_EQUAL_STRING("Shift+F5", items[1].also);
    TEST_ASSERT_TRUE(items[5].hidden);
    TEST_ASSERT_EQUAL_UINT(
        2u, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = file, .capacity = 2u, .items = items}));
    items_release(&(MenusCfg){.items = items});
    // the rows of a list are the entries as they stand, the lines too
    const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = file});
    const unsigned int rows = command_line_rows_count(&(MenusCfg){.list = list});
    TEST_ASSERT_EQUAL_UINT(6u, rows);
    items = command_line_items_alloc(&(MenusCfg){.count = rows});
    TEST_ASSERT_EQUAL_UINT(rows, command_line_menu_rows(&(MenusCfg){.list = list, .items = items, .capacity = rows}));
    TEST_ASSERT_TRUE(items[1].line);
    TEST_ASSERT_TRUE(items[3].list != 0u);
    TEST_ASSERT_EQUAL_UINT(3u, command_line_menu_rows(&(MenusCfg){.list = list, .items = items, .capacity = 3u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_rows(&(MenusCfg){.list = 0u, .items = items, .capacity = 3u}));
    items_release(&(MenusCfg){.items = items});
    TEST_ASSERT_EQUAL_UINT(0u, command_line_rows_count(&(MenusCfg){.list = 0u}));
    TEST_ASSERT_NULL(command_line_items_alloc(&(MenusCfg){.count = 0u}));
    // a menu with no items has no list, and the words of the command line have one
    const unsigned int empty = menu_of("preferences.opacity");
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_list(&(MenusCfg){.menu = empty}));
    TEST_ASSERT_EQUAL_UINT(
        0u, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = empty, .capacity = 1u, .items = &s_item}));
    TEST_ASSERT_EQUAL_UINT(2u, command_line_rows_count(&(MenusCfg){.list = line_list()}));
}

void test_the_usage_has_a_line_for_each_word(void)
{
    char said[1024];
    VerbaLinea sink = mmgr_line_over(said, sizeof(said));
    query_terminal_sink(&(QueryErrorsCtx){.sink = &sink});
    const unsigned int rows = command_line_usage_written(line_list());
    query_terminal_sink(&(QueryErrorsCtx){.sink = EMBED_NULL});
    (void)mmgr_line_finish(&sink);
    TEST_ASSERT_EQUAL_UINT(2u, rows);
    TEST_ASSERT_EQUAL_STRING("help [word]\n    Help\nversion \n    About\n", said);
}

void test_a_command_and_a_chain_find_their_item(void)
{
    TEST_ASSERT_EQUAL_INT(1, command_line_menu_command(
                                 &(CommandsMenuCfg){.menu = menu_of("file"), .word_text = "deepest", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("Undo", s_item.label);
    TEST_ASSERT_EQUAL_INT(0, command_line_menu_command(
                                 &(CommandsMenuCfg){.menu = menu_of("file"), .word_text = "undo", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, command_line_menu_command(&(CommandsMenuCfg){
                                 .menu = menu_of("preferences.opacity"), .word_text = "undo", .item = &s_item}));
    // a setting has its key as the chain of the commands
    TEST_ASSERT_EQUAL_INT(1, setting_node(&(CommandsMenuCfg){.word_text = "editor", .item = &s_item}));
    const unsigned int under = s_item.list;
    TEST_ASSERT_EQUAL_INT(
        1, command_line_item_command(&(CommandsMenuCfg){.list = under, .word_text = "size", .item = &s_item}));
    TEST_ASSERT_TRUE(s_item.machine);
    TEST_ASSERT_EQUAL_INT(
        0, command_line_item_command(&(CommandsMenuCfg){.list = 0u, .word_text = "size", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, setting_node(&(CommandsMenuCfg){.word_text = "editor.runner", .item = &s_item}));
    TEST_ASSERT_TRUE(s_item.reader && s_item.setting);
    // a node marked `each` is the node of each key that starts with it
    TEST_ASSERT_EQUAL_INT(1, setting_node(&(CommandsMenuCfg){.word_text = "keys.save.all", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("source", s_item.action);
    TEST_ASSERT_EQUAL_STRING("Keyboard Shortcuts", s_item.hint);
    static const char *const s_none[] = {"editor.none", "none", "editor.size.more", "save"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, setting_node(&(CommandsMenuCfg){.word_text = s_none[at], .item = &s_item}),
                                      s_none[at]);
    }
    TEST_ASSERT_EQUAL_INT(1, chain_item(&(CommandsMenuCfg){.word_text = "save", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, chain_item(&(CommandsMenuCfg){.word_text = "save.more", .item = &s_item}));
    // a tree cannot set the settings that are the reader's alone
    TEST_ASSERT_EQUAL_INT(1, settings_tree_scope(&(SettingsKeyCtx){.key = "editor.runner"}));
    TEST_ASSERT_EQUAL_INT(1, settings_tree_scope(&(SettingsKeyCtx){.key = "keys.save"}));
    TEST_ASSERT_EQUAL_INT(0, settings_tree_scope(&(SettingsKeyCtx){.key = "editor.size"}));
    TEST_ASSERT_EQUAL_INT(0, settings_tree_scope(&(SettingsKeyCtx){.key = "none"}));
}

void test_the_words_that_an_item_needs_are_those_outside_the_brackets(void)
{
    static const struct
    {
        const char *args;
        unsigned int needs;
    } s_cases[] = {{"", 0u},     {"<path> [name] <line>:<col>", 2u}, {"[<path>]", 0u},    {"<a file> <b>", 2u},
                   {"word", 0u}, {"[a [<b>] <c>] <d>", 1u},          {"] <a> > <b>", 2u}, {"--to=<a>", 1u}};
    for (unsigned int each = 0u; each < (sizeof(s_cases) / sizeof(s_cases[0])); each += 1u)
    {
        const CommandLineItem item = {.args = s_cases[each].args};
        TEST_ASSERT_EQUAL_UINT_MESSAGE(s_cases[each].needs,
                                       command_line_item_words_need(&(CommandsItemCfg){.item_read = &item}),
                                       s_cases[each].args);
    }
}

void test_keys_name_a_stroke_whatever_the_order_of_their_modifiers(void)
{
    static const struct
    {
        const char *keys;
        const char *name;
        int same;
    } s_cases[] = {{"Mod+S", "Ctrl+S", 1},
                   {"Alt+Shift+F4", "Shift+Alt+F4", 1},
                   {"Mod+S", "Mod+s", 0},
                   {"Mod+S", "S", 0},
                   {"Ctrl+K V", "Mod+K V", 1},
                   {"Ctrl+K V", "Mod+K", 0},
                   {"Ctrl+K", "Mod+K V", 0},
                   {"Ctrl+K V", "Mod+K W", 0},
                   {"", "", 0},
                   {"Ctrl+", "Ctrl+", 0},
                   {"F5", "F5", 1}};
    for (unsigned int each = 0u; each < (sizeof(s_cases) / sizeof(s_cases[0])); each += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(
            s_cases[each].same, menus_keys_name(&(MenusCfg){.keys = s_cases[each].keys, .name = s_cases[each].name}),
            s_cases[each].keys);
    }
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Ctrl+S", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("save", s_item.command);
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Mod+K V", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("quiet", s_item.command);
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Shift+F5", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("quiet", s_item.command);
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Shift+Alt+F4", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("deepest", s_item.command);
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "F12", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_chord_first(&(MenusCfg){.name = "Ctrl+K"}));
    TEST_ASSERT_EQUAL_INT(0, menus_chord_first(&(MenusCfg){.name = "Ctrl+S"}));
    // the second keys need the editor, and the save needs a file
    s_disabled_needs = "editor";
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "Shift+F5", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Mod+K V", .item = &s_item}));
    s_disabled_needs = "file";
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "Mod+S", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_named(&(MenusCfg){.name = "save", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, menus_named(&(MenusCfg){.name = "none", .item = &s_item}));
    // with no answers of a window, each item is on and shows no state
    TEST_ASSERT_EQUAL_INT(1, menus_checked(&(MenusCfg){.rows = &(CommandLineItem){.checks = "quiet"}}));
    TEST_ASSERT_EQUAL_INT(1, menus_disabled(&(MenusCfg){.rows = &(CommandLineItem){.needs = "file"}}));
    menus_answers(&(MenusOpenCfg){.fill = EMBED_NULL});
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Mod+S", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, menus_checked(&(MenusCfg){.rows = &(CommandLineItem){.checks = "quiet"}}));
    TEST_ASSERT_EQUAL_INT(0, menus_disabled(&(MenusCfg){.rows = &(CommandLineItem){.needs = "file"}}));
}

void test_a_title_opens_and_the_keys_step_through_its_rows(void)
{
    TEST_ASSERT_EQUAL_UINT(TITLES, menu_titles());
    menus_title_press(&(MenusCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    // the hidden row does not show, and the line takes no mark
    TEST_ASSERT_EQUAL_UINT(5u, menus_level_rows(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_STRING("save", marked());
    pressed("Down");
    TEST_ASSERT_EQUAL_STRING("quiet", marked());
    pressed("Up");
    pressed("Up");
    TEST_ASSERT_EQUAL_STRING("zoom", marked());
    pressed("Home");
    TEST_ASSERT_EQUAL_STRING("save", marked());
    pressed("End");
    TEST_ASSERT_EQUAL_STRING("zoom", marked());
    pressed("Down");
    TEST_ASSERT_EQUAL_STRING("save", marked());
    pressed("z");
    TEST_ASSERT_EQUAL_STRING("zoom", marked());
    pressed("L");
    TEST_ASSERT_EQUAL_STRING("Language", marked());
    pressed("q");
    TEST_ASSERT_EQUAL_STRING("Language", marked());
    TEST_ASSERT_EQUAL_INT(0, menus_selectable(&(MenusCfg){.level = 0u, .at = 1u}));
    TEST_ASSERT_EQUAL_INT(0, menus_selectable(&(MenusCfg){.level = 0u, .at = 9u}));
    TEST_ASSERT_EQUAL_INT(0, menus_selectable(&(MenusCfg){.level = 2u, .at = 0u}));
    // a second press on the title closes it
    menus_title_press(&(MenusCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    TEST_ASSERT_EQUAL_INT(-1, menus_open_title());
    // with no menu open, a key is not theirs
    int chose = 0;
    TEST_ASSERT_EQUAL_INT(0, key("Down", &chose));
}

void test_up_with_no_mark_goes_to_the_last_row(void)
{
    menus_title_open(&(MenusCfg){.at = 1u, .marked = 0});
    TEST_ASSERT_EQUAL_STRING("-", marked());
    pressed("Up");
    TEST_ASSERT_EQUAL_STRING("redo", marked());
    menus_title_open(&(MenusCfg){.at = 1u, .marked = 0});
    pressed("Down");
    TEST_ASSERT_EQUAL_STRING("undo", marked());
}

void test_a_key_with_a_modifier_is_not_of_the_open_menu(void)
{
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    int chose = 0;
    static const char *const s_names[] = {"Mod+S", "Ctrl+S", "Shift+Down", "Ctrl+Alt+f"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, key(s_names[at], &chose), s_names[at]);
        TEST_ASSERT_EQUAL_STRING("save", marked());
    }
}

void test_the_keys_step_between_the_menus_and_their_lists(void)
{
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    pressed("Right");
    TEST_ASSERT_EQUAL_INT(1, menus_open_title());
    pressed("Left");
    pressed("Left");
    TEST_ASSERT_EQUAL_INT(3, menus_open_title());
    pressed("Right");
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    // into the list, which has the row that the window fills in after its own rows
    pressed("l");
    pressed("Right");
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_INT(3, menus_level_opened(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_UINT(3u, menus_level_rows(&(MenusCfg){.level = 1u}));
    TEST_ASSERT_EQUAL_STRING("one", marked());
    pressed("End");
    TEST_ASSERT_EQUAL_STRING("open", marked());
    TEST_ASSERT_EQUAL_STRING("a.txt", s_item.args);
    TEST_ASSERT_EQUAL_STRING("a.txt", menus_own_word(&(MenusCfg){.item_args = s_item.args}));
    pressed("Left");
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    TEST_ASSERT_EQUAL_INT(-1, menus_level_opened(&(MenusCfg){.level = 0u}));
    // four menus can be open one under another, and a list under the last one does not open
    pressed("Enter");
    pressed("Down");
    pressed("Space");
    pressed("Enter");
    TEST_ASSERT_EQUAL_UINT(MENU_LEVELS, menus_levels());
    TEST_ASSERT_EQUAL_STRING("Edit", marked());
    pressed("Enter");
    TEST_ASSERT_EQUAL_UINT(MENU_LEVELS, menus_levels());
    pressed("Escape");
    TEST_ASSERT_EQUAL_UINT(MENU_LEVELS - 1u, menus_levels());
    pressed("Tab");
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    TEST_ASSERT_EQUAL_UINT(0u, menus_level_rows(&(MenusCfg){.level = MENU_LEVELS}));
    TEST_ASSERT_EQUAL_INT(-1, menus_level_pointed(&(MenusCfg){.level = MENU_LEVELS}));
    TEST_ASSERT_EQUAL_INT(-1, menus_level_opened(&(MenusCfg){.level = MENU_LEVELS}));
    TEST_ASSERT_EQUAL_UINT(0u, menus_level_serial(&(MenusCfg){.level = MENU_LEVELS}));
}

void test_alt_with_the_character_of_a_title_opens_it(void)
{
    int chose = 0;
    // File has the f, Edit the e, Preferences the p and Help the h
    static const char *const s_names[TITLES] = {"Alt+f", "Alt+E", "Alt+p", "Alt+h"};
    for (int at = 0; at < (int)TITLES; at += 1)
    {
        TEST_ASSERT_EQUAL_INT(1, key(s_names[at], &chose));
        TEST_ASSERT_EQUAL_INT(at, menus_open_title());
    }
    TEST_ASSERT_EQUAL_INT(0, key("Alt+x", &chose));
    TEST_ASSERT_EQUAL_INT(0, key("Alt+F4", &chose));
    TEST_ASSERT_EQUAL_INT(0, key("Alt+", &chose));
    TEST_ASSERT_EQUAL_INT(0, key("Alt+Mod+f", &chose));
    // a title that the bar folds has no character
    menus_bar(&(MenusCfg){.displayed = 1u, .folded = 1});
    TEST_ASSERT_EQUAL_INT(0, key("Alt+e", &chose));
}

void test_the_titles_that_do_not_fit_fold_into_a_last_one(void)
{
    menus_bar(&(MenusCfg){.displayed = 1u, .folded = 1});
    menus_title_open(&(MenusCfg){.at = 1u, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(3u, menus_level_rows(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_STRING("Edit", marked());
    pressed("Enter");
    TEST_ASSERT_EQUAL_STRING("undo", marked());
    // the bar has two places, File and the last one
    pressed("Left");
    pressed("Left");
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    pressed("Left");
    TEST_ASSERT_EQUAL_INT(1, menus_open_title());
    menus_bar(&(MenusCfg){.displayed = TITLES, .folded = 1});
    menus_title_open(&(MenusCfg){.at = TITLES, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(0u, menus_level_rows(&(MenusCfg){.level = 0u}));
    menus_bar(&(MenusCfg){.displayed = TITLES, .folded = 0});
    menus_title_open(&(MenusCfg){.at = TITLES, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(0u, menus_level_rows(&(MenusCfg){.level = 0u}));
}

void test_a_row_is_chosen_by_a_press_and_by_a_key(void)
{
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    int chose = 0;
    TEST_ASSERT_EQUAL_INT(1, key("Enter", &chose));
    TEST_ASSERT_EQUAL_INT(1, chose);
    TEST_ASSERT_EQUAL_STRING("save", s_item.command);
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 0});
    // a line, a row that is off, and a row with a list
    TEST_ASSERT_EQUAL_INT(0, menus_row_press(&(MenusCfg){.level = 0u, .at = 1u, .chosen = &s_item}));
    s_disabled_needs = "file";
    TEST_ASSERT_EQUAL_INT(0, menus_row_press(&(MenusCfg){.level = 0u, .at = 0u, .chosen = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, menus_row_press(&(MenusCfg){.level = 0u, .at = 3u, .chosen = &s_item}));
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_INT(1, menus_row_press(&(MenusCfg){.level = 1u, .at = 0u, .chosen = &s_item}));
    TEST_ASSERT_EQUAL_STRING("one", s_item.command);
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
}

void test_the_pointer_opens_and_closes_after_its_rest(void)
{
    // a move over a title opens nothing until a title is open
    menus_title_move(&(MenusCfg){.at = 1u});
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    menus_title_open(&(MenusCfg){.at = 1u, .marked = 0});
    const unsigned int serial = menus_level_serial(&(MenusCfg){.level = 0u});
    menus_title_move(&(MenusCfg){.at = 1u});
    TEST_ASSERT_EQUAL_UINT(serial, menus_level_serial(&(MenusCfg){.level = 0u}));
    menus_title_move(&(MenusCfg){.at = 0u});
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    TEST_ASSERT_TRUE(menus_level_serial(&(MenusCfg){.level = 0u}) != serial);
    menus_row_move(&(MenusCfg){.level = 0u, .at = 0u});
    TEST_ASSERT_EQUAL_UINT64(0ULL, menus_rest_due());
    TEST_ASSERT_EQUAL_INT(0, menus_rest());
    menus_row_move(&(MenusCfg){.level = 0u, .at = 3u});
    menus_row_move(&(MenusCfg){.level = 0u, .at = 3u});
    menus_row_move(&(MenusCfg){.level = 0u, .at = 1u});
    menus_row_move(&(MenusCfg){.level = 3u, .at = 0u});
    TEST_ASSERT_EQUAL_INT(3, menus_level_pointed(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_TRUE(menus_rest_due() != 0ULL);
    TEST_ASSERT_EQUAL_INT(0, menus_rest());
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    platform_paused(MENU_REST_MS + 60ULL);
    TEST_ASSERT_EQUAL_INT(1, menus_rest());
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_INT(-1, menus_level_pointed(&(MenusCfg){.level = 1u}));
    // a rest on a row with no list closes the list beside it
    menus_row_move(&(MenusCfg){.level = 0u, .at = 4u});
    platform_paused(MENU_REST_MS + 60ULL);
    TEST_ASSERT_EQUAL_INT(1, menus_rest());
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
}

void test_a_part_opens_a_menu_of_its_own_rows(void)
{
    menus_own_begin();
    // the text of a row is the part's own, and the menu keeps its own copy
    char label[16] = "first";
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){
                        .label = label, .command = "go", .keys = "", .args = "here", .needs = "", .checks = ""}});
    label[0] = 'F';
    menus_own_line();
    TEST_ASSERT_EQUAL_INT(1, menus_own_named(&(MenusCfg){.command = "save", .item_args = "b.txt"}));
    TEST_ASSERT_EQUAL_INT(0, menus_own_named(&(MenusCfg){.command = "none", .item_args = "b.txt"}));
    TEST_ASSERT_EQUAL_INT(1, menus_popup(&(MenusCfg){.word = POPUP, .item_args = "c.txt"}));
    TEST_ASSERT_EQUAL_INT(0, menus_popup(&(MenusCfg){.word = "file", .item_args = "c.txt"}));
    TEST_ASSERT_EQUAL_UINT(6u, menus_own_count());
    menus_own_relabel(&(MenusCfg){.at = 2u, .label = "Keep"});
    menus_own_relabel(&(MenusCfg){.at = 9u, .label = "Keep"});
    static const char *const s_labels[] = {"first", "", "Keep", "Undo", "", "Redo"};
    static const char *const s_words[] = {"here", "", "b.txt", "c.txt", "", "c.txt"};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, menus_own_read(&(MenusCfg){.at = at, .item = &s_item}));
        TEST_ASSERT_EQUAL_STRING(s_labels[at], s_item.label);
        TEST_ASSERT_EQUAL_STRING(s_words[at], s_item.args);
        TEST_ASSERT_EQUAL_INT(((at == 1u) || (at == 4u)) ? 1 : 0, s_item.line);
    }
    TEST_ASSERT_EQUAL_INT(0, menus_own_read(&(MenusCfg){.at = 6u, .item = &s_item}));
    menus_own_open(
        &(MenusCfg){.rows = EMBED_NULL, .count = menus_own_count(), .place = MENU_PLACE_POINT, .x = 12, .y = -7});
    TEST_ASSERT_EQUAL_UINT(MENU_PLACE_POINT, menus_place());
    TEST_ASSERT_EQUAL_INT(12, menus_x());
    TEST_ASSERT_EQUAL_INT(-7, menus_y());
    TEST_ASSERT_EQUAL_INT(-1, menus_open_title());
    TEST_ASSERT_EQUAL_STRING("go", marked());
    // no title is open, and thus Left and Right open none
    pressed("Right");
    pressed("Left");
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    // the rows of the caller, with none that the reader can choose
    static const CommandLineItem s_rows[] = {{.label = "a", .command = "", .needs = ""},
                                             {.label = "b", .command = "b", .needs = "never"}};
    menus_own_open(&(MenusCfg){.rows = s_rows, .count = 2u, .place = MENU_PLACE_TERMINAL_KEYS});
    TEST_ASSERT_EQUAL_UINT(MENU_PLACE_TERMINAL_KEYS, menus_place());
    TEST_ASSERT_EQUAL_INT(-1, menus_level_pointed(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_INT(1, menus_row(&(MenusCfg){.level = 0u, .at = 1u, .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("b", s_item.label);
    pressed("Enter");
    // the pattern of an item of the list is no word to run with
    TEST_ASSERT_EQUAL_INT(1, menus_named(&(MenusCfg){.name = "save", .item = &s_item}));
    TEST_ASSERT_NULL(menus_own_word(&(MenusCfg){.item_args = s_item.args}));
    TEST_ASSERT_NULL(menus_own_word(&(MenusCfg){.item_args = ""}));
    TEST_ASSERT_NULL(menus_own_word(&(MenusCfg){.item_args = EMBED_NULL}));
}

void test_the_menus_of_the_reader_take_their_places_on_the_bar(void)
{
    int changed = 0;
    TEST_ASSERT_EQUAL_INT(
        1, reader_read("{\"menus\": [{\"title\": \"Edit\", \"items\": [\"undo\", \"-\", \"none\", 7,"
                       " {\"command\": \"save\", \"label\": \"Keep\", \"icon\": \"disk\"}, {\"label\": \"More\", "
                       "\"items\": [\"redo\"]}, {\"items\": []}, {\"label\": \"bad\"}]},"
                       " {\"title\": \"Mine\", \"items\": [\"zoom\"]}, {\"title\": \"Empty\", \"items\": []}, 5],"
                       " \"hide\": [\"File\"], // the file menu\n \"toolbar\": [{\"command\": \"undo\", \"icon\": "
                       "\"back\"}, \"redo\"]}",
                       &changed));
    TEST_ASSERT_EQUAL_INT(1, changed);
    TEST_ASSERT_EQUAL_UINT(4u, menu_titles());
    static const char *const s_titles[] = {"Edit", "Preferences", "Mine", "Help"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        TEST_ASSERT_EQUAL_STRING(s_titles[at],
                                 menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = at})}));
    }
    TEST_ASSERT_EQUAL_UINT(0u, menu_title_menu(&(MenusCfg){.at = 4u}));
    TEST_ASSERT_EQUAL_INT(1, menu_displayed(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = 0u})}));
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(8u, menus_level_rows(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_STRING("undo", marked());
    pressed("Down");
    TEST_ASSERT_EQUAL_STRING("save", marked());
    TEST_ASSERT_EQUAL_STRING("Keep", s_item.label);
    TEST_ASSERT_EQUAL_STRING("Mod+S", s_item.keys);
    TEST_ASSERT_EQUAL_INT(0, menus_selectable(&(MenusCfg){.level = 0u, .at = 2u}));
    TEST_ASSERT_EQUAL_INT(1, menus_row(&(MenusCfg){.level = 0u, .at = 2u, .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("none: no such command", s_item.label);
    pressed("Down");
    pressed("Enter");
    TEST_ASSERT_EQUAL_STRING("redo", marked());
    const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = 0u})});
    TEST_ASSERT_EQUAL_UINT(8u, command_line_rows_count(&(MenusCfg){.list = list}));
    CommandLineItem rows[8];
    TEST_ASSERT_EQUAL_UINT(8u, command_line_menu_rows(&(MenusCfg){.list = list, .items = rows, .capacity = 8u}));
    TEST_ASSERT_TRUE(rows[1].line);
    const char *icon = EMBED_NULL;
    TEST_ASSERT_EQUAL_UINT(2u, reader_toolbar_count(&(ReaderMenusCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_INT(1, reader_toolbar_item(&(ReaderMenusCfg){.at = 0u, .item = &s_item, .icon_out = &icon}));
    TEST_ASSERT_EQUAL_STRING("back", icon);
    TEST_ASSERT_EQUAL_INT(1, reader_toolbar_item(&(ReaderMenusCfg){.at = 1u, .item = &s_item, .icon_out = &icon}));
    TEST_ASSERT_EQUAL_STRING("redo", s_item.command);
    TEST_ASSERT_EQUAL_STRING("", icon);
    TEST_ASSERT_EQUAL_INT(0, reader_toolbar_item(&(ReaderMenusCfg){.at = 2u, .item = &s_item, .icon_out = &icon}));
    // the same text changes nothing, and an empty object gives the menus of the program back
    TEST_ASSERT_EQUAL_INT(1, reader_menus_read(&(ReaderMenusCfg){.err_msg = EMBED_NULL, .changed_out = &changed}));
    TEST_ASSERT_EQUAL_INT(0, changed);
    TEST_ASSERT_EQUAL_INT(1, reader_read("{}", &changed));
    TEST_ASSERT_EQUAL_INT(1, changed);
    TEST_ASSERT_EQUAL_UINT(0u, menus_levels());
    TEST_ASSERT_EQUAL_STRING("File", menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = 0u})}));
    TEST_ASSERT_EQUAL_UINT(0u, reader_toolbar_count(&(ReaderMenusCfg){.at = 0u}));
}

void test_a_menus_file_with_a_fault_says_why(void)
{
    int changed = 0;
    TEST_ASSERT_EQUAL_INT(0, reader_read("{\n\"menus\": [}", &changed));
    CLI_TEST_ASSERT_CONTAINS("line 2", s_why);
    TEST_ASSERT_EQUAL_INT(0, reader_read("[1]", &changed));
    CLI_TEST_ASSERT_CONTAINS("no object", s_why);
    TEST_ASSERT_EQUAL_UINT(TITLES, menu_titles());
    // as many titles as `hide` takes are no fault, and one more is
    char text[1024];
    for (unsigned int more = 0u; more < 2u; more += 1u)
    {
        VerbaLinea line = mmgr_line_over(text, sizeof(text));
        mmgr_line_put(&line, "{\"hide\": [\"edit\"");
        for (unsigned int at = 1u; at < (READER_HIDE + more); at += 1u)
        {
            mmgr_line_put(&line, ", \"x\"");
        }
        mmgr_line_put(&line, "]}");
        TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
        TEST_ASSERT_EQUAL_INT((more == 0u) ? 1 : 0, reader_read(text, &changed));
        TEST_ASSERT_EQUAL_UINT(TITLES - 1u, menu_titles());
    }
    TEST_ASSERT_EQUAL_STRING(command_line_message("reader-menus.past-bounds"), s_why);
    TEST_ASSERT_EQUAL_INT(1, reader_read("", &changed));
}

void test_the_menus_of_the_reader_stay_inside_their_tables(void)
{
    static char s_text[65536];
    int changed = 0;
    // more menus than the table has
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    mmgr_line_put(&line, "{\"menus\": [{\"title\": \"T\", \"items\": [\"undo\"]}");
    for (unsigned int at = 0u; at < READER_MENUS; at += 1u)
    {
        mmgr_line_put(&line, ", {\"title\": \"T\", \"items\": [\"undo\"]}");
    }
    mmgr_line_put(&line, "]}");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_INT(0, reader_read(s_text, &changed));
    TEST_ASSERT_EQUAL_UINT(TITLES + READER_MENUS, menu_titles());
    // more items than the table has, then more lists
    static const char *const s_rows[] = {"\"-\"", "{\"items\": [\"-\"]}"};
    static const unsigned int s_counts[] = {READER_ITEMS + 1u, READER_LISTS + 1u};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        line = mmgr_line_over(s_text, sizeof(s_text));
        mmgr_line_put(&line, "{\"menus\": [{\"title\": \"T\", \"items\": [\"undo\"");
        for (unsigned int at = 0u; at < s_counts[each]; at += 1u)
        {
            mmgr_line_put(&line, ", ");
            mmgr_line_put(&line, s_rows[each]);
        }
        // a menu after the last list has no list of its own, and the bar does not show it
        mmgr_line_put(&line, (each == 0u) ? "]}]}" : "]}, {\"title\": \"U\", \"items\": [\"undo\"]}]}");
        TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
        TEST_ASSERT_EQUAL_INT(0, reader_read(s_text, &changed));
        TEST_ASSERT_EQUAL_STRING(command_line_message("reader-menus.past-bounds"), s_why);
        TEST_ASSERT_EQUAL_UINT(TITLES + 1u, menu_titles());
    }
    // more text than the texts hold
    static char s_label[201];
    memor.set(&(MemoriaCfg){.dst = s_label, .val = 'a', .bytes = sizeof(s_label) - 1u});
    line = mmgr_line_over(s_text, sizeof(s_text));
    mmgr_line_put(&line, "{\"menus\": [{\"title\": \"T\", \"items\": [\"undo\"");
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        mmgr_line_put(&line, ", {\"command\": \"undo\", \"label\": \"");
        mmgr_line_put(&line, s_label);
        mmgr_line_put(&line, "\"}");
    }
    mmgr_line_put(&line, "]}]}");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_INT(0, reader_read(s_text, &changed));
    TEST_ASSERT_EQUAL_STRING(command_line_message("reader-menus.past-bounds"), s_why);
    // a file past the most bytes of one
    static char s_huge[READER_FILE + 2u];
    memor.set(&(MemoriaCfg){.dst = s_huge, .val = ' ', .bytes = sizeof(s_huge) - 1u});
    TEST_ASSERT_EQUAL_INT(0, reader_read(s_huge, &changed));
    TEST_ASSERT_EQUAL_INT(0, changed);
    CLI_TEST_ASSERT_CONTAINS("menus.json", s_why);
}

void test_the_keys_of_the_reader_take_the_place_of_the_keys_of_the_list(void)
{
    // the last case of the suite, as the keys of the reader hold from here on
    static const char *const s_long = "Ctrl+Alt+Shift+F11";
    commands_keys_own(&(MenusCfg){.command = "", .keys = "F1"});
    commands_keys_own(&(MenusCfg){.command = "save", .keys = ""});
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "Mod+S", .item = &s_item}));
    commands_keys_own(&(MenusCfg){.command = "quiet", .keys = "F1"});
    commands_keys_own(&(MenusCfg){.command = "save", .keys = "F3"});
    commands_keys_own(&(MenusCfg){.command = "save", .keys = s_long});
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "Mod+S", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "F3", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = s_long, .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING(s_long, s_item.keys);
    // the second keys of the list go away with the first ones
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "Shift+F5", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "F1", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("quiet", s_item.command);
    // each item of a cell has its own keys at one time
    const unsigned int file = menu_of("file");
    const unsigned int count = menu_items_count(&(MenusCfg){.menu = file});
    CommandLineItem *const items = command_line_items_alloc(&(MenusCfg){.count = count});
    TEST_ASSERT_EQUAL_UINT(
        count, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = file, .capacity = count, .items = items}));
    TEST_ASSERT_EQUAL_STRING(s_long, items[0].keys);
    TEST_ASSERT_EQUAL_STRING("F1", items[1].keys);
    TEST_ASSERT_EQUAL_STRING("F2", items[2].keys);
    items_release(&(MenusCfg){.items = items});
    // many commands grow the cells
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        char command[32];
        VerbaLinea line = mmgr_line_over(command, sizeof(command));
        mmgr_line_put(&line, "command-");
        mmgr_line_decimal(&line, at, 1u);
        TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
        commands_keys_own(&(MenusCfg){.command = command, .keys = "F7"});
    }
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = s_long, .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("save", s_item.command);
    // a command and keys past the room of a label: the keys end inside it, and no other command changes
    static char s_past[LABEL_MAX_LEN + 50u];
    memor.set(&(MemoriaCfg){.dst = s_past, .val = 'k', .bytes = sizeof(s_past) - 1u});
    commands_keys_own(&(MenusCfg){.command = s_past, .keys = "F8"});
    commands_keys_own(&(MenusCfg){.command = s_past, .keys = "F8"});
    commands_keys_own(&(MenusCfg){.command = "zoom", .keys = s_past});
    TEST_ASSERT_EQUAL_INT(1, menus_named(&(MenusCfg){.name = "zoom", .item = &s_item}));
    TEST_ASSERT_EQUAL_UINT64(LABEL_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_item.keys));
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "F8", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = s_long, .item = &s_item}));
}

// the list `text` read in place of the one that stands: the answer, with the reason in s_why
static int list_read(const char *text)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int read =
        command_line_commands_read(&(CommandsCfg){.err_msg = &why, .text = text, .size = CLI_UNITY_LENGTH(text)});
    (void)mmgr_line_finish(&why);
    return read;
}

void test_a_list_with_a_fault_says_why_and_keeps_no_cell(void)
{
    static const char *const s_lists[] = {"{\"menus\":[", "{\"line\":[]}", "{\"menus\":3}", "{\"menus\":{}}"};
    for (unsigned int at = 0u; at < (sizeof(s_lists) / sizeof(s_lists[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, list_read(s_lists[at]), s_lists[at]);
        TEST_ASSERT_TRUE_MESSAGE(s_why[0] != '\0', s_lists[at]);
    }
    // the same list again and again leaves no more bytes with the owner than one read of it
    TEST_ASSERT_EQUAL_INT(0, list_read(s_lists[1]));
    const embed_word first = mmgr_owner_in_use(g_command_line_owner);
    for (unsigned int turn = 0u; turn < 50u; turn += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, list_read(s_lists[1]));
    }
    TEST_ASSERT_EQUAL_UINT64(first, mmgr_owner_in_use(g_command_line_owner));
    // a list of no menus is whole
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read("{\"menus\":[]}"), s_why);
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menus());
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read((const char *)bundled_commands_json()), s_why);
}

void test_a_list_with_no_cell_says_why(void)
{
    static const char s_list[] = "{\"menus\":[{\"title\":\"menu.edit\",\"items\":[]}]}";
    // the cells that this list gives back are too small for the next one
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read("{\"menus\":[]}"), s_why);
    cli_unity_pool_filled(g_command_line_owner);
    const int read = list_read((const char *)bundled_commands_json());
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(0, read);
    TEST_ASSERT_TRUE(s_why[0] != '\0');
    // with no list that stands, each word is the word of a part
    TEST_ASSERT_EQUAL_STRING("word", menus_own_word(&(MenusCfg){.item_args = "word"}));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read(s_list), s_why);
    TEST_ASSERT_EQUAL_UINT(1u, command_line_menus());
    TEST_ASSERT_EQUAL_INT(0, menu_displayed(&(MenusCfg){.menu = 0u}));
}

// A member of another type is no member: each text is empty, each list has nothing, and no mark is on
void test_a_member_of_another_type_is_no_member(void)
{
    static const char s_list[] = "{\"line\":3,\"menus\":["
                                 "{\"title\":4,\"groups\":5,\"split\":6,\"items\":7},"
                                 "{\"title\":\"menu.edit\",\"items\":["
                                 "{\"label\":1,\"command\":2,\"keys\":3,\"args\":4,\"needs\":5,\"checks\":6,"
                                 "\"console\":7,\"terminal\":8,\"items\":9,\"also\":10},"
                                 "{\"label\":\"menu.file\",\"items\":9},"
                                 "{\"label\":\"menu.file\",\"items\":[]},"
                                 "3]},{}]}";
    char text[NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read(s_list), s_why);
    TEST_ASSERT_EQUAL_UINT(3u, command_line_menus());
    command_line_menu_word(&(CommandsMenuWordCfg){.menu = 2u, .word_out = text});
    TEST_ASSERT_EQUAL_STRING("", text);
    TEST_ASSERT_EQUAL_UINT(0u, line_list());
    command_line_menu_title(&(CommandsMenuTitleCfg){.menu = 0u, .title = text});
    TEST_ASSERT_EQUAL_STRING("", text);
    TEST_ASSERT_EQUAL_UINT(0u, menu_items_count(&(MenusCfg){.menu = 0u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_list(&(MenusCfg){.menu = 0u}));
    const unsigned int list = command_line_menu_list(&(MenusCfg){.menu = 1u});
    TEST_ASSERT_TRUE(list != 0u);
    command_line_menu_word(&(CommandsMenuWordCfg){.menu = 0u, .word_out = text});
    TEST_ASSERT_EQUAL_STRING("", text);
    char groups[2][LABEL_MAX_LEN];
    for (unsigned int menu = 0u; menu < 2u; menu += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(
            0u, command_line_menu_groups(&(CommandsMenuGroupsCfg){.menu = menu, .groups = groups, .capacity = 2u}));
        TEST_ASSERT_EQUAL_INT(
            0, command_line_menu_command(&(CommandsMenuCfg){.menu = menu, .word_text = "none", .item = &s_item}));
    }
    TEST_ASSERT_EQUAL_INT(0, menu_displayed(&(MenusCfg){.menu = 0u}));
    // a list that is none, a token that is no array, and a menu past the last one
    TEST_ASSERT_EQUAL_INT(
        0, command_line_item_command(&(CommandsMenuCfg){.list = 0u, .word_text = "none", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(
        0, command_line_item_command(&(CommandsMenuCfg){.list = list + 1u, .word_text = "none", .item = &s_item}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_list(&(MenusCfg){.menu = 99u}));
    TEST_ASSERT_EQUAL_INT(0, menus_keyed(&(MenusCfg){.name = "F1", .item = &s_item}));
    TEST_ASSERT_EQUAL_INT(0, menus_chord_first(&(MenusCfg){.name = "F1"}));
    TEST_ASSERT_EQUAL_INT(0, menus_named(&(MenusCfg){.name = "none", .item = &s_item}));
    // the three objects are rows, and the number is none. One of them has a member for a command
    CommandLineItem rows[4];
    TEST_ASSERT_EQUAL_UINT(3u, command_line_menu_rows(&(MenusCfg){.list = list, .items = rows, .capacity = 4u}));
    TEST_ASSERT_EQUAL_UINT(1u, menu_items_count(&(MenusCfg){.menu = 1u}));
    TEST_ASSERT_EQUAL_UINT(
        1u, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = 1u, .capacity = 4u, .items = rows}));
    TEST_ASSERT_EQUAL_UINT(
        0u, command_line_menu_items(&(CommandsMenuCapacityCfg){.menu = 0u, .capacity = 4u, .items = rows}));
    // this list has no menu of the settings
    TEST_ASSERT_EQUAL_INT(0, setting_node(&(CommandsMenuCfg){.word_text = "editor", .item = &s_item}));
    menus_bar(&(MenusCfg){.displayed = 2u, .folded = 0});
    TEST_ASSERT_TRUE(menu_titles() != 0u);
    menus_title_open(&(MenusCfg){.at = menu_titles() - 1u});
    TEST_ASSERT_EQUAL_INT(1, menus_row(&(MenusCfg){.level = 0u, .at = 0u, .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("", s_item.label);
    TEST_ASSERT_EQUAL_STRING("", s_item.command);
    TEST_ASSERT_EQUAL_STRING("", s_item.keys);
    TEST_ASSERT_EQUAL_INT(0, s_item.console);
    TEST_ASSERT_EQUAL_INT(0, s_item.terminal);
    TEST_ASSERT_EQUAL_UINT(0u, s_item.list);
    menus_close(&(MenusCfg){.level = 0u});
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read((const char *)bundled_commands_json()), s_why);
}

void test_a_member_of_the_menus_file_of_another_type_is_no_member(void)
{
    static const char *const s_files[] = {
        "{\"menus\": 3, \"hide\": 4, \"toolbar\": 5}",
        "{\"menus\": {}, \"hide\": {}, \"toolbar\": []}",
        "{\"menus\": [{\"title\": \"T\"}, {\"title\": \"T\", \"items\": 3}, {\"title\": 3, \"items\": [\"undo\"]},"
        " {\"items\": [\"undo\"]}]}",
    };
    int changed = 0;
    for (unsigned int at = 0u; at < (sizeof(s_files) / sizeof(s_files[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, reader_read(s_files[at], &changed), s_files[at]);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(TITLES, menu_titles(), s_files[at]);
        TEST_ASSERT_EQUAL_UINT(0u, reader_toolbar_count(&(ReaderMenusCfg){.at = 0u}));
    }
    const char *icon = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, reader_toolbar_item(&(ReaderMenusCfg){.at = 0u, .item = &s_item, .icon_out = &icon}));
    // a file with a toolbar alone leaves the bar as it was
    TEST_ASSERT_EQUAL_INT(1, reader_read("{\"toolbar\": [\"undo\"]}", &changed));
    TEST_ASSERT_EQUAL_UINT(1u, reader_toolbar_count(&(ReaderMenusCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_UINT(TITLES, menu_titles());
    TEST_ASSERT_EQUAL_STRING("Help",
                             menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = TITLES - 1u})}));
    // a name past the room of a label and a number hide nothing, and items of no form are rows that say so
    static char s_text[1024];
    VerbaLinea line = mmgr_line_over(s_text, sizeof(s_text));
    mmgr_line_put(&line, "{\"hide\": [3, \"");
    for (unsigned int at = 0u; at < (LABEL_MAX_LEN + 10u); at += 1u)
    {
        mmgr_line_ch(&line, 'x');
    }
    mmgr_line_put(&line, "\"], \"menus\": [{\"title\": \"Mine\", \"items\": [{}, {\"label\": 3, \"command\": \"undo\"},"
                         " {\"label\": \"L\", \"items\": 3}, {\"label\": \"D\", \"items\": [\"undo\"]}]}]}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, reader_read(s_text, &changed), s_why);
    TEST_ASSERT_EQUAL_UINT(TITLES + 1u, menu_titles());
    menus_title_open(&(MenusCfg){.at = TITLES - 1u, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(4u, menus_level_rows(&(MenusCfg){.level = 0u}));
    TEST_ASSERT_EQUAL_STRING("undo", marked());
    TEST_ASSERT_EQUAL_STRING("Undo", s_item.label);
    // a list of the reader's opens under its row, with no row that the window fills
    menus_row_open(&(MenusCfg){.level = 0u, .at = 3u, .marked = 1});
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_UINT(1u, menus_level_rows(&(MenusCfg){.level = 1u}));
    // numbers past the menus and the lists of the reader
    TEST_ASSERT_EQUAL_STRING("", menu_title_text(&(MenusCfg){.menu = MENUS_READER | 99u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_list(&(MenusCfg){.menu = MENUS_READER | 99u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_rows_count(&(MenusCfg){.list = MENUS_READER | 99u}));
    TEST_ASSERT_EQUAL_UINT(
        0u, command_line_menu_rows(&(MenusCfg){.list = MENUS_READER | 99u, .items = &s_item, .capacity = 1u}));
}

void test_a_file_of_the_same_size_with_another_text_is_a_change(void)
{
    int changed = 0;
    TEST_ASSERT_EQUAL_INT(1, reader_read("{\"hide\": [\"edit\"]}", &changed));
    TEST_ASSERT_EQUAL_STRING("File", menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = 0u})}));
    TEST_ASSERT_EQUAL_INT(1, reader_read("{\"hide\": [\"file\"]}", &changed));
    TEST_ASSERT_EQUAL_INT(1, changed);
    TEST_ASSERT_EQUAL_STRING("Edit", menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = 0u})}));
    // with no Help on the bar, a menu of the reader's comes last
    TEST_ASSERT_EQUAL_INT(
        1, reader_read("{\"hide\": [\"help\"], \"menus\": [{\"title\": \"Mine\", \"items\": [\"undo\"]}]}", &changed));
    TEST_ASSERT_EQUAL_UINT(TITLES, menu_titles());
    TEST_ASSERT_EQUAL_STRING("Mine",
                             menu_title_text(&(MenusCfg){.menu = menu_title_menu(&(MenusCfg){.at = TITLES - 1u})}));
}

void test_a_title_takes_a_character_that_no_title_before_it_has(void)
{
    int changed = 0;
    int chose = 0;
    // File has the f. The second title has no other character, and the third one has the z
    TEST_ASSERT_EQUAL_INT(1, reader_read("{\"menus\": [{\"title\": \"F\", \"items\": [\"undo\"]},"
                                         " {\"title\": \"1 \xc3\xa9 f z\", \"items\": [\"undo\"]}]}",
                                         &changed));
    TEST_ASSERT_EQUAL_UINT(TITLES + 2u, menu_titles());
    menus_bar(&(MenusCfg){.displayed = TITLES + 2u, .folded = 0});
    TEST_ASSERT_EQUAL_INT(1, key("Alt+z", &chose));
    TEST_ASSERT_EQUAL_INT((int)TITLES, menus_open_title());
    TEST_ASSERT_EQUAL_INT(1, key("Alt+f", &chose));
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    TEST_ASSERT_EQUAL_INT(0, key("Alt+1", &chose));
    // a bar that shows more than it has
    menus_bar(&(MenusCfg){.displayed = 99u, .folded = 0});
    TEST_ASSERT_EQUAL_INT(0, key("Alt+q", &chose));
}

void test_a_key_with_no_row_marked_moves_between_the_titles_alone(void)
{
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 0});
    pressed("Enter");
    pressed("Space");
    // Enter takes no row that goes off after its mark
    pressed("Home");
    TEST_ASSERT_EQUAL_STRING("save", marked());
    s_disabled_needs = "file";
    pressed("Enter");
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    s_disabled_needs = "never";
    // a row with no list, under another one, opens nothing to its right
    menus_row_open(&(MenusCfg){.level = 0u, .at = 3u, .marked = 1});
    TEST_ASSERT_EQUAL_STRING("one", marked());
    pressed("Right");
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 0});
    // names of no key
    pressed("");
    pressed("F12");
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    TEST_ASSERT_EQUAL_STRING("-", marked());
    pressed("Right");
    TEST_ASSERT_EQUAL_INT(1, menus_open_title());
    // a bar with no title
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 0});
    menus_bar(&(MenusCfg){.displayed = 0u, .folded = 0});
    pressed("Right");
    pressed("Left");
    TEST_ASSERT_EQUAL_INT(0, menus_open_title());
    // rows that open nothing: one past the last, one with no list, and one under the last level
    menus_bar(&(MenusCfg){.displayed = TITLES, .folded = 0});
    menus_row_open(&(MenusCfg){.level = 0u, .at = 99u});
    menus_row_open(&(MenusCfg){.level = 0u, .at = 0u});
    TEST_ASSERT_EQUAL_UINT(1u, menus_levels());
    menus_row_open(&(MenusCfg){.level = 0u, .at = 3u});
    menus_row_open(&(MenusCfg){.level = 1u, .at = 1u});
    menus_row_open(&(MenusCfg){.level = 2u, .at = 0u});
    TEST_ASSERT_EQUAL_UINT(MENU_LEVELS, menus_levels());
    menus_row_open(&(MenusCfg){.level = MENU_LEVELS - 1u, .at = 0u});
    TEST_ASSERT_EQUAL_UINT(MENU_LEVELS, menus_levels());
    TEST_ASSERT_EQUAL_UINT(0u, menu_title_menu(&(MenusCfg){.at = 99u}));
    TEST_ASSERT_EQUAL_UINT(0u, command_line_usage_written(0u));
}

void test_a_window_with_no_answers_has_each_row_on(void)
{
    // the keys that the reader gave in a case before this one stay, and F9 is of the list
    menus_answers(&(MenusOpenCfg){.disabled = EMBED_NULL, .checked = EMBED_NULL, .fill = EMBED_NULL});
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    TEST_ASSERT_EQUAL_STRING("save", marked());
    // the list with a row that the window fills has its own rows alone
    menus_row_open(&(MenusCfg){.level = 0u, .at = 3u});
    TEST_ASSERT_EQUAL_UINT(2u, menus_level_rows(&(MenusCfg){.level = 1u}));
    TEST_ASSERT_EQUAL_INT(1, menus_keyed(&(MenusCfg){.name = "F9", .item = &s_item}));
    TEST_ASSERT_EQUAL_STRING("secret", s_item.command);
    static const char s_list[] =
        "{\"menus\":[{\"title\":\"menu.edit\",\"items\":[\"-\",{\"label\":\"menu.file\",\"items\":[\"-\","
        "{\"label\":\"menu.edit\",\"command\":\"in\",\"also\":\"Ctrl+J X\",\"also_needs\":\"never\"},"
        "{\"label\":\"menu.help\",\"command\":\"on\",\"keys\":\"Ctrl+L X\",\"also\":\"Ctrl+M X\"}]}]}]}";
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read(s_list), s_why);
    menus_bar(&(MenusCfg){.displayed = 1u, .folded = 0});
    menus_title_open(&(MenusCfg){.at = 0u, .marked = 1});
    pressed("Enter");
    TEST_ASSERT_EQUAL_UINT(2u, menus_levels());
    TEST_ASSERT_EQUAL_STRING("in", marked());
    static const char *const s_chords[] = {"Ctrl+J", "Ctrl+L", "Ctrl+M"};
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, menus_chord_first(&(MenusCfg){.name = s_chords[each]}), s_chords[each]);
    }
    // the second keys of an item whose need is not there start no chord
    menus_answers(&(MenusOpenCfg){.disabled = item_disabled, .checked = item_checked, .fill = rows_filled});
    TEST_ASSERT_EQUAL_INT(0, menus_chord_first(&(MenusCfg){.name = "Ctrl+J"}));
    TEST_ASSERT_EQUAL_INT(1, menus_chord_first(&(MenusCfg){.name = "Ctrl+M"}));
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, list_read((const char *)bundled_commands_json()), s_why);
}

void test_a_row_of_a_part_with_no_text_or_a_long_one(void)
{
    static char s_past[PATH_MAX_LEN + 100u];
    memor.set(&(MemoriaCfg){.dst = s_past, .val = 'a', .bytes = sizeof(s_past) - 1u});
    menus_own_begin();
    menus_own_row(&(MenusCfg){
        .item = &(CommandLineItem){
            .label = EMBED_NULL, .command = "go", .keys = "", .args = EMBED_NULL, .needs = "", .checks = ""}});
    menus_own_row(
        &(MenusCfg){.item = &(CommandLineItem){
                        .label = s_past, .command = "go", .keys = "", .args = s_past, .needs = "", .checks = ""}});
    TEST_ASSERT_EQUAL_INT(1, menus_own_read(&(MenusCfg){.at = 0u, .item = &s_item}));
    TEST_ASSERT_NULL(s_item.label);
    TEST_ASSERT_NULL(s_item.args);
    TEST_ASSERT_EQUAL_INT(1, menus_own_read(&(MenusCfg){.at = 1u, .item = &s_item}));
    TEST_ASSERT_EQUAL_UINT64(LABEL_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_item.label));
    TEST_ASSERT_EQUAL_UINT64(PATH_MAX_LEN - 1u, CLI_UNITY_LENGTH(s_item.args));
}

#if defined(__linux__)
// Each part of the commands that takes a cell, where the pool refuses one of them. A refusal leaves what stood before,
// or nothing, and each call after it has its answer
static int cells_taken(void)
{
    static const char *const s_keys[2] = {"F6", "Ctrl+F6"};
    static const char s_none[] = "{\"line\":[]}";
    int changed = 0;
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    // after a list with a fault, the next call that needs one reads the list of the program
    (void)list_read(s_none);
    (void)setting_node(&(CommandsMenuCfg){.word_text = "editor", .item = &s_item});
    (void)list_read(s_none);
    (void)chain_item(&(CommandsMenuCfg){.word_text = "editor", .item = &s_item});
    (void)list_read(s_none);
    const int read = list_read((const char *)bundled_commands_json());
    if (!read && (s_why[0] == '\0'))
    {
        return 1;
    }
    (void)command_line_commands_read(&(CommandsCfg){.err_msg = &why});
    why = mmgr_line_over(s_why, sizeof(s_why));
    if (!reader_menus_read(&(ReaderMenusCfg){.err_msg = &why, .changed_out = &changed}) && (why.at == 0u))
    {
        return 2;
    }
    menus_own_begin();
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        char command[32];
        VerbaLinea line = mmgr_line_over(command, sizeof(command));
        mmgr_line_put(&line, "swept-");
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        commands_keys_own(&(MenusCfg){.command = command, .keys = s_keys[at & 1u]});
        menus_own_row(&(MenusCfg){
            .item = &(CommandLineItem){
                .label = command, .command = "go", .keys = "", .args = command, .needs = "", .checks = ""}});
    }
    for (unsigned int at = 0u; at < menus_own_count(); at += 1u)
    {
        if (!menus_own_read(&(MenusCfg){.at = at, .item = &s_item}))
        {
            return 3;
        }
    }
    CommandLineItem *const items = command_line_items_alloc(&(MenusCfg){.count = 3u});
    items_release(&(MenusCfg){.items = items});
    return 0;
}
#endif

#if defined(__linux__)
// with no folder of the program there is no menus file, and the menus of the program stand
static int child_with_no_home(void)
{
    int changed = 1;
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    return (reader_menus_read(&(ReaderMenusCfg){.err_msg = &why, .changed_out = &changed}) && !changed &&
            (menu_titles() == TITLES))
               ? 0
               : 1;
}
#endif

void test_a_program_with_no_folder_has_its_own_menus(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_no_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_each_cell_of_the_commands_that_the_pool_refuses(void)
{
#if defined(__linux__)
    cli_unity_file(s_home, "menus.json", "{\"menus\": [{\"title\": \"Mine\", \"items\": [\"undo\"]}]}");
    cli_unity_takes_swept_apart(cells_taken);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}
