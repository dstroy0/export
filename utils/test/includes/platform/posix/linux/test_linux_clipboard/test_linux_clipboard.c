// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_clipboard.c: the clipboard of X11 (linux_clipboard.c, posix_clipboard.c) against xclip, a program from
// outside this tree.
//
// The suite starts an X server of its own with no screen, Xvfb, and sets DISPLAY to it. No case reaches the clipboard
// of a desktop. A machine without Xvfb or xclip leaves the cases out and says so. With ORIOR_X11_REQUIRED=1 in the
// environment, as CI sets it, such a machine fails.
#include "base/system_calls/command_line_base.h"
#include "platform/platform_services.h"
#include "utils/test/support/suite.h"

// the bytes of the long text, past the capacity of one request of X11, and thus sent in pieces
#define CLIPBOARD_LONG (3ULL << 20u)

static char s_folder[PATH_MAX_LEN];
static char s_text[CLIPBOARD_LONG + 1ULL];
static char s_back[CLIPBOARD_LONG + 1ULL];
static int s_served;

// `command` run by the shell in the folder of the suite: its exit code
static long long shell(const char *command)
{
    const char *const words[] = {"/bin/sh", "-c", command, EMBED_NULL};
    PlatformStart start;
    memor.set(&(MemoriaCfg){.dst = &start, .val = 0, .bytes = EMBED_SIZEOF(start)});
    start.words = words;
    start.folder = s_folder;
    start.output = PLATFORM_OUTPUT_FILE;
    char output[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(output, EMBED_SIZEOF(output));
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/shell.txt");
    (void)mmgr_line_finish(&line);
    start.output_path = output;
    PlatformProgram program;
    return platform_program_started(&start, &program) ? platform_program_waited(&program) : -1LL;
}

// the file `name` of the folder read into s_back: its bytes
static unsigned long long file_back(const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    unsigned long long got = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read_at(path, 0ULL, s_back, CLIPBOARD_LONG, &got));
    s_back[got] = '\0';
    return got;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("linux_clipboard", s_folder);
    s_served = 0;
#if !defined(__linux__)
    TEST_IGNORE_MESSAGE("X11 is the clipboard of Linux alone");
#endif
    // no case before this line, and none after a failure of it, can reach the display of a desktop
    TEST_ASSERT_TRUE(platform_environment_set("DISPLAY", ":none"));
    char required[8];
    const int needs = platform_environment("ORIOR_X11_REQUIRED", required, EMBED_SIZEOF(required)) != 0ULL;
    if (shell("command -v Xvfb && command -v xclip") != 0LL)
    {
        TEST_ASSERT_FALSE_MESSAGE(needs, "this machine has no Xvfb or no xclip");
        TEST_IGNORE_MESSAGE("this machine has no Xvfb or no xclip");
    }
    // the server writes the number of its display into the file once it takes connections. X11_KEYS names the folder of
    // the keyboards for a server that is not in its own place
    TEST_ASSERT_EQUAL_INT64(
        0, shell("Xvfb -displayfd 3 -screen 0 64x64x24 -nolisten tcp ${X11_KEYS:+-xkbdir \"$X11_KEYS\"} "
                 "3> display 2> server.txt & echo $! > server; "
                 "for wait in $(seq 1 100); do [ -s display ] && exit 0; sleep 0.1; done; exit 1"));
    s_served = 1;
    const unsigned long long digits = file_back("display");
    TEST_ASSERT_GREATER_THAN_UINT64(1ULL, digits);
    s_back[digits - 1ULL] = '\0';
    char display[32];
    VerbaLinea line = mmgr_line_over(display, EMBED_SIZEOF(display));
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, s_back);
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(platform_environment_set("DISPLAY", display));
}

void tearDown(void)
{
    if (s_served)
    {
        clipboard_clear();
        (void)shell("kill $(cat server); for wait in $(seq 1 50); do kill -0 $(cat server) 2> /dev/null || exit 0; "
                    "sleep 0.1; done");
    }
    (void)platform_environment_set("DISPLAY", ":none");
}

