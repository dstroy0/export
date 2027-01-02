// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_saving.c: the cases of one source, named below.
// Each call of the source gets a case that shows what it does. The source:
// deps/export/includes/text/file_paging/file_saving.c
//
// A save puts the text into its file, and an edit in the time of the save stays in the text. A change of the file on
// the disk changes no line of a text that has an edit. A refusal leaves the file and the text. Two texts of one file
// with ends of their own write no file of each other
#include "memoria_operor/memoria_operor.h"
#include "platform/owners.h"
#include "text/file_paging/file_saving.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

// the longest wait for the end of a save or of a copy
#define SAVING_WAIT_MS 20000ULL

// the two texts of the cases: the paged file and the record of its save
#define SAVING_TEXTS 2u

static char s_folder[PLATFORM_PATH_BYTES];

static char s_path[PLATFORM_PATH_BYTES];

static char s_read[4096];

static FilePaged s_paged[SAVING_TEXTS];

static FileSaving s_saving[SAVING_TEXTS];

static int s_open[SAVING_TEXTS];

// the ends of the names beside the file, for each text its shadow, its file before and its new file
static const char *const s_ending[SAVING_TEXTS][3] = {{".~a", ".~a.before", ".a.new"}, {".~b", ".~b.before", ".b.new"}};

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_saving", s_folder);
}

// the text let go, with no file of it left beside its own
static void text_let_go(unsigned int text)
{
    EMBED_CALL(file_saving_close, FileSavingCfg, .saving = &s_saving[text]);
    s_open[text] = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char beside[PLATFORM_PATH_BYTES];
        unsigned long long size = 0ULL;
        TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path,
                                    .ending = s_ending[text][at], .adjacent = beside,
                                    .capacity = EMBED_SIZEOF(beside)));
        TEST_ASSERT_FALSE_MESSAGE(platform_file_size(beside, &size), beside);
    }
}

void tearDown(void)
{
    for (unsigned int text = 0u; text < SAVING_TEXTS; text += 1u)
    {
        if (s_open[text])
        {
            EMBED_CALL(file_saving_close, FileSavingCfg, .saving = &s_saving[text]);
            s_open[text] = 0;
        }
    }
}

// the file of the cases written with `text`
static void file_put(const char *text)
{
    VerbaLinea line = {s_path, EMBED_SIZEOF(s_path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/saved.txt");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(platform_file_written(s_path, text, CLI_UNITY_LENGTH(text)));
}

// the file open as the text `text`, with its index whole
static void text_opened(unsigned int text)
{
    char shadow[PLATFORM_PATH_BYTES];
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[text][0],
                                .adjacent = shadow, .capacity = EMBED_SIZEOF(shadow)));
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_opened, FileSavingOpenCfg, .saving = &s_saving[text],
                                .paged = &s_paged[text], .path = s_path, .ending_before = s_ending[text][1],
                                .ending_next = s_ending[text][2], .shared = 1));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged[text],
                                                     .path = s_path, .shadow = shadow, .owner = g_checks_owner));
    s_open[text] = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged[text]);
}

// the line `at` of the text put as `line`, which ends in "\n"
static void line_put(unsigned int text, unsigned long long at, const char *line)
{
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &s_saving[text]));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged[text], .from = at,
                                     .to = at + 1ULL, .text = line, .size = CLI_UNITY_LENGTH(line)));
}

static void line_is(unsigned int text, unsigned long long at, const char *expected)
{
    FilePageLines lines = {.owner = g_checks_owner};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged[text],
                                                     .from = at, .to = at + 1ULL, .lines = &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    CLI_TEST_ASSERT_TEXT(expected, lines.text + lines.start[0], lines.length[0]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

static void file_is(const char *expected)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(s_path, s_read, EMBED_SIZEOF(s_read), &size));
    CLI_TEST_ASSERT_TEXT(expected, s_read, size);
}

// how the save of the text ended, after the wait for it
static FileSavingState save_ended(unsigned int text)
{
    FileSavingState state = FILE_SAVING_GOES_ON;
    const unsigned long long until = clock_milliseconds() + SAVING_WAIT_MS;
    while ((state == FILE_SAVING_GOES_ON) && (clock_milliseconds() < until))
    {
        state = EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[text]);
        platform_paused(1u);
    }
    return state;
}

