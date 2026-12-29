// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_predict.h: the predictions of a pixel of a lossless WebP image from the pixels before it, as section 3.5.1 of
// RFC 9649 gives them. The writer takes them from the pixels, and the reader adds them back
#ifndef WEBP_PREDICT_H
#define WEBP_PREDICT_H
#include "webp_internal.h"

// the mode that picks the pixel to the left or the pixel above
#define WEBP_MODE_SELECT 11u

// the mean of each channel of two pixels, rounded down
EMBED_INLINE Color webp_mean(Color one, Color other)
{
    return (((one ^ other) & 0xfefefefeu) >> 1u) + (one & other);
}

// the distance of two bytes
EMBED_INLINE int webp_byte_apart(int one, int other)
{
    return (one > other) ? (one - other) : (other - one);
}

// `value` between 0 and 255
EMBED_INLINE unsigned int webp_byte_held(int value)
{
    // the value is 0 to 255 after the two tests
    return (unsigned int)((value < 0) ? 0 : ((value > 255) ? 255 : value));
}

// the pixel to the left or the pixel above, the one nearer to the sum of the two less the corner
EMBED_INLINE Color webp_select(Color left, Color above, Color corner)
{
    int to_left = 0;
    int to_above = 0;
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        // each channel is a byte
        const int at_left = (int)((left >> shift) & 0xffu);
        const int at_above = (int)((above >> shift) & 0xffu);
        const int at_corner = (int)((corner >> shift) & 0xffu);
        to_left += webp_byte_apart(at_above, at_corner);
        to_above += webp_byte_apart(at_left, at_corner);
    }
    return (to_left < to_above) ? left : above;
}

// each channel of `left` and `above` summed less `corner`, from 0 to 255
EMBED_INLINE Color webp_full(Color left, Color above, Color corner)
{
    Color sum = 0u;
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        // each channel is a byte
        const int value =
            (int)((left >> shift) & 0xffu) + (int)((above >> shift) & 0xffu) - (int)((corner >> shift) & 0xffu);
        sum |= webp_byte_held(value) << shift;
    }
    return sum;
}

// each channel of `middle` with half of its distance from `corner` more, from 0 to 255
EMBED_INLINE Color webp_half(Color middle, Color corner)
{
    Color sum = 0u;
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        // each channel is a byte, and the half goes toward 0
        const int value = (int)((middle >> shift) & 0xffu);
        sum |= webp_byte_held(value + ((value - (int)((corner >> shift) & 0xffu)) / 2)) << shift;
    }
    return sum;
}

// The prediction of the mode `mode` for the pixel at `pixel`, in an image of `width` pixels across. A caller with a
// constant mode keeps the work of that mode alone
EMBED_INLINE Color webp_predicted(unsigned int mode, const Color *pixel, unsigned int width)
{
    const Color left = pixel[-1];
    const Color above = *(pixel - width);
    const Color corner = *(pixel - width - 1);
    // for the last pixel of a row this is the first pixel of the row, as the format has it
    const Color beyond = *(pixel - width + 1);
    switch (mode)
    {
    case 1u:
        return left;
    case 2u:
        return above;
    case 3u:
        return beyond;
    case 4u:
        return corner;
    case 5u:
        return webp_mean(webp_mean(left, beyond), above);
    case 6u:
        return webp_mean(left, corner);
    case 7u:
        return webp_mean(left, above);
    case 8u:
        return webp_mean(corner, above);
    case 9u:
        return webp_mean(above, beyond);
    case 10u:
        return webp_mean(webp_mean(left, corner), webp_mean(above, beyond));
    case WEBP_MODE_SELECT:
        return webp_select(left, above, corner);
    case 12u:
        return webp_full(left, above, corner);
    case 13u:
        return webp_half(webp_mean(left, above), corner);
    default:
        return WEBP_BLACK;
    }
}

#endif
