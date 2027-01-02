// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fparith_types.h: the forms of fixed point with a type of their own, as one table. A row has the name of the form, its
// whole bits with the sign, and its bits below the point. Then come the bits of its word, and 1 for a form in common
// use. Each other form is the product of two of them. The name has the whole bits and then the bits below the point.
//
// The second table maps two forms to the form of their product, which adds their bits. Thus 16.16 by 2.30 is 18.46, and
// the product has each of its bits. Two forms of 16 bits give one of 32, and two of 32 bits give one of 64. The types,
// the functions and the tests all come from the two tables, and the compiler checks each row.
//
// Sums of products stay in the form of the product, and the one round comes at the end, with fparith_brought. Each form
// is a set of points of R. theory/fparith/Fparith/Any.lean proves the map from any form to any form, one time for all.
// It proves the rows of these tables too
#ifndef FPARITH_TYPES_H
#define FPARITH_TYPES_H
#include "fparith.h"

// the forms: name, whole bits, bits below the point, bits of the word, and 1 for a form in common use
#define FPARITH_FORMS(row_)                                                                                           \
    row_(1_15, 1, 15, 16, 1)                                                                                          \
    row_(2_14, 2, 14, 16, 1)                                                                                          \
    row_(8_8, 8, 8, 16, 1)                                                                                            \
    row_(1_31, 1, 31, 32, 1)                                                                                          \
    row_(2_30, 2, 30, 32, 1)                                                                                          \
    row_(3_29, 3, 29, 32, 0)                                                                                          \
    row_(4_28, 4, 28, 32, 0)                                                                                          \
    row_(8_24, 8, 24, 32, 1)                                                                                          \
    row_(9_23, 9, 23, 32, 0)                                                                                          \
    row_(10_22, 10, 22, 32, 0)                                                                                        \
    row_(16_16, 16, 16, 32, 1)                                                                                        \
    row_(26_6, 26, 6, 32, 1)                                                                                          \
    row_(2_62, 2, 62, 64, 1)                                                                                          \
    row_(3_61, 3, 61, 64, 0)                                                                                          \
    row_(4_60, 4, 60, 64, 0)                                                                                          \
    row_(9_55, 9, 55, 64, 0)                                                                                          \
    row_(10_54, 10, 54, 64, 0)                                                                                        \
    row_(16_48, 16, 48, 64, 0)                                                                                        \
    row_(17_47, 17, 47, 64, 0)                                                                                        \
    row_(18_46, 18, 46, 64, 0)                                                                                        \
    row_(24_40, 24, 40, 64, 0)                                                                                        \
    row_(27_37, 27, 37, 64, 0)                                                                                        \
    row_(28_36, 28, 36, 64, 0)                                                                                        \
    row_(32_32, 32, 32, 64, 1)                                                                                        \
    row_(34_30, 34, 30, 64, 0)                                                                                        \
    row_(40_24, 40, 24, 64, 1)                                                                                        \
    row_(42_22, 42, 22, 64, 0)                                                                                        \
    row_(48_16, 48, 16, 64, 1)                                                                                        \
    row_(52_12, 52, 12, 64, 0)

// the products: one factor, the other factor, and the form of the product
#define FPARITH_PRODUCTS(row_)                                                                                        \
    row_(1_15, 1_15, 2_30)                                                                                            \
    row_(1_15, 2_14, 3_29)                                                                                            \
    row_(1_15, 8_8, 9_23)                                                                                             \
    row_(2_14, 2_14, 4_28)                                                                                            \
    row_(2_14, 8_8, 10_22)                                                                                            \
    row_(8_8, 8_8, 16_16)                                                                                             \
    row_(1_31, 1_31, 2_62)                                                                                            \
    row_(1_31, 2_30, 3_61)                                                                                            \
    row_(1_31, 8_24, 9_55)                                                                                            \
    row_(1_31, 16_16, 17_47)                                                                                          \
    row_(1_31, 26_6, 27_37)                                                                                           \
    row_(2_30, 2_30, 4_60)                                                                                            \
    row_(2_30, 8_24, 10_54)                                                                                           \
    row_(8_24, 8_24, 16_48)                                                                                           \
    row_(8_24, 26_6, 34_30)                                                                                           \
    row_(16_16, 2_30, 18_46)                                                                                          \
    row_(16_16, 8_24, 24_40)                                                                                          \
    row_(16_16, 16_16, 32_32)                                                                                         \
    row_(16_16, 26_6, 42_22)                                                                                          \
    row_(26_6, 2_30, 28_36)                                                                                           \
    row_(26_6, 26_6, 52_12)