#if defined(__linux__)
// 1 where the file of the cases has `expected`
static int file_has(const char *expected)
{
    unsigned long long size = 0ULL;
    // the kernel refuses one call alone, and thus a second read tells whether the file is there
    const int read = platform_file_read(s_path, s_read, sizeof(s_read) - 1u, &size) ||
                     platform_file_read(s_path, s_read, sizeof(s_read) - 1u, &size);
    s_read[read ? size : 0ULL] = '\0';
    return read && cellul.eq(&(CatenaFinitaCfg){.src = s_read, .other = expected, .cap = sizeof(s_read)});
}

// 1 where the line `at` of the text is `expected`, or where the text does not read
static int line_holds(FilePaged *paged, unsigned long long at, const char *expected)
{
    FilePageLines lines = {.owner = g_checks_owner};
    const int read = EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = paged, .from = at, .to = at + 1ULL,
                                .lines = &lines) == FILE_PAGE_DONE;
    const unsigned int length = CLI_UNITY_LENGTH(expected);
    const int holds =
        !read ||
        ((lines.count == 1ULL) && (lines.length[0] == length) &&
         (memor.cmp(&(MemoriaCfg){.src = lines.text + lines.start[0], .other = expected, .bytes = length}) == 0));
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
    return holds;
}

// the file of the cases opened as `paged` and `saving`, with its index read: 1, or 0 where a call refused
static int child_opened(FilePaged *paged, FileSaving *saving)
{
    char shadow[PLATFORM_PATH_BYTES];
    const int opened = file_saving_adjacent(&(FileSavingPathCfg){
                           .path = s_path, .ending = s_ending[0][0], .adjacent = shadow, .capacity = sizeof(shadow)}) &&
                       file_saving_opened(&(FileSavingOpenCfg){.saving = saving,
                                                               .paged = paged,
                                                               .path = s_path,
                                                               .ending_before = s_ending[0][1],
                                                               .ending_next = s_ending[0][2],
                                                               .shared = 1}) &&
                       (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = paged, .path = s_path,
                                   .shadow = shadow, .owner = g_checks_owner) == FILE_PAGE_DONE);
    if (opened)
    {
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = paged);
    }
    return opened;
}

static FilePageAnswer child_put(FilePaged *paged, unsigned long long at, const char *line)
{
    return EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = paged, .from = at, .to = at + 1ULL, .text = line,
                      .size = CLI_UNITY_LENGTH(line));
}

// a text with an edit in a child that gets no thread. The save refuses, and the file and the text stay
static int child_without_a_thread(void)
{
    static FilePaged s_text;
    static FileSaving s_record;
    const FileSavingCfg saving = {.saving = &s_record};
    if (!child_opened(&s_text, &s_record) || (file_saving_edit(&saving) != FILE_PAGE_DONE) ||
        (child_put(&s_text, 0ULL, "ONE\n") != FILE_PAGE_DONE))
    {
        return 1;
    }
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        if ((file_saving_run(&saving) != FILE_PAGE_NO_ROOM) || !file_has("one\ntwo\n") ||
            !line_holds(&s_text, 0ULL, "ONE") || !line_holds(&s_text, 1ULL, "two"))
        {
            return 2;
        }
    }
    file_saving_close(&saving);
    return file_has("one\ntwo\n") ? 0 : 3;
}
#endif