// the text of the clipboard into s_back: 1, or 0 where the read failed
static int text_back(void)
{
    VerbaLinea line = mmgr_line_over(s_back, EMBED_SIZEOF(s_back));
    const int read = command_line_clipboard_text_read(&(Ctx){.text_verba_linea_pointer = &line});
    s_back[(line.at < CLIPBOARD_LONG) ? line.at : CLIPBOARD_LONG] = '\0';
    return read && mmgr_line_ok(&line);
}

static int text_put(const char *text)
{
    return command_line_clipboard_text_write(&(SizeTextCtx){.text = text, .size = CLI_UNITY_LENGTH(text)});
}

// a text of CLIPBOARD_LONG bytes in s_text, whose characters take 1 to 4 bytes, so that some pieces cut one
static void text_long(void)
{
    static const char *const s_characters[4] = {"a", "\xc3\xa9", "\xe2\x82\xac", "\xf0\x9f\x98\x80"};
    unsigned long long at = 0ULL;
    for (unsigned int turn = 0u; at < CLIPBOARD_LONG; turn += 1u)
    {
        const unsigned int form = (turn * 7u) % 4u;
        const char *const character = ((CLIPBOARD_LONG - at) >= 4ULL) ? s_characters[form] : s_characters[0];
        const unsigned long long length = ((CLIPBOARD_LONG - at) >= 4ULL) ? (form + 1ULL) : 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = s_text + at, .src = character, .bytes = length});
        at += length;
    }
    s_text[CLIPBOARD_LONG] = '\0';
}

// The bytes that `command` prints go to xclip, which copies them as `target`. The program xclip returns before it owns
// the clipboard. The call thus waits until a paste gives the same bytes. 1, or 0 where that did not come in time
static int copied_by_other(const char *command, const char *target)
{
    char words[1024];
    VerbaLinea line = mmgr_line_over(words, EMBED_SIZEOF(words));
    mmgr_line_put(&line, command);
    mmgr_line_put(&line, " > given; timeout 60 xclip -selection clipboard -in -t ");
    mmgr_line_put(&line, target);
    mmgr_line_put(&line, " given > /dev/null 2>&1 || exit 1; for wait in $(seq 1 100); do timeout 60 xclip -selection "
                         "clipboard -out -t ");
    mmgr_line_put(&line, target);
    mmgr_line_put(&line, " > seen 2> /dev/null; cmp -s given seen && exit 0; sleep 0.05; done; exit 1");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    return shell(words) == 0LL;
}

void test_the_clipboard_reads_what_another_program_copied(void)
{
    TEST_ASSERT_TRUE(copied_by_other("printf 'na\\303\\257ve \\360\\237\\230\\200\\nend'", "UTF8_STRING"));
    TEST_ASSERT_TRUE(text_back());
    TEST_ASSERT_EQUAL_STRING("na\xc3\xafve \xf0\x9f\x98\x80\nend", s_back);
}

void test_another_program_pastes_what_the_clipboard_holds(void)
{
    TEST_ASSERT_TRUE(text_put("copied by base \xe2\x82\xac"));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out > pasted 2>&1"));
    CLI_TEST_ASSERT_TEXT("copied by base \xe2\x82\xac", s_back, file_back("pasted"));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out -t TARGETS > targets 2>&1"));
    (void)file_back("targets");
    CLI_TEST_ASSERT_CONTAINS("UTF8_STRING", s_back);
    // the program reads its own text too, and a second copy takes the place of the first
    TEST_ASSERT_TRUE(text_back());
    TEST_ASSERT_EQUAL_STRING("copied by base \xe2\x82\xac", s_back);
    TEST_ASSERT_TRUE(text_put("second"));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out > pasted 2>&1"));
    CLI_TEST_ASSERT_TEXT("second", s_back, file_back("pasted"));
    // a target that the clipboard does not have
    TEST_ASSERT_NOT_EQUAL(0, shell("timeout 20 xclip -selection clipboard -out -t image/png > pasted 2>&1"));
}

