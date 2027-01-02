// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_lane.h: one lane of a record program, run on the host for a test. Each step gives the value that record.h
// specifies for its operation. The values are integers of 128 bits, and a value past 126 bits fails the test.
//
// The suites of the calls that write a program (exact_record.h, edouble_record.h) run what they wrote through this
// lane. They compare its values with the same arithmetic in C.
#ifndef RECORD_LANE_H
#define RECORD_LANE_H

#include "base/exact_types/integers/exact_record/exact_record.h"
#include "unity.h"

// the max steps of a program that a lane runs, and the max bits of a value
#define RECORD_LANE_STEPS 8192u
#define RECORD_LANE_BITS 126u

typedef __int128 LaneValue;
typedef unsigned __int128 LaneSize;

// The values of the steps of the last program that ran
static LaneValue s_lane[RECORD_LANE_STEPS];

static inline LaneSize lane_size(LaneValue value)
{
    // Explicit cast reads the size of a value of 126 bits at max
    return (LaneSize)((value < 0) ? -value : value);
}

static inline unsigned int lane_bits(LaneValue value)
{
    const LaneSize size = lane_size(value);
    const unsigned long long high = (unsigned long long)(size >> 64u);
    const unsigned long long low = (unsigned long long)size;
    if (high != 0ULL)
    {
        return 128u - (unsigned int)__builtin_clzll(high);
    }
    return (low != 0ULL) ? (64u - (unsigned int)__builtin_clzll(low)) : 0u;
}

static inline LaneValue lane_bounded(LaneValue value)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT_MESSAGE(RECORD_LANE_BITS, lane_bits(value), "a value of the lane is too wide");
    return value;
}

// The product of two values. Its bits are at most the sum of theirs, and 127 bits fit beside the sign
static inline LaneValue lane_product(LaneValue left, LaneValue right)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT_MESSAGE(RECORD_LANE_BITS + 1u, lane_bits(left) + lane_bits(right),
                                           "a product of the lane is too wide");
    return left * right;
}

// `left` over `right` toward zero, with its remainder in `rest`, a bit at a time. A program with no C library has no
// division of 128 bits
static inline LaneValue lane_quotient(LaneValue left, LaneValue right, LaneValue *rest)
{
    TEST_ASSERT_TRUE_MESSAGE(right != 0, "a lane divides by zero");
    const LaneSize top = lane_size(left);
    const LaneSize bottom = lane_size(right);
    LaneSize quotient = 0u;
    LaneSize remainder = 0u;
    for (unsigned int bit = RECORD_LANE_BITS; bit > 0u; bit -= 1u)
    {
        remainder = (remainder << 1u) | ((top >> (bit - 1u)) & 1u);
        quotient <<= 1u;
        if (remainder >= bottom)
        {
            remainder -= bottom;
            quotient |= 1u;
        }
    }
    // Explicit casts give the two their signs, and both have 126 bits at max
    *rest = (left < 0) ? -(LaneValue)remainder : (LaneValue)remainder;
    return ((left < 0) != (right < 0)) ? -(LaneValue)quotient : (LaneValue)quotient;
}

// the floor and the ceiling of `left` over `right`
static inline LaneValue lane_floor(LaneValue left, LaneValue right)
{
    LaneValue rest = 0;
    const LaneValue quotient = lane_quotient(left, right, &rest);
    return ((rest != 0) && ((left < 0) != (right < 0))) ? (quotient - 1) : quotient;
}

static inline LaneValue lane_ceiling(LaneValue left, LaneValue right)
{
    return -lane_floor(-left, right);
}

static inline LaneValue lane_two_to(unsigned int bits)
{
    TEST_ASSERT_LESS_THAN_UINT_MESSAGE(RECORD_LANE_BITS, bits, "a power of the lane is too wide");
    return (LaneValue)1 << bits;
}

// the residue of `value` below 2^bits
static inline LaneValue lane_residue(LaneValue value, unsigned int bits)
{
    return (bits >= RECORD_LANE_BITS) ? value : (value & (lane_two_to(bits) - 1));
}