// The first case, as the worker of the saves stays for each later one
void test_a_save_with_no_thread_leaves_the_file_and_the_text(void)
{
#if defined(__linux__)
    const CliUnityRefusal refused = {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN};
    file_put("one\ntwo\n");
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_without_a_thread));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_path_beside_a_file_is_in_its_folder_and_fits_or_is_refused(void)
{
    char beside[16];
    TEST_ASSERT_TRUE(file_saving_adjacent(&(FileSavingPathCfg){
        .path = "a/b\\c.txt", .ending = ".~", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
    TEST_ASSERT_EQUAL_STRING("a/b\\.c.txt.~", beside);
    TEST_ASSERT_TRUE(file_saving_adjacent(
        &(FileSavingPathCfg){.path = "c.txt", .ending = ".~", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
    TEST_ASSERT_EQUAL_STRING(".c.txt.~", beside);
    TEST_ASSERT_FALSE(file_saving_adjacent(&(FileSavingPathCfg){
        .path = "a/b/longer.txt", .ending = ".before", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
}

#if defined(__linux__)
// the text that the file of a swept save has before it, and the text that it has after it
static const char *s_swept_before;
static const char *s_swept_after;

// A text opened, changed and saved two times. The file has the text from before or the text from after at each moment,
// and a save that succeeds leaves the text from after. 0, or the number of the step that is wrong
static int swept_run(void)
{
    static FilePaged s_text;
    static FileSaving s_record;
    char shadow[PLATFORM_PATH_BYTES];
    unsigned long long size = 0ULL;
    if (!platform_file_written(s_path, s_swept_before, CLI_UNITY_LENGTH(s_swept_before)) ||
        !file_saving_adjacent(&(FileSavingPathCfg){
            .path = s_path, .ending = s_ending[0][0], .adjacent = shadow, .capacity = sizeof(shadow)}) ||
        !file_saving_opened(&(FileSavingOpenCfg){.saving = &s_record,
                                                 .paged = &s_text,
                                                 .path = s_path,
                                                 .ending_before = s_ending[0][1],
                                                 .ending_next = s_ending[0][2],
                                                 .shared = 1}) ||
        (EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_text, .path = s_path, .shadow = shadow,
                    .owner = g_checks_owner) != FILE_PAGE_DONE))
    {
        return 0;
    }
    int wrong = 0;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_text);
    if ((file_saving_edit(&(FileSavingCfg){.saving = &s_record}) == FILE_PAGE_DONE) &&
        (EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_text, .from = 0ULL, .to = 1ULL, .text = "ONE\n",
                    .size = 4ULL) == FILE_PAGE_DONE))
    {
        int saved = file_saving_run(&(FileSavingCfg){.saving = &s_record}) == FILE_PAGE_DONE;
        // a save after one that failed can succeed, and a save after one that succeeded writes the same text
        saved = (file_saving_run(&(FileSavingCfg){.saving = &s_record}) == FILE_PAGE_DONE) || saved;
        const int read = platform_file_read(s_path, s_read, sizeof(s_read) - 1u, &size);
        s_read[read ? size : 0ULL] = '\0';
        const int is_after =
            cellul.eq(&(CatenaFinitaCfg){.src = s_read, .other = s_swept_after, .cap = sizeof(s_read)});
        const int is_before =
            cellul.eq(&(CatenaFinitaCfg){.src = s_read, .other = s_swept_before, .cap = sizeof(s_read)});
        // a file that is there and does not read at this moment does not tell
        wrong = (!read && platform_file_size(s_path, &size)) ? 0 : (is_after ? 0 : ((is_before && !saved) ? 0 : 1));
    }
    file_saving_close(&(FileSavingCfg){.saving = &s_record});
    return wrong;
}

static const char *const s_swept_texts[2][2] = {{"one\ntwo\n", "ONE\ntwo\n"}, {"one\ntwo\r\n", "ONE\ntwo\n"}};
#endif

void test_a_cell_that_the_pool_refuses_loses_no_file(void)
{
#if defined(__linux__)
    file_put("");
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        s_swept_before = s_swept_texts[each][0];
        s_swept_after = s_swept_texts[each][1];
        cli_unity_takes_swept_apart(swept_run);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_call_that_the_kernel_refuses_loses_no_file(void)
{
#if CLI_UNITY_CALLS_SWEPT
    file_put("");
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        s_swept_before = s_swept_texts[each][0];
        s_swept_after = s_swept_texts[each][1];
        cli_unity_calls_swept(KERNEL_EIO, swept_run);
    }
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

#if CLI_UNITY_CALLS_SWEPT
// A text saved with an edit in the time of the save. The file before then takes a name beside, and the new file takes
// its place. The file of the text is there at each end, whole, and each line of the text stays. 0, or the number of the
// step that is wrong
static int swept_edited_run(void)
{
    static FilePaged s_text;
    static FileSaving s_record;
    static const char s_first[] = "one\ntwo\nthree\n";
    static const char s_between[] = "ONE\ntwo\nthree\n";
    const FileSavingCfg saving = {.saving = &s_record};
    if (!platform_file_written(s_path, s_first, sizeof(s_first) - 1u) || !child_opened(&s_text, &s_record) ||
        (child_put(&s_text, 0ULL, "ONE\n") != FILE_PAGE_DONE) || (file_saving_begin(&saving) != FILE_PAGE_DONE))
    {
        return 0;
    }
    // no call of file_saving_edit comes before the edit, and thus no copy of the file is there
    const int edited = child_put(&s_text, 1ULL, "TWO\n") == FILE_PAGE_DONE;
    file_saving_ended(&saving);
    const int first = file_has((s_record.answer == FILE_PAGE_DONE) ? s_between : s_first);
    int wrong = first ? 0 : 1;
    wrong = (line_holds(&s_text, 0ULL, "ONE") && line_holds(&s_text, 1ULL, edited ? "TWO" : "two") &&
             line_holds(&s_text, 2ULL, "three"))
                ? wrong
                : 2;
    const char *const last = edited ? "ONE\nTWO\nthree\n" : s_between;
    if (file_saving_run(&saving) == FILE_PAGE_DONE)
    {
        wrong = file_has(last) ? wrong : 3;
    }
    else
    {
        wrong = (file_has(s_first) || file_has(s_between)) ? wrong : 4;
    }
    file_saving_close(&saving);
    return wrong;
}
#endif

void test_an_edit_in_the_time_of_a_save_that_the_kernel_refuses_loses_no_file(void)
{
#if CLI_UNITY_CALLS_SWEPT
    file_put("");
    cli_unity_calls_swept(KERNEL_EIO, swept_edited_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

// more texts than the table of the work has places for
#define SAVING_MANY 11u

void test_more_texts_than_places_are_saved_each_to_its_own_file(void)
{
    static FilePaged s_many[SAVING_MANY];
    static FileSaving s_many_saving[SAVING_MANY];
    static char s_many_path[SAVING_MANY][PLATFORM_PATH_BYTES];
    for (unsigned int text = 0u; text < SAVING_MANY; text += 1u)
    {
        char shadow[PLATFORM_PATH_BYTES];
        VerbaLinea line = mmgr_line_over(s_many_path[text], sizeof(s_many_path[text]));
        mmgr_line_put(&line, s_folder);
        mmgr_line_put(&line, "/many");
        mmgr_line_decimal(&line, text, 1u);
        TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
        // each file has a line of its own
        const char own[] = {(char)('a' + (int)text), '\n', 't', 'w', 'o', '\n'};
        TEST_ASSERT_TRUE(platform_file_written(s_many_path[text], own, sizeof(own)));
        TEST_ASSERT_TRUE(file_saving_adjacent(&(FileSavingPathCfg){
            .path = s_many_path[text], .ending = s_ending[0][0], .adjacent = shadow, .capacity = sizeof(shadow)}));
        TEST_ASSERT_TRUE(file_saving_opened(&(FileSavingOpenCfg){.saving = &s_many_saving[text],
                                                                 .paged = &s_many[text],
                                                                 .path = s_many_path[text],
                                                                 .ending_before = s_ending[0][1],
                                                                 .ending_next = s_ending[0][2],
                                                                 .shared = 1}));
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_many[text],
                                         .path = s_many_path[text], .shadow = shadow, .owner = g_checks_owner));
        EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_many[text]);
    }
    for (unsigned int text = 0u; text < SAVING_MANY; text += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_saving_edit(&(FileSavingCfg){.saving = &s_many_saving[text]}));
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_many[text],
                                                         .from = 1ULL, .to = 2ULL, .text = "TWO\n", .size = 4ULL));
    }
    for (unsigned int text = 0u; text < SAVING_MANY; text += 1u)
    {
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_saving_begin(&(FileSavingCfg){.saving = &s_many_saving[text]}));
    }
    for (unsigned int text = 0u; text < SAVING_MANY; text += 1u)
    {
        const char own[] = {(char)('a' + (int)text), '\n', 'T', 'W', 'O', '\n'};
        unsigned long long size = 0ULL;
        file_saving_ended(&(FileSavingCfg){.saving = &s_many_saving[text]});
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, s_many_saving[text].answer);
        TEST_ASSERT_TRUE(platform_file_read(s_many_path[text], s_read, sizeof(s_read), &size));
        TEST_ASSERT_EQUAL_UINT64(sizeof(own), size);
        TEST_ASSERT_EQUAL_MEMORY(own, s_read, sizeof(own));
        file_saving_close(&(FileSavingCfg){.saving = &s_many_saving[text]});
    }
}

void test_a_save_run_puts_the_text_into_its_file(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 1ULL, "TWO\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_NONE, EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[0]));
    file_is("one\nTWO\n");
    line_is(0u, 1ULL, "TWO");
    // the text goes on from the new file, and a second save has a second edit
    line_put(0u, 0ULL, "ONE\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("ONE\nTWO\n");
    text_let_go(0u);
}

void test_the_shadow_has_the_texts_of_undo_after_a_save(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    const unsigned long long put_at = s_paged[0].shadow_used;
    line_put(0u, 1ULL, "TWO\n");
    unsigned long long kept_at = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_put(&(FilePagingShadowCfg){
                                              .paged = &s_paged[0], .text = "two", .size = 3ULL, .at_out = &kept_at}));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    // a put after the save goes after the bytes before it
    line_put(0u, 0ULL, "ONE\n");
    char bytes[8] = {0};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_read(&(FilePagingShadowCfg){
                                              .paged = &s_paged[0], .bytes = bytes, .size = 3ULL, .at = put_at}));
    TEST_ASSERT_EQUAL_STRING("TWO", bytes);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_read(&(FilePagingShadowCfg){
                                              .paged = &s_paged[0], .bytes = bytes, .size = 3ULL, .at = kept_at}));
    TEST_ASSERT_EQUAL_STRING("two", bytes);
    TEST_ASSERT_EQUAL_INT(
        FILE_PAGE_SHADOW_UNREAD,
        file_paging_shadow_read(&(FilePagingShadowCfg){
            .paged = &s_paged[0], .bytes = bytes, .size = 3ULL, .at = s_paged[0].shadow_used - 1ULL}));
    // the text reads no line from the bytes of undo
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("ONE\nTWO\n");
    text_let_go(0u);
}

