// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_forms.c: the forms that the pixels of a lossless WebP image take before their codes. They are the differences
// from a prediction, red and blue less green, and the places in a palette (section 4 of RFC 9649)
#include "webp_internal.h"

#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"
#include "webp.h"

// the modes of the prediction, and the one that picks the pixel to the left or the pixel above
#define WEBP_MODES 14u
#define WEBP_MODE_SELECT 11u
// the differences of a channel
#define WEBP_COSTS 256u

// about the bits that each difference of a channel takes
static void webp_costs_filled(unsigned char *costs)
{
    costs[0] = 0u;
    for (unsigned int value = 1u; value < WEBP_COSTS; value += 1u)
    {
        const unsigned int apart = (value < 128u) ? value : (WEBP_COSTS - value);
        // the count of the zeros is 0 to 63
        const unsigned int bits = 3u + (2u * (63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = apart)));
        // the bits are at most 11
        costs[value] = (unsigned char)((bits < 11u) ? bits : 11u);
    }
}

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

// a tile of the prediction: its first pixel, its size and the width of the image
typedef struct
{
    const Color *pixels;
    unsigned int across;
    unsigned int down;
    unsigned int width;
} WebpTile;

// about the bits of the differences of the tile `tile` under the mode `mode`
EMBED_INLINE unsigned int webp_tile_cost(const WebpTile *tile, const unsigned char *costs, unsigned int mode)
{
    unsigned int cost = 0u;
    for (unsigned int y = 0u; y < tile->down; y += 1u)
    {
        const Color *const row = tile->pixels + ((unsigned long long)y * tile->width);
        for (unsigned int x = 0u; x < tile->across; x += 1u)
        {
            const Color apart = webp_apart(row[x], webp_predicted(mode, &row[x], tile->width));
            cost += (unsigned int)costs[ALPHA_OF(apart)] + costs[RED_OF(apart)] + costs[GREEN_OF(apart)] +
                    costs[BLUE_OF(apart)];
        }
    }
    return cost;
}

// the cost of the mode `mode`, one loop for each mode
static unsigned int webp_mode_cost(const WebpTile *tile, const unsigned char *costs, unsigned int mode)
{
    switch (mode)
    {
    case 1u:
        return webp_tile_cost(tile, costs, 1u);
    case 2u:
        return webp_tile_cost(tile, costs, 2u);
    case 3u:
        return webp_tile_cost(tile, costs, 3u);
    case 4u:
        return webp_tile_cost(tile, costs, 4u);
    case 5u:
        return webp_tile_cost(tile, costs, 5u);
    case 6u:
        return webp_tile_cost(tile, costs, 6u);
    case 7u:
        return webp_tile_cost(tile, costs, 7u);
    case 8u:
        return webp_tile_cost(tile, costs, 8u);
    case 9u:
        return webp_tile_cost(tile, costs, 9u);
    case 10u:
        return webp_tile_cost(tile, costs, 10u);
    case WEBP_MODE_SELECT:
        return webp_tile_cost(tile, costs, WEBP_MODE_SELECT);
    case 12u:
        return webp_tile_cost(tile, costs, 12u);
    case 13u:
        return webp_tile_cost(tile, costs, 13u);
    default:
        return webp_tile_cost(tile, costs, 0u);
    }
}

// The mode of each tile of the `width` by `height` pixels into `tiles`, in the green of a pixel. The first row and the
// first column have predictions of their own, and no mode counts them. A tile whose modes cost the same keeps the mode
// of the tile before it
void webp_modes_picked(const Color *pixels, unsigned int width, unsigned int height, unsigned int effort, Color *tiles)
{
    const unsigned int size = 1u << WEBP_TILE_BITS;
    unsigned char costs[WEBP_COSTS];
    webp_costs_filled(costs);
    unsigned int mode = WEBP_MODE_SELECT;
    for (unsigned int y = 0u; y < height; y += size)
    {
        for (unsigned int x = 0u; x < width; x += size)
        {
            const unsigned int left = (x == 0u) ? 1u : 0u;
            const unsigned int top = (y == 0u) ? 1u : 0u;
            const unsigned int right = ((width - x) < size) ? width : (x + size);
            const unsigned int foot = ((height - y) < size) ? height : (y + size);
            const WebpTile tile = {.pixels = pixels + ((unsigned long long)(y + top) * width) + x + left,
                                   .across = right - x - left,
                                   .down = foot - y - top,
                                   .width = width};
            if ((effort != 0u) && (tile.across != 0u) && (tile.down != 0u))
            {
                unsigned int best = webp_mode_cost(&tile, costs, mode);
                for (unsigned int next = 0u; (next < WEBP_MODES) && (best != 0u); next += 1u)
                {
                    const unsigned int cost = webp_mode_cost(&tile, costs, next);
                    mode = (cost < best) ? next : mode;
                    best = (cost < best) ? cost : best;
                }
            }
            tiles[((unsigned long long)(y >> WEBP_TILE_BITS) * webp_tiles(width)) + (x >> WEBP_TILE_BITS)] =
                WEBP_BLACK | (mode << 8u);
        }
    }
}

