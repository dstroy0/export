// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_back.c: the inverse of each transform of a lossless WebP image, as section 3.5 of RFC 9649 gives them. Each goes
// over the pixels where they lie. A pixel of a prediction needs the pixels before it whole, and thus that work goes
// from the first pixel to the last. A palette of few colors has more than one pixel in one, and its work goes from the
// last pixel to the first
#include "webp_internal.h"
#include "webp_predict.h"

// the pixels from `x` to `end` of the row at `line` with the prediction of the mode `mode` added to each. A caller with
// a constant mode keeps the work of that mode alone
EMBED_INLINE void webp_run_joined(Color *line, unsigned int x, unsigned int end, unsigned int width, unsigned int mode)
{
    for (unsigned int at = x; at < end; at += 1u)
    {
        line[at] = webp_joined(line[at], webp_predicted(mode, &line[at], width));
    }
}

// the same for the mode of a tile, one loop for each mode
static void webp_tile_joined(Color *line, unsigned int x, unsigned int end, unsigned int width, unsigned int mode)
{
    switch (mode)
    {
    case 1u:
        webp_run_joined(line, x, end, width, 1u);
        break;
    case 2u:
        webp_run_joined(line, x, end, width, 2u);
        break;
    case 3u:
        webp_run_joined(line, x, end, width, 3u);
        break;
    case 4u:
        webp_run_joined(line, x, end, width, 4u);
        break;
    case 5u:
        webp_run_joined(line, x, end, width, 5u);
        break;
    case 6u:
        webp_run_joined(line, x, end, width, 6u);
        break;
    case 7u:
        webp_run_joined(line, x, end, width, 7u);
        break;
    case 8u:
        webp_run_joined(line, x, end, width, 8u);
        break;
    case 9u:
        webp_run_joined(line, x, end, width, 9u);
        break;
    case 10u:
        webp_run_joined(line, x, end, width, 10u);
        break;
    case WEBP_MODE_SELECT:
        webp_run_joined(line, x, end, width, WEBP_MODE_SELECT);
        break;
    case 12u:
        webp_run_joined(line, x, end, width, 12u);
        break;
    case 13u:
        webp_run_joined(line, x, end, width, 13u);
        break;
    default:
        webp_run_joined(line, x, end, width, 0u);
        break;
    }
}

// Each pixel as its difference and its prediction. The first row has the pixel to the left, and the first column the
// pixel above. The first pixel has an opaque black
static void webp_predictions_joined(const WebpBack *back, Color *pixels, unsigned int height)
{
    const unsigned int width = back->width;
    const unsigned int across = webp_parts(width, back->bits);
    const unsigned int tile = 1u << back->bits;
    pixels[0] = webp_joined(pixels[0], WEBP_BLACK);
    // the first row has no row above it, and an image of one row has no pixel past its last one
    for (unsigned int x = 1u; x < width; x += 1u)
    {
        pixels[x] = webp_joined(pixels[x], pixels[x - 1u]);
    }
    for (unsigned int y = 1u; y < height; y += 1u)
    {
        Color *const line = pixels + ((unsigned long long)y * width);
        const Color *const modes = back->data + ((unsigned long long)(y >> back->bits) * across);
        line[0] = webp_joined(line[0], *(line - width));
        for (unsigned int x = 1u; x < width;)
        {
            const unsigned int place = x >> back->bits;
            const unsigned int next = (place + 1u) * tile;
            const unsigned int end = (next < width) ? next : width;
            webp_tile_joined(line, x, end, width, GREEN_OF(modes[place]) & 15u);
            x = end;
        }
    }
}

// a byte as a number from -128 to 127
EMBED_INLINE int webp_byte_signed(unsigned int value)
{
    // the value is a byte
    return ((int)value ^ 0x80) - 0x80;
}

// what the channel `channel` adds to another under the element `part` of a color transform
EMBED_INLINE unsigned int webp_part_of(unsigned int part, unsigned int channel)
{
    // the sum takes the low 8 bits alone
    return (unsigned int)((webp_byte_signed(part) * webp_byte_signed(channel)) >> 5);
}

// red and blue of each pixel with the parts of green and of red that the write took from them
static void webp_colors_joined(const WebpBack *back, Color *pixels, unsigned int height)
{
    const unsigned int width = back->width;
    const unsigned int across = webp_parts(width, back->bits);
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        Color *const line = pixels + ((unsigned long long)y * width);
        const Color *const parts = back->data + ((unsigned long long)(y >> back->bits) * across);
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const Color part = parts[x >> back->bits];
            const Color pixel = line[x];
            const unsigned int green = GREEN_OF(pixel);
            const unsigned int red = (RED_OF(pixel) + webp_part_of(BLUE_OF(part), green)) & 0xffu;
            const unsigned int blue =
                (BLUE_OF(pixel) + webp_part_of(GREEN_OF(part), green) + webp_part_of(RED_OF(part), red)) & 0xffu;
            line[x] = (pixel & 0xff00ff00u) | (red << 16u) | blue;
        }
    }
}

// red and blue of each pixel with green added
static void webp_green_joined(Color *pixels, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const Color pixel = pixels[at];
        const Color both = (pixel & 0x00ff00ffu) + (GREEN_OF(pixel) * 0x00010001u);
        pixels[at] = (pixel & 0xff00ff00u) | (both & 0x00ff00ffu);
    }
}

// Each pixel as the color of its place in the palette. A row of the places has fewer pixels than a row of the image
// where more than one goes into one
static void webp_palette_joined(const WebpBack *back, Color *pixels, unsigned int height)
{
    const unsigned int width = back->width;
    const unsigned int across = webp_parts(width, back->bits);
    const unsigned int each = 8u >> back->bits;
    const unsigned int inside = (1u << back->bits) - 1u;
    const unsigned int mask = (1u << each) - 1u;
    for (unsigned int row = height; row > 0u; row -= 1u)
    {
        const Color *const from = pixels + ((unsigned long long)(row - 1u) * across);
        Color *const to = pixels + ((unsigned long long)(row - 1u) * width);
        for (unsigned int place = across; place > 0u; place -= 1u)
        {
            const unsigned int packed = GREEN_OF(from[place - 1u]);
            const unsigned int first = (place - 1u) << back->bits;
            const unsigned int end = ((width - first) <= inside) ? width : (first + inside + 1u);
            for (unsigned int x = end; x > first; x -= 1u)
            {
                to[x - 1u] = back->data[(packed >> (((x - 1u) & inside) * each)) & mask];
            }
        }
    }
}

void webp_back_put(const WebpBack *back, Color *pixels, unsigned int height)
{
    switch (back->kind)
    {
    case WEBP_BACK_PREDICTION:
        webp_predictions_joined(back, pixels, height);
        break;
    case WEBP_BACK_COLOR:
        webp_colors_joined(back, pixels, height);
        break;
    case WEBP_BACK_GREEN:
        webp_green_joined(pixels, (unsigned long long)back->width * height);
        break;
    default:
        webp_palette_joined(back, pixels, height);
        break;
    }
}
