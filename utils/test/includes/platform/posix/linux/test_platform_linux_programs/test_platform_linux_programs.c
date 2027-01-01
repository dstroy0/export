// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_linux_programs.c: the cases of a confined program of Linux and of its box
// (includes/platform/posix/linux/platform_linux_programs.c). The suite includes the source. Thus a case reaches the box of
// mounts on a kernel that has Landlock too. A child of the suite takes each confinement, as it has no end
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "platform/posix/linux/platform_linux_programs.c"
#include "utils/test/support/suite.h"

#if defined(__linux__) && PLATFORM_BOXES && PLATFORM_BOX_MOUNTS
#define BOXES_HERE 1
// the exit code of a child whose kernel gives it no confinement of the kind
#define NO_CONFINEMENT 99

static char s_folder[PATH_MAX_LEN];
static char s_read[PATH_MAX_LEN];
static char s_write[PATH_MAX_LEN];
static char s_run[PATH_MAX_LEN];
static char s_other[PATH_MAX_LEN];

// the folder `name` of the suite with a file `f` in it that is a program too, and its path in `path`
static void folder_made(const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    TEST_ASSERT_TRUE((kernel_mkdir(path, 0755u) == 0) || (kernel_error_last() == KERNEL_EEXIST));
    char file[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = path, .relative = "f", .joined = file);
    static const char s_text[] = "#!/bin/sh\nexit 0\n";
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(file, s_text, sizeof(s_text) - 1u));
    TEST_ASSERT_EQUAL_INT(1, platform_file_mode_set(file, 0755u));
}

// The words of a shell that tries each right of a box. Its exit code is the number of the first right that is not as the
// box has it, or 0
static const char *const *box_words(void)
{
    static const char *s_words[] = {"/bin/sh",
                                    "-c",
                                    "cat \"$1/f\" > /dev/null || exit 1\n"
                                    "( echo x > \"$1/g\" ) 2> /dev/null && exit 2\n"
                                    "\"$1/f\" 2> /dev/null && exit 3\n"
                                    "echo x > \"$2/g\" || exit 4\n"
                                    "cat \"$2/g\" > /dev/null || exit 5\n"
                                    "\"$2/f\" 2> /dev/null && exit 6\n"
                                    "\"$3/f\" || exit 7\n"
                                    "( echo x > \"$3/g\" ) 2> /dev/null && exit 8\n"
                                    "cat \"$4/f\" > /dev/null 2>&1 && exit 9\n"
                                    "( echo x > /usr/export_none ) 2> /dev/null && exit 10\n"
                                    "exit 0\n",
                                    "box",
                                    EMBED_NULL,
                                    EMBED_NULL,
                                    EMBED_NULL,
                                    EMBED_NULL,
                                    EMBED_NULL};
    s_words[4] = s_read;
    s_words[5] = s_write;
    s_words[6] = s_run;
    s_words[7] = s_other;
    return s_words;
}

static const char *s_reads[2];
static const char *s_writes[1];
static const char *s_runs[1];

static PlatformBox box_given(void)
{
    s_reads[0] = s_read;
    s_reads[1] = "/none/of/this/name";
    s_writes[0] = s_write;
    s_runs[0] = s_run;
    const PlatformBox box = {s_reads, 2u, s_writes, 1u, s_runs, 1u};
    return box;
}

// `run` run in a child of the suite: the exit code of the child, or -1 where a signal ended it
static int child_code(int (*run)(void))
{
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(run());
    }
    int status = 0;
    TEST_ASSERT_EQUAL_INT((int)child, (int)kernel_waitpid(child, &status, 0));
    return KERNEL_WIFEXITED(status) ? KERNEL_WEXITSTATUS(status) : -1;
}

// 1 where a socket of `family` comes, and 0 where the kernel refuses it with the error `refused`
static int socket_there(int family, int refused)
{
    const int made = kernel_socket(family, KERNEL_SOCK_STREAM, 0);
    return (made >= 0) ? 1 : ((kernel_error_last() == refused) ? 0 : 2);
}

static int mounted_shell(void)
{
    const PlatformBox box = box_given();
    if (!platform_child_mounted(&box))
    {
        return NO_CONFINEMENT;
    }
    (void)kernel_execve("/bin/sh", (char *const *)(embed_address)box_words(), kernel_environment());
    return 98;
}

