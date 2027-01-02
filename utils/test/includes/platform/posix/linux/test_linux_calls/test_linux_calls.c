// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_calls.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/platform/posix/linux/linux_calls.c
#include "utils/test/support/suite.h"

#if defined(__linux__)
#include "platform/platform.h"
#include "platform/posix/posix_kernel.h"
#include "platform/posix/posix_systems.h"
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// The program's own file is a regular file, and the kernel takes the advice that the program needs its pages no more.
// The case reads it after the advice, since the advice drops no byte of the file
void test_linux_calls_fadvise_takes_the_advice_on_a_regular_file(void)
{
#if defined(__linux__)
    const int descriptor = kernel_open("/proc/self/exe", KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, descriptor);
    TEST_ASSERT_EQUAL_INT(0, kernel_fadvise(descriptor, 0, 0, KERNEL_FADV_DONTNEED));
    unsigned char head[4] = {0u, 0u, 0u, 0u};
    TEST_ASSERT_EQUAL_INT(4, (int)kernel_read(descriptor, head, 4u));
    TEST_ASSERT_EQUAL_UINT8(0x7Fu, head[0]);
    TEST_ASSERT_EQUAL_UINT8('E', head[1]);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(descriptor));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

// A descriptor that names no file, and a pipe, which has no pages of a file, answer an error
void test_linux_calls_fadvise_refuses_a_closed_descriptor_and_a_pipe(void)
{
#if defined(__linux__)
    TEST_ASSERT_NOT_EQUAL(0, kernel_fadvise(-1, 0, 0, KERNEL_FADV_DONTNEED));
    int ends[2] = {-1, -1};
    TEST_ASSERT_EQUAL_INT(0, kernel_pipe2(ends, KERNEL_O_CLOEXEC));
    TEST_ASSERT_NOT_EQUAL(0, kernel_fadvise(ends[0], 0, 0, KERNEL_FADV_DONTNEED));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(ends[1]));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_static_program_opens_no_library(void)
{
#if defined(__linux__)
    // the link of a suite gives no loader of the system, and each call answers as for a library that is not there
    TEST_ASSERT_NULL(platform_library_opened("libc.so.6"));
    TEST_ASSERT_NULL(platform_library_symbol(EMBED_NULL, "strlen"));
    platform_library_closed(EMBED_NULL);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_shared_memory_has_a_name_with_one_slash(void)
{
#if defined(__linux__)
    static char s_long[300];
    static const char *const s_wrong[] = {"", "name", "/", "/.", "/..", "/a/b", "/a/"};
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(-1, kernel_shm_open(s_wrong[at], KERNEL_O_RDWR | KERNEL_O_CREAT, 0600u),
                                      s_wrong[at]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(KERNEL_EINVAL, kernel_error_last(), s_wrong[at]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(-1, kernel_shm_unlink(s_wrong[at]), s_wrong[at]);
    }
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    s_long[0] = '/';
    TEST_ASSERT_EQUAL_INT(-1, kernel_shm_open(s_long, KERNEL_O_RDWR | KERNEL_O_CREAT, 0600u));
    TEST_ASSERT_EQUAL_INT(KERNEL_ENAMETOOLONG, kernel_error_last());
    char name[64];
    VerbaLinea line = mmgr_line_over(name, sizeof(name));
    mmgr_line_put(&line, "/orior-suite-");
    mmgr_line_decimal(&line, process_own(), 1u);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    const int made = kernel_shm_open(name, KERNEL_O_RDWR | KERNEL_O_CREAT | KERNEL_O_EXCL, 0600u);
    TEST_ASSERT_TRUE(made >= 0);
    TEST_ASSERT_EQUAL_INT(5, (int)kernel_write(made, "bytes", 5u));
    // a second open of the name reads the same bytes
    char held[5];
    const int again = kernel_shm_open(name, KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_TRUE(again >= 0);
    TEST_ASSERT_EQUAL_INT(5, (int)kernel_read(again, held, sizeof(held)));
    TEST_ASSERT_EQUAL_MEMORY("bytes", held, sizeof(held));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(again));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(made));
    TEST_ASSERT_EQUAL_INT(0, kernel_shm_unlink(name));
    TEST_ASSERT_EQUAL_INT(-1, kernel_shm_open(name, KERNEL_O_RDONLY, 0u));
    TEST_ASSERT_EQUAL_INT(KERNEL_ENOENT, kernel_error_last());
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_a_second_name_of_a_file_is_the_same_file(void)
{
#if defined(__linux__)
    char folder[PATH_MAX_LEN];
    char one[PATH_MAX_LEN];
    char two[PATH_MAX_LEN];
    char held[4];
    cli_unity_folder("linux_links", folder);
    cli_unity_file(folder, "one", "text");
    machine_full(&(JupyterRootCtx){.root = folder, .relative = "one", .joined = one});
    machine_full(&(JupyterRootCtx){.root = folder, .relative = "two", .joined = two});
    TEST_ASSERT_EQUAL_INT(0, kernel_link(one, two));
    TEST_ASSERT_EQUAL_INT(-1, kernel_link(one, two));
    TEST_ASSERT_EQUAL_INT(KERNEL_EEXIST, kernel_error_last());
    TEST_ASSERT_EQUAL_INT(0, kernel_unlink(one));
    TEST_ASSERT_EQUAL_UINT64(4ULL, platform_file_sized_read(two, (unsigned char *)held, sizeof(held)));
    TEST_ASSERT_EQUAL_MEMORY("text", held, sizeof(held));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

void test_the_processors_and_the_name_of_the_machine(void)
{
#if defined(__linux__)
    embed_u64 affinity = 0u;
    TEST_ASSERT_EQUAL_INT(0, kernel_affinity_read(&affinity));
    TEST_ASSERT_TRUE((affinity != 0u) || (kernel_processors() > 1u));
    char name[65];
    TEST_ASSERT_EQUAL_INT(0, kernel_gethostname(name, sizeof(name)));
    const unsigned int length = CLI_UNITY_LENGTH(name);
    TEST_ASSERT_TRUE(length > 0u);
    // a room of the name and its 0 is enough, and one byte less is not
    char exact[65];
    TEST_ASSERT_EQUAL_INT(0, kernel_gethostname(exact, length + 1u));
    TEST_ASSERT_EQUAL_STRING(name, exact);
    TEST_ASSERT_EQUAL_INT(-1, kernel_gethostname(exact, length));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

#if defined(__linux__)
// the pieces of a read: their bytes, and how many more come before the end
typedef struct
{
    unsigned long long bytes;
    int left;
} PiecesTaken;

static int piece_taken(const ClipboardPiece *piece)
{
    PiecesTaken *const taken = piece->context;
    taken->bytes += piece->size;
    taken->left -= 1;
    return taken->left > 0;
}
#endif

void test_the_clipboard_of_a_window_is_there_from_its_set_to_its_end(void)
{
#if defined(__linux__)
    static const ClipboardWindow s_window;
    TEST_ASSERT_NULL(clipboard_window());
    clipboard_window_set(&s_window);
    TEST_ASSERT_EQUAL_PTR(&s_window, clipboard_window());
    clipboard_window_set(EMBED_NULL);
    TEST_ASSERT_NULL(clipboard_window());
    // the bytes go to the caller's call, which ends the read, or into its line
    PiecesTaken taken = {0ULL, 2};
    ClipboardWindowCtx pieces = {.each = piece_taken, .context = &taken};
    TEST_ASSERT_EQUAL_INT(1, clipboard_window_given(&pieces, "abc", 3ULL));
    TEST_ASSERT_EQUAL_INT(1, clipboard_window_given(&pieces, "", 0ULL));
    TEST_ASSERT_EQUAL_INT(0, clipboard_window_given(&pieces, "de", 2ULL));
    TEST_ASSERT_EQUAL_UINT64(5ULL, taken.bytes);
    char text[8];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    const ClipboardWindowCtx whole = {.out = &line};
    TEST_ASSERT_EQUAL_INT(1, clipboard_window_given(&whole, "abc", 3ULL));
    TEST_ASSERT_EQUAL_INT(1, clipboard_window_given(&whole, "de", 2ULL));
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_STRING("abcde", text);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}