// Each pixel as its difference from its prediction. The work goes from the last pixel to the first. Thus each
// prediction reads the pixels as they were
void webp_differences(Color *pixels, unsigned int width, unsigned int height, const Color *tiles)
{
    for (unsigned int row = height; row > 1u; row -= 1u)
    {
        const unsigned int y = row - 1u;
        Color *const line = pixels + ((unsigned long long)y * width);
        const Color *const modes = tiles + ((unsigned long long)(y >> WEBP_TILE_BITS) * webp_tiles(width));
        for (unsigned int x = width - 1u; x > 0u; x -= 1u)
        {
            line[x] = webp_apart(line[x], webp_predicted(GREEN_OF(modes[x >> WEBP_TILE_BITS]), &line[x], width));
        }
        line[0] = webp_apart(line[0], *(line - width));
    }
    for (unsigned int x = width - 1u; x > 0u; x -= 1u)
    {
        pixels[x] = webp_apart(pixels[x], pixels[x - 1u]);
    }
    pixels[0] = webp_apart(pixels[0], WEBP_BLACK);
}

// the pixels of `raster` into `pixels`, with green taken from red and from blue
void webp_green_taken(const WebpLosslessCfg *args, Color *pixels)
{
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const from = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        Color *const to = &pixels[(unsigned long long)y * args->width];
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            const Color pixel = from[x];
            const Color both = ((pixel & 0x00ff00ffu) | 0x01000100u) - (GREEN_OF(pixel) * 0x00010001u);
            to[x] = (pixel & 0xff00ff00u) | (both & 0x00ff00ffu);
        }
    }
}

// the order of two colors
static int webp_color_order(const void *one, const void *other)
{
    const Color first = *(const Color *)one;
    const Color second = *(const Color *)other;
    return (first > second) - (first < second);
}

// whether the first `count` colors of `palette` have `color`
EMBED_INLINE int webp_color_there(const Color *palette, unsigned int count, Color color)
{
    unsigned int there = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        there |= (palette[at] == color) ? 1u : 0u;
    }
    return there != 0u;
}

// The colors of the raster in their order into the room. `colors` is 0 where the raster has more than a palette holds
void webp_palette_read(const WebpLosslessCfg *args, WebpPalette *palette)
{
    unsigned int count = 0u;
    palette->count = 0u;
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const row = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        Color before = ~row[0];
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            const Color color = row[x];
            if ((color == before) || webp_color_there(palette->colors, count, color))
            {
                before = color;
                continue;
            }
            if (count == WEBP_COLORS)
            {
                return;
            }
            palette->colors[count] = color;
            count += 1u;
            before = color;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = palette->colors, .scratch = palette->sorted, .count = count,
                     .bytes = EMBED_SIZEOF(Color), .order = webp_color_order);
    palette->count = count;
}

// the place of `color` in the palette, which has it
static unsigned int webp_palette_place(const WebpPalette *palette, Color color)
{
    unsigned int low = 0u;
    unsigned int high = palette->count - 1u;
    while (low < high)
    {
        const unsigned int middle = (low + high) / 2u;
        const int after = palette->colors[middle] < color;
        low = after ? (middle + 1u) : low;
        high = after ? high : middle;
    }
    return low;
}

// The pixels of the raster as places in the palette, each in the green of a pixel. The answer is the pixels across
unsigned int webp_palette_placed(const WebpLosslessCfg *args, const WebpPalette *palette, Color *pixels)
{
    const unsigned int bits = webp_palette_bits(palette->count);
    const unsigned int each = 8u >> bits;
    const unsigned int mask = (1u << bits) - 1u;
    const unsigned int across = (args->width + mask) >> bits;
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const from = &args->raster->pixels[(unsigned long long)y * args->raster->width];
        Color *const to = &pixels[(unsigned long long)y * across];
        Color before = from[0];
        unsigned int place = webp_palette_place(palette, before);
        unsigned int packed = 0u;
        for (unsigned int x = 0u; x < args->width; x += 1u)
        {
            if (from[x] != before)
            {
                before = from[x];
                place = webp_palette_place(palette, before);
            }
            packed |= place << ((x & mask) * each);
            if (((x & mask) == mask) || ((x + 1u) == args->width))
            {
                to[x >> bits] = WEBP_BLACK | (packed << 8u);
                packed = 0u;
            }
        }
    }
    return across;
}
