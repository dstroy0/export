// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_decimal.c: the read of a decimal number, the order of two, and the test of a multiple
#include "exact_decimal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define DECIMAL_DIGITS "0123456789"

// the digits that one step of the remainder takes, whose power of ten a word holds
#define DECIMAL_STEP 9u

// the count of digits at the start of the `length` bytes at `text`
static embed_word decimal_digits(const char *text, embed_word length)
{
    return (length != 0u)
               ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = DECIMAL_DIGITS)
               : 0u;
}

// The count of zeros at the start of the `length` bytes at `text`, and the count at their end. An empty run can lie at
// the end of the text, and the call reads no byte there
static embed_word decimal_zeros(const char *text, embed_word length)
{
    return (length != 0u) ? EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = length, .other = "0") : 0u;
}

static embed_word decimal_zeros_last(const char *text, embed_word length)
{
    return (length != 0u) ? EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text, .cap = length, .other = "0")
                          : 0u;
}

// The exponent of the `length` bytes at `text` after the e, a sign and digits, into `exponent`
static ExactDecimalAnswer decimal_exponent(const char *text, embed_word length, long long *exponent)
{
    const embed_word sign = ((length != 0u) && ((text[0] == '+') || (text[0] == '-'))) ? 1u : 0u;
    const embed_word count = decimal_digits(text + sign, length - sign);
    if ((count == 0u) || ((sign + count) != length))
    {
        return EXACT_DECIMAL_NO_NUMBER;
    }
    const embed_word zeros = decimal_zeros(text + sign, count);
    if ((count - zeros) > EXACT_DECIMAL_EXPONENT_DIGITS)
    {
        return EXACT_DECIMAL_EXPONENT;
    }
    long long value = 0LL;
    for (embed_word at = sign + zeros; at < length; at += 1u)
    {
        value = (value * 10LL) + (long long)(text[at] - '0');
    }
    *exponent = ((sign != 0u) && (text[0] == '-')) ? -value : value;
    return EXACT_DECIMAL_MADE;
}

ExactDecimalAnswer exact_decimal_read(const char *text, embed_word length, ExactDecimal *number)
{
    const embed_word minus = ((length != 0u) && (text[0] == '-')) ? 1u : 0u;
    ExactDecimal made = {.first = text + minus, .sign = (minus != 0u) ? -1 : 1};
    made.first_count = decimal_digits(made.first, length - minus);
    // one digit at least before the point, and a 0 there stands alone
    if ((made.first_count == 0u) || ((made.first_count > 1u) && (made.first[0] == '0')))
    {
        return EXACT_DECIMAL_NO_NUMBER;
    }
    embed_word at = minus + made.first_count;
    made.second = text + at;
    if ((at < length) && (text[at] == '.'))
    {
        made.second = text + at + 1u;
        made.second_count = decimal_digits(made.second, length - at - 1u);
        if (made.second_count == 0u)
        {
            return EXACT_DECIMAL_NO_NUMBER;
        }
        at += 1u + made.second_count;
    }
    if (at < length)
    {
        const ExactDecimalAnswer answer = ((text[at] == 'e') || (text[at] == 'E'))
                                              ? decimal_exponent(text + at + 1u, length - at - 1u, &made.exponent)
                                              : EXACT_DECIMAL_NO_NUMBER;
        if (answer != EXACT_DECIMAL_MADE)
        {
            return answer;
        }
    }
    // The zeros at the end go first, from behind the point and then from before it. Explicit casts take counts of bytes
    // of one text, far below 2^63, and the exponent of a text is below 10^18
    made.second_count -= decimal_zeros_last(made.second, made.second_count);
    made.exponent -= (long long)made.second_count;
    if (made.second_count == 0u)
    {
        const embed_word zeros = decimal_zeros_last(made.first, made.first_count);
        made.first_count -= zeros;
        made.exponent += (long long)zeros;
    }
    // then the zeros at the start. Only a 0 alone lies before the point
    if ((made.first_count != 0u) && (made.first[0] == '0'))
    {
        const embed_word zeros = decimal_zeros(made.second, made.second_count);
        made.first_count = 0u;
        made.second += zeros;
        made.second_count -= zeros;
    }
    if ((made.first_count + made.second_count) == 0u)
    {
        made.sign = 0;
        made.exponent = 0LL;
    }
    *number = made;
    return EXACT_DECIMAL_MADE;
}

// the run of digits of `number` from the digit `at`, up to the end of its run, and the count of them into `count`
static const char *decimal_run(const ExactDecimal *number, embed_word at, embed_word *count)
{
    if (at < number->first_count)
    {
        *count = number->first_count - at;
        return number->first + at;
    }
    *count = number->second_count - (at - number->first_count);
    return number->second + (at - number->first_count);
}

