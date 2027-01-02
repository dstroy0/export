// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_integer_newton.c: the cases of the division by a reciprocal
// (includes/base/exact_types/integers/exact_integer_divide.c). The suite includes the source for its static calls. The
// rows are the answers of Python for the same numbers.
//
// A divisor much longer than its quotient starts the reciprocal from its top limbs alone. The first guess is then too
// high, and the steps go down
#include "base/exact_types/integers/exact_integer_divide.c"
#include "utils/test/support/suite.h"

#define LIMBS_MOST 2000u
#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

// The kinds of a number: limbs of the generator, each bit at 1, a power of 2^32, one more than that power, and nearly
// twice that power
typedef enum
{
    KIND_DRAWN,
    KIND_ONES,
    KIND_POWER,
    KIND_ABOVE,
    KIND_BELOW
} NumberKind;

typedef struct
{
    unsigned int top;
    unsigned int bottom;
    NumberKind top_kind;
    NumberKind bottom_kind;
    embed_u32 quotient;
    embed_u32 rest;
} DivideRow;

static const DivideRow s_rows[] = {
    {264u, 200u, KIND_DRAWN, KIND_DRAWN, 0xe22aace6u, 0x2894db43u},
    {300u, 100u, KIND_DRAWN, KIND_DRAWN, 0x9fbfba64u, 0xba968a92u},
    {500u, 400u, KIND_DRAWN, KIND_ONES, 0x7ce0f9dcu, 0x58337ff6u},
    {1000u, 900u, KIND_ONES, KIND_DRAWN, 0xcc23729eu, 0x651b5755u},
    {131u, 65u, KIND_ONES, KIND_ONES, 0x7b4aa89bu, 0xffffffffu},
    {400u, 200u, KIND_DRAWN, KIND_POWER, 0x9cf149a7u, 0x2827d5cfu},
    {400u, 300u, KIND_ONES, KIND_ABOVE, 0x30547ffcu, 0x97392389u},
    {700u, 350u, KIND_DRAWN, KIND_ABOVE, 0x0be3e4d4u, 0xa41ccc20u},
    {640u, 320u, KIND_DRAWN, KIND_BELOW, 0x7aac8176u, 0xdc23a5f7u},
    {999u, 500u, KIND_ONES, KIND_BELOW, 0x8ed3ac08u, 0x5d18924bu},
    {2000u, 700u, KIND_DRAWN, KIND_DRAWN, 0x89aadae4u, 0x0bccdebfu},
    {90u, 50u, KIND_POWER, KIND_DRAWN, 0xad874114u, 0xda61c1ddu},
    {420u, 300u, KIND_POWER, KIND_BELOW, 0x283d44d7u, 0x28f42d2bu},
    {100u, 100u, KIND_DRAWN, KIND_DRAWN, 0xae26484bu, 0x9afe505du},
    {200u, 50u, KIND_DRAWN, KIND_BELOW, 0xcae91febu, 0xdff51c96u},
};

static embed_u32 s_top[LIMBS_MOST];
static embed_u32 s_bottom[LIMBS_MOST];
static embed_u32 s_quotient[LIMBS_MOST + 1u];
static embed_u32 s_rest[LIMBS_MOST];
static embed_u64 s_state;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static embed_u32 limb_drawn(void)
{
    s_state ^= s_state << 13u;
    s_state ^= s_state >> 7u;
    s_state ^= s_state << 17u;
    // Explicit cast keeps the low 32 bits of the state past its first 16
    return (embed_u32)(s_state >> 16u);
}

static void number_made(embed_u32 *limbs, unsigned int count, NumberKind kind)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        limbs[at] = (kind == KIND_DRAWN) ? limb_drawn() : (((kind == KIND_ONES) || (kind == KIND_BELOW)) ? ~0u : 0u);
    }
    if (kind == KIND_DRAWN)
    {
        limbs[count - 1u] |= (limbs[count - 1u] == 0u) ? 1u : 0u;
    }
    else if (kind != KIND_ONES)
    {
        limbs[count - 1u] = 1u;
        limbs[0] |= (kind == KIND_ABOVE) ? 1u : 0u;
    }
}

static void row_made(const DivideRow *row)
{
    s_state = 0xC2B2AE3D27D4EB4FULL;
    number_made(s_top, row->top, row->top_kind);
    number_made(s_bottom, row->bottom, row->bottom_kind);
}

