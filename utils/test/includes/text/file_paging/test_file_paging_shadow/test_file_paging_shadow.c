// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_paging_shadow.c: the cases of a shadow that the system removes, and of the map of a shadow
// (includes/text/file_paging/file_paging_shadow.c). One case starts this suite as a second program, which holds a mapped
// shadow until the case kills it
#include "platform/owners.h"
#include "text/file_paging/file_paging.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

// the variable that names the folder of a second program, which holds its shadow there
#define HOLDS "EXPORT_TEST_SHADOW_HOLDS"
// the bytes of one put, more than the system gives a page for, and not a whole count of pages
#define PART 300007u
#define PARTS 5u

static char s_folder[PATH_MAX_LEN];
static char s_shadow[PATH_MAX_LEN];
static char s_bytes[PART];
static FilePaged s_paged;

static void path_joined(const char *folder, const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = name, .joined = path);
}

// the bytes of the part `part`, no two parts alike
static void part_made(unsigned int part)
{
    for (unsigned int at = 0u; at < PART; at += 1u)
    {
        // Explicit cast keeps the low seven bits as a character
        s_bytes[at] = (char)(((at * 7u) + (at >> 9u) + part) & 127u);
    }
}

static FilePageAnswer shadow_opened(const char *path)
{
    return file_paging_open(&(FilePagingOpenCfg){
        .paged = &s_paged, .path = "", .shadow = path, .temporary = 1, .owner = g_checks_owner});
}

static FilePageAnswer part_put(unsigned int part, unsigned long long *at)
{
    part_made(part);
    return file_paging_shadow_put(
        &(FilePagingShadowCfg){.paged = &s_paged, .text = s_bytes, .size = PART, .at_out = at});
}

static void entry_counted(void *context, const char *name, int folder)
{
    unsigned int *const count = (unsigned int *)context;
    (void)name;
    (void)folder;
    *count += 1u;
}

// how many entries the folder of the case has
static unsigned int entries(void)
{
    unsigned int count = 0u;
    TEST_ASSERT_TRUE(platform_folder_listed(s_folder, entry_counted, &count));
    return count;
}

// This process as the second program: a shadow with its map, and then a wait for the kill. The file `ready` beside it
// says that the map is there. It waits no longer than the case that started it does
static void shadow_held(const char *folder)
{
    char path[PATH_MAX_LEN];
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    path_joined(folder, "shadow", path);
    if ((shadow_opened(path) == FILE_PAGE_DONE) && (part_put(0u, &at) == FILE_PAGE_DONE))
    {
        const unsigned char *const bytes = file_paging_shadow_mapped(&s_paged, &size);
        if ((bytes != EMBED_NULL) && (size == PART) && (bytes[PART - 1u] == (unsigned char)s_bytes[PART - 1u]))
        {
            path_joined(folder, "ready", path);
            (void)platform_file_written(path, "", 0ULL);
        }
    }
    for (unsigned int waits = 0u; waits < 600u; waits += 1u)
    {
        platform_paused(100ULL);
    }
}

void setUp(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_begun();
    if (platform_environment(HOLDS, folder, sizeof(folder)) != 0ULL)
    {
        shadow_held(folder);
    }
    cli_unity_folder("file_paging_shadow", s_folder);
    path_joined(s_folder, "shadow", s_shadow);
}

void tearDown(void)
{
    file_paging_close(&(FilePagingCfg){.paged = &s_paged});
}