// the worker waits after its write until the case lets it go on, for SAVING_WAIT_MS at most
static embed_atomic_u32 s_goes_on;
static embed_atomic_u32 s_told;

static void written_waited(const FileSavingWrittenCfg *args)
{
    unsigned long long size = 0ULL;
    // the file is there with the new one beside it, and the caller gave the context
    const int beside = platform_file_size(args->file, &size) && platform_file_size(args->adjacent, &size);
    EMBED_ATOMIC_STORE(&s_told, (beside && (args->context == s_folder)) ? 1u : 0u);
    const unsigned long long until = clock_milliseconds() + SAVING_WAIT_MS;
    while ((EMBED_ATOMIC_LOAD(&s_goes_on) == 0u) && (clock_milliseconds() < until))
    {
        platform_paused(1u);
    }
}

void test_an_edit_in_the_time_of_a_save_stays_in_the_text_and_out_of_the_file(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    EMBED_ATOMIC_STORE(&s_goes_on, 0u);
    EMBED_ATOMIC_STORE(&s_told, 0u);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_begin, FileSavingCfg, .saving = &s_saving[0],
                                                     .written = written_waited, .context = s_folder));
    // a put with no call of file_saving_edit counts as an edit too
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged[0],
                                                     .from = 1ULL, .to = 2ULL, .text = "TWO\n", .size = 4ULL));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_GOES_ON, EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[0]));
    EMBED_ATOMIC_STORE(&s_goes_on, 1u);
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_DONE, save_ended(0u));
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_told));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_NONE, save_ended(0u));
    file_is("ONE\ntwo\n");
    line_is(0u, 0ULL, "ONE");
    line_is(0u, 1ULL, "TWO");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("ONE\nTWO\n");
    text_let_go(0u);
}

