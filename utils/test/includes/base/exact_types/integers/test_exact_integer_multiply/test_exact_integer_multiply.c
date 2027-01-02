// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_exact_integer_multiply.c: the cases of the product by the transform
// (includes/base/exact_types/integers/exact_integer_multiply.c). The suite includes the source for its static calls. The
// rows are the answers of Python for the same numbers in the ring 2^n + 1.
//
// Two numbers that fill their ring wrap about its end. A coefficient of their product can then be below zero, which no
// product of two whole numbers has at the first level
#include "base/exact_types/integers/exact_integer_multiply.c"
#include "utils/test/support/suite.h"

#define LIMBS_MOST 1024u
#define COUNT_OF(array_) (sizeof(array_) / sizeof((array_)[0]))

// the kinds of a number: limbs of the generator, and each bit at 1
typedef enum
{
    KIND_DRAWN,
    KIND_ONES
} NumberKind;

typedef struct
{
    unsigned int limbs;
    unsigned int depth;
    NumberKind left;
    NumberKind right;
    embed_u32 product;
} RingRow;

static const RingRow s_rows[] = {
    {16u, 2u, KIND_DRAWN, KIND_DRAWN, 0x149cfef2u},   {64u, 2u, KIND_DRAWN, KIND_DRAWN, 0x643bf85fu},
    {64u, 3u, KIND_ONES, KIND_DRAWN, 0x61282d83u},    {64u, 4u, KIND_ONES, KIND_ONES, 0xb9fbf1c6u},
    {128u, 3u, KIND_DRAWN, KIND_DRAWN, 0x01e22724u},  {128u, 5u, KIND_DRAWN, KIND_ONES, 0x4f410b4cu},
    {256u, 4u, KIND_DRAWN, KIND_DRAWN, 0x59c4fd2bu},  {256u, 5u, KIND_ONES, KIND_ONES, 0x2b764744u},
    {512u, 5u, KIND_DRAWN, KIND_DRAWN, 0x89f3414du},  {1024u, 6u, KIND_DRAWN, KIND_DRAWN, 0x696e7677u},
};

// an element of a ring has one limb more than the ring
static embed_u32 s_left[LIMBS_MOST + 1u];
static embed_u32 s_right[LIMBS_MOST + 1u];
static embed_u32 s_product[LIMBS_MOST + 1u];
static embed_u64 s_state;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static void number_made(embed_u32 *limbs, unsigned int count, NumberKind kind)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_state ^= (kind == KIND_DRAWN) ? (s_state << 13u) : 0ULL;
        s_state ^= (kind == KIND_DRAWN) ? (s_state >> 7u) : 0ULL;
        s_state ^= (kind == KIND_DRAWN) ? (s_state << 17u) : 0ULL;
        // Explicit cast keeps the low 32 bits of the state past its first 16
        limbs[at] = (kind == KIND_DRAWN) ? (embed_u32)(s_state >> 16u) : ~0u;
    }
    limbs[count] = 0u;
}

static void row_made(const RingRow *row)
{
    s_state = 0xC2B2AE3D27D4EB4FULL;
    number_made(s_left, row->limbs, row->left);
    number_made(s_right, row->limbs, row->right);
}

void test_a_product_in_a_full_ring_gives_the_answer_of_python(void)
{
    for (unsigned int at = 0u; at < COUNT_OF(s_rows); at += 1u)
    {
        const RingRow *const row = &s_rows[at];
        row_made(row);
        TEST_ASSERT_EQUAL_INT(1, fermat_transform(s_product, s_left, s_right, row->limbs, row->depth));
        TEST_ASSERT_EQUAL_HEX32(row->product, cli_unity_words_crc(s_product, row->limbs + 1u));
        // the product that the cost picks is the same one
        TEST_ASSERT_EQUAL_INT(1, fermat_multiply(s_product, s_left, s_right, row->limbs));
        TEST_ASSERT_EQUAL_HEX32(row->product, cli_unity_words_crc(s_product, row->limbs + 1u));
    }
}

// 2^n is -1 in the ring, and it has the one limb past the others
void test_a_product_by_the_last_element_of_the_ring_changes_the_sign(void)
{
    static embed_u32 s_sum[LIMBS_MOST + 1u];
    const RingRow row = {64u, 0u, KIND_DRAWN, KIND_DRAWN, 0u};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        row_made(&row);
        embed_u32 *const last = (side == 0u) ? s_left : s_right;
        const embed_u32 *const other = (side == 0u) ? s_right : s_left;
        memor.set(&(MemoriaCfg){.dst = last, .val = 0, .bytes = 64u * sizeof(last[0])});
        last[64] = 1u;
        TEST_ASSERT_EQUAL_INT(1, fermat_multiply(s_product, s_left, s_right, 64u));
        // a number and its product by -1 are 0 together
        fermat_add(s_sum, s_product, other, 64u);
        for (unsigned int at = 0u; at <= 64u; at += 1u)
        {
            TEST_ASSERT_EQUAL_HEX32(0u, s_sum[at]);
        }
    }
    // both are the last element
    memor.cpy(&(MemoriaCfg){.dst = s_left, .src = s_right, .bytes = 65u * sizeof(s_left[0])});
    TEST_ASSERT_EQUAL_INT(1, fermat_multiply(s_product, s_left, s_right, 64u));
    TEST_ASSERT_EQUAL_HEX32(1u, s_product[0]);
    for (unsigned int at = 1u; at <= 64u; at += 1u)
    {
        TEST_ASSERT_EQUAL_HEX32(0u, s_product[at]);
    }
}

