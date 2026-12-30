// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chroma_row.h: a row of chroma from two rows of a raster, for a format with one sample of chroma for four pixels. The
// writers of AV1 and VP8 share it
#ifndef CHROMA_ROW_H
#define CHROMA_ROW_H

#include "../graphics/raster/raster.h"
#include "embed_compiler_directives.h"

// The two rows `row` and `below` have `own` pixels each. The row of chroma covers `width` pixels, and the last pixel
// stands for those past `own`. `shares` has the parts of red, green and blue in the blue difference, then in the red one.
// Each is in 262144ths for the sum of four pixels
typedef struct
{
    const Color *row;
    const Color *below;
    unsigned int own;
    unsigned int width;
    const int *shares;
    unsigned char *blue;
    unsigned char *red;
} ChromaRowCfg;

EMBED_INLINE void chroma_row_put(const ChromaRowCfg *args)
{
    const int *const shares = args->shares;
    for (unsigned int x = 0u; x < args->width; x += 2u)
    {
        const unsigned int one = (x < args->own) ? x : (args->own - 1u);
        const unsigned int two = ((x + 1u) < args->own) ? (x + 1u) : (args->own - 1u);
        const Color pixels[4] = {args->row[one], args->row[two], args->below[one], args->below[two]};
        int sums[3] = {0, 0, 0};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            // each channel is a byte
            sums[0] += (int)RED_OF(pixels[at]);
            sums[1] += (int)GREEN_OF(pixels[at]);
            sums[2] += (int)BLUE_OF(pixels[at]);
        }
        const int middle = (128 << 18) + (1 << 17);
        const int blues = (shares[0] * sums[0]) + (shares[1] * sums[1]) + (shares[2] * sums[2]) + middle;
        const int reds = (shares[3] * sums[0]) + (shares[4] * sums[1]) + (shares[5] * sums[2]) + middle;
        // the shares of a standard keep each sample from 16 to 240
        args->blue[x / 2u] = (unsigned char)(blues >> 18);
        args->red[x / 2u] = (unsigned char)(reds >> 18);
    }
}

#endif