void test_a_change_of_the_file_changes_no_line_of_a_text_with_an_edit(void)
{
    file_put("one\ntwo\nthree\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = &s_saving[0]);
    file_put("other\n");
    line_is(0u, 0ULL, "ONE");
    line_is(0u, 1ULL, "two");
    line_is(0u, 2ULL, "three");
    text_let_go(0u);
    file_is("other\n");
}

void test_an_edit_of_a_file_that_changed_is_refused(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    file_put("zero\none\ntwo\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_CHANGED, EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &s_saving[0]));
    text_let_go(0u);
}

void test_a_save_that_cannot_write_or_move_leaves_the_file_and_the_text(void)
{
    char beside[PLATFORM_PATH_BYTES];
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    // a folder has the name of the new file
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[0][2],
                                .adjacent = beside, .capacity = EMBED_SIZEOF(beside)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNWRITTEN, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_STEP_WRITE, s_saving[0].step);
    file_is("one\ntwo\n");
    line_is(0u, 0ULL, "ONE");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    // a folder has the name of the file before, which an edit in the time of the save asks for
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[0][1],
                                .adjacent = beside, .capacity = EMBED_SIZEOF(beside)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_begin, FileSavingCfg, .saving = &s_saving[0]));
    line_put(0u, 1ULL, "TWO\n");
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_REFUSED, save_ended(0u));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNWRITTEN, s_saving[0].answer);
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_STEP_BESIDE, s_saving[0].step);
    TEST_ASSERT_NOT_EQUAL_UINT32(0u, s_saving[0].error);
    file_is("ONE\ntwo\n");
    line_is(0u, 1ULL, "TWO");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = beside));
    text_let_go(0u);
}