void test_a_shadow_of_the_system_has_each_put_and_goes_at_the_close(void)
{
    static char s_read[PART];
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_opened(s_shadow));
    for (unsigned int part = 0u; part < PARTS; part += 1u)
    {
        unsigned long long at = 1ULL;
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(part, &at));
        TEST_ASSERT_EQUAL_UINT64((unsigned long long)part * PART, at);
    }
    TEST_ASSERT_EQUAL_UINT64((unsigned long long)PARTS * PART, s_paged.shadow_used);
    for (unsigned int part = PARTS; part > 0u; part -= 1u)
    {
        part_made(part - 1u);
        TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                              file_paging_shadow_read(&(FilePagingShadowCfg){.paged = &s_paged,
                                                                             .at = (part - 1ULL) * PART,
                                                                             .size = PART,
                                                                             .bytes = s_read}));
        TEST_ASSERT_EQUAL_MEMORY(s_bytes, s_read, PART);
    }
    // a read past the last byte, and one of no byte
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNREAD,
                          file_paging_shadow_read(&(FilePagingShadowCfg){
                              .paged = &s_paged, .at = (PARTS * PART) - 1ULL, .size = 2ULL, .bytes = s_read}));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_shadow_read(&(FilePagingShadowCfg){.paged = &s_paged}));
    file_paging_close(&(FilePagingCfg){.paged = &s_paged});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_paged.shadow_used);
    TEST_ASSERT_EQUAL_UINT(0u, entries());
}

void test_a_map_of_a_shadow_stays_as_more_bytes_come(void)
{
    unsigned long long at = 0ULL;
    unsigned long long size = 1ULL;
    unsigned long long later_size = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_opened(s_shadow));
    // a shadow with no byte maps to none
    const unsigned char *const none = file_paging_shadow_mapped(&s_paged, &size);
    TEST_ASSERT_NOT_NULL(none);
    TEST_ASSERT_EQUAL_UINT64(0ULL, size);
    platform_file_unmapped(none, size);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(0u, &at));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(1u, &at));
    const unsigned char *const bytes = file_paging_shadow_mapped(&s_paged, &size);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_EQUAL_UINT64(2ULL * PART, size);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(2u, &at));
    TEST_ASSERT_EQUAL_UINT64(2ULL * PART, at);
    const unsigned char *const later = file_paging_shadow_mapped(&s_paged, &later_size);
    TEST_ASSERT_NOT_NULL(later);
    TEST_ASSERT_EQUAL_UINT64(3ULL * PART, later_size);
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, later + (2u * PART), PART);
    for (unsigned int part = 0u; part < 2u; part += 1u)
    {
        part_made(part);
        TEST_ASSERT_EQUAL_MEMORY(s_bytes, bytes + (part * PART), PART);
        TEST_ASSERT_EQUAL_MEMORY(s_bytes, later + (part * PART), PART);
    }
    platform_file_unmapped(bytes, size);
    platform_file_unmapped(later, later_size);
    file_paging_close(&(FilePagingCfg){.paged = &s_paged});
    TEST_ASSERT_EQUAL_UINT(0u, entries());
}

void test_a_shadow_at_its_path_maps_too(void)
{
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, file_paging_open(&(FilePagingOpenCfg){
                                              .paged = &s_paged, .path = "", .shadow = s_shadow, .owner = g_checks_owner}));
    // the file comes with the first put
    TEST_ASSERT_NULL(file_paging_shadow_mapped(&s_paged, &size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(3u, &at));
    const unsigned char *const bytes = file_paging_shadow_mapped(&s_paged, &size);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_EQUAL_UINT64(PART, size);
    TEST_ASSERT_EQUAL_MEMORY(s_bytes, bytes, PART);
    platform_file_unmapped(bytes, size);
    file_paging_close(&(FilePagingCfg){.paged = &s_paged});
    TEST_ASSERT_EQUAL_UINT(0u, entries());
}

void test_a_shadow_of_the_system_takes_the_place_of_a_file_that_a_run_left(void)
{
    unsigned long long at = 0ULL;
    unsigned long long size = 0ULL;
    cli_unity_file(s_folder, "shadow", "the bytes of a run that ended");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_opened(s_shadow));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          file_paging_shadow_put(&(FilePagingShadowCfg){
                              .paged = &s_paged, .text = "new", .size = 3ULL, .at_out = &at}));
    const unsigned char *const bytes = file_paging_shadow_mapped(&s_paged, &size);
    TEST_ASSERT_NOT_NULL(bytes);
    CLI_TEST_ASSERT_TEXT("new", bytes, size);
    platform_file_unmapped(bytes, size);
    file_paging_close(&(FilePagingCfg){.paged = &s_paged});
    TEST_ASSERT_EQUAL_UINT(0u, entries());
}

