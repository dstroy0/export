// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_kernel_shared.c: the cases of the environment of a process
// (includes/platform/posix/posix_kernel_shared.c). Threads read the environment while other threads set it, and each
// read must give a whole value
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#endif
#include "platform/posix/posix_kernel.h"

// The threads that read and the threads that set. The platform has four records for threads that it lets go. Then the
// sets of each thread
#define READERS 2u
#define SETTERS 2u
#define SETS 40u

static embed_atomic_u32 s_wrong;
static embed_atomic_u32 s_setting;
static embed_atomic_u32 s_left;

// the text of `number` after `head` into `out`, `capacity` bytes
static void numbered(char *out, embed_word capacity, const char *head, unsigned int number)
{
    VerbaLinea line = mmgr_line_over(out, capacity);
    mmgr_line_put(&line, head);
    mmgr_line_decimal(&line, number, 1u);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

// a name that is always there keeps its value, and each entry of the list is whole
static void reader_ran(void *context)
{
    (void)context;
    while (EMBED_ATOMIC_LOAD(&s_setting) != 0u)
    {
        const char *const value = kernel_getenv("SUITE_FIXED");
        const int holds =
            (value != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = value, .other = "fixed", .cap = 6u});
        (void)EMBED_ATOMIC_ADD_32(&s_wrong, holds ? 0u : 1u);
        for (unsigned int at = 0u; kernel_environment_entry(at) != EMBED_NULL; at += 1u)
        {
            const char *const sign =
                cellul.chr(&(CatenaFinitaCfg){.src = kernel_environment_entry(at), .cap = POOL_BYTES, .byte = '='});
            (void)EMBED_ATOMIC_ADD_32(&s_wrong, (sign != EMBED_NULL) ? 0u : 1u);
        }
    }
    (void)EMBED_ATOMIC_ADD_32(&s_left, ~0u);
}

