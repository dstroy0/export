// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_confine.h: what the confinement of a program reads of the kernel of Linux, with no header of the system. It has
// the filter of seccomp, the rules of Landlock, and the flags of the namespaces and the mounts. Each name has a prefix
// of its own. Thus a source can include the header of the system beside it, as the check of these numbers does
// (test_linux_confine.c)
#ifndef LINUX_CONFINE_H
#define LINUX_CONFINE_H

#if defined(__linux__)

#include "embed_types.h"

// the architecture that a filter sees, as the audit of the kernel names it
#define CONFINE_ARCH_X86_64 0xC000003Eu
#define CONFINE_ARCH_AARCH64 0xC00000B7u
#define CONFINE_ARCH_PPC64 0x80000015u
#define CONFINE_ARCH_PPC64LE 0xC0000015u

// the instructions of a filter that the platform writes: a load of a word, the jumps, and the answer
#define CONFINE_LOAD_WORD 0x20u
#define CONFINE_JUMP 0x05u
#define CONFINE_JUMP_EQUAL 0x15u
#define CONFINE_JUMP_LEAST 0x35u
#define CONFINE_JUMP_BITS 0x45u
#define CONFINE_ANSWER 0x06u

// the answers of a filter, and the bits of an answer that hold the number of an error
#define CONFINE_ENDS 0x80000000u
#define CONFINE_ERROR 0x00050000u
#define CONFINE_ALLOWS 0x7FFF0000u
#define CONFINE_ERROR_BITS 0x0000FFFFu

// one instruction of a filter: its code, the instructions that it passes over where it holds and where it does not, and
// its value
typedef struct
{
    embed_u16 code;
    embed_u8 holds;
    embed_u8 fails;
    embed_u32 value;
} ConfineStep;

// a filter: the count of its instructions, and the instructions [BORROWS]
typedef struct
{
    embed_u16 count;
    const ConfineStep *steps;
} ConfineFilter;

// what a filter loads from: the number of the call, its architecture, the place of its instruction and its arguments
typedef struct
{
    embed_i32 call;
    embed_u32 arch;
    embed_u64 at;
    embed_u64 arguments[6];
} ConfineCall;

// the request of prctl that takes the gain of a right from a program for good, and the request of seccomp for a filter
#define CONFINE_NO_NEW_RIGHTS 38L
#define CONFINE_FILTER_SET 1L

// the flags of a clone: a thread of the caller, and a namespace of its own for the mounts, the users and the network
#define CONFINE_CLONE_THREAD 0x00010000u
#define CONFINE_CLONE_MOUNTS 0x00020000u
#define CONFINE_CLONE_USERS 0x10000000u
#define CONFINE_CLONE_NETWORK 0x40000000u

// the request of Landlock for its version, the kind of a rule on a folder, and the rights that a rule can give
#define CONFINE_RULES_VERSION 1u
#define CONFINE_RULE_PATH 1u
#define CONFINE_RUN (1ULL << 0u)
#define CONFINE_WRITE_FILE (1ULL << 1u)
#define CONFINE_READ_FILE (1ULL << 2u)
#define CONFINE_READ_FOLDER (1ULL << 3u)
#define CONFINE_REMOVE_FOLDER (1ULL << 4u)
#define CONFINE_REMOVE_FILE (1ULL << 5u)
#define CONFINE_MAKE_CHARACTER (1ULL << 6u)
#define CONFINE_MAKE_FOLDER (1ULL << 7u)
#define CONFINE_MAKE_FILE (1ULL << 8u)
#define CONFINE_MAKE_SOCKET (1ULL << 9u)
#define CONFINE_MAKE_PIPE (1ULL << 10u)
#define CONFINE_MAKE_BLOCK (1ULL << 11u)
#define CONFINE_MAKE_LINK (1ULL << 12u)
#define CONFINE_MOVE (1ULL << 13u)
#define CONFINE_TRUNCATE (1ULL << 14u)
#define CONFINE_DEVICE (1ULL << 15u)

// The rights that a set of rules handles. Later versions of the kernel have more fields, and a size of this record
// leaves them out
typedef struct
{
    embed_u64 rights;
} ConfineRules;

// a rule on a folder: the rights that it gives, and the descriptor of the folder. The kernel reads it with no space
// between the two and none after them, 12 bytes
typedef struct __attribute__((packed))
{
    embed_u64 rights;
    embed_i32 folder;
} ConfineRule;

// the flags of the calls that clone a tree of mounts, move it and set its flags, and the record of the last
#define CONFINE_TREE_CLONE 1u
#define CONFINE_TREE_CLOEXEC 02000000u
#define CONFINE_TREE_WHOLE 0x8000u
#define CONFINE_MOVE_FROM_DESCRIPTOR 0x00000004L
#define CONFINE_MOUNT_READS 0x00000001u
#define CONFINE_MOUNT_NO_SET_USER 0x00000002u
#define CONFINE_MOUNT_NO_DEVICES 0x00000004u
#define CONFINE_MOUNT_NO_RUN 0x00000008u

typedef struct
{
    embed_u64 set;
    embed_u64 cleared;
    embed_u64 propagation;
    embed_u64 users;
} ConfineMount;

// the flags of the older call of a mount: no program that takes another user, no devices, each mount below too, and
// private
#define CONFINE_OLD_NO_SET_USER 2L
#define CONFINE_OLD_NO_DEVICES 4L
#define CONFINE_OLD_WHOLE 16384L
#define CONFINE_OLD_PRIVATE (1L << 18)

#endif
#endif
