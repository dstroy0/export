// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_internal.h: what the sources of the WebP writer share: the writer of bits, and the lossless image of RFC 9649
#ifndef WEBP_INTERNAL_H
#define WEBP_INTERNAL_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "endian/endian.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct WebpLosslessCfg WebpLosslessCfg;

// the tile of the prediction as a power of two, the colors of a palette at most, and an opaque black
#define WEBP_TILE_BITS 4u
#define WEBP_COLORS 256u
#define WEBP_BLACK 0xff000000u
// the pixels after an image that a compare of whole words can read
#define WEBP_AFTER 4u

// The colors of an image in their order, and the room of their sort. `count` is 0 where the image has more than a
// palette holds
typedef struct
{
    Color colors[WEBP_COLORS + WEBP_AFTER];
    Color sorted[WEBP_COLORS];
    unsigned int count;
} WebpPalette;

// The writer of the bits of a lossless image, the low bit of a byte first. `bits` holds the last `count` bits, fewer
// than 32 between two puts. `overflow` is 1 where the bytes went past `room`
typedef struct
{
    unsigned char *out;
    unsigned long long room;
    unsigned long long at;
    unsigned long long bits;
    unsigned int count;
    int overflow;
} WebpBits;

// the low `count` bits of `value` put, 32 at most. The bits of `value` above them are 0
EMBED_INLINE void webp_bits_put(WebpBits *writer, unsigned int value, unsigned int count)
{
    writer->bits |= (unsigned long long)value << writer->count;
    writer->count += count;
    if (writer->count < 32u)
    {
        return;
    }
    if ((writer->room - writer->at) < 4ULL)
    {
        writer->overflow = 1;
    }
    else
    {
        // the write takes the low 32 bits
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = writer->out + writer->at,
                         .val = writer->bits & 0xffffffffULL, .width = MMGR_ENDIAN_32);
        writer->at += 4ULL;
    }
    writer->bits >>= 32u;
    writer->count -= 32u;
}

// each channel of `one` less that of `other`, each of which wraps in its byte
EMBED_INLINE Color webp_apart(Color one, Color other)
{
    const Color high = 0x00ff00ffu + (one & 0xff00ff00u) - (other & 0xff00ff00u);
    const Color low = 0xff00ff00u + (one & 0x00ff00ffu) - (other & 0x00ff00ffu);
    return (high & 0xff00ff00u) | (low & 0x00ff00ffu);
}

// the count of the tiles of `side` pixels
EMBED_INLINE unsigned int webp_tiles(unsigned int side)
{
    return (side + (1u << WEBP_TILE_BITS) - 1u) >> WEBP_TILE_BITS;
}

// the places of a pixel of the palette form as a power of two: 8, 4 or 2 pixels go into one where the palette is small
EMBED_INLINE unsigned int webp_palette_bits(unsigned int colors)
{
    return (colors <= 2u) ? 3u : ((colors <= 4u) ? 2u : ((colors <= 16u) ? 1u : 0u));
}

// The bits that wait put with zeros up to a whole byte
void webp_bits_ended(WebpBits *writer);

// the bytes that the lossless image of `width` by `height` takes at most, with its five bytes of head
unsigned long long webp_lossless_bound(const WebpLosslessCfg *args);
// The straight pixels of `raster` put on `writer` as a lossless image, with its head where `headed` is 1. The call
// takes its cell from `owner` and gives it back before it returns. The answer is WEBP_WRITTEN, WEBP_LARGE or
// WEBP_NO_CELL (webp.h)
unsigned int webp_lossless_put(const WebpLosslessCfg *args);

// The mode of each tile of the `width` by `height` pixels into `tiles`, in the green of a pixel (webp_forms.c)
void webp_modes_picked(const Color *pixels, unsigned int width, unsigned int height, unsigned int effort, Color *tiles);
// each pixel as its difference from the prediction of the mode of its tile
void webp_differences(Color *pixels, unsigned int width, unsigned int height, const Color *tiles);
// the pixels of `raster` into `pixels`, with green taken from red and from blue
void webp_green_taken(const WebpLosslessCfg *args, Color *pixels);
// the colors of the raster in their order into `palette`
void webp_palette_read(const WebpLosslessCfg *args, WebpPalette *palette);
// The pixels of the raster as places in the palette, each in the green of a pixel. The answer is the pixels across
unsigned int webp_palette_placed(const WebpLosslessCfg *args, const WebpPalette *palette, Color *pixels);

struct WebpLosslessCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned int effort;
    int headed;
    WebpBits *writer;
    const CellOwner *owner;
};

#endif