// names of its own, and one name that both threads set
static void setter_ran(void *context)
{
    const char *const head = (const char *)context;
    for (unsigned int at = 0u; at < SETS; at += 1u)
    {
        char name[32];
        char value[32];
        numbered(name, sizeof(name), head, at);
        numbered(value, sizeof(value), "value ", at);
        const int whole = (kernel_setenv(name, value) == 0) && (kernel_setenv("SUITE_SHARED", value) == 0);
        const char *const back = kernel_getenv(name);
        const int holds =
            whole && (back != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = back, .other = value, .cap = 32u});
        (void)EMBED_ATOMIC_ADD_32(&s_wrong, holds ? 0u : 1u);
    }
    (void)EMBED_ATOMIC_ADD_32(&s_setting, ~0u);
    (void)EMBED_ATOMIC_ADD_32(&s_left, ~0u);
}
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_set_name_gives_its_value(void)
{
#if !defined(_WIN32)
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ABSENT"));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_ONE", "first"));
    TEST_ASSERT_EQUAL_STRING("first", kernel_getenv("SUITE_ONE"));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_ONE", ""));
    TEST_ASSERT_EQUAL_STRING("", kernel_getenv("SUITE_ONE"));
    // the start of a name is another name
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ON"));
    TEST_ASSERT_NULL(kernel_getenv("SUITE_ONE_MORE"));
    // the list that the kernel reads has the same entries, and ends at 0
    char **const list = kernel_environment();
    unsigned int count = 0u;
    while (kernel_environment_entry(count) != EMBED_NULL)
    {
        TEST_ASSERT_EQUAL_PTR(kernel_environment_entry(count), list[count]);
        count += 1u;
    }
    TEST_ASSERT_TRUE(count > 0u);
    TEST_ASSERT_NULL(list[count]);
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_name_or_a_value_out_of_range_refuses(void)
{
#if !defined(_WIN32)
    static char s_long[4096];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv("", "value"));
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv("SUITE_LONG", s_long));
    TEST_ASSERT_EQUAL_INT(-1, kernel_setenv(s_long, "value"));
    TEST_ASSERT_NULL(kernel_getenv("SUITE_LONG"));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_threads_read_whole_entries_while_others_set(void)
{
#if !defined(_WIN32)
    static char s_first[] = "SUITE_FIRST_";
    static char s_second[] = "SUITE_SECOND_";
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("SUITE_FIXED", "fixed"));
    EMBED_ATOMIC_STORE(&s_setting, SETTERS);
    EMBED_ATOMIC_STORE(&s_left, READERS + SETTERS);
    unsigned int started = 0u;
    for (unsigned int each = 0u; each < READERS; each += 1u)
    {
        started += platform_thread_started(reader_ran, EMBED_NULL) ? 1u : 0u;
    }
    started += platform_thread_started(setter_ran, s_first) ? 1u : 0u;
    started += platform_thread_started(setter_ran, s_second) ? 1u : 0u;
    TEST_ASSERT_EQUAL_UINT(READERS + SETTERS, started);
    for (unsigned int turn = 0u; (EMBED_ATOMIC_LOAD(&s_left) != 0u) && (turn < 20000u); turn += 1u)
    {
        platform_paused(1u);
    }
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_left));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_wrong));
    // the list has each set of both threads
    for (unsigned int at = 0u; at < SETS; at += 1u)
    {
        char name[32];
        numbered(name, sizeof(name), s_first, at);
        TEST_ASSERT_NOT_NULL(kernel_getenv(name));
        numbered(name, sizeof(name), s_second, at);
        TEST_ASSERT_NOT_NULL(kernel_getenv(name));
    }
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if !defined(_WIN32) && (defined(__x86_64__) || defined(__aarch64__))
#define FRAMES_WALKED 1
// kernel_frames_read called from a caller that has `pointer` in the register of its frame pointer. The answer is the
// count of the addresses
static unsigned int frames_read_from(void *pointer, void **addresses, unsigned int capacity)
{
#if defined(__x86_64__)
    // each value has a register of its own, as none of them can be in the one that the call changes
    unsigned long count = (unsigned long)&kernel_frames_read;
    // The call goes on a stack at a multiple of 16 bytes, under the bytes that a function can keep below its stack
    __asm__ volatile("movq %%rsp, %%r12\n\t"
                     "movq %%rbp, %%r13\n\t"
                     "leaq -256(%%rsp), %%rsp\n\t"
                     "andq $-16, %%rsp\n\t"
                     "movq %%rcx, %%rbp\n\t"
                     "callq *%%rax\n\t"
                     "movq %%r13, %%rbp\n\t"
                     "movq %%r12, %%rsp"
                     : "+a"(count), "+D"(addresses), "+S"(capacity), "+c"(pointer)
                     :
                     : "rdx", "r8", "r9", "r10", "r11", "r12", "r13", "cc", "memory", "xmm0", "xmm1", "xmm2", "xmm3",
                       "xmm4", "xmm5", "xmm6", "xmm7", "xmm8", "xmm9", "xmm10", "xmm11", "xmm12", "xmm13", "xmm14",
                       "xmm15");
#else
    register void **one __asm__("x0") = addresses;
    register unsigned long two __asm__("x1") = capacity;
    register void *from __asm__("x9") = pointer;
    register unsigned long read __asm__("x10") = (unsigned long)&kernel_frames_read;
    __asm__ volatile("mov x20, x29\n\t"
                     "mov x29, x9\n\t"
                     "blr x10\n\t"
                     "mov x29, x20"
                     : "+r"(one), "+r"(two), "+r"(from), "+r"(read)
                     :
                     : "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x20",
                       "x30", "cc", "memory", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v17", "v18",
                       "v19", "v20", "v21", "v22", "v23", "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31");
    const unsigned long count = (unsigned long)one;
#endif
    // the count is at most the capacity
    return (unsigned int)count;
}
#else
#define FRAMES_WALKED 0
#endif

