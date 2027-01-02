// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_bounds.h: a value with no exact fraction, between two integers at one power of two.
//
// A root or a logarithm of a fraction has no last digit in most cases. This type gives a lower and an upper integer in
// its place. The value x has lower <= x * 2^bits <= upper. The two are equal where x * 2^bits is an integer.
//
// Nothing here rounds. A caller that must decide between two values asks for their order. The answer
// EXACT_BOUNDS_UNSETTLED says that the bounds meet, and it is not equality. The caller then asks for both values again
// at more bits. Two equal values with no last digit never settle. Thus each caller has a limit on its bits, and says
// what it does there.
//
// The width of the exact integer limits the bits (ORIOR_EXACT_BITS). A call past it gives EXACT_BOUNDS_WIDE, and cuts
// nothing. On each answer but EXACT_BOUNDS_MADE the call leaves its result as it was.
#ifndef EXACT_BOUNDS_H
#define EXACT_BOUNDS_H
#include "base/exact_types/integers/exact_integer.h"

EMBED_BEGIN_DECLS

typedef struct
{
    OriorExactInteger lower;
    OriorExactInteger upper;
    unsigned int bits;
} ExactBounds;

typedef enum
{
    EXACT_BOUNDS_MADE = 0,
    EXACT_BOUNDS_WIDE,   // a number of the call passes the width, or the call gets no work copy
    EXACT_BOUNDS_OUTSIDE // no value there: a whole of 0, a root below 0, or a logarithm at or below 0
} ExactBoundsAnswer;

// the order of two values. No answer is 0, and thus no caller reads an order that no call wrote as an answer
typedef enum
{
    EXACT_BOUNDS_BELOW = 1,
    EXACT_BOUNDS_EQUAL, // both values are exact, and they are one value
    EXACT_BOUNDS_ABOVE,
    EXACT_BOUNDS_UNSETTLED // the bounds meet, and more bits can settle them
} ExactBoundsOrder;

// The bounds of `part` / `whole`, a fraction of any sign. A whole below 0 is no refusal: -4 / -9 is 4 / 9, and 4 / -9
// is -4 / 9. A whole of 0 gives EXACT_BOUNDS_OUTSIDE
ExactBoundsAnswer exact_bounds_fraction(const OriorExactInteger *part, const OriorExactInteger *whole,
                                        unsigned int bits, ExactBounds *bounds);

// The bounds of the square root of `part` / `whole`. The lower squared is at or below the floor of the fraction times
// 4^bits, and the square of the lower plus 1 is above it. The two bounds are equal only where the fraction times 4^bits
// is an integer and a square. The signs are those of exact_bounds_fraction, and so -4 / -9 has the root of 4 / 9. A
// whole of 0 or a fraction below 0 gives EXACT_BOUNDS_OUTSIDE
ExactBoundsAnswer exact_bounds_root(const OriorExactInteger *part, const OriorExactInteger *whole, unsigned int bits,
                                    ExactBounds *bounds);

// The bounds of the logarithm of `part` / `whole` to base 2. Take the fraction to the power 2^bits. The lower is the
// largest integer whose power of two is not above that. The upper is the next integer, and the two are equal only where
// the fraction is a power of two. The signs are those of exact_bounds_fraction. A whole of 0 or a fraction at or below
// 0 gives EXACT_BOUNDS_OUTSIDE.
//
// A logarithm to another base is a quotient of two of these. The work takes at least twice the bits plus 66 of the
// width, and EXACT_BOUNDS_WIDE says that it has no such room
ExactBoundsAnswer exact_bounds_log2(const OriorExactInteger *part, const OriorExactInteger *whole, unsigned int bits,
                                    ExactBounds *bounds);

// `bounds` at `bits` bits. At more bits both integers take the power of two, and they stay exact. At fewer bits the
// lower goes to the floor and the upper to the integer at or above it. Thus the value stays between them. A drop of
// ORIOR_EXACT_BITS or more gives EXACT_BOUNDS_WIDE. `made` can be `bounds`
ExactBoundsAnswer exact_bounds_at(const ExactBounds *bounds, unsigned int bits, ExactBounds *made);

// The bounds of `left` plus `right`, and of `left` minus `right`, at the bits of the side with more. `made` can be a
// side
ExactBoundsAnswer exact_bounds_sum(const ExactBounds *left, const ExactBounds *right, ExactBounds *made);
ExactBoundsAnswer exact_bounds_difference(const ExactBounds *left, const ExactBounds *right, ExactBounds *made);

// The bounds of `left` times `right`, each of any sign, at the bits of the two sides added. exact_bounds_at takes them
// to fewer bits. `made` can be a side
ExactBoundsAnswer exact_bounds_product(const ExactBounds *left, const ExactBounds *right, ExactBounds *made);

// The order of `left` to `right` into `order`. The two can have different bits. The side with fewer goes up to the bits
// of the other, and EXACT_BOUNDS_WIDE says that it passes the width there. Bounds that touch at one integer are not
// apart
ExactBoundsAnswer exact_bounds_order(const ExactBounds *left, const ExactBounds *right, ExactBoundsOrder *order);

EMBED_END_DECLS
#endif