// The type of a form, and its bits. The product of the two names gives fparith_16_16_by_2_30
#define FPARITH_TYPE_ROW(name_, whole_, part_, bits_, usual_)                                                          \
    typedef embed_i##bits_ fparith_##name_;                                                                            \
    enum                                                                                                               \
    {                                                                                                                  \
        FPARITH_WHOLE_##name_ = (whole_),                                                                              \
        FPARITH_PART_##name_ = (part_)                                                                                 \
    };                                                                                                                 \
    EMBED_STATIC_ASSERT(((whole_) + (part_)) == (bits_), "a form has the bits of its word");

// The product of two forms with each of its bits. Each factor fits one half of the product
#define FPARITH_PRODUCT_ROW(one_, other_, product_)                                                                    \
    EMBED_STATIC_ASSERT((int)FPARITH_WHOLE_##product_ == ((int)FPARITH_WHOLE_##one_ + (int)FPARITH_WHOLE_##other_),    \
                        "a product adds the whole bits of its factors");                                               \
    EMBED_STATIC_ASSERT((int)FPARITH_PART_##product_ == ((int)FPARITH_PART_##one_ + (int)FPARITH_PART_##other_),       \
                        "a product adds the bits below the points of its factors");                                    \
    EMBED_INLINE fparith_##product_ fparith_##one_##_by_##other_(fparith_##one_ one, fparith_##other_ other)           \
    {                                                                                                                  \
        return (fparith_##product_)one * (fparith_##product_)other;                                                    \
    }

FPARITH_FORMS(FPARITH_TYPE_ROW)
FPARITH_PRODUCTS(FPARITH_PRODUCT_ROW)

// the form of a name of the table, as FPARITH_FORM(18_46)
#define FPARITH_FORM(name_) ((FparithForm){(unsigned int)FPARITH_WHOLE_##name_, (unsigned int)FPARITH_PART_##name_})

// `number`, which has `part` bits below its point, in the form `to` with one round. `to` has `part` bits below its point
// at most. It gives the number of fparith_resized, with no wide number. A form that the call knows folds away
EMBED_INLINE embed_i64 fparith_brought(embed_i64 number, unsigned int part, FparithForm to, unsigned int style)
{
    const unsigned int shift = part - to.part;
    const embed_u64 step = 1ULL << shift;
    // the shift of a number below 0 rounds down, as the assert of fparith.c asks of the compiler
    const embed_i64 down = number >> shift;
    // Explicit cast reads the low bits, which are what the round down left
    const embed_u64 left = (embed_u64)number & (step - 1ULL);
    const embed_u64 twice = left << 1u;
    const int some = left != 0ULL;
    const int directed = some && (((style & FPARITH_UP) != 0u) || (((style & FPARITH_TOWARD_ZERO) != 0u) && (number < 0)));
    const int tie = (twice == step) && (((style & FPARITH_HALF_UP) != 0u) || ((down & 1LL) != 0LL));
    const int up = ((style & FPARITH_DIRECTED) != 0u) ? directed : ((twice > step) || tie);
    const embed_i64 rounded = down + (up ? 1LL : 0LL);
    const unsigned int above = 64u - (to.whole + to.part);
    // Explicit casts take the low bits of the form, and the shift down brings their sign
    const embed_i64 wrapped = (embed_i64)((embed_u64)rounded << above) >> above;
    // Explicit cast reads the greatest number of the form, below 2 to the power 63
    const embed_i64 most = (embed_i64)((1ULL << ((to.whole + to.part) - 1u)) - 1ULL);
    const embed_i64 kept = (rounded > most) ? most : ((rounded < (-most - 1LL)) ? (-most - 1LL) : rounded);
    return ((style & FPARITH_WRAPS) != 0u) ? wrapped : kept;
}

#endif