void test_a_shadow_of_the_system_needs_a_place_and_has_no_text(void)
{
    char text[PATH_MAX_LEN];
    char far[PATH_MAX_LEN];
    cli_unity_file(s_folder, "text", "one\n");
    path_joined(s_folder, "text", text);
    path_joined(s_folder, "no_folder/shadow", far);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN,
                          file_paging_open(&(FilePagingOpenCfg){.paged = &s_paged,
                                                                .path = text,
                                                                .shadow = s_shadow,
                                                                .temporary = 1,
                                                                .owner = g_checks_owner}));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, shadow_opened(far));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, shadow_opened(""));
    TEST_ASSERT_EQUAL_UINT(1u, entries());
}

void test_a_shadow_of_the_system_goes_as_its_process_is_killed(void)
{
    static char s_why[ERR_MSG_MAX_LEN];
    static char s_program[PATH_MAX_LEN];
    char ready[PATH_MAX_LEN];
    CLI_UNITY_NEEDS_PROGRAMS();
    TEST_ASSERT_TRUE(platform_program_path(s_program, sizeof(s_program)) != 0u);
    path_joined(s_folder, "ready", ready);
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    const char *const words[2] = {s_program, EMBED_NULL};
    const PlatformSetting holds = {HOLDS, s_folder};
    const PlatformStart start = {.words = words,
                                 .settings = &holds,
                                 .setting_count = 1u,
                                 .output = PLATFORM_OUTPUT_NONE,
                                 .windowless = 1,
                                 .err_msg = &err_msg};
    PlatformProgram program = {0};
    TEST_ASSERT_TRUE_MESSAGE(platform_program_started(&start, &program), s_why);
    unsigned long long size = 0ULL;
    int held = 0;
    for (unsigned int waits = 0u; !held && (waits < 2000u); waits += 1u)
    {
        platform_paused(10ULL);
        held = platform_file_size(ready, &size);
    }
    platform_program_killed(&program);
    platform_program_closed(&program);
    TEST_ASSERT_TRUE(held);
    // the file `ready` alone stays. The system can take a moment to let the files of a killed process go
    for (unsigned int waits = 0u; (entries() != 1u) && (waits < 500u); waits += 1u)
    {
        platform_paused(10ULL);
    }
    TEST_ASSERT_EQUAL_UINT(1u, entries());
}

#if defined(__linux__)
// a put that the system refuses, in a child: the count stays as it is
static int child_without_writes(void)
{
    unsigned long long at = 7ULL;
    const unsigned long long used = s_paged.shadow_used;
    return ((part_put(1u, &at) == FILE_PAGE_SHADOW_UNWRITTEN) && (at == 7ULL) && (s_paged.shadow_used == used)) ? 0 : 1;
}

static int child_without_maps(void)
{
    unsigned long long size = 0ULL;
    return (file_paging_shadow_mapped(&s_paged, &size) == EMBED_NULL) ? 0 : 1;
}

static int child_without_opens(void)
{
    return (shadow_opened(s_shadow) == FILE_PAGE_SHADOW_UNWRITTEN) ? 0 : 1;
}
#endif

void test_a_shadow_of_the_system_says_what_the_kernel_refuses(void)
{
#if defined(__linux__)
    static const CliUnityRefusal s_writes = {.call = LINUX_CALL_PWRITE64, .error = KERNEL_ENOSPC};
    static const CliUnityRefusal s_maps = {.call = LINUX_CALL_MMAP, .error = KERNEL_ENOMEM};
    static const CliUnityRefusal s_opens = {.call = LINUX_CALL_OPENAT, .error = KERNEL_EMFILE};
    unsigned long long at = 0ULL;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, shadow_opened(s_shadow));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, part_put(0u, &at));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_writes, 1u, child_without_writes));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_maps, 1u, child_without_maps));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_opens, 1u, child_without_opens));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_handle_of_no_file_does_not_map(void)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_NULL(platform_handle_mapped(0xfff0ULL, &size));
}
