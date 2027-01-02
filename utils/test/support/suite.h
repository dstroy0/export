// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite.h: what each Unity suite shares (suite.c). It starts the memory pool once and gives a test a clean folder. It
// fills the pool so that it refuses a cell, parses JSON for a test to read, and writes the report
#ifndef SUITE_H
#define SUITE_H

#include "base/system_calls/command_line_base.h"
#include "platform/platform.h"
#include "suite_jump.h"
#include "text/json_tree/json_tree.h"
#include "unity.h"

// the size of a NUL-terminated string, no longer than the pool
#define CLI_UNITY_LENGTH(text_) cellul.len(&(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES})
// `size_` bytes at `text_` are exactly the string `requested_`
#define CLI_TEST_ASSERT_TEXT(requested_, text_, size_)                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(requested_), (size_));                                               \
        if ((size_) > 0ULL)                                                                                            \
        {                                                                                                              \
            TEST_ASSERT_EQUAL_MEMORY((requested_), (text_), (size_));                                                  \
        }                                                                                                              \
    } while (0)
// the string `text_` contains the string `part_`. A failure names `text_`
#define CLI_TEST_ASSERT_CONTAINS(part_, text_)                                                                         \
    TEST_ASSERT_NOT_NULL_MESSAGE(                                                                                      \
        cellul.find(&(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES, .other = (part_), .other_cap = POOL_BYTES}), \
        (text_))
// the string `text_` does not contain the string `part_`
#define CLI_TEST_ASSERT_NOT_CONTAINS(part_, text_)                                                                     \
    TEST_ASSERT_NULL(                                                                                                  \
        cellul.find(&(CatenaFinitaCfg){.src = (text_), .cap = POOL_BYTES, .other = (part_), .other_cap = POOL_BYTES}))

// A case that starts a program ends here where the system lets none start, as on iOS
#define CLI_UNITY_NEEDS_PROGRAMS()                                                                                     \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!platform_programs_open())                                                                                 \
        {                                                                                                              \
            TEST_IGNORE_MESSAGE("the system starts no program");                                                       \
        }                                                                                                              \
    } while (0)
// A case that needs the process at the other end of a join ends here where the system reports none, as on iOS
#define CLI_UNITY_NEEDS_PEERS()                                                                                        \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!cli_unity_peers())                                                                                        \
        {                                                                                                              \
            TEST_IGNORE_MESSAGE("the system reports no process for a join");                                           \
        }                                                                                                              \
    } while (0)
// 1 where the system reports the process at the other end of a join of the interface, else 0
int cli_unity_peers(void);

// the memory pool started, once for the process: every suite's setUp calls it
void cli_unity_begun(void);

// the folder `name` under the working directory, deleted and created empty; its full path into `full`, PATH_MAX_LEN
// bytes
void cli_unity_folder(const char *name, char *full);
// the file `name` under the folder `root` written with the string `text`
void cli_unity_file(const char *root, const char *name, const char *text);
// The temporary tier and the persistent tier filled with cells of `owner`, so that the pool refuses the next cell. Each
// cell is half the size of the last that the pool refused, down to one word. A case that fills the pool empties it
void cli_unity_pool_filled(const CellOwner *owner);
// each cell that cli_unity_pool_filled took given back
void cli_unity_pool_emptied(void);
#if defined(__linux__)
// One call that the kernel of Linux refuses in a child of the suite. It has its number, one of LINUX_CALL_*
// (linux_kernel.h), and the error that it gives. Where `argument` is not 0, the kernel refuses the call alone whose
// argument of that place, from 1, has the low 32 bits `value`
typedef struct
{
    long call;
    int error;
    unsigned int argument;
    unsigned int value;
} CliUnityRefusal;

// `run` run in a child of the suite in which the kernel refuses the `count` calls of `refusals`. The answer of `run`,
// from 0 to 255, or -1 where the child did not start or a signal ended it. A case judges the answer, as the child has
// no judge
int cli_unity_refused(const CliUnityRefusal *refusals, unsigned int count, int (*run)(void));
// The same refusals from now on, in each thread of the process that calls: 1, or 0 where the kernel takes none. They
// hold for good, and thus a child alone calls this, after the threads that it needs start
int cli_unity_refused_now(const CliUnityRefusal *refusals, unsigned int count);

// From here on, the pool counts each take of a cell, of each tier, from 1. It refuses the take with the number `at`,
// and it meets each other take. A case runs one call again and again, with `at` one higher each time, and thus meets
// each refusal of the call. The suite changes the table of the guard for this, which the kernel of Linux permits
void cli_unity_take_refused(unsigned int at);
// The count of takes ended: 1 where the pool refused the take, and 0 where the call took fewer cells
int cli_unity_take_ended(void);
// `run` run two times for each cell that it takes. The pool refuses that one cell, and then that cell with each later
// one. The last runs have each cell. Each run must give 0, and must leave `owner` the bytes that it had. A failure
// names the number of the take
void cli_unity_takes_swept(const CellOwner *owner, int (*run)(void));
// The same, with each run in a child of its own. It is for code that reads a thing once and keeps it
void cli_unity_takes_swept_apart(int (*run)(void));
#endif
#if defined(__linux__) && defined(__x86_64__)
// 1 where the suite can refuse one call of the kernel by its number, which needs the registers of x86-64
#define CLI_UNITY_CALLS_SWEPT 1
// `run` run in a child of the suite once for each call that it makes of the files, the folders, the pipes and the
// sockets. The kernel refuses that one call with `error`, and it meets each other call. The last child has each call.
// Each run must give 0, and a signal must end none. A failure names the number of the call
void cli_unity_calls_swept(int error, int (*run)(void));
#else
#define CLI_UNITY_CALLS_SWEPT 0
#endif
// The CRC-32 of `count` words at `words`, each as its four bytes with the low one first. A processor of each byte order
// gives the same sum
unsigned int cli_unity_words_crc(const unsigned int *words, unsigned long long count);
// `size` bytes of JSON parsed into a tree the suite shares, in place of the last one. Returns the tree, its root in
// `*root`, JSON_NONE where the text is not JSON
const Json *cli_unity_parsed(const char *text, unsigned long long size, unsigned int *root);
// that tree's memory released, for a test that needs no cell allocated
void cli_unity_parsed_released(void);
// a string member of a node of that tree, the empty string where it has none
const char *cli_unity_member_text(unsigned int node, const char *name);
// The first item of the findings array `found` of that tree with the code `code` and a message that contains `part`,
// either EMBED_NULL for any. Returns its node, JSON_NONE where none has them
unsigned int cli_unity_finding(unsigned int found, const char *code, const char *part);
#endif