void test_the_clipboard_goes_to_the_program_that_copied_last(void)
{
    TEST_ASSERT_TRUE(text_put("ours"));
    TEST_ASSERT_TRUE(copied_by_other("printf theirs", "UTF8_STRING"));
    TEST_ASSERT_TRUE(text_back());
    TEST_ASSERT_EQUAL_STRING("theirs", s_back);
    TEST_ASSERT_TRUE(text_put("ours again"));
    TEST_ASSERT_TRUE(text_back());
    TEST_ASSERT_EQUAL_STRING("ours again", s_back);
}

// the pieces of a read: their bytes so far, and the piece that ends the read, 0 for none
typedef struct
{
    unsigned long long at;
    unsigned int pieces;
    unsigned int most;
} ClipboardSeen;

static int piece_seen(const ClipboardPiece *piece)
{
    ClipboardSeen *const seen = (ClipboardSeen *)piece->context;
    if (piece->size > (CLIPBOARD_LONG - seen->at))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_back + seen->at, .src = piece->bytes, .bytes = piece->size});
    seen->at += piece->size;
    seen->pieces += 1u;
    return (seen->most == 0u) || (seen->pieces < seen->most);
}

void test_a_long_text_goes_both_ways_in_pieces(void)
{
    text_long();
    TEST_ASSERT_TRUE(text_put(s_text));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 60 xclip -selection clipboard -out > pasted 2> pasted_errors"));
    TEST_ASSERT_EQUAL_UINT64(CLIPBOARD_LONG, file_back("pasted"));
    TEST_ASSERT_EQUAL_INT(
        0, (int)(memor.cmp(&(MemoriaCfg){.src = s_text, .other = s_back, .bytes = CLIPBOARD_LONG}) != 0));
    // the same bytes from the other program, which then owns the clipboard
    TEST_ASSERT_TRUE(copied_by_other("cat pasted", "UTF8_STRING"));
    memor.set(&(MemoriaCfg){.dst = s_back, .val = 0, .bytes = CLIPBOARD_LONG});
    ClipboardSeen seen = {0ULL, 0u, 0u};
    TEST_ASSERT_TRUE(clipboard_text_each(&(ClipboardEachCtx){.each = piece_seen, .context = &seen}));
    TEST_ASSERT_EQUAL_UINT64(CLIPBOARD_LONG, seen.at);
    TEST_ASSERT_GREATER_THAN_UINT(1u, seen.pieces);
    TEST_ASSERT_EQUAL_INT(
        0, (int)(memor.cmp(&(MemoriaCfg){.src = s_text, .other = s_back, .bytes = CLIPBOARD_LONG}) != 0));
    // a reader that wants no more ends the read
    seen = (ClipboardSeen){0ULL, 0u, 1u};
    TEST_ASSERT_FALSE(clipboard_text_each(&(ClipboardEachCtx){.each = piece_seen, .context = &seen}));
    TEST_ASSERT_EQUAL_UINT(1u, seen.pieces);
}

// the paths that a read of files gave, a line for each
static void path_seen(const EachPathCfg *args)
{
    VerbaLinea *const line = (VerbaLinea *)args->context;
    mmgr_line_put(line, args->path);
    mmgr_line_ch(line, '\n');
}

static unsigned int files_back(int *cut)
{
    VerbaLinea line = mmgr_line_over(s_back, EMBED_SIZEOF(s_back));
    const unsigned int count =
        command_line_clipboard_files_read(&(EachCtx){.each = path_seen, .context = &line, .cut_pointer = cut});
    (void)mmgr_line_finish(&line);
    return count;
}

