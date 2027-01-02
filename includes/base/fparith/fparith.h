// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith.h: signed fixed point in any form of 2 to 64 bits, by the rules of IEEE Std 1076, fixed_generic_pkg. A form
// is a count of whole bits, the sign among them, and a count of bits below the point. Thus FPARITH_16_16 and
// FPARITH_2_30 are two forms of 32 bits. A number is a whole number of 64 bits that counts the parts of its form
// (fparith.c).
//
// Each operation makes the exact result first, and then resizes it to the form that the caller asks for. A resize
// rounds to the nearest, and a tie goes to the even one of the two. A result past the form is its greatest or its least
// number. These are `fixed_round` and `fixed_saturate`, the defaults of the standard. The standard has two other
// styles, `fixed_truncate` and `fixed_wrap`, and the style of a call can ask for each of them.
//
// theory/fparith has each step of fparith.c as a definition in Lean, and the proof that it gives the result of the
// standard
#ifndef FPARITH_H
#define FPARITH_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

// A form: its whole bits with the sign, at least 1, and its bits below the point. The two make 2 to 64 bits
typedef struct
{
    unsigned int whole;
    unsigned int part;
} FparithForm;

#define FPARITH_16_16 ((FparithForm){16u, 16u})
#define FPARITH_2_30 ((FparithForm){2u, 30u})
#define FPARITH_2_14 ((FparithForm){2u, 14u})
#define FPARITH_26_6 ((FparithForm){26u, 6u})
#define FPARITH_32_32 ((FparithForm){32u, 32u})

// The style of a resize. FPARITH_IEEE has the defaults of the standard. FPARITH_TRUNCATES cuts the bits below the form,
// which rounds down. FPARITH_WRAPS keeps the low bits of a result past the form. FPARITH_TOWARD_ZERO cuts the bits of
// the magnitude, as a division of C does. It has the rule of `roundTowardZero` of IEEE Std 754.
//
// FPARITH_UP goes to the number above, `roundTowardPositive`. FPARITH_HALF_UP goes to the nearest number, and a tie
// goes to the one above. Thus a grid of pixels rounds the same way at each pixel. A call takes one round at most, and
// FPARITH_WRAPS goes with each
#define FPARITH_IEEE 0u
#define FPARITH_NEAREST FPARITH_IEEE
#define FPARITH_TRUNCATES 1u
#define FPARITH_DOWN FPARITH_TRUNCATES
#define FPARITH_WRAPS 2u
#define FPARITH_TOWARD_ZERO 4u
#define FPARITH_UP 8u
#define FPARITH_HALF_UP 16u
// the rounds that look at the sign alone
#define FPARITH_DIRECTED (FPARITH_TRUNCATES | FPARITH_TOWARD_ZERO | FPARITH_UP)

// 1 where the round of `style` takes the magnitude up. `below` is 1 for a number below 0, and `odd` is 1 for an odd
// magnitude. `some`, `half` and `past` are 1 where a bit went, where they were a half, and where they were more
EMBED_INLINE embed_u64 fparith_round_up(int below, int odd, int some, int half, int past, unsigned int style)
{
    const int away = ((style & FPARITH_TRUNCATES) != 0u) ? below : (((style & FPARITH_UP) != 0u) && !below);
    const int tie = ((style & FPARITH_HALF_UP) != 0u) ? !below : odd;
    return (((style & FPARITH_DIRECTED) != 0u) ? (away && some) : (past || (half && tie))) ? 1ULL : 0ULL;
}

// A number and its form
typedef struct
{
    embed_i64 number;
    FparithForm form;
} Fparith;

// 1 where the form has 1 whole bit at least, and 2 to 64 bits in all
int fparith_form_whole(FparithForm form);
// `value` in the form `to`: the `resize` of the standard
embed_i64 fparith_resized(Fparith value, FparithForm to, unsigned int style);
// the sum, the difference and the product of two numbers in the form `to`
embed_i64 fparith_sum(Fparith one, Fparith other, FparithForm to, unsigned int style);
embed_i64 fparith_difference(Fparith one, Fparith other, FparithForm to, unsigned int style);
embed_i64 fparith_product(Fparith one, Fparith other, FparithForm to, unsigned int style);
// `over` by `under` in the form `to`. The standard cuts the quotient 3 bits below its own form, rounds it to that form,
// and the resize to `to` comes after it. A division by 0 gives the greatest number of the quotient's own form
embed_i64 fparith_quotient(Fparith over, Fparith under, FparithForm to, unsigned int style);

// The product of two numbers of 32 bits at most, `shift` bits down and in the form `to`, by FPARITH_IEEE. `shift` is
// the bits below the point of both factors less those of `to`, from 0 to 62. It is fparith_product with no wide number
EMBED_INLINE embed_i64 fparith_narrow_product(embed_i64 one, embed_i64 other, unsigned int shift, FparithForm to)
{
    const embed_i64 product = one * other;
    const embed_i64 step = 1LL << shift;
    // the shift of a number below 0 rounds down, as the assert of fparith.c asks of the compiler
    const embed_i64 down = product >> shift;
    const embed_i64 left = product - (down * step);
    const embed_i64 apart = step - left;
    const int up = (left > apart) || ((left == apart) && ((down & 1LL) != 0LL));
    const embed_i64 rounded = down + (up ? 1LL : 0LL);
    // Explicit cast reads the greatest number of the form, below 2 to the power 63
    const embed_i64 most = (embed_i64)((1ULL << ((to.whole + to.part) - 1u)) - 1ULL);
    return (rounded > most) ? most : ((rounded < (-most - 1LL)) ? (-most - 1LL) : rounded);
}

#endif