static int unforked_child(void)
{
    const PlatformStart start = {.confined = 1};
    if (!platform_child_confined(&start))
    {
        return NO_CONFINEMENT;
    }
    const int sockets = socket_there(KERNEL_AF_INET, KERNEL_EACCES) + socket_there(KERNEL_AF_INET6, KERNEL_EACCES);
    const int local = socket_there(KERNEL_AF_UNIX, KERNEL_EACCES);
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(0);
    }
    return ((sockets == 0) ? 1 : 0) + ((local == 1) ? 2 : 0) +
           (((child < 0) && (kernel_error_last() == KERNEL_EPERM)) ? 4 : 0);
}

static int boxed_child(void)
{
    const PlatformBox box = box_given();
    const PlatformStart start = {.confined = 1, .box = &box};
    if (!platform_child_confined(&start))
    {
        return NO_CONFINEMENT;
    }
    const int sockets = socket_there(KERNEL_AF_INET, KERNEL_EACCES) + socket_there(KERNEL_AF_INET6, KERNEL_EACCES);
    const int local = socket_there(KERNEL_AF_UNIX, KERNEL_EACCES);
    const kernel_pid child = kernel_fork();
    if (child == 0)
    {
        kernel_exit(0);
    }
    return ((sockets == 0) ? 1 : 0) + ((local == 1) ? 2 : 0) + ((child > 0) ? 4 : 0);
}
#else
#define BOXES_HERE 0
#endif

void setUp(void)
{
    cli_unity_begun();
#if BOXES_HERE
    cli_unity_folder("boxes", s_folder);
    folder_made("read", s_read);
    folder_made("write", s_write);
    folder_made("run", s_run);
    folder_made("other", s_other);
#endif
}

void tearDown(void)
{
}