void test_files_go_as_a_file_manager_puts_them(void)
{
    static const char *const s_paths[2] = {"/tmp/one file.txt", "/tmp/\xc3\xa9t\xc3\xa9%#?.bin"};
    TEST_ASSERT_TRUE(command_line_clipboard_files_append(&(CountCtx){.count = 2u, .paths = s_paths, .cut = 1}));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out -t text/uri-list > uris 2>&1"));
    CLI_TEST_ASSERT_TEXT("file:///tmp/one%20file.txt\r\nfile:///tmp/%C3%A9t%C3%A9%25%23%3F.bin\r\n", s_back,
                         file_back("uris"));
    TEST_ASSERT_EQUAL_INT64(
        0, shell("timeout 20 xclip -selection clipboard -out -t x-special/gnome-copied-files > copied 2>&1"));
    CLI_TEST_ASSERT_TEXT("cut\nfile:///tmp/one%20file.txt\nfile:///tmp/%C3%A9t%C3%A9%25%23%3F.bin", s_back,
                         file_back("copied"));
    // a text field takes the paths
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out > pasted 2>&1"));
    CLI_TEST_ASSERT_TEXT("/tmp/one file.txt\n/tmp/\xc3\xa9t\xc3\xa9%#?.bin", s_back, file_back("pasted"));
    int cut = 7;
    TEST_ASSERT_EQUAL_UINT(2u, files_back(&cut));
    TEST_ASSERT_EQUAL_INT(1, cut);
    TEST_ASSERT_EQUAL_STRING("/tmp/one file.txt\n/tmp/\xc3\xa9t\xc3\xa9%#?.bin\n", s_back);
}

void test_files_come_from_another_program_with_a_cut_or_without_a_word_of_it(void)
{
    int cut = 7;
    TEST_ASSERT_TRUE(
        copied_by_other("printf 'copy\\nfile:///tmp/a%%20b\\nfile:///tmp/c'", "x-special/gnome-copied-files"));
    TEST_ASSERT_EQUAL_UINT(2u, files_back(&cut));
    TEST_ASSERT_EQUAL_INT(0, cut);
    TEST_ASSERT_EQUAL_STRING("/tmp/a b\n/tmp/c\n", s_back);
    // a list of URIs alone does not say whether the files move
    TEST_ASSERT_TRUE(copied_by_other("printf '# comment\\r\\nfile:///tmp/a%%20b\\r\\nhttps://example.com/x\\r\\n'",
                                     "text/uri-list"));
    TEST_ASSERT_EQUAL_UINT(1u, files_back(&cut));
    TEST_ASSERT_EQUAL_INT(-1, cut);
    TEST_ASSERT_EQUAL_STRING("/tmp/a b\n", s_back);
    // the first line of such a list names a file too, and the read gives it
    TEST_ASSERT_TRUE(copied_by_other("printf 'file:///tmp/first\\r\\nfile:///tmp/second\\r\\n'", "text/uri-list"));
    TEST_ASSERT_EQUAL_UINT(2u, files_back(&cut));
    TEST_ASSERT_EQUAL_INT(-1, cut);
    TEST_ASSERT_EQUAL_STRING("/tmp/first\n/tmp/second\n", s_back);
    // a clipboard of text has no file
    TEST_ASSERT_TRUE(copied_by_other("printf text", "UTF8_STRING"));
    TEST_ASSERT_EQUAL_UINT(0u, files_back(&cut));
}