// the order of the digits of two numbers whose first digits have one place
static int decimal_digits_compare(const ExactDecimal *left, const ExactDecimal *right)
{
    const embed_word left_count = left->first_count + left->second_count;
    const embed_word right_count = right->first_count + right->second_count;
    const embed_word shared = (left_count < right_count) ? left_count : right_count;
    // each number has two runs at most, and thus three pairs of runs cover the digits that both have
    for (embed_word at = 0u; at < shared;)
    {
        embed_word one = 0u;
        embed_word other = 0u;
        const char *const ones = decimal_run(left, at, &one);
        const char *const others = decimal_run(right, at, &other);
        const embed_word count = (one < other) ? one : other;
        const embed_iword order = EMBED_CALL(memor.cmp, MemoriaCfg, .src = ones, .other = others, .bytes = count);
        if (order != 0)
        {
            return (order < 0) ? -1 : 1;
        }
        at += count;
    }
    // the last digit is not 0, and so the number with more digits is above the other
    return (left_count > right_count) - (left_count < right_count);
}

int exact_decimal_compare(const ExactDecimal *left, const ExactDecimal *right)
{
    if ((left->sign != right->sign) || (left->sign == 0))
    {
        return (left->sign > right->sign) - (left->sign < right->sign);
    }
    // The place of the first digit decides before the digits do. Explicit casts take counts far below 2^63
    const long long left_place = left->exponent + (long long)(left->first_count + left->second_count);
    const long long right_place = right->exponent + (long long)(right->first_count + right->second_count);
    const int order =
        (left_place != right_place) ? ((left_place < right_place) ? -1 : 1) : decimal_digits_compare(left, right);
    return left->sign * order;
}

// `value` with the digits of `number` after its own, DECIMAL_STEP at a time. Where `divisor` is not EMBED_NULL, each
// step keeps the remainder by it alone. 1, or 0 where a number passes the width
static int decimal_taken(const ExactDecimal *number, const OriorExactInteger *divisor, OriorExactInteger *value)
{
    orior_exact_zero(value);
    const embed_word digits = number->first_count + number->second_count;
    for (embed_word at = 0u; at < digits;)
    {
        embed_word run = 0u;
        const char *const text = decimal_run(number, at, &run);
        const embed_word count = (run < DECIMAL_STEP) ? run : DECIMAL_STEP;
        embed_i64 step = 0;
        for (embed_word digit = 0u; digit < count; digit += 1u)
        {
            step = (step * 10) + (embed_i64)(text[digit] - '0');
        }
        OriorExactInteger added;
        OriorExactInteger quotient;
        orior_exact_from_i64(step, &added);
        // Explicit cast takes a count of nine digits at most
        if ((orior_exact_scale_by_ten(value, (embed_u32)count) != ORIOR_EXACT_OK) ||
            (orior_exact_add(value, &added, value) != ORIOR_EXACT_OK) ||
            ((divisor != EMBED_NULL) && (orior_exact_divide(value, divisor, &quotient, value) != ORIOR_EXACT_OK)))
        {
            return 0;
        }
        at += count;
    }
    return 1;
}

// `value` with the factor `factor` taken out while it divides, `most` times at most. 1, or 0 where a division gets no
// work copy
static int decimal_factor_out(OriorExactInteger *value, embed_i64 factor, long long most)
{
    OriorExactInteger by;
    orior_exact_from_i64(factor, &by);
    for (long long taken = 0LL; taken < most; taken += 1LL)
    {
        OriorExactInteger quotient;
        OriorExactInteger rest;
        if (orior_exact_divide(value, &by, &quotient, &rest) != ORIOR_EXACT_OK)
        {
            return 0;
        }
        if (rest.sign != 0)
        {
            return 1;
        }
        *value = quotient;
    }
    return 1;
}

ExactDecimalAnswer exact_decimal_multiple(const ExactDecimal *number, const ExactDecimal *divisor, int *multiple)
{
    if (divisor->sign == 0)
    {
        return EXACT_DECIMAL_ZERO;
    }
    if ((divisor->first_count + divisor->second_count) > EXACT_DECIMAL_DIVISOR_DIGITS)
    {
        return EXACT_DECIMAL_DIVISOR;
    }
    // Let the number be m * 10^e and the divisor n * 10^f, with no 0 at the end of m. The number is a multiple where n
    // divides m * 10^(e - f). Where e is below f, that needs a 0 at the end of m, and only the number 0 is a multiple
    if ((number->sign == 0) || (number->exponent < divisor->exponent))
    {
        *multiple = (number->sign == 0) ? 1 : 0;
        return EXACT_DECIMAL_MADE;
    }
    // The power of ten takes out of n a 2 and a 5 for each of its places, while n has them. A 2 that stays in n means
    // that the power has none left, and the same holds for a 5. What stays of n thus shares no factor with what stays
    // of the power, and it divides the product only where it divides m
    const long long places = number->exponent - divisor->exponent;
    OriorExactInteger whole;
    OriorExactInteger rest;
    if (!decimal_taken(divisor, EMBED_NULL, &whole) || !decimal_factor_out(&whole, 2, places) ||
        !decimal_factor_out(&whole, 5, places) || !decimal_taken(number, &whole, &rest))
    {
        return EXACT_DECIMAL_DIVISOR;
    }
    *multiple = (rest.sign == 0) ? 1 : 0;
    return EXACT_DECIMAL_MADE;
}