void test_a_division_by_a_reciprocal_gives_the_answer_of_python(void)
{
    for (unsigned int at = 0u; at < COUNT_OF(s_rows); at += 1u)
    {
        const DivideRow *const row = &s_rows[at];
        row_made(row);
        TEST_ASSERT_EQUAL_INT(1, limbs_divide_newton(s_top, row->top, s_bottom, row->bottom, s_quotient, s_rest));
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(row->quotient, cli_unity_words_crc(s_quotient, (row->top - row->bottom) + 1u),
                                        "the quotient");
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(row->rest, cli_unity_words_crc(s_rest, row->bottom), "the rest");
    }
}

// long division is the judge of each pair of lengths about the first level of the reciprocal
void test_a_division_by_a_reciprocal_gives_the_answer_of_long_division(void)
{
    static embed_u32 s_long_quotient[LIMBS_MOST + 1u];
    static embed_u32 s_long_rest[LIMBS_MOST];
    static embed_u32 s_work[(2u * LIMBS_MOST) + 1u];
    for (unsigned int bottom = 30u; bottom <= 130u; bottom += 5u)
    {
        for (unsigned int more = 0u; more <= 140u; more += 7u)
        {
            for (NumberKind kind = KIND_DRAWN; kind <= KIND_BELOW; kind += 1)
            {
                const DivideRow row = {bottom + more, bottom, KIND_DRAWN, kind, 0u, 0u};
                row_made(&row);
                TEST_ASSERT_EQUAL_INT(1, limbs_divide_newton(s_top, row.top, s_bottom, bottom, s_quotient, s_rest));
                limbs_divide(s_top, row.top, s_bottom, bottom, s_long_quotient, s_long_rest, s_work);
                TEST_ASSERT_EQUAL_HEX32_ARRAY(s_long_quotient, s_quotient, more + 1u);
                TEST_ASSERT_EQUAL_HEX32_ARRAY(s_long_rest, s_rest, bottom);
            }
        }
    }
}

void test_a_top_below_the_bottom_is_the_rest(void)
{
    const DivideRow row = {60u, 90u, KIND_DRAWN, KIND_DRAWN, 0u, 0u};
    row_made(&row);
    memor.set(&(MemoriaCfg){.dst = s_rest, .val = 0xff, .bytes = sizeof(s_rest)});
    TEST_ASSERT_EQUAL_INT(1, limbs_divide_newton(s_top, 60u, s_bottom, 90u, s_quotient, s_rest));
    TEST_ASSERT_EQUAL_HEX32_ARRAY(s_top, s_rest, 60u);
    for (unsigned int at = 60u; at < 90u; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_rest[at]);
    }
}

#if defined(__linux__)
// a division where the pool can refuse a cell: a refusal, or the right answer
static int division_made(void)
{
    row_made(&s_rows[0]);
    if (limbs_divide_newton(s_top, s_rows[0].top, s_bottom, s_rows[0].bottom, s_quotient, s_rest) == 0)
    {
        return 0;
    }
    return cli_unity_words_crc(s_rest, s_rows[0].bottom) != s_rows[0].rest;
}

// the division of the width, which goes on by long division where the reciprocal has no cell
static int width_divided(void)
{
    OriorExactInteger top = {0};
    OriorExactInteger bottom = {0};
    OriorExactInteger quotient = {0};
    OriorExactInteger rest = {0};
    OriorExactInteger wanted = {0};
    OriorExactInteger wanted_rest = {0};
    s_state = 0xC2B2AE3D27D4EB4FULL;
    number_made(top.limb, (unsigned int)EXACT_LIMBS, KIND_DRAWN);
    number_made(bottom.limb, (unsigned int)EXACT_LIMBS / 2u, KIND_DRAWN);
    top.sign = 1;
    bottom.sign = -1;
    const OriorExactStatus newton = orior_exact_divide_newton(&top, &bottom, &quotient, &rest);
    const OriorExactStatus plain = orior_exact_divide(&top, &bottom, &wanted, &wanted_rest);
    if ((newton != ORIOR_EXACT_OK) || (plain != ORIOR_EXACT_OK))
    {
        return 0;
    }
    return !orior_exact_equal(&quotient, &wanted) || !orior_exact_equal(&rest, &wanted_rest);
}
#endif

void test_each_cell_of_a_division_that_the_pool_refuses(void)
{
#if defined(__linux__)
    cli_unity_takes_swept(g_exact_owner, division_made);
    cli_unity_takes_swept(g_exact_owner, width_divided);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}