void test_a_walk_of_the_frames_reads_no_pointer_that_is_no_frame(void)
{
#if FRAMES_WALKED
    void *addresses[8];
    void *here[4] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    const embed_address top = (embed_address)&here[0];
    // The first numbers are above the stack. Some of them have no page, and some are no multiple of the size of a
    // pointer. The last ones of the memory are there too. Then come numbers below the stack
    const embed_address pointers[] = {top + (1ULL << 30u),
                                      top + (1ULL << 40u),
                                      0x7ffffffff000ULL,
                                      0x8000000000000000ULL,
                                      top + 1ULL,
                                      top + 4097ULL,
                                      ~(embed_address)0u,
                                      ~(embed_address)0u - 7u,
                                      ~(embed_address)0u - 15u,
                                      0u,
                                      1u,
                                      8u,
                                      4096u};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(pointers) / EMBED_SIZEOF(pointers[0])); at += 1u)
    {
        // Explicit cast makes the pointer that the register then holds
        const unsigned int count = frames_read_from((void *)pointers[at], addresses, 8u);
        // the address of the caller is there, and none after it
        TEST_ASSERT_EQUAL_UINT(1u, count);
    }
    // a frame that is there goes into the list, and the walk ends at the one after it, whose pointer is no frame
    here[0] = (void *)&here[2];
    here[1] = (void *)&frames_read_from;
    here[2] = (void *)(top + (1ULL << 40u));
    here[3] = (void *)&frames_read_from;
    TEST_ASSERT_EQUAL_UINT(2u, frames_read_from(here, addresses, 8u));
    TEST_ASSERT_TRUE(addresses[1] == here[1]);
    TEST_ASSERT_EQUAL_UINT(1u, frames_read_from(here, addresses, 1u));
#else
    TEST_IGNORE_MESSAGE("a POSIX call on two processors");
#endif
}

void test_each_word_of_a_frame_has_a_question_of_its_own(void)
{
#if defined(__linux__)
    // the last word of a page is there, and the word after it is on a page that no call can read
    const embed_word page = kernel_page_bytes();
    unsigned char *const pages = kernel_mmap(EMBED_NULL, 2u * page, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                             KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
    TEST_ASSERT_TRUE(pages != KERNEL_MAP_FAILED);
    TEST_ASSERT_EQUAL_INT(0, kernel_mprotect(pages + page, page, KERNEL_PROT_NONE));
    TEST_ASSERT_EQUAL_INT(1, kernel_frame_readable(pages));
    TEST_ASSERT_EQUAL_INT(1, kernel_frame_readable(pages + page - 8u));
    TEST_ASSERT_EQUAL_INT(0, kernel_frame_readable(pages + page));
    TEST_ASSERT_EQUAL_INT(0, kernel_munmap(pages, 2u * page));
    TEST_ASSERT_EQUAL_INT(0, kernel_frame_readable(pages));
    TEST_ASSERT_EQUAL_INT(1, kernel_frame_readable(&page));
#else
    TEST_IGNORE_MESSAGE("a call of Linux");
#endif
}

static embed_atomic_u32 s_refused;

// a take past the pool from a function with much in its registers, which counts in s_refused where it is right
static void take_refused(void *context)
{
    (void)context;
    // the values stay in use after the take, and each compiler puts one of them where the pointer of a frame can be
    volatile embed_u64 seed = 0x5a5a5a5a5a5a5a5aULL;
    embed_u64 held[12];
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        held[at] = seed * (at + 1u);
    }
    void *const cell = platform_cell_taken(1ULL << 63u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    embed_u64 sum = 0ULL;
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        sum += held[at];
    }
    if ((cell == EMBED_NULL) && (sum == (seed * 78ULL)))
    {
        (void)EMBED_ATOMIC_ADD_32(&s_refused, 1u);
    }
}

void test_a_take_past_the_pool_is_refused_on_each_thread(void)
{
    take_refused(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_refused));
#if !defined(_WIN32)
    KernelThread *thread = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, kernel_thread_started(&thread, take_refused, EMBED_NULL, 1u << 20u, 0));
    kernel_thread_joined(thread);
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_ATOMIC_LOAD(&s_refused));
#endif
}