void test_units_of_two_bytes_go_both_ways(void)
{
    // a pair of units for the one character past the first plane
    static const char s_part[] = "x\xe2\x82\xac\xf0\x9f\x98\x80";
    TEST_ASSERT_TRUE(clipboard_units_take(&(ClipboardUnitsCtx){.count = 8ULL, .breaks = 1ULL}));
    TEST_ASSERT_TRUE(clipboard_units_append_text(&(SizeTextCtx){.text = s_part, .size = EMBED_SIZEOF(s_part) - 1ULL}));
    TEST_ASSERT_TRUE(clipboard_units_break(&(ClipboardUnitsCtx){0}));
    TEST_ASSERT_TRUE(clipboard_units_append_text(&(SizeTextCtx){.text = "yz", .size = 2ULL}));
    TEST_ASSERT_TRUE(clipboard_units_put(&(ClipboardUnitsCtx){0}));
    TEST_ASSERT_EQUAL_INT64(0, shell("timeout 20 xclip -selection clipboard -out > pasted 2>&1"));
    CLI_TEST_ASSERT_TEXT("x\xe2\x82\xac\xf0\x9f\x98\x80\nyz", s_back, file_back("pasted"));
    unsigned long long count = 0ULL;
    const ClipboardUnitsCtx open = {.count_out = &count};
    const unsigned short *const units = clipboard_units_open(&open);
    TEST_ASSERT_NOT_NULL(units);
    static const unsigned short s_units[7] = {'x', 0x20acu, 0xd83du, 0xde00u, '\n', 'y', 'z'};
    TEST_ASSERT_EQUAL_UINT64(7ULL, count);
    TEST_ASSERT_EQUAL_MEMORY(s_units, units, EMBED_SIZEOF(s_units));
    clipboard_units_close(&open);
    // a put with no take before it, and units past the take
    TEST_ASSERT_FALSE(clipboard_units_put(&(ClipboardUnitsCtx){0}));
    TEST_ASSERT_FALSE(clipboard_units_append_text(&(SizeTextCtx){.text = "a", .size = 1ULL}));
    TEST_ASSERT_FALSE(clipboard_units_break(&(ClipboardUnitsCtx){0}));
    TEST_ASSERT_TRUE(clipboard_units_take(&(ClipboardUnitsCtx){.count = 1ULL, .breaks = 0ULL}));
    TEST_ASSERT_FALSE(clipboard_units_append_text(&(SizeTextCtx){.text = "\xf0\x9f\x98\x80", .size = 4ULL}));
    TEST_ASSERT_TRUE(clipboard_units_put(&(ClipboardUnitsCtx){0}) == 0 || text_back());
}

void test_a_cleared_clipboard_holds_nothing(void)
{
    TEST_ASSERT_TRUE(text_put("gone soon"));
    clipboard_clear();
    TEST_ASSERT_NOT_EQUAL(0, shell("timeout 20 xclip -selection clipboard -out > pasted 2>&1"));
    TEST_ASSERT_FALSE(text_back());
    unsigned long long count = 9ULL;
    TEST_ASSERT_NULL(clipboard_units_open(&(ClipboardUnitsCtx){.count_out = &count}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, count);
}

void test_a_server_that_ends_does_not_end_the_program(void)
{
    text_long();
    TEST_ASSERT_TRUE(text_put(s_text));
    // a paste of the long text is under way while the server ends
    TEST_ASSERT_EQUAL_INT64(0, shell("(timeout 20 xclip -selection clipboard -out > /dev/null 2>&1 &) ; sleep 0.05; "
                                     "kill -9 $(cat server); sleep 0.2"));
    s_served = 0;
    for (unsigned int turn = 0u; turn < 20u; turn += 1u)
    {
        (void)text_put("to no server");
        platform_paused(5ULL);
    }
    TEST_ASSERT_FALSE(text_put("still none"));
    clipboard_clear();
    TEST_ASSERT_FALSE(text_back());
}

void test_no_call_works_with_no_display(void)
{
    clipboard_clear();
    static const char *const s_displays[] = {"", ":none", "nonsense", ":4000", ":99999999999999999999", "/nowhere/x:0"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_displays) / EMBED_SIZEOF(s_displays[0])); at += 1u)
    {
        TEST_ASSERT_TRUE(platform_environment_set("DISPLAY", s_displays[at]));
        int cut = 7;
        TEST_ASSERT_FALSE_MESSAGE(text_back(), s_displays[at]);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(0u, files_back(&cut), s_displays[at]);
    }
}
