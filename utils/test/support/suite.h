// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// suite.h: what each Unity suite shares (suite.c). It starts the memory pool once, gives a test a clean folder, fills the
// pool so that it refuses a cell, and writes the report
#ifndef SUITE_H
#define SUITE_H

#include "base/system_calls/command_line_base.h"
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

// the memory pool started, once for the process: every suite's setUp calls it
void cli_unity_begun(void);

// one character of Unity's report onto the output line of the platform
void cli_unity_output_char(int character);
// the folder `name` under the working directory, deleted and created empty; its full path into `full`, PATH_MAX_LEN
// bytes
void cli_unity_folder(const char *name, char *full);
// the file `name` under the folder `root` written with the string `text`
void cli_unity_file(const char *root, const char *name, const char *text);
// The temporary tier of the pool filled with cells of `owner`, so that the pool refuses the next temporary cell. Each
// cell is half the size of the last that the pool refused, down to one word. A case that fills the pool empties it
void cli_unity_pool_filled(const CellOwner *owner);
// each cell that cli_unity_pool_filled took given back
void cli_unity_pool_emptied(void);
#endif
