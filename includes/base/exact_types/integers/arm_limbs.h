// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// arm_limbs.h: the order of limbs one at a time, which each vector arm shares
#ifndef ARM_LIMBS_H
#define ARM_LIMBS_H

#include "embed_types.h"

/**
 * @brief Orders the limbs of two magnitudes from one place down to another.
 *
 * @param[in] left  First magnitude [BORROWS].
 * @param[in] right Second magnitude [BORROWS].
 * @param[in] above The place above the first limb that the walk reads.
 * @param[in] least The last limb that the walk reads.
 * @return          -1 where left is smaller, 1 where it is larger, 0 where the limbs are equal.
 */
static inline int arm_limbs_order(const embed_u32 *left, const embed_u32 *right, embed_word above, embed_word least)
{
    embed_word at = above;
    while (at > least)
    {
        at--;
        if (left[at] != right[at])
        {
            return (left[at] < right[at]) ? -1 : 1;
        }
    }
    return 0;
}

#endif