#if !defined(_WIN32)
static char s_links[PATH_MAX_LEN];

// a link `name` in the folder of the case, to `target`
static void link_made(const char *name, const char *target)
{
    char path[PATH_MAX_LEN];
    machine_full(&(JupyterRootCtx){.root = s_links, .relative = name, .joined = path});
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, kernel_symlink(target, path), name);
}

// the walk of `name` in the folder of the case gives `wanted` there, or no path where `wanted` is EMBED_NULL
static void walk_gives(const char *name, const char *wanted)
{
    char path[PATH_MAX_LEN * 2u];
    char whole[PATH_MAX_LEN];
    char resolved[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, s_links);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    char *const answer = kernel_realpath(path, resolved, sizeof(resolved));
    if (wanted == EMBED_NULL)
    {
        TEST_ASSERT_NULL_MESSAGE(answer, name);
        return;
    }
    TEST_ASSERT_NOT_NULL_MESSAGE(answer, name);
    machine_full(&(JupyterRootCtx){.root = s_links, .relative = wanted, .joined = whole});
    TEST_ASSERT_EQUAL_STRING_MESSAGE(whole, resolved, name);
}
#endif

void test_a_path_resolves_through_each_link(void)
{
#if !defined(_WIN32)
    static char s_long[5000];
    char folder[PATH_MAX_LEN];
    char inner[PATH_MAX_LEN];
    char resolved[PATH_MAX_LEN];
    cli_unity_folder("links", folder);
    // the folder of the case can itself be behind a link of the system
    TEST_ASSERT_NOT_NULL(kernel_realpath(folder, s_links, sizeof(s_links)));
    machine_full(&(JupyterRootCtx){.root = s_links, .relative = "one/two", .joined = inner});
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = inner));
    cli_unity_file(s_links, "one/two/file", "text");
    link_made("near", "one/two");
    link_made("whole", inner);
    link_made("chain", "near");
    link_made("loop", "loop");
    link_made("gone", "no/such");
    link_made("one/up", "../one");
    walk_gives("one/two/file", "one/two/file");
    walk_gives("one/./two//file", "one/two/file");
    walk_gives("one/../near/file", "one/two/file");
    walk_gives("chain/file", "one/two/file");
    walk_gives("whole/file", "one/two/file");
    walk_gives("one/up/two/file", "one/two/file");
    walk_gives("loop", EMBED_NULL);
    walk_gives("gone", EMBED_NULL);
    walk_gives("none", EMBED_NULL);
    // the top is its own parent
    TEST_ASSERT_EQUAL_STRING("/", kernel_realpath("/..", resolved, sizeof(resolved)));
    TEST_ASSERT_NOT_NULL(kernel_realpath(".", resolved, sizeof(resolved)));
    // a path of no bytes, one past the room, and an answer past its own room
    TEST_ASSERT_NULL(kernel_realpath("", resolved, sizeof(resolved)));
    TEST_ASSERT_NULL(kernel_realpath("/", resolved, 1u));
    // a part that the folder of this process leaves no room for
    static char s_part[4096];
    memor.set(&(MemoriaCfg){.dst = s_part, .val = 'p', .bytes = sizeof(s_part) - 1u});
    TEST_ASSERT_NULL(kernel_realpath(s_part, resolved, sizeof(resolved)));
    TEST_ASSERT_NULL(kernel_realpath(s_links, resolved, 4u));
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_NULL(kernel_realpath(s_long, resolved, sizeof(resolved)));
    s_long[4000] = '\0';
    TEST_ASSERT_NULL(kernel_realpath(s_long, resolved, sizeof(resolved)));
    // the target of a link and the path after it, past the room together
    char start[PATH_MAX_LEN];
    machine_full(&(JupyterRootCtx){.root = s_links, .relative = "whole/", .joined = start});
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = start, .cap = PATH_MAX_LEN});
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_long, .src = start, .bytes = length});
    s_long[length] = '/';
    s_long[4094] = '\0';
    TEST_ASSERT_NULL(kernel_realpath(s_long, resolved, sizeof(resolved)));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if defined(__linux__)
