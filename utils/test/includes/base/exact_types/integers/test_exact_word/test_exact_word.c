// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_word.c: the count of the set bits of a word, includes/base/exact_types/integers/exact_word.h, against a
// count of each bit on its own
#include "base/exact_types/integers/exact_word.h"
#include "utils/test/support/suite.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static unsigned int counted(unsigned long long word)
{
    unsigned int count = 0u;
    for (unsigned int bit = 0u; bit < 64u; bit += 1u)
    {
        count += (unsigned int)((word >> bit) & 1ULL);
    }
    return count;
}

void test_no_bit_and_every_bit(void)
{
    TEST_ASSERT_EQUAL_UINT32(0u, exact_word_population(0ULL));
    TEST_ASSERT_EQUAL_UINT32(64u, exact_word_population(~0ULL));
}

void test_each_bit_on_its_own_counts_one(void)
{
    for (unsigned int bit = 0u; bit < 64u; bit += 1u)
    {
        TEST_ASSERT_EQUAL_UINT32(1u, exact_word_population(1ULL << bit));
    }
}

void test_words_of_many_shapes_count_as_their_bits_do(void)
{
    unsigned long long word = 0x9E3779B97F4A7C15ULL;
    for (unsigned int at = 0u; at < 1000u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT32(counted(word), exact_word_population(word));
        word = (word * 0xD1342543DE82EF95ULL) + 0x9E3779B97F4A7C15ULL;
    }
}
