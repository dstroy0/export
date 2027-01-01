// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_confine.c: each number and each record of linux_confine.h beside that of the headers of the kernel. The
// platform includes none of those headers, and this suite alone does. A number that differs fails its case
#include "platform/posix/linux/linux_confine.h"
#include "utils/test/support/suite.h"

#if defined(__linux__) && defined(__has_include)
#if __has_include(<linux/audit.h>) && __has_include(<linux/landlock.h>) && __has_include(<linux/mount.h>)
#include <linux/audit.h>
#include <linux/fcntl.h>
#include <linux/filter.h>
#include <linux/landlock.h>
#include <linux/mount.h>
#include <linux/prctl.h>
#include <linux/sched.h>
#include <linux/seccomp.h>
#define HEADERS_HERE 1
#endif
#endif
#if !defined(HEADERS_HERE)
#define HEADERS_HERE 0
#endif

void setUp(void)
{
}

void tearDown(void)
{
}

void test_the_numbers_of_the_filter_are_those_of_the_kernel(void)
{
#if HEADERS_HERE
    TEST_ASSERT_EQUAL_HEX32(AUDIT_ARCH_X86_64, CONFINE_ARCH_X86_64);
    TEST_ASSERT_EQUAL_HEX32(AUDIT_ARCH_AARCH64, CONFINE_ARCH_AARCH64);
    TEST_ASSERT_EQUAL_HEX32(AUDIT_ARCH_PPC64, CONFINE_ARCH_PPC64);
    TEST_ASSERT_EQUAL_HEX32(AUDIT_ARCH_PPC64LE, CONFINE_ARCH_PPC64LE);
    TEST_ASSERT_EQUAL_HEX32(BPF_LD | BPF_W | BPF_ABS, CONFINE_LOAD_WORD);
    TEST_ASSERT_EQUAL_HEX32(BPF_JMP | BPF_JA, CONFINE_JUMP);
    TEST_ASSERT_EQUAL_HEX32(BPF_JMP | BPF_JEQ | BPF_K, CONFINE_JUMP_EQUAL);
    TEST_ASSERT_EQUAL_HEX32(BPF_JMP | BPF_JGE | BPF_K, CONFINE_JUMP_LEAST);
    TEST_ASSERT_EQUAL_HEX32(BPF_JMP | BPF_JSET | BPF_K, CONFINE_JUMP_BITS);
    TEST_ASSERT_EQUAL_HEX32(BPF_RET | BPF_K, CONFINE_ANSWER);
    TEST_ASSERT_EQUAL_HEX32(SECCOMP_RET_KILL_PROCESS, CONFINE_ENDS);
    TEST_ASSERT_EQUAL_HEX32(SECCOMP_RET_ERRNO, CONFINE_ERROR);
    TEST_ASSERT_EQUAL_HEX32(SECCOMP_RET_ALLOW, CONFINE_ALLOWS);
    TEST_ASSERT_EQUAL_HEX32(SECCOMP_RET_DATA, CONFINE_ERROR_BITS);
    TEST_ASSERT_EQUAL_HEX32(SECCOMP_SET_MODE_FILTER, CONFINE_FILTER_SET);
    TEST_ASSERT_EQUAL_HEX32(PR_SET_NO_NEW_PRIVS, CONFINE_NO_NEW_RIGHTS);
    TEST_ASSERT_EQUAL_HEX32(CLONE_THREAD, CONFINE_CLONE_THREAD);
    TEST_ASSERT_EQUAL_HEX32(CLONE_NEWNS, CONFINE_CLONE_MOUNTS);
    TEST_ASSERT_EQUAL_HEX32(CLONE_NEWUSER, CONFINE_CLONE_USERS);
    TEST_ASSERT_EQUAL_HEX32(CLONE_NEWNET, CONFINE_CLONE_NETWORK);
#else
    TEST_IGNORE_MESSAGE("the headers of the kernel of Linux are not here");
#endif
}