void test_the_ring_of_the_pieces_has_room_for_each_coefficient(void)
{
    for (unsigned int depth = 2u; depth <= 13u; depth += 1u)
    {
        for (embed_word piece = LIMB_BITS; piece <= (64u * LIMB_BITS); piece *= 2u)
        {
            const embed_word bits = fermat_inner_bits(piece, depth);
            TEST_ASSERT_TRUE(bits >= ((2u * piece) + depth + 2u));
            TEST_ASSERT_EQUAL_UINT64(0ULL, bits % LIMB_BITS);
            TEST_ASSERT_EQUAL_UINT64(0ULL, bits % ((embed_word)1u << depth));
        }
    }
    // a split whose inner ring is no smaller than the ring is never the cheapest
    TEST_ASSERT_TRUE(fermat_cost_at(64u, 13u) == ~0ULL);
}

#if defined(__linux__)
// a product where the pool can refuse a cell: a refusal, or the right answer
static int product_made(void)
{
    row_made(&s_rows[1]);
    return (fermat_transform(s_product, s_left, s_right, s_rows[1].limbs, s_rows[1].depth) != 0) &&
           (cli_unity_words_crc(s_product, s_rows[1].limbs + 1u) != s_rows[1].product);
}

// the product of the width by each way, where the pool can refuse a cell
static int width_multiplied(void)
{
    OriorExactInteger one = {0};
    OriorExactInteger other = {0};
    OriorExactInteger product = {0};
    OriorExactInteger wanted = {0};
    const unsigned int half = (unsigned int)EXACT_LIMBS / 2u;
    s_state = 0xC2B2AE3D27D4EB4FULL;
    number_made(one.limb, half - 1u, KIND_DRAWN);
    number_made(other.limb, half, KIND_DRAWN);
    one.sign = 1;
    other.sign = -1;
    const OriorExactStatus transform = orior_exact_multiply_transform(&one, &other, &product);
    const OriorExactStatus plain = orior_exact_multiply(&one, &other, &wanted);
    return (transform == ORIOR_EXACT_OK) && (plain == ORIOR_EXACT_OK) && !orior_exact_equal(&product, &wanted);
}
#endif

void test_each_cell_of_a_product_that_the_pool_refuses(void)
{
#if defined(__linux__)
    cli_unity_takes_swept(g_exact_owner, product_made);
    cli_unity_takes_swept(g_exact_owner, width_multiplied);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_sum_below_zero_wraps_to_the_end_of_the_ring(void)
{
    // in the ring 2^128 + 1, the number 2^128 is -1, and each sum of two of them is the end of the ring less a few
    embed_u32 left[5] = {0u, 0u, 0u, 0u, 1u};
    embed_u32 right[5] = {0u, 0u, 0u, 0u, 0u};
    embed_u32 sum[5];
    // -1 and 0 are -1
    fermat_add(sum, left, right, 4u);
    TEST_ASSERT_EQUAL_HEX32_ARRAY(left, sum, 5u);
    // -1 and 1 are 0
    right[0] = 1u;
    fermat_add(sum, left, right, 4u);
    TEST_ASSERT_EACH_EQUAL_HEX32(0u, sum, 5u);
    // -1 and -1 are -2, which is 2^128 - 1
    fermat_add(sum, left, left, 4u);
    TEST_ASSERT_EACH_EQUAL_HEX32(0xFFFFFFFFu, sum, 4u);
    TEST_ASSERT_EQUAL_HEX32(0u, sum[4]);
}

void test_a_product_with_a_number_of_no_limbs_is_zero(void)
{
    static const embed_u32 s_number[3] = {1u, 2u, 3u};
    embed_u32 product[4] = {9u, 9u, 9u, 9u};
    limbs_long_product(product, s_number, 3u, s_number, 0u);
    TEST_ASSERT_EACH_EQUAL_HEX32(0u, product, 3u);
    TEST_ASSERT_EQUAL_HEX32(9u, product[3]);
    product[0] = 9u;
    limbs_long_product(product, s_number, 0u, s_number, 1u);
    TEST_ASSERT_EQUAL_HEX32(0u, product[0]);
}