void test_two_texts_of_one_file_write_no_file_of_each_other(void)
{
    file_put("one\ntwo\nthree\n");
    text_opened(0u);
    text_opened(1u);
    line_put(0u, 0ULL, "A\n");
    line_put(1u, 1ULL, "B\n");
    // the second text has its copy of the file before the first one saves
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = &s_saving[1]);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("A\ntwo\nthree\n");
    line_is(0u, 0ULL, "A");
    line_is(1u, 0ULL, "one");
    line_is(1u, 1ULL, "B");
    line_is(1u, 2ULL, "three");
    text_let_go(0u);
    line_is(1u, 1ULL, "B");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[1]));
    file_is("one\nB\nthree\n");
    text_let_go(1u);
}

// What the worker found of the ranges of a save. That is how many saves it saw, and whether one was wrong. Then the
// ranges of the save that goes on, and the bytes of the last one that no range has
#define RANGES_MAX 1024u
static embed_atomic_u32 s_checked;
static embed_atomic_u32 s_wrong;
static FilePageSpan s_ranges[RANGES_MAX];
static unsigned int s_range_count;
static unsigned long long s_fresh_bytes;

static void range_noted(const FilePageTakenCfg *args)
{
    if (s_range_count < RANGES_MAX)
    {
        s_ranges[s_range_count] = args->span;
    }
    s_range_count += 1u;
}

