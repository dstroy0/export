// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_decimal.h: a decimal number of a text, read as its exact value. It has an order, and a test of whether one
// number is a multiple of another.
//
// The number stays in its text. ExactDecimal names the digits that count there and the power of ten of the last one. No
// call copies the digits, and none rounds. Thus 1, 1.0, 10e-1 and 0.1E+1 are one value.
//
// The bounds, each a refusal with an answer of its own:
//
//   - The digits of a number have no bound but the text.
//   - The exponent of a text has at most EXACT_DECIMAL_EXPONENT_DIGITS digits after the zeros at its start.
//   - The divisor of exact_decimal_multiple has at most EXACT_DECIMAL_DIVISOR_DIGITS digits that count. The zeros at
//     its two ends do not count.
#ifndef EXACT_DECIMAL_H
#define EXACT_DECIMAL_H
#include "base/exact_types/integers/exact_integer.h"

EMBED_BEGIN_DECLS

#define EXACT_DECIMAL_EXPONENT_DIGITS 18u

// The width of the exact integer holds ORIOR_EXACT_DIGITS digits, and the remainder takes nine more than the divisor
#define EXACT_DECIMAL_DIVISOR_DIGITS (ORIOR_EXACT_DIGITS - 9u)

typedef enum
{
    EXACT_DECIMAL_MADE = 0,
    EXACT_DECIMAL_NO_NUMBER, // the text is not one number of JSON (RFC 8259, section 6)
    EXACT_DECIMAL_EXPONENT,  // the exponent of the text has too many digits
    EXACT_DECIMAL_DIVISOR,   // the divisor has too many digits, or the call gets no work copy
    EXACT_DECIMAL_ZERO       // the divisor is 0
} ExactDecimalAnswer;

// A number: its sign, and its digits in at most two runs of the text, as a point can lie between them. The first digit
// and the last are not 0. The value is the integer of the digits times 10^exponent. For 0, the sign is 0 and there is
// no digit
typedef struct
{
    const char *first; // [BORROWS] the text
    embed_word first_count;
    const char *second; // [BORROWS] the text
    embed_word second_count;
    long long exponent;
    int sign;
} ExactDecimal;

// The number that the `length` bytes of `text` are, by the grammar of JSON. That grammar has no space, no plus sign at the
// start, and no zero before another digit. `number` borrows the text. On each answer but EXACT_DECIMAL_MADE the call
// leaves it as it was
ExactDecimalAnswer exact_decimal_read(const char *text, embed_word length, ExactDecimal *number);

// -1 where `left` is below `right`, 1 where it is above, and 0 where the two are one value
int exact_decimal_compare(const ExactDecimal *left, const ExactDecimal *right);

// 1 into `multiple` where `number` is an integer times `divisor`, and 0 where it is not. The two can have any sign, and
// 0 is a multiple of each divisor. A divisor of 0 gives EXACT_DECIMAL_ZERO
ExactDecimalAnswer exact_decimal_multiple(const ExactDecimal *number, const ExactDecimal *divisor, int *multiple);

EMBED_END_DECLS
#endif
