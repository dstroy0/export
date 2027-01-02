// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_platform_linux_programs.c: the cases of a confined program of Linux and of its box
// (includes/platform/posix/linux/platform_linux_programs.c). The suite includes the source. Thus a case reaches the box
// of mounts on a kernel that has Landlock too. A child of the suite takes each confinement, as it has no end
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

// The words of a shell that tries each right of a box. Its exit code is the number of the first right that is not as
// the box has it, or 0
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

// 0 where the box of mounts refuses, and 1 where it holds
static int mounts_refused(void)
{
    const PlatformBox box = box_given();
    return platform_child_mounted(&box) ? 1 : 0;
}

// 0 where each list of a box that has more paths than the mounts have room for refuses the box
static int mounts_past_their_room(void)
{
    static const char *s_many[PLATFORM_BOX_MOUNTS_MAX + 1u];
    for (unsigned int at = 0u; at <= PLATFORM_BOX_MOUNTS_MAX; at += 1u)
    {
        s_many[at] = s_read;
    }
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        PlatformBox box = box_given();
        box.reads = (list == 0u) ? s_many : box.reads;
        box.read_count = (list == 0u) ? (PLATFORM_BOX_MOUNTS_MAX + 1u) : box.read_count;
        box.writes = (list == 1u) ? s_many : box.writes;
        box.write_count = (list == 1u) ? (PLATFORM_BOX_MOUNTS_MAX + 1u) : box.write_count;
        box.runs = (list == 2u) ? s_many : box.runs;
        box.run_count = (list == 2u) ? (PLATFORM_BOX_MOUNTS_MAX + 1u) : box.run_count;
        kernel_error_set(0);
        if (platform_child_mounted(&box) || (kernel_error_last() != KERNEL_E2BIG))
        {
            return 1;
        }
    }
    return 0;
}

static int box_refused(void)
{
    const PlatformBox box = box_given();
    return platform_child_boxed(&box) ? 1 : 0;
}

static int confinement_refused(void)
{
    const PlatformBox box = box_given();
    const PlatformStart start = {.confined = 1, .box = &box};
    return platform_child_confined(&start) ? 1 : 0;
}