// the row of the table `table` that `index` selects
static inline LaneValue lane_row(const EngineRecordTable *table, LaneValue index)
{
    const unsigned int limbs = (table->out_bits + 31u) / 32u;
    const unsigned int row = (unsigned int)lane_residue(index, table->index_bits);
    LaneValue value = 0;
    for (unsigned int limb = limbs; limb > 0u; limb -= 1u)
    {
        TEST_ASSERT_LESS_OR_EQUAL_UINT_MESSAGE(RECORD_LANE_BITS - 32u, lane_bits(value), "a row is too wide");
        value = (value << 32u) | (LaneValue)table->values[(row * limbs) + limb - 1u];
    }
    return value;
}

// the value of the step `step` of `program`, for the lane `lane` whose fields hold `fields`
static inline LaneValue lane_step(const ExactRecordProgram *program, const EngineRecordStep *step,
                                  const long long *fields, unsigned long long lane)
{
    const LaneValue left = s_lane[step->left % RECORD_LANE_STEPS];
    const LaneValue right = s_lane[step->right % RECORD_LANE_STEPS];
    LaneValue rest = 0;
    switch (step->operation)
    {
    case ENGINE_RECORD_FIELD:
        return lane_residue(fields[step->left], program->field_bits[step->left]);
    case ENGINE_RECORD_FIELD_SIGNED:
        return fields[step->left];
    case ENGINE_RECORD_CONSTANT:
        return (LaneValue)(((unsigned long long)step->right << 32u) | step->left);
    case ENGINE_RECORD_PRODUCT:
        return lane_product(left, right);
    case ENGINE_RECORD_SUM:
        return lane_bounded(left + right);
    case ENGINE_RECORD_DIFFERENCE:
        return lane_bounded(left - right);
    case ENGINE_RECORD_ABSOLUTE:
        return (left < 0) ? -left : left;
    case ENGINE_RECORD_COMPARE:
        return (LaneValue)((left > right) - (left < right));
    case ENGINE_RECORD_TABLE:
        return lane_row(&program->tables[step->right], left);
    case ENGINE_RECORD_QUOTIENT:
        return lane_quotient(left, right, &rest);
    case ENGINE_RECORD_REMAINDER:
        (void)lane_quotient(left, right, &rest);
        return rest;
    case ENGINE_RECORD_EXACT_QUOTIENT: {
        const LaneValue quotient = lane_quotient(left, right, &rest);
        TEST_ASSERT_TRUE_MESSAGE(rest == 0, "an exact quotient of the lane has a remainder");
        return quotient;
    }
    case ENGINE_RECORD_XOR:
        return left ^ right;
    case ENGINE_RECORD_AND:
        return left & right;
    case ENGINE_RECORD_WRAP: {
        TEST_ASSERT_GREATER_OR_EQUAL_UINT_MESSAGE(ENGINE_RECORD_WRAP_BITS_LEAST, step->right, "a wrap is too narrow");
        const LaneValue residue = lane_residue(left, step->right);
        return ((step->right < RECORD_LANE_BITS) && (residue >= lane_two_to(step->right - 1u)))
                   ? (residue - lane_two_to(step->right))
                   : residue;
    }
    case ENGINE_RECORD_LANE:
        return (LaneValue)lane;
    default:
        TEST_FAIL_MESSAGE("a step has an operation that no call writes");
        return 0;
    }
}

// Every step of `program` run for the lane `lane`, whose fields hold `fields`. The value of a step goes into s_lane at
// its number. A step that the program knows must have the value that the program gives for it
static inline void lane_run(const ExactRecordProgram *program, const long long *fields, unsigned long long lane)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, program->failed, "the program failed");
    TEST_ASSERT_LESS_OR_EQUAL_UINT_MESSAGE(RECORD_LANE_STEPS, program->count, "the program has too many steps");
    for (unsigned int at = 0u; at < program->count; at += 1u)
    {
        s_lane[at] = lane_step(program, &program->steps[at], fields, lane);
        long long known = 0LL;
        if (exact_record_known(program, at, &known))
        {
            TEST_ASSERT_TRUE_MESSAGE(s_lane[at] == (LaneValue)known, "a known value is not the value of its step");
        }
    }
}

#endif