// The ranges go up in both files, and each has the same bytes in the two. The text of a file that an edit in the time
// of a save left reads the file before, which has a name beside. The check runs on the worker, and a case reads the
// result after the save
static void written_checked(const FileSavingWrittenCfg *args)
{
    static char s_beside[PATH_MAX_LEN];
    const int beside = EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[0][1],
                                  .adjacent = s_beside, .capacity = EMBED_SIZEOF(s_beside));
    unsigned long long replaced = 0ULL;
    unsigned long long sizes[2] = {0ULL, 0ULL};
    unsigned long long got[2] = {0ULL, 0ULL};
    int right = beside && args->spanned && (s_range_count <= RANGES_MAX);
    const char *const source = args->saved ? s_beside : args->file;
    right = right && platform_file_size(args->file, &replaced) && (replaced == args->before_size) &&
            platform_file_size(source, &sizes[0]) && platform_file_size(args->adjacent, &sizes[1]) &&
            (sizes[1] == args->after_size);
    char *const one = g_platform_guard->temporary_buf_alloc(sizes[0] + 1ULL, g_checks_owner);
    char *const other = g_platform_guard->temporary_buf_alloc(sizes[1] + 1ULL, g_checks_owner);
    right = right && (one != EMBED_NULL) && (other != EMBED_NULL) &&
            platform_file_read_at(source, 0ULL, one, sizes[0], &got[0]) &&
            platform_file_read_at(args->adjacent, 0ULL, other, sizes[1], &got[1]) && (got[0] == sizes[0]) &&
            (got[1] == sizes[1]);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    s_fresh_bytes = sizes[1];
    for (unsigned int at = 0u; right && (at < s_range_count); at += 1u)
    {
        const FilePageSpan range = s_ranges[at];
        right = (range.size != 0ULL) && (range.from >= from) && (range.to >= to) &&
                ((range.from + range.size) <= sizes[0]) && ((range.to + range.size) <= sizes[1]) &&
                (memor.cmp(&(MemoriaCfg){
                     .src = one + range.from, .other = other + range.to, .bytes = (embed_word)range.size}) == 0);
        from = range.from + range.size;
        to = range.to + range.size;
        s_fresh_bytes -= range.size;
    }
    g_platform_guard->buf_release(other, g_checks_owner);
    g_platform_guard->buf_release(one, g_checks_owner);
    s_range_count = 0u;
    if (!right)
    {
        EMBED_ATOMIC_STORE(&s_wrong, 1u);
    }
    EMBED_ATOMIC_STORE(&s_checked, EMBED_ATOMIC_LOAD(&s_checked) + 1u);
}

// 200 lines with the end `ending`, and random edits of them saved 60 times. Each third save has an edit in its time,
// and the text then goes on from the file before
static void ranges_followed(const char *ending)
{
    static char s_text[8192];
    unsigned int state = 2463534242u;
    VerbaLinea text = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        mmgr_line_put(&text, "line ");
        mmgr_line_decimal(&text, at, 1u);
        mmgr_line_put(&text, ending);
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&text));
    file_put(s_text);
    text_opened(0u);
    EMBED_ATOMIC_STORE(&s_checked, 0u);
    EMBED_ATOMIC_STORE(&s_wrong, 0u);
    s_range_count = 0u;
    for (unsigned int save = 0u; save < 60u; save += 1u)
    {
        for (unsigned int edit = 0u; edit < (save % 5u); edit += 1u)
        {
            state = (state * 1664525u) + 1013904223u;
            // each fourth edit is at the end of the text, up to its last line
            int whole = 0;
            const unsigned long long total =
                EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &s_paged[0], .done = &whole);
            const unsigned long long from = ((edit % 4u) == 3u) ? total - 2ULL : (state >> 8u) % 150u;
            const unsigned long long to = from + ((state >> 20u) % 3u);
            const char *const put = ((state >> 24u) % 3u == 0u) ? "" : "put\nand put\n";
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &s_saving[0]));
            TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                                  EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged[0], .from = from,
                                             .to = to, .text = put, .size = CLI_UNITY_LENGTH(put)));
        }
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_begin, FileSavingCfg, .saving = &s_saving[0],
                                                         .written = written_checked, .taken = range_noted));
        if ((save % 3u) != 0u)
        {
            line_put(0u, save, "in the time of the save\n");
        }
        TEST_ASSERT_EQUAL_INT(FILE_SAVING_DONE, save_ended(0u));
        TEST_ASSERT_EQUAL_UINT32(save + 1u, EMBED_ATOMIC_LOAD(&s_checked));
        TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_wrong));
    }
}

void test_a_save_gives_each_range_that_it_takes(void)
{
    ranges_followed("\n");
}

void test_a_save_gives_the_ranges_of_a_text_with_carriage_returns(void)
{
    ranges_followed("\r\n");
}

void test_the_ranges_of_a_save_have_each_line_but_that_of_its_edit(void)
{
    file_put("one\ntwo\nthree\nfour\nfive\n");
    text_opened(0u);
    line_put(0u, 2ULL, "THREE\n");
    EMBED_ATOMIC_STORE(&s_wrong, 0u);
    s_range_count = 0u;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0],
                                                     .written = written_checked, .taken = range_noted));
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_wrong));
    // the line and the two ends about it, as a write puts the end between two pieces itself
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(8ULL, s_fresh_bytes);
}
