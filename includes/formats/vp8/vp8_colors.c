// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_colors.c: the three planes of a frame of VP8 made the colors of a raster. A value of chroma stands for four
// pixels of luma, and it is at the middle of them. Thus a pixel takes nine parts of the nearest value, and three of
// each of the two beside that. It takes one part of the value across the corner. At an edge of the frame the nearest
// value stands for those that are not there.
//
// The colors are those of BT.601 with luma from 16 to 235. The rounding is that of the library of WebP, so that a file
// gives the same pixels in both
#include "vp8_internal.h"

// the fraction of a color before its last shift, and the largest value of a color with that fraction
#define VP8_COLOR_BITS 6
#define VP8_COLOR_MOST ((256 << VP8_COLOR_BITS) - 1)

// `value` times `part`, less its low 8 bits
EMBED_INLINE int vp8_parted(int value, int part)
{
    return (value * part) >> 8;
}

// the byte of a color with VP8_COLOR_BITS of fraction, from 0 to 255
EMBED_INLINE unsigned int vp8_color_byte(int value)
{
    const int held = (value < 0) ? 0 : ((value > VP8_COLOR_MOST) ? VP8_COLOR_MOST : value);
    // the value is 0 to 255 after the shift
    return (unsigned int)held >> VP8_COLOR_BITS;
}

// the color of a pixel of the luma `luma` and the chroma `blue` and `red`
EMBED_INLINE Color vp8_color_of(int luma, int blue, int red)
{
    const int gray = vp8_parted(luma, 19077);
    const unsigned int reds = vp8_color_byte(gray + vp8_parted(red, 26149) - 14234);
    const unsigned int greens = vp8_color_byte(gray - vp8_parted(blue, 6419) - vp8_parted(red, 13320) + 8708);
    const unsigned int blues = vp8_color_byte(gray + vp8_parted(blue, 33050) - 17685);
    return RGBA(reds, greens, blues, 255u);
}

// the value of a chroma at `near`, with `beside` in the same row and the two of the row `far` at the same columns
EMBED_INLINE int vp8_chroma_between(const unsigned char *row, const unsigned char *far, unsigned int near,
                                    unsigned int beside)
{
    // sums of 16 bytes at most
    const int here = (3 * (int)row[near]) + (int)far[near];
    const int there = (3 * (int)row[beside]) + (int)far[beside];
    return ((3 * here) + there + 8) >> 4;
}

void vp8_colored(const Vp8Plane *planes, const Raster *raster)
{
    const unsigned int last_column = (raster->width - 1u) / 2u;
    const unsigned int last_row = (raster->height - 1u) / 2u;
    for (unsigned int y = 0u; y < raster->height; y += 1u)
    {
        const unsigned int near = y / 2u;
        // an odd row is nearer to the row of chroma after its own, and an even one to the row before
        const unsigned int after = (near < last_row) ? (near + 1u) : near;
        const unsigned int before = (near > 0u) ? (near - 1u) : near;
        const unsigned int far = ((y & 1u) != 0u) ? after : before;
        const unsigned char *const luma = planes[0].pixels + ((unsigned long long)y * planes[0].stride);
        const unsigned char *const blue = planes[1].pixels + ((unsigned long long)near * planes[1].stride);
        const unsigned char *const blue_far = planes[1].pixels + ((unsigned long long)far * planes[1].stride);
        const unsigned char *const red = planes[2].pixels + ((unsigned long long)near * planes[2].stride);
        const unsigned char *const red_far = planes[2].pixels + ((unsigned long long)far * planes[2].stride);
        Color *const out = raster->pixels + ((unsigned long long)y * raster->width);
        for (unsigned int x = 0u; x < raster->width; x += 1u)
        {
            const unsigned int column = x / 2u;
            const unsigned int right = (column < last_column) ? (column + 1u) : column;
            const unsigned int left = (column > 0u) ? (column - 1u) : column;
            const unsigned int beside = ((x & 1u) != 0u) ? right : left;
            out[x] = vp8_color_of(luma[x], vp8_chroma_between(blue, blue_far, column, beside),
                                  vp8_chroma_between(red, red_far, column, beside));
        }
    }
}