// A program that no folder of PATH has. One folder of the list is empty, one is a file, and one is past the room. Then
// there is no PATH
static int child_without_a_program(void)
{
    static char s_path[4200];
    static char s_word[] = "no-such-program";
    char *const words[2] = {s_word, EMBED_NULL};
    static const char s_head[] = ":/etc/hostname:/usr/bin:";
    if ((kernel_setenv("PATH", s_head) != 0) || (kernel_execvp(s_word, words) != -1) ||
        (kernel_error_last() != KERNEL_ENOENT))
    {
        return 1;
    }
    static char s_entry[] = "PATH=";
    memor.set(&(MemoriaCfg){.dst = s_path, .val = 'a', .bytes = sizeof(s_path) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_path, .src = s_entry, .bytes = sizeof(s_entry) - 1u});
    char *past[2] = {s_path, EMBED_NULL};
    (void)kernel_environment_started(past);
    if ((kernel_execvp(s_word, words) != -1) || (kernel_error_last() != KERNEL_ENOENT))
    {
        return 2;
    }
    (void)kernel_environment_started(EMBED_NULL);
    return ((kernel_environment_entry(0u) == EMBED_NULL) && (kernel_execvp(s_word, words) == -1) &&
            (kernel_error_last() == KERNEL_ENOENT))
               ? 0
               : 3;
}
#endif

void test_a_program_that_no_folder_has_does_not_start(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_program));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

#if defined(__linux__)
// more entries than the list of the program itself has room for
#define ENTRIES_MANY 1000u

// A process that starts with many entries has each of them, and a set adds to them and changes them. A program that it
// starts has them too
static int child_of_many_entries(void)
{
    static char s_text[ENTRIES_MANY][24];
    static char *s_list[ENTRIES_MANY + 1u];
    for (unsigned int at = 0u; at < ENTRIES_MANY; at += 1u)
    {
        VerbaLinea line = mmgr_line_over(s_text[at], sizeof(s_text[at]));
        mmgr_line_put(&line, "ENTRY_");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_ch(&line, '=');
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        s_list[at] = s_text[at];
    }
    if (!kernel_environment_started(s_list))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < ENTRIES_MANY; at += 1u)
    {
        if (kernel_environment_entry(at) != s_list[at])
        {
            return 2;
        }
    }
    if ((kernel_environment_entry(ENTRIES_MANY) != EMBED_NULL) || (kernel_setenv("ENTRY_999", "changed") != 0) ||
        (kernel_setenv("ENTRY_NEW", "new") != 0) || (kernel_environment_entry(ENTRIES_MANY + 1u) != EMBED_NULL) ||
        (kernel_environment()[ENTRIES_MANY + 1u] != EMBED_NULL))
    {
        return 3;
    }
    static char s_shell[] = "/bin/sh";
    static char s_option[] = "-c";
    static char s_script[] = "[ \"$ENTRY_0 $ENTRY_256 $ENTRY_998 $ENTRY_999 $ENTRY_NEW\" = \"0 256 998 changed new\" ]";
    char *const words[4] = {s_shell, s_option, s_script, EMBED_NULL};
    (void)kernel_execvp(s_shell, words);
    return 4;
}

// the same with no pages from the system: the process has no entry, and the call says so
static int child_with_no_pages(void)
{
    static char s_one[] = "ONE=1";
    static char *s_list[ENTRIES_MANY + 1u];
    for (unsigned int at = 0u; at < ENTRIES_MANY; at += 1u)
    {
        s_list[at] = s_one;
    }
    return (!kernel_environment_started(s_list) && (kernel_environment_entry(0u) == EMBED_NULL) &&
            (kernel_environment()[0] == EMBED_NULL))
               ? 0
               : 1;
}
#endif

void test_a_process_has_each_entry_that_it_started_with(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_of_many_entries));
    const CliUnityRefusal refused = {.call = LINUX_CALL_MMAP, .error = KERNEL_ENOMEM};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_with_no_pages));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}
