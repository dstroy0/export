// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_rings.c: the cases of the block that the rings of the process have their bytes in (includes/base/rings/rings.c)
#include "base/rings/rings.h"
#include "utils/test/support/suite.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_each_part_of_the_block_ends_before_the_next_one(void)
{
    for (unsigned int part = 0u; part < RINGS_COUNT; part += 1u)
    {
        const unsigned char *const bytes = command_line_rings.part(&(RingsPartCfg){.part = part});
        const unsigned long long count = command_line_rings.bytes(&(RingsPartCfg){.part = part});
        TEST_ASSERT_NOT_NULL(bytes);
        TEST_ASSERT_TRUE(count != 0ULL);
        if ((part + 1u) < RINGS_COUNT)
        {
            const unsigned char *const next = command_line_rings.part(&(RingsPartCfg){.part = part + 1u});
            TEST_ASSERT_TRUE(next >= (bytes + count));
        }
    }
}

void test_a_program_with_no_parts_of_its_own_has_none_past_the_last(void)
{
    TEST_ASSERT_NULL(command_line_rings.part(&(RingsPartCfg){.part = RINGS_COUNT}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, command_line_rings.bytes(&(RingsPartCfg){.part = RINGS_COUNT}));
}