// a program of the child started, and its tree read where the kernel lists no process
static int tree_refused(void)
{
    static const char *const s_words[] = {"sleep", "30", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    unsigned long long microseconds = 0ULL;
    if (!platform_program_started(&start, &program))
    {
        return 1;
    }
    const int timed = platform_program_processor_time(&program, &microseconds);
    // the tree that no list gives ends with its own program
    const unsigned long long forced = platform_program_tree_stopped(&program, 1000ULL, 1u);
    const long long code = platform_program_waited(&program);
    return (!timed && (forced == 1ULL) && (code != 0LL)) ? 0 : 2;
}

// the wait for a program where the kernel gives no descriptor of it
static int watch_refused(void)
{
    static const char *const s_words[] = {"sleep", "1", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    if (!platform_program_started(&start, &program))
    {
        return 1;
    }
    const int early = platform_program_ended_within(&program, 20000ULL);
    const int late = platform_program_ended_within(&program, 20000000ULL);
    return (!early && late && (platform_program_waited(&program) == 0LL)) ? 0 : 2;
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
                                          " R 7 1 2 3 4 5 6 7 8 9 10 11 12 13 14\n",
                                          " R 7 1 2 3 4 5 6 7 8 9 10 11 12 13 -2 15 16 17 x",
                                          " R 7 1 2 3 4 5 6 7 8 9 10 11 12 13 -2 15 16 17 18 19\n"};
    static const int s_fields[] = {0, 1, 1, 2, 2, 2, 3, 5, 6, 6, 7};
    for (unsigned int at = 0u; at < (sizeof(s_fields) / sizeof(s_fields[0])); at += 1u)
    {
        PlatformTreeProcess process = {0};
        unsigned long long ticks[4] = {0ULL, 0ULL, 0ULL, 0ULL};
        TEST_ASSERT_EQUAL_INT_MESSAGE(s_fields[at], platform_stat_fields(s_lines[at], &process, ticks), s_lines[at]);
        if (s_fields[at] == 7)
        {
            TEST_ASSERT_EQUAL_UINT64(18ULL, process.started);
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

void test_a_box_does_not_hold_where_the_kernel_refuses_one_step(void)
{
#if BOXES_HERE
    // the mount of the new root alone has these flags, and the flags of the root alone go to the folder of the process
    static const CliUnityRefusal s_mounts[] = {
        {.call = LINUX_CALL_GETCWD, .error = KERNEL_EACCES},
        {.call = LINUX_CALL_UNSHARE, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_OPENAT, .error = KERNEL_EACCES},
        {.call = LINUX_CALL_WRITE, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_MOUNT, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_OPEN_TREE, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_MOUNT_SETATTR, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_MOUNT,
         .error = KERNEL_EPERM,
         .argument = 4u,
         .value = (unsigned int)(CONFINE_OLD_NO_SET_USER | CONFINE_OLD_NO_DEVICES)},
        {.call = LINUX_CALL_MKDIRAT, .error = KERNEL_EROFS},
        {.call = LINUX_CALL_MOVE_MOUNT, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_CHDIR, .error = KERNEL_EACCES},
        {.call = LINUX_CALL_PIVOT_ROOT, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_UMOUNT2, .error = KERNEL_EPERM},
        {.call = LINUX_CALL_MOUNT_SETATTR,
         .error = KERNEL_EPERM,
         .argument = 1u,
         .value = (unsigned int)KERNEL_AT_FDCWD}};
    for (unsigned int at = 0u; at < (sizeof(s_mounts) / sizeof(s_mounts[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_mounts[at], 1u, mounts_refused));
    }
    // the second make of a set of rules alone gives its size
    static const CliUnityRefusal s_rules[] = {{.call = LINUX_CALL_LANDLOCK_CREATE_RULESET,
                                               .error = KERNEL_EPERM,
                                               .argument = 2u,
                                               .value = (unsigned int)sizeof(ConfineRules)},
                                              {.call = LINUX_CALL_LANDLOCK_ADD_RULE, .error = KERNEL_EPERM},
                                              {.call = LINUX_CALL_LANDLOCK_RESTRICT_SELF, .error = KERNEL_EPERM}};
    for (unsigned int at = 0u; at < (sizeof(s_rules) / sizeof(s_rules[0])); at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_rules[at], 1u, box_refused));
    }
    // with no rules and no namespace, nothing holds the box
    static const CliUnityRefusal s_both[] = {{.call = LINUX_CALL_LANDLOCK_CREATE_RULESET, .error = KERNEL_ENOSYS},
                                             {.call = LINUX_CALL_UNSHARE, .error = KERNEL_EPERM}};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(s_both, 2u, confinement_refused));
    static const CliUnityRefusal s_rights = {.call = LINUX_CALL_PRCTL, .error = KERNEL_EPERM};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_rights, 1u, confinement_refused));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_tree_that_the_kernel_does_not_list_ends_with_its_program(void)
{
#if BOXES_HERE
    static const CliUnityRefusal s_list = {.call = LINUX_CALL_GETDENTS64, .error = KERNEL_EACCES};
    static const CliUnityRefusal s_watch = {.call = LINUX_CALL_PIDFD_OPEN, .error = KERNEL_ENOSYS};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_list, 1u, tree_refused));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&s_watch, 1u, watch_refused));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_file_of_a_box_has_a_place_in_the_new_root(void)
{
#if BOXES_HERE
    char target[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    // the new root is the folder /tmp, which this process can write too
    VerbaLinea line = mmgr_line_over(path, sizeof(path));
    mmgr_line_put(&line, "/suite_box_");
    mmgr_line_decimal(&line, process_own(), 1u);
    mmgr_line_put(&line, "/inside/file");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    const PlatformBoxMount file = {.path = path, .length = line.at};
    TEST_ASSERT_EQUAL_INT(1, platform_box_mount_target(&file, target, sizeof(target)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = target));
    // a second time, each folder and the file are there already
    TEST_ASSERT_EQUAL_INT(1, platform_box_mount_target(&file, target, sizeof(target)));
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(target));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_process_that_took_a_number_over_gets_no_signal(void)
{
#if BOXES_HERE
    static const char *const s_words[] = {"sleep", "30", EMBED_NULL};
    const PlatformStart start = {.words = s_words, .output = PLATFORM_OUTPUT_NONE};
    PlatformProgram program;
    TEST_ASSERT_EQUAL_INT(1, platform_program_started(&start, &program));
    PlatformTreeProcess process;
    unsigned long long sent = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, platform_tree_process_read(program.process, &process));
    TEST_ASSERT_TRUE(process.started != 0ULL);
    process.in_tree = 1;
    // the process that had the number started before, and it is no more
    PlatformTreeProcess before = process;
    before.started -= 1ULL;
    TEST_ASSERT_EQUAL_UINT64(0ULL, platform_tree_living(&before, 1ULL, KERNEL_SIGKILL, &sent));
    TEST_ASSERT_EQUAL_UINT64(0ULL, sent);
    TEST_ASSERT_EQUAL_INT(0, platform_program_ended_within(&program, 100000ULL));
    // the process itself gets each signal one time
    TEST_ASSERT_EQUAL_UINT64(1ULL, platform_tree_living(&process, 1ULL, KERNEL_SIGKILL, &sent));
    TEST_ASSERT_EQUAL_UINT64(1ULL, sent);
    TEST_ASSERT_EQUAL_INT(KERNEL_SIGKILL, process.asked);
    TEST_ASSERT_TRUE(platform_program_waited(&program) != 0LL);
    platform_program_closed(&program);
    // a later list takes the signal of the same process, and none of another one
    PlatformTreeProcess later = process;
    later.in_tree = 0;
    later.asked = 0;
    platform_tree_known(&later, &before, 1ULL);
    TEST_ASSERT_EQUAL_INT(0, later.in_tree);
    platform_tree_known(&later, &process, 1ULL);
    TEST_ASSERT_EQUAL_INT(1, later.in_tree);
    TEST_ASSERT_EQUAL_INT(KERNEL_SIGKILL, later.asked);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_box_of_mounts_with_too_many_paths_is_refused(void)
{
#if BOXES_HERE
    TEST_ASSERT_EQUAL_INT(0, child_code(mounts_past_their_room));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_tree_with_no_cell_for_a_new_list_keeps_the_one_that_it_has(void)
{
#if BOXES_HERE
    unsigned long long count = 0ULL;
    PlatformTreeProcess *const processes = platform_tree_read((kernel_pid)process_own(), EMBED_NULL, 0ULL, &count);
    TEST_ASSERT_NOT_NULL(processes);
    TEST_ASSERT_TRUE(count != 0ULL);
    unsigned long long again = count;
    cli_unity_pool_filled(g_checks_owner);
    PlatformTreeProcess *const kept = platform_tree_again(processes, &again);
    cli_unity_pool_emptied();
    TEST_ASSERT_TRUE(kept == processes);
    TEST_ASSERT_EQUAL_UINT64(count, again);
    // with room, the new list has this process in the tree too
    PlatformTreeProcess *const now = platform_tree_again(kept, &again);
    unsigned int own = 0u;
    for (unsigned long long at = 0ULL; at < again; at += 1ULL)
    {
        own += (now[at].in_tree && (now[at].pid == process_own())) ? 1u : 0u;
    }
    platform_cell_released(now, (unsigned int)platform_place_g_program_owner);
    TEST_ASSERT_EQUAL_UINT(1u, own);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}