void test_the_rights_of_a_rule_and_of_a_mount_are_those_of_the_kernel(void)
{
#if HEADERS_HERE
    TEST_ASSERT_EQUAL_HEX32(LANDLOCK_CREATE_RULESET_VERSION, CONFINE_RULES_VERSION);
    TEST_ASSERT_EQUAL_HEX32(LANDLOCK_RULE_PATH_BENEATH, CONFINE_RULE_PATH);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_EXECUTE, CONFINE_RUN);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_WRITE_FILE, CONFINE_WRITE_FILE);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_READ_FILE, CONFINE_READ_FILE);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_READ_DIR, CONFINE_READ_FOLDER);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_REMOVE_DIR, CONFINE_REMOVE_FOLDER);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_REMOVE_FILE, CONFINE_REMOVE_FILE);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_CHAR, CONFINE_MAKE_CHARACTER);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_DIR, CONFINE_MAKE_FOLDER);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_REG, CONFINE_MAKE_FILE);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_SOCK, CONFINE_MAKE_SOCKET);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_FIFO, CONFINE_MAKE_PIPE);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_BLOCK, CONFINE_MAKE_BLOCK);
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_MAKE_SYM, CONFINE_MAKE_LINK);
#if defined(LANDLOCK_ACCESS_FS_REFER)
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_REFER, CONFINE_MOVE);
#endif
#if defined(LANDLOCK_ACCESS_FS_TRUNCATE)
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_TRUNCATE, CONFINE_TRUNCATE);
#endif
#if defined(LANDLOCK_ACCESS_FS_IOCTL_DEV)
    TEST_ASSERT_EQUAL_HEX64(LANDLOCK_ACCESS_FS_IOCTL_DEV, CONFINE_DEVICE);
#endif
    TEST_ASSERT_EQUAL_HEX32(OPEN_TREE_CLONE, CONFINE_TREE_CLONE);
    TEST_ASSERT_EQUAL_HEX32(02000000, CONFINE_TREE_CLOEXEC);
    TEST_ASSERT_EQUAL_HEX32(AT_RECURSIVE, CONFINE_TREE_WHOLE);
    TEST_ASSERT_EQUAL_HEX32(MOVE_MOUNT_F_EMPTY_PATH, CONFINE_MOVE_FROM_DESCRIPTOR);
    TEST_ASSERT_EQUAL_HEX32(MOUNT_ATTR_RDONLY, CONFINE_MOUNT_READS);
    TEST_ASSERT_EQUAL_HEX32(MOUNT_ATTR_NOSUID, CONFINE_MOUNT_NO_SET_USER);
    TEST_ASSERT_EQUAL_HEX32(MOUNT_ATTR_NODEV, CONFINE_MOUNT_NO_DEVICES);
    TEST_ASSERT_EQUAL_HEX32(MOUNT_ATTR_NOEXEC, CONFINE_MOUNT_NO_RUN);
    TEST_ASSERT_EQUAL_HEX32(MS_NOSUID, CONFINE_OLD_NO_SET_USER);
    TEST_ASSERT_EQUAL_HEX32(MS_NODEV, CONFINE_OLD_NO_DEVICES);
    TEST_ASSERT_EQUAL_HEX32(MS_REC, CONFINE_OLD_WHOLE);
    TEST_ASSERT_EQUAL_HEX32(MS_PRIVATE, CONFINE_OLD_PRIVATE);
#else
    TEST_IGNORE_MESSAGE("the headers of the kernel of Linux are not here");
#endif
}

void test_the_records_lay_out_as_those_of_the_kernel(void)
{
#if HEADERS_HERE
    TEST_ASSERT_EQUAL_UINT(sizeof(struct sock_filter), sizeof(ConfineStep));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct sock_filter, jt), offsetof(ConfineStep, holds));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct sock_filter, jf), offsetof(ConfineStep, fails));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct sock_filter, k), offsetof(ConfineStep, value));
    TEST_ASSERT_EQUAL_UINT(sizeof(struct sock_fprog), sizeof(ConfineFilter));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct sock_fprog, filter), offsetof(ConfineFilter, steps));
    TEST_ASSERT_EQUAL_UINT(sizeof(struct seccomp_data), sizeof(ConfineCall));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct seccomp_data, nr), offsetof(ConfineCall, call));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct seccomp_data, arch), offsetof(ConfineCall, arch));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct seccomp_data, args), offsetof(ConfineCall, arguments));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct landlock_ruleset_attr, handled_access_fs), offsetof(ConfineRules, rights));
    TEST_ASSERT_EQUAL_UINT(sizeof(struct landlock_path_beneath_attr), sizeof(ConfineRule));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct landlock_path_beneath_attr, parent_fd), offsetof(ConfineRule, folder));
    TEST_ASSERT_EQUAL_UINT(sizeof(struct mount_attr), sizeof(ConfineMount));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct mount_attr, attr_clr), offsetof(ConfineMount, cleared));
    TEST_ASSERT_EQUAL_UINT(offsetof(struct mount_attr, userns_fd), offsetof(ConfineMount, users));
#else
    TEST_IGNORE_MESSAGE("the headers of the kernel of Linux are not here");
#endif
}