void test_a_boxed_program_has_the_rights_of_its_box_alone(void)
{
#if BOXES_HERE
    const PlatformBox box = box_given();
    VerbaLinea why = {0};
    char text[256];
    why = mmgr_line_over(text, sizeof(text));
    PlatformRefusal refusal = {0};
    const PlatformStart start = {.words = box_words(),
                                 .output = PLATFORM_OUTPUT_NONE,
                                 .err_msg = &why,
                                 .refusal = &refusal,
                                 .confined = 1,
                                 .box = &box};
    PlatformProgram program;
    if (!platform_program_started(&start, &program))
    {
        TEST_IGNORE_MESSAGE("the kernel gives this process no box");
    }
    const long long code = platform_program_waited(&program);
    platform_program_closed(&program);
    TEST_ASSERT_EQUAL_INT64(0LL, code);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_box_of_mounts_has_the_same_rights(void)
{
#if BOXES_HERE
    const int code = child_code(mounted_shell);
    if (code == NO_CONFINEMENT)
    {
        TEST_IGNORE_MESSAGE("the kernel gives this process no namespace of its own");
    }
    TEST_ASSERT_EQUAL_INT(0, code);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_confined_program_has_no_network_and_forks_in_a_box_alone(void)
{
#if BOXES_HERE
    TEST_ASSERT_EQUAL_INT(7, child_code(unforked_child));
    const int boxed = child_code(boxed_child);
    TEST_ASSERT_TRUE((boxed == 7) || (boxed == NO_CONFINEMENT));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_line_of_proc_gives_as_many_fields_as_it_has(void)
{
#if BOXES_HERE
    static const char *const s_lines[] = {"",
                                          " R",
                                          " R x",
                                          " R 7",
                                          " R 7 1 2 3 4 5 6 7 8",
                                          " R 7 1 2 3 4 5 6 7 8 9 x",
                                          " R 7 1 2 3 4 5 6 7 8 9 10 x",
                                          " R 7 1 2 3 4 5 6 7 8 9 10 11 12",
                                          " R 7 1 2 3 4 5 6 7 8 9 10 11 12 13 14\n"};
    static const int s_fields[] = {0, 1, 1, 2, 2, 2, 3, 5, 6};
    for (unsigned int at = 0u; at < (sizeof(s_fields) / sizeof(s_fields[0])); at += 1u)
    {
        PlatformTreeProcess process = {0};
        unsigned long long ticks[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_fields[at], platform_stat_fields(s_lines[at], &process, ticks), s_lines[at]);
        if (s_fields[at] == 6)
        {
            TEST_ASSERT_EQUAL_INT('R', process.state);
            TEST_ASSERT_EQUAL_UINT64(7ULL, process.parent);
            TEST_ASSERT_EQUAL_UINT64(10ULL + 11ULL + 12ULL + 13ULL, ticks[0] + ticks[1] + ticks[2] + ticks[3]);
        }
    }
    TEST_ASSERT_EQUAL_UINT64(12ULL, platform_tree_number("12"));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_tree_number("12x"));
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_tree_number("self"));
    PlatformTreeProcess none;
    TEST_ASSERT_EQUAL_INT(0, platform_tree_process_read(~0ULL, &none));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_the_paths_of_a_box_join_as_their_folders_do(void)
{
#if BOXES_HERE
    static PlatformBoxMounts s_mounts;
    s_mounts.count = 0u;
    static const char *const s_wide[] = {"/usr"};
    static const char *const s_inner[] = {"/usr/bin", "/usr", "/none/of/this/name"};
    TEST_ASSERT_EQUAL_INT(1, platform_box_mounts_listed(&s_mounts, s_wide, 1u, PLATFORM_BOX_MOUNT_RUNS));
    TEST_ASSERT_EQUAL_INT(1, platform_box_mounts_listed(&s_mounts, s_inner, 3u, PLATFORM_BOX_MOUNT_WRITES));
    TEST_ASSERT_EQUAL_UINT(3u, s_mounts.count);
    platform_box_mounts_joined(&s_mounts);
    TEST_ASSERT_EQUAL_UINT(PLATFORM_BOX_MOUNT_RUNS | PLATFORM_BOX_MOUNT_WRITES, s_mounts.mounts[0].rights);
    TEST_ASSERT_EQUAL_UINT(PLATFORM_BOX_MOUNT_RUNS | PLATFORM_BOX_MOUNT_WRITES, s_mounts.mounts[1].rights);
    TEST_ASSERT_EQUAL_INT(0, s_mounts.mounts[0].repeated);
    TEST_ASSERT_EQUAL_INT(0, s_mounts.mounts[1].repeated);
    TEST_ASSERT_EQUAL_INT(1, s_mounts.mounts[2].repeated);
    // a name that only begins as another does is not under it
    const PlatformBoxMount longer = {.path = "/usrs", .length = 5u};
    const PlatformBoxMount outer = {.path = "/usr", .length = 4u};
    const PlatformBoxMount top = {.path = "/", .length = 1u};
    TEST_ASSERT_EQUAL_INT(0, platform_box_mount_under(&longer, &outer));
    TEST_ASSERT_EQUAL_INT(0, platform_box_mount_under(&outer, &longer));
    TEST_ASSERT_EQUAL_INT(1, platform_box_mount_under(&longer, &top));
    // more paths than a box of mounts has room for
    int listed = 1;
    while (listed && (s_mounts.count < PLATFORM_BOX_MOUNTS_MAX))
    {
        listed = platform_box_mounts_listed(&s_mounts, s_wide, 1u, 0u);
    }
    TEST_ASSERT_EQUAL_INT(1, listed);
    TEST_ASSERT_EQUAL_INT(0, platform_box_mounts_listed(&s_mounts, s_wide, 1u, 0u));
    TEST_ASSERT_EQUAL_INT(KERNEL_E2BIG, kernel_error_last());
    // a path that the new root has no room for, and a map that is not there
    char target[8];
    TEST_ASSERT_EQUAL_INT(0, platform_box_mount_target(&outer, target, sizeof(target)));
    TEST_ASSERT_EQUAL_INT(KERNEL_ENAMETOOLONG, kernel_error_last());
    TEST_ASSERT_EQUAL_INT(0, platform_box_id_mapped("/none/of/this/name", 1ULL));
    // each version of the kernel's rules has the rights of the one before it, and more
    TEST_ASSERT_TRUE(platform_box_handled(1L) < platform_box_handled(2L));
    TEST_ASSERT_TRUE(platform_box_handled(2L) < platform_box_handled(3L));
    TEST_ASSERT_TRUE(platform_box_handled(3L) <= platform_box_handled(5L));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}
