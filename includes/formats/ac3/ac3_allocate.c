// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ac3_allocate.c: the bits of each coefficient of AC-3, from the exponents alone (clause 6.2 of ETSI TS 102 366). A
// reader does the same steps with whole numbers, and thus the file does not hold the bits of each coefficient
#include "ac3_internal.h"

// The values of the parameters of the mask for their codes in ac3_internal.h (tables 6.6 to 6.11). First come the slow
// decay, the fast decay, and the slow gain. The knee, the floor and the fast gain follow
#define AC3_SLOW_DECAY_VALUE 0x13
#define AC3_FAST_DECAY_VALUE 0x53
#define AC3_SLOW_GAIN_VALUE 0x4d8
#define AC3_KNEE_VALUE 0x900
#define AC3_FLOOR_VALUE 0x1f0
#define AC3_FAST_GAIN_VALUE 0x280
// the bits of a mask that count, over its floor
#define AC3_MASK_BITS 0x1fe0
// the bands with a correction for low tones
#define AC3_LOW_BANDS 22u

EMBED_INLINE int ac3_most(int one, int other)
{
    return (one > other) ? one : other;
}

// the level of a coefficient with the exponent `exponent`
EMBED_INLINE int ac3_level(unsigned int exponent)
{
    // an exponent is at most 24, and the level thus 0 to 3072
    return 3072 - (int)(exponent << 7u);
}

// The correction for low tones after the band `band`, whose level is `own` and whose next one has the level `next`
static int ac3_low(int low, int own, int next, unsigned int band)
{
    const int lower = ac3_most(0, low - ((band < 20u) ? 64 : 128));
    if (band >= 20u)
    {
        return lower;
    }
    if ((own + 256) == next)
    {
        return (band < 7u) ? 384 : 320;
    }
    return (own > next) ? lower : low;
}

void ac3_mask_made(const unsigned char *exponents, unsigned int end, unsigned int rate, short *mask)
{
    int levels[AC3_BANDS] = {0};
    unsigned int count = 0u;
    for (; (count < AC3_BANDS) && (ac3_bands[count] < end); count += 1u)
    {
        const unsigned int last = (ac3_bands[count + 1u] < end) ? ac3_bands[count + 1u] : end;
        int sum = ac3_level(exponents[ac3_bands[count]]);
        for (unsigned int at = ac3_bands[count] + 1u; at < last; at += 1u)
        {
            const int level = ac3_level(exponents[at]);
            const int apart = (sum > level) ? (sum - level) : (level - sum);
            sum = ac3_most(sum, level) + ac3_added[((apart >> 1) < 255) ? (apart >> 1) : 255];
        }
        levels[count] = sum;
    }
    // The two decays start at the first band after a fall. A channel has more bands than AC3_LOW_BANDS
    int excited[AC3_BANDS] = {0};
    int low = 0;
    int fast = 0;
    int slow = 0;
    int falls = 0;
    for (unsigned int band = 0u; band < count; band += 1u)
    {
        const int own = levels[band];
        if (band < AC3_LOW_BANDS)
        {
            low = ac3_low(low, own, levels[band + 1u], band);
        }
        else
        {
            low = 0;
        }
        const int fast_own = own - AC3_FAST_GAIN_VALUE;
        const int slow_own = own - AC3_SLOW_GAIN_VALUE;
        fast = falls ? ac3_most(fast - AC3_FAST_DECAY_VALUE, fast_own) : fast_own;
        slow = falls ? ac3_most(slow - AC3_SLOW_DECAY_VALUE, slow_own) : slow_own;
        excited[band] = falls ? ac3_most(fast - low, slow) : (fast - low);
        // the first two bands start no decay, and the band 6 starts one in each case
        falls = falls || ((band >= 2u) && ((band >= 6u) || (own <= levels[band + 1u])));
    }
    for (unsigned int band = 0u; band < count; band += 1u)
    {
        const int under = AC3_KNEE_VALUE - levels[band];
        const int value = excited[band] + ((under > 0) ? (under >> 2) : 0);
        // a level is at most 3072 and some, and a mask is not above it by much
        mask[band] = (short)ac3_most(value, ac3_hearing[rate][band]);
    }
}

void ac3_allocated(const unsigned char *exponents, unsigned int end, const short *mask, unsigned int offset,
                   unsigned char *pointers)
{
    // the offset 0 gives no coefficient any bits
    if (offset == 0u)
    {
        for (unsigned int at = 0u; at < end; at += 1u)
        {
            pointers[at] = 0u;
        }
        return;
    }
    // the offset is below 1024, and the coarse part 15 is the middle
    const int down = ((int)offset - (15 * 16)) * 4;
    for (unsigned int band = 0u; (band < AC3_BANDS) && (ac3_bands[band] < end); band += 1u)
    {
        const unsigned int last = (ac3_bands[band + 1u] < end) ? ac3_bands[band + 1u] : end;
        const int over = ac3_most(0, (int)mask[band] - down - AC3_FLOOR_VALUE);
        // the value is not below 0, and the cast keeps it
        const int own = (int)((unsigned int)over & AC3_MASK_BITS) + AC3_FLOOR_VALUE;
        for (unsigned int at = ac3_bands[band]; at < last; at += 1u)
        {
            const int apart = ac3_most(0, ac3_level(exponents[at]) - own) >> 5;
            pointers[at] = ac3_pointers[(apart < 63) ? apart : 63];
        }
    }
}
