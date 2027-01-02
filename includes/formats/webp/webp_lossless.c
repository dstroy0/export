// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp_lossless.c: the lossless image of a WebP file, as section 3 of RFC 9649 gives it.
//
// The pixels first take one of three forms, and the image goes out in the form of the fewest bits:
// - The palette. An image of 256 colors at most has the place of each color in place of the color. Small palettes put
//   2, 4 or 8 pixels into one.
// - The prediction. Each tile of 16 by 16 pixels has the mode that gives its pixels from those before them. A pixel is
//   then the difference from its prediction.
// - The plain form, for flat art that repeats.
// In the last two, red and blue are first the differences from green.
//
// The pixels of the form then become literals and copies of pixels before them. Five codes hold their parts. The
// lengths of the codes come from the package merge of deflate, whose room holds each alphabet of this file
#include "webp_internal.h"

#include "../../codecs/deflate/deflate_internal.h"
#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "clz/clz.h"
#include "memoria_operor/memoria_operor.h"
#include "webp.h"

// The five codes of an image in their order in the file, and the most symbols of one. The first has the greens and
// the prefixes of the lengths
#define WEBP_GREEN 0u
#define WEBP_RED 1u
#define WEBP_BLUE 2u
#define WEBP_ALPHA 3u
#define WEBP_DISTANCE 4u
#define WEBP_CODES 5u
#define WEBP_LITERALS 256u
#define WEBP_SYMBOLS (WEBP_LITERALS + 24u)
#define WEBP_DISTANCES 40u
_Static_assert(WEBP_SYMBOLS <= DEFLATE_LITERAL_CODES,
               "webp_lossless.c: the room of the package merge must hold the largest alphabet");

// the longest code of a symbol, and of the length of a code
#define WEBP_CODE_BITS 15u
#define WEBP_LENGTH_BITS 7u
#define WEBP_LENGTH_CODES 19u

// The numbers of the matcher. They are the bits of a key, the pixels that a copy can go back, and the shortest and the
// longest copy. A copy of WEBP_COPY_LAZY pixels needs no look at the next pixel. A token holds the distance in its low
// bits and the length less 1 above them
#define WEBP_KEY_BITS 16u
#define WEBP_WINDOW (1u << 17u)
#define WEBP_COPY_LEAST 3u
#define WEBP_COPY_MOST 4096u
#define WEBP_COPY_LAZY 64u
#define WEBP_TOKEN_BITS 20u
#define WEBP_TOKEN_DISTANCE ((1u << WEBP_TOKEN_BITS) - 1u)
_Static_assert(WEBP_WINDOW <= WEBP_TOKEN_DISTANCE, "webp_lossless.c: a token must hold each distance");
_Static_assert(WEBP_SIDE <= WEBP_WINDOW, "webp_lossless.c: a copy must reach the pixel above");
_Static_assert(((WEBP_COPY_MOST - 1u) >> (32u - WEBP_TOKEN_BITS)) == 0u, "webp_lossless.c: a token must hold a length");

// the codes of the distances that name a pixel near the current one, and the bits that a symbol with no code takes
#define WEBP_NEAR 120u
#define WEBP_ABSENT 12u

// the kinds of the transforms
#define WEBP_TRANSFORM_PREDICT 0u
#define WEBP_TRANSFORM_GREEN 2u
#define WEBP_TRANSFORM_PALETTE 3u

// The groups of codes that an image has at most, the tries of the groups, and the least pixels of an image with groups.
// A block of an image has one group. Its side is a power of two, and an image has WEBP_BLOCKS blocks at most
#define WEBP_GROUPS 64u
#define WEBP_GROUP_TURNS 4u
#define WEBP_GROUP_PIXELS 4096ULL
#define WEBP_BLOCK_BITS_LEAST 4u
#define WEBP_BLOCK_BITS_MOST 9u
#define WEBP_BLOCKS 4096u
_Static_assert((((WEBP_SIDE >> WEBP_BLOCK_BITS_MOST) + 1u) * ((WEBP_SIDE >> WEBP_BLOCK_BITS_MOST) + 1u)) <=
                   (WEBP_BLOCKS / 2u),
               "webp_lossless.c: the largest block must put each image below the half of the blocks");

// the forms of the pixels
#define WEBP_FORM_PALETTE 0u
#define WEBP_FORM_PREDICTED 1u
#define WEBP_FORM_PLAIN 2u
#define WEBP_FORMS 3u

// The places near a pixel in the order of their codes. The first number of a pair is the columns to the left, and the
// second the rows above
const signed char webp_near[120][2] = {
    {0, 1},  {1, 0},  {1, 1},  {-1, 1}, {0, 2},  {2, 0},  {1, 2},  {-1, 2}, {2, 1},  {-2, 1}, {2, 2}, {-2, 2},
    {0, 3},  {3, 0},  {1, 3},  {-1, 3}, {3, 1},  {-3, 1}, {2, 3},  {-2, 3}, {3, 2},  {-3, 2}, {0, 4}, {4, 0},
    {1, 4},  {-1, 4}, {4, 1},  {-4, 1}, {3, 3},  {-3, 3}, {2, 4},  {-2, 4}, {4, 2},  {-4, 2}, {0, 5}, {3, 4},
    {-3, 4}, {4, 3},  {-4, 3}, {5, 0},  {1, 5},  {-1, 5}, {5, 1},  {-5, 1}, {2, 5},  {-2, 5}, {5, 2}, {-5, 2},
    {4, 4},  {-4, 4}, {3, 5},  {-3, 5}, {5, 3},  {-5, 3}, {0, 6},  {6, 0},  {1, 6},  {-1, 6}, {6, 1}, {-6, 1},
    {2, 6},  {-2, 6}, {6, 2},  {-6, 2}, {4, 5},  {-4, 5}, {5, 4},  {-5, 4}, {3, 6},  {-3, 6}, {6, 3}, {-6, 3},
    {0, 7},  {7, 0},  {1, 7},  {-1, 7}, {5, 5},  {-5, 5}, {7, 1},  {-7, 1}, {4, 6},  {-4, 6}, {6, 4}, {-6, 4},
    {2, 7},  {-2, 7}, {7, 2},  {-7, 2}, {3, 7},  {-3, 7}, {7, 3},  {-7, 3}, {5, 6},  {-5, 6}, {6, 5}, {-6, 5},
    {8, 0},  {4, 7},  {-4, 7}, {7, 4},  {-7, 4}, {8, 1},  {8, 2},  {6, 6},  {-6, 6}, {8, 3},  {5, 7}, {-5, 7},
    {7, 5},  {-7, 5}, {8, 4},  {6, 7},  {-6, 7}, {7, 6},  {-7, 6}, {8, 5},  {7, 7},  {-7, 7}, {8, 6}, {8, 7}};
// the rows and the columns of the table of those codes, and the column of the pixel above
#define WEBP_NEAR_ROWS 8u
#define WEBP_NEAR_COLUMNS 16u
#define WEBP_NEAR_MIDDLE 7u

// the order of the lengths of the codes that hold the lengths of the codes
const unsigned char webp_length_order[19] = {17u, 18u, 0u, 1u,  2u,  3u,  4u,  5u,  16u, 6u,
                                             7u,  8u,  9u, 10u, 11u, 12u, 13u, 14u, 15u};
static const unsigned int s_symbols[WEBP_CODES] = {WEBP_SYMBOLS, WEBP_LITERALS, WEBP_LITERALS, WEBP_LITERALS,
                                                   WEBP_DISTANCES};
// the places of a chain that a find reads, for each effort
static const unsigned short s_places[WEBP_EFFORT_MOST + 1u] = {2u, 6u, 12u, 24u, 48u, 128u, 512u};

// One code: the count of each symbol, the bits of each, the bits that the copies compare, and the code itself.
// `used` is the count of the symbols with a count, and `first` and `last` the first and the last of them
typedef struct
{
    unsigned long long counts[WEBP_SYMBOLS];
    unsigned char lengths[WEBP_SYMBOLS];
    unsigned char costs[WEBP_SYMBOLS];
    unsigned int codes[WEBP_SYMBOLS];
    unsigned int used;
    unsigned int first;
    unsigned int last;
} WebpCode;

// The work of an image. `heads` holds the nearest place of each key plus 1, and `chain` a ring of the places before
// each. `near` holds the code of each near place.
//
// `codes` holds the codes of each group, and `part` those of the pixels of a transform. `shares` has the bits of each
// symbol in each group, and `blocks` the bits of each block under each group. `groups` has the group of each block in
// the green and the red of a pixel
typedef struct
{
    embed_u32 heads[1u << WEBP_KEY_BITS];
    embed_u32 chain[WEBP_WINDOW];
    DeflateLengthsRoom lengths;
    WebpCode codes[WEBP_GROUPS][WEBP_CODES];
    WebpCode part[WEBP_CODES];
    unsigned char shares[WEBP_CODES][WEBP_SYMBOLS][WEBP_GROUPS];
    unsigned int blocks[WEBP_BLOCKS][WEBP_GROUPS];
    Color groups[WEBP_BLOCKS + WEBP_AFTER];
    embed_u32 group_tokens[WEBP_BLOCKS];
    unsigned char near[WEBP_NEAR_ROWS][WEBP_NEAR_COLUMNS];
    WebpPalette palette;
} WebpRoom;

// An image to code: its pixels and their tokens. A token of 0 is a literal, and one inside a copy is 0 too. `groups` is
// the count of the groups of its codes, and `block_bits` the side of a block as a power of two
typedef struct
{
    WebpRoom *room;
    WebpCode (*codes)[WEBP_CODES];
    unsigned int groups;
    unsigned int block_bits;
    const Color *pixels;
    embed_u32 *tokens;
    unsigned int width;
    unsigned int height;
    unsigned int effort;
} WebpImage;

// a find of the matcher: the length of a copy, 0 for none, and how far back it goes
typedef struct
{
    unsigned int length;
    unsigned int distance;
} WebpCopy;

// a length or a distance as the format puts it: a symbol, and `extra` in `bits` bits after it
typedef struct
{
    unsigned int symbol;
    unsigned int bits;
    unsigned int extra;
} WebpPrefix;

void webp_bits_ended(WebpBits *writer)
{
    const unsigned int bytes = (writer->count + 7u) / 8u;
    if ((writer->room - writer->at) < bytes)
    {
        writer->overflow = 1;
        return;
    }
    unsigned char last[MMGR_SWAR_BYTES] = {0u};
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = last, .val = writer->bits & 0xffffffffULL,
                     .width = MMGR_ENDIAN_32);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = writer->out + writer->at, .src = last, .bytes = bytes);
    writer->at += bytes;
    writer->bits = 0ULL;
    writer->count = 0u;
}

// the place of the highest set bit of `value`, which is above 0
EMBED_INLINE unsigned int webp_top_bit(unsigned int value)
{
    // the count of the zeros is 0 to 63
    return 63u - (unsigned int)EMBED_CALL(clz.lead, ClzCfg, .val = value);
}

// the prefix of `value`, which is 1 or more
EMBED_INLINE WebpPrefix webp_prefix(unsigned int value)
{
    const unsigned int over = value - 1u;
    if (over < 4u)
    {
        return (WebpPrefix){.symbol = over};
    }
    const unsigned int bits = webp_top_bit(over) - 1u;
    return (WebpPrefix){.symbol = (2u * bits) + (over >> bits), .bits = bits, .extra = over & ((1u << bits) - 1u)};
}

// The value of the format for the distance `distance` in an image of `width` pixels across. A near place has a code of
// its own
EMBED_INLINE unsigned int webp_distance_value(const WebpRoom *room, unsigned int width, unsigned int distance)
{
    const unsigned int rows = distance / width;
    const unsigned int left = distance - (rows * width);
    if ((left <= 8u) && (rows < WEBP_NEAR_ROWS))
    {
        return room->near[rows][WEBP_NEAR_MIDDLE + left];
    }
    // the place is right of the pixel, one row more above
    if (((left + WEBP_NEAR_MIDDLE) >= width) && ((rows + 1u) < WEBP_NEAR_ROWS))
    {
        return room->near[rows + 1u][WEBP_NEAR_MIDDLE + left - width];
    }
    return distance + WEBP_NEAR;
}

// the tables of the room that no image changes
static void webp_room_begun(WebpRoom *room)
{
    for (unsigned int code = 0u; code < WEBP_NEAR; code += 1u)
    {
        // the column is 0 to 15, and a code fits a byte
        const unsigned int column = (unsigned int)((int)WEBP_NEAR_MIDDLE + webp_near[code][0]);
        room->near[(unsigned int)webp_near[code][1]][column] = (unsigned char)(code + 1u);
    }
}

// The count of the pixels at `earlier` and at `at` that agree, `limit` at most. The image has WEBP_AFTER pixels after
// it, and the compare of whole words can thus read past the limit
EMBED_INLINE unsigned int webp_agreed(const Color *pixels, unsigned long long earlier, unsigned long long at,
                                      unsigned int limit)
{
    // a limit is at most WEBP_COPY_MOST, and the count of its bytes fits an unsigned int
    return (unsigned int)(EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = (const char *)&pixels[earlier],
                                     .other = (const char *)&pixels[at],
                                     .cap = (embed_word)limit * EMBED_SIZEOF(Color)) /
                          EMBED_SIZEOF(Color));
}

// The place `at` put at the head of the chain of its key, which is two pixels. The answer is the head before it, a
// place plus 1, or 0
EMBED_INLINE embed_u32 webp_chained(WebpRoom *room, const Color *pixels, unsigned long long at)
{
    // the products wrap, and the top bits of the low 32 are the key
    const embed_u32 spread = (pixels[at] * 0x9e3779b1u) + (pixels[at + 1ULL] * 0x85ebca77u);
    embed_u32 *const head = &room->heads[(spread * 0xc2b2ae3du) >> (32u - WEBP_KEY_BITS)];
    const embed_u32 before = *head;
    room->chain[at & (WEBP_WINDOW - 1u)] = before;
    // an image has at most 2^28 pixels, and a place plus 1 fits 32 bits
    *head = (embed_u32)(at + 1ULL);
    return before;
}

// The longest copy for the place `at` of `image`, of the first `places` places of its chain. The pixel above comes
// first, as its distance takes the fewest bits. The place goes into its chain
static WebpCopy webp_found(const WebpImage *image, unsigned long long at, unsigned long long count, unsigned int places)
{
    WebpRoom *const room = image->room;
    const Color *const pixels = image->pixels;
    const unsigned long long rest = count - at;
    // the lesser of the two fits an unsigned int
    const unsigned int limit = (rest < WEBP_COPY_MOST) ? (unsigned int)rest : WEBP_COPY_MOST;
    WebpCopy best = {0u, 0u};
    if (limit < WEBP_COPY_LEAST)
    {
        return best;
    }
    if (at >= image->width)
    {
        best = (WebpCopy){.length = webp_agreed(pixels, at - image->width, at, limit), .distance = image->width};
    }
    embed_u32 candidate = webp_chained(room, pixels, at);
    for (unsigned int left = places; (left != 0u) && (candidate != 0u) && (best.length < limit); left -= 1u)
    {
        const unsigned long long earlier = candidate - 1ULL;
        if ((at - earlier) >= WEBP_WINDOW)
        {
            break;
        }
        // a longer copy agrees at the pixel past the best one
        if (pixels[earlier + best.length] == pixels[at + best.length])
        {
            const unsigned int length = webp_agreed(pixels, earlier, at, limit);
            if (length > best.length)
            {
                // the distance is below WEBP_WINDOW
                best = (WebpCopy){.length = length, .distance = (unsigned int)(at - earlier)};
            }
        }
        // the place is inside the window, and the ring still has its link, which goes down
        candidate = room->chain[earlier & (WEBP_WINDOW - 1u)];
    }
    return (best.length >= WEBP_COPY_LEAST) ? best : (WebpCopy){0u, 0u};
}

// The tokens of `image`. A copy gives way to a literal where the next pixel has a longer copy
static void webp_parsed(const WebpImage *image)
{
    WebpRoom *const room = image->room;
    const unsigned long long count = (unsigned long long)image->width * image->height;
    const unsigned int places = s_places[image->effort];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->heads, .val = 0, .bytes = EMBED_SIZEOF(room->heads));
    // both sides of an image are at most 16383, and the bytes of its tokens fit a size
    EMBED_CALL(memor.set, MemoriaCfg, .dst = image->tokens, .val = 0,
               .bytes = (embed_word)(count * EMBED_SIZEOF(embed_u32)));
    unsigned long long at = 0ULL;
    WebpCopy here = webp_found(image, at, count, places);
    while (at < count)
    {
        WebpCopy next = {0u, 0u};
        const int asks = (here.length < WEBP_COPY_LAZY) && ((at + 1ULL) < count);
        if (asks)
        {
            next = webp_found(image, at + 1ULL, count, (here.length < 8u) ? places : ((places / 4u) + 1u));
        }
        if ((here.length == 0u) || (next.length > here.length))
        {
            at += 1ULL;
            here = next;
            continue;
        }
        image->tokens[at] = ((here.length - 1u) << WEBP_TOKEN_BITS) | here.distance;
        // each place of the copy that no find put into its chain goes in now, where a key fits before the end
        const unsigned long long end = at + here.length;
        for (unsigned long long place = at + (asks ? 2ULL : 1ULL); (place < end) && ((place + 1ULL) < count);
             place += 1ULL)
        {
            (void)webp_chained(room, image->pixels, place);
        }
        at = end;
        here = (at < count) ? webp_found(image, at, count, places) : (WebpCopy){0u, 0u};
    }
}

// the blocks of `side` pixels
EMBED_INLINE unsigned int webp_blocks(const WebpImage *image, unsigned int side)
{
    return (side + (1u << image->block_bits) - 1u) >> image->block_bits;
}

// the block of the pixel at `x`, `y`
EMBED_INLINE unsigned int webp_block(const WebpImage *image, unsigned int x, unsigned int y)
{
    return ((y >> image->block_bits) * webp_blocks(image, image->width)) + (x >> image->block_bits);
}

// the group of the pixel at `x`, `y`
EMBED_INLINE unsigned int webp_group(const WebpImage *image, unsigned int x, unsigned int y)
{
    return (image->groups == 1u) ? 0u : GREEN_OF(image->room->groups[webp_block(image, x, y)]);
}

// A place in the tokens of an image: the pixel `at`, which is at `x`, `y`
typedef struct
{
    unsigned long long at;
    unsigned int x;
    unsigned int y;
} WebpPlace;

// the place `length` pixels after `place`
EMBED_INLINE WebpPlace webp_place_after(const WebpImage *image, WebpPlace place, unsigned int length)
{
    const unsigned int across = place.x + length;
    // most steps stay in the row, and only the others divide
    const unsigned int rows = (across < image->width) ? 0u : (across / image->width);
    return (WebpPlace){.at = place.at + length, .x = across - (rows * image->width), .y = place.y + rows};
}

// a copy of a token as the format puts it
typedef struct
{
    unsigned int length;
    WebpPrefix length_prefix;
    WebpPrefix distance_prefix;
} WebpCopied;

// the copy of the token `token` of `image`
EMBED_INLINE WebpCopied webp_copied(const WebpImage *image, embed_u32 token)
{
    const unsigned int length = (token >> WEBP_TOKEN_BITS) + 1u;
    const unsigned int distance = webp_distance_value(image->room, image->width, token & WEBP_TOKEN_DISTANCE);
    return (WebpCopied){
        .length = length, .length_prefix = webp_prefix(length), .distance_prefix = webp_prefix(distance)};
}

// the count of each symbol of the tokens of `image` in the codes of its group
static void webp_counted(const WebpImage *image)
{
    for (unsigned int group = 0u; group < image->groups; group += 1u)
    {
        for (unsigned int code = 0u; code < WEBP_CODES; code += 1u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = image->codes[group][code].counts, .val = 0,
                       .bytes = EMBED_SIZEOF(image->codes[group][code].counts));
        }
    }
    const unsigned long long count = (unsigned long long)image->width * image->height;
    WebpPlace place = {0ULL, 0u, 0u};
    while (place.at < count)
    {
        WebpCode *const codes = image->codes[webp_group(image, place.x, place.y)];
        const embed_u32 token = image->tokens[place.at];
        if (token == 0u)
        {
            const Color pixel = image->pixels[place.at];
            codes[WEBP_GREEN].counts[GREEN_OF(pixel)] += 1ULL;
            codes[WEBP_RED].counts[RED_OF(pixel)] += 1ULL;
            codes[WEBP_BLUE].counts[BLUE_OF(pixel)] += 1ULL;
            codes[WEBP_ALPHA].counts[ALPHA_OF(pixel)] += 1ULL;
            place = webp_place_after(image, place, 1u);
            continue;
        }
        const WebpCopied copy = webp_copied(image, token);
        codes[WEBP_GREEN].counts[WEBP_LITERALS + copy.length_prefix.symbol] += 1ULL;
        codes[WEBP_DISTANCE].counts[copy.distance_prefix.symbol] += 1ULL;
        place = webp_place_after(image, place, copy.length);
    }
}

// The lengths of the codes of `count` symbols as runs, into `symbols` and `extras`. The answer is the count of the runs
static unsigned int webp_runs(const unsigned char *lengths, unsigned int count, unsigned char *symbols,
                              unsigned char *extras)
{
    unsigned int runs = 0u;
    unsigned int at = 0u;
    while (at < count)
    {
        const unsigned int value = lengths[at];
        // the run is at most the count, and fits an unsigned int
        const unsigned int run = (unsigned int)EMBED_CALL(memor.run, MemoriaCfg, .src = lengths + at,
                                                          .bytes = count - at, .val = (embed_u8)value);
        at += run;
        // a length above 0 goes out once, and a repeat then follows it
        unsigned int rest = run;
        if (value != 0u)
        {
            symbols[runs] = (unsigned char)value;
            extras[runs] = 0u;
            runs += 1u;
            rest -= 1u;
        }
        while (rest != 0u)
        {
            const unsigned int most = (value != 0u) ? 6u : ((rest > 10u) ? 138u : 10u);
            const unsigned int least = (value != 0u) ? 3u : ((rest > 10u) ? 11u : 3u);
            const unsigned int take = (rest < least) ? 1u : ((rest < most) ? rest : most);
            const unsigned int repeat = (value != 0u) ? 16u : ((rest > 10u) ? 18u : 17u);
            // a symbol is below 19 and its extra value below 128
            symbols[runs] = (unsigned char)((take == 1u) ? value : repeat);
            extras[runs] = (unsigned char)((take == 1u) ? 0u : (take - least));
            runs += 1u;
            rest -= take;
        }
    }
    return runs;
}

// The codes of the counts. A code with one symbol takes no bits for it. The answer is about the bits of the codes and
// of the symbols, with no extra bits of the copies
static unsigned long long webp_group_made(WebpRoom *room, WebpCode *codes)
{
    unsigned long long bits = 0ULL;
    for (unsigned int at = 0u; at < WEBP_CODES; at += 1u)
    {
        WebpCode *const code = &codes[at];
        code->used = 0u;
        code->first = 0u;
        code->last = 0u;
        for (unsigned int symbol = 0u; symbol < s_symbols[at]; symbol += 1u)
        {
            const int there = code->counts[symbol] != 0ULL;
            code->first = (there && (code->used == 0u)) ? symbol : code->first;
            code->last = there ? symbol : code->last;
            code->used += there ? 1u : 0u;
        }
        if (code->used < 2u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = code->lengths, .val = 0, .bytes = EMBED_SIZEOF(code->lengths));
        }
        else
        {
            deflate_lengths(code->counts, s_symbols[at], WEBP_CODE_BITS, code->lengths, &room->lengths);
        }
        deflate_codes(code->lengths, s_symbols[at], code->codes);
        for (unsigned int symbol = 0u; symbol < s_symbols[at]; symbol += 1u)
        {
            code->costs[symbol] = (code->counts[symbol] != 0ULL) ? code->lengths[symbol] : WEBP_ABSENT;
            bits += code->counts[symbol] * code->lengths[symbol];
        }
        // the simple form has 12 bits at most. A run takes about 4 bits, and the codes of the runs about 40 in all
        unsigned char symbols[WEBP_SYMBOLS];
        unsigned char extras[WEBP_SYMBOLS];
        const unsigned long long shape =
            (code->used <= 2u) ? 12ULL : (40ULL + (4ULL * webp_runs(code->lengths, s_symbols[at], symbols, extras)));
        bits += shape;
    }
    return bits;
}

// the codes of each group of `image`, with the bits of all of them
static unsigned long long webp_codes_made(const WebpImage *image)
{
    unsigned long long bits = 0ULL;
    for (unsigned int group = 0u; group < image->groups; group += 1u)
    {
        bits += webp_group_made(image->room, image->codes[group]);
    }
    return bits;
}

// The bits of the extra parts of the copies of `image`. Each copy whose code takes more bits than its literals do gives
// way to them, where `drops` is 1
static unsigned long long webp_copies_weighed(const WebpImage *image, int drops)
{
    const unsigned long long count = (unsigned long long)image->width * image->height;
    unsigned long long extra = 0ULL;
    WebpPlace place = {0ULL, 0u, 0u};
    while (place.at < count)
    {
        const embed_u32 token = image->tokens[place.at];
        if (token == 0u)
        {
            place = webp_place_after(image, place, 1u);
            continue;
        }
        const WebpCode *const codes = image->codes[webp_group(image, place.x, place.y)];
        const WebpCopied copy = webp_copied(image, token);
        const unsigned int after = copy.length_prefix.bits + copy.distance_prefix.bits;
        const unsigned int bits = codes[WEBP_GREEN].costs[WEBP_LITERALS + copy.length_prefix.symbol] +
                                  codes[WEBP_DISTANCE].costs[copy.distance_prefix.symbol] + after;
        unsigned int literal = drops ? 0u : (bits + 1u);
        for (unsigned int next = 0u; (next < copy.length) && (literal <= bits); next += 1u)
        {
            const Color pixel = image->pixels[place.at + next];
            literal += (unsigned int)codes[WEBP_GREEN].costs[GREEN_OF(pixel)] + codes[WEBP_RED].costs[RED_OF(pixel)] +
                       codes[WEBP_BLUE].costs[BLUE_OF(pixel)] + codes[WEBP_ALPHA].costs[ALPHA_OF(pixel)];
        }
        image->tokens[place.at] = (literal <= bits) ? 0u : token;
        extra += (literal <= bits) ? 0u : after;
        place = webp_place_after(image, place, copy.length);
    }
    return extra;
}

// the bits of the symbol `symbol` of the code `code` added to the bits of a block, for each group
EMBED_INLINE void webp_share_added(const WebpRoom *room, unsigned int *block, unsigned int code, unsigned int symbol)
{
    const unsigned char *const shares = room->shares[code][symbol];
    for (unsigned int group = 0u; group < WEBP_GROUPS; group += 1u)
    {
        block[group] += shares[group];
    }
}

// The bits of each block of `image` under each of its groups, into the room
static void webp_blocks_weighed(const WebpImage *image)
{
    WebpRoom *const room = image->room;
    for (unsigned int code = 0u; code < WEBP_CODES; code += 1u)
    {
        for (unsigned int symbol = 0u; symbol < s_symbols[code]; symbol += 1u)
        {
            for (unsigned int group = 0u; group < image->groups; group += 1u)
            {
                room->shares[code][symbol][group] = image->codes[group][code].costs[symbol];
            }
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->blocks, .val = 0, .bytes = EMBED_SIZEOF(room->blocks));
    const unsigned long long count = (unsigned long long)image->width * image->height;
    WebpPlace place = {0ULL, 0u, 0u};
    while (place.at < count)
    {
        unsigned int *const block = room->blocks[webp_block(image, place.x, place.y)];
        const embed_u32 token = image->tokens[place.at];
        if (token == 0u)
        {
            const Color pixel = image->pixels[place.at];
            webp_share_added(room, block, WEBP_GREEN, GREEN_OF(pixel));
            webp_share_added(room, block, WEBP_RED, RED_OF(pixel));
            webp_share_added(room, block, WEBP_BLUE, BLUE_OF(pixel));
            webp_share_added(room, block, WEBP_ALPHA, ALPHA_OF(pixel));
            place = webp_place_after(image, place, 1u);
            continue;
        }
        const WebpCopied copy = webp_copied(image, token);
        webp_share_added(room, block, WEBP_GREEN, WEBP_LITERALS + copy.length_prefix.symbol);
        webp_share_added(room, block, WEBP_DISTANCE, copy.distance_prefix.symbol);
        place = webp_place_after(image, place, copy.length);
    }
}

// Each block of `image` put into the group that gives it the fewest bits. The groups with no block go, and the numbers
// of the others stay in turn
static void webp_blocks_moved(WebpImage *image, unsigned int blocks)
{
    WebpRoom *const room = image->room;
    unsigned int taken[WEBP_GROUPS] = {0u};
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        unsigned int best = 0u;
        for (unsigned int group = 1u; group < image->groups; group += 1u)
        {
            best = (room->blocks[block][group] < room->blocks[block][best]) ? group : best;
        }
        room->groups[block] = best;
        taken[best] = 1u;
    }
    unsigned int numbers[WEBP_GROUPS] = {0u};
    unsigned int kept = 0u;
    for (unsigned int group = 0u; group < image->groups; group += 1u)
    {
        numbers[group] = kept;
        kept += taken[group];
    }
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        room->groups[block] = WEBP_BLACK | (numbers[room->groups[block]] << 8u);
    }
    image->groups = kept;
}

// The blocks of `image` put into groups by the bits of a pixel in each block, from the fewest to the most
static void webp_blocks_begun(WebpImage *image, unsigned int blocks)
{
    WebpRoom *const room = image->room;
    webp_blocks_weighed(image);
    unsigned int least = ~0u;
    unsigned int most = 0u;
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        const unsigned int bits = room->blocks[block][0];
        least = (bits < least) ? bits : least;
        most = (bits > most) ? bits : most;
    }
    const unsigned long long span = (unsigned long long)(most - least) + 1ULL;
    for (unsigned int block = 0u; block < blocks; block += 1u)
    {
        // the group is below WEBP_GROUPS
        const unsigned int group =
            (unsigned int)(((unsigned long long)(room->blocks[block][0] - least) * WEBP_GROUPS) / span);
        room->groups[block] = WEBP_BLACK | (group << 8u);
    }
    image->groups = WEBP_GROUPS;
}

// The tokens and the codes of `image` made. The answer is about the bits that they take. An image with groups gets the
// groups that give it fewer bits than one group does
static unsigned long long webp_image_made(WebpImage *image, int grouped)
{
    image->groups = 1u;
    webp_parsed(image);
    const unsigned int passes = (image->effort < 2u) ? 1u : 2u;
    for (unsigned int pass = 0u; pass < passes; pass += 1u)
    {
        webp_counted(image);
        (void)webp_codes_made(image);
        (void)webp_copies_weighed(image, 1);
    }
    webp_counted(image);
    unsigned long long bits = webp_codes_made(image);
    bits += webp_copies_weighed(image, 0);
    const unsigned long long count = (unsigned long long)image->width * image->height;
    if (!grouped || (image->effort < 2u) || (count < WEBP_GROUP_PIXELS))
    {
        return bits;
    }
    image->block_bits = WEBP_BLOCK_BITS_LEAST;
    while ((webp_blocks(image, image->width) * webp_blocks(image, image->height)) > (WEBP_BLOCKS / 2u))
    {
        image->block_bits += 1u;
    }
    const unsigned int blocks = webp_blocks(image, image->width) * webp_blocks(image, image->height);
    webp_blocks_begun(image, blocks);
    for (unsigned int turn = 0u; turn < WEBP_GROUP_TURNS; turn += 1u)
    {
        webp_counted(image);
        (void)webp_codes_made(image);
        webp_blocks_weighed(image);
        webp_blocks_moved(image, blocks);
    }
    webp_counted(image);
    // the group of a block takes about 3 bits
    unsigned long long parted = webp_codes_made(image) + (3ULL * blocks);
    parted += webp_copies_weighed(image, 0);
    if (parted < bits)
    {
        return parted;
    }
    image->groups = 1u;
    webp_counted(image);
    (void)webp_codes_made(image);
    return bits;
}

// the symbol `symbol` of `code` put
EMBED_INLINE void webp_symbol_put(WebpBits *writer, const WebpCode *code, unsigned int symbol)
{
    webp_bits_put(writer, code->codes[symbol], code->lengths[symbol]);
}

// the code `code` of `count` symbols put
static void webp_code_put(WebpBits *writer, WebpRoom *room, const WebpCode *code, unsigned int count)
{
    if ((code->used <= 2u) && (code->last < WEBP_LITERALS))
    {
        // the simple form: one or two symbols, the first in 1 bit or in 8
        const unsigned int wide = (code->first > 1u) ? 1u : 0u;
        webp_bits_put(writer, 1u, 1u);
        webp_bits_put(writer, (code->used == 2u) ? 1u : 0u, 1u);
        webp_bits_put(writer, wide, 1u);
        webp_bits_put(writer, code->first, (wide != 0u) ? 8u : 1u);
        if (code->used == 2u)
        {
            webp_bits_put(writer, code->last, 8u);
        }
        return;
    }
    unsigned char whole[WEBP_SYMBOLS];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = whole, .src = code->lengths, .bytes = count);
    // The only symbol of a code has a length here, and takes no bits in the tokens
    whole[code->first] = (code->used == 1u) ? 1u : whole[code->first];
    unsigned char symbols[WEBP_SYMBOLS];
    unsigned char extras[WEBP_SYMBOLS];
    const unsigned int runs = webp_runs(whole, count, symbols, extras);
    unsigned long long counts[WEBP_LENGTH_CODES] = {0ULL};
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        counts[symbols[run]] += 1ULL;
    }
    unsigned char lengths[WEBP_LENGTH_CODES];
    unsigned int codes[WEBP_LENGTH_CODES];
    deflate_lengths(counts, WEBP_LENGTH_CODES, WEBP_LENGTH_BITS, lengths, &room->lengths);
    deflate_codes(lengths, WEBP_LENGTH_CODES, codes);
    unsigned int kept = WEBP_LENGTH_CODES;
    while ((kept > 4u) && (lengths[webp_length_order[kept - 1u]] == 0u))
    {
        kept -= 1u;
    }
    webp_bits_put(writer, 0u, 1u);
    webp_bits_put(writer, kept - 4u, 4u);
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        webp_bits_put(writer, lengths[webp_length_order[at]], 3u);
    }
    // each symbol of the alphabet has a length
    webp_bits_put(writer, 0u, 1u);
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        const unsigned int symbol = symbols[run];
        webp_bits_put(writer, codes[symbol], lengths[symbol]);
        webp_bits_put(writer, extras[run], (symbol < 16u) ? 0u : ((symbol == 16u) ? 2u : ((symbol == 17u) ? 3u : 7u)));
    }
}

// the tokens of `image` put, each by the codes of its group
static void webp_tokens_put(WebpBits *writer, const WebpImage *image)
{
    const unsigned long long count = (unsigned long long)image->width * image->height;
    WebpPlace place = {0ULL, 0u, 0u};
    while (place.at < count)
    {
        const WebpCode *const codes = image->codes[webp_group(image, place.x, place.y)];
        const embed_u32 token = image->tokens[place.at];
        if (token == 0u)
        {
            const Color pixel = image->pixels[place.at];
            webp_symbol_put(writer, &codes[WEBP_GREEN], GREEN_OF(pixel));
            webp_symbol_put(writer, &codes[WEBP_RED], RED_OF(pixel));
            webp_symbol_put(writer, &codes[WEBP_BLUE], BLUE_OF(pixel));
            webp_symbol_put(writer, &codes[WEBP_ALPHA], ALPHA_OF(pixel));
            place = webp_place_after(image, place, 1u);
            continue;
        }
        const WebpCopied copy = webp_copied(image, token);
        webp_symbol_put(writer, &codes[WEBP_GREEN], WEBP_LITERALS + copy.length_prefix.symbol);
        webp_bits_put(writer, copy.length_prefix.extra, copy.length_prefix.bits);
        webp_symbol_put(writer, &codes[WEBP_DISTANCE], copy.distance_prefix.symbol);
        webp_bits_put(writer, copy.distance_prefix.extra, copy.distance_prefix.bits);
        place = webp_place_after(image, place, copy.length);
    }
}

// the codes of `image` put, then its tokens. The tokens must be there
static void webp_image_put(WebpBits *writer, const WebpImage *image)
{
    for (unsigned int group = 0u; group < image->groups; group += 1u)
    {
        for (unsigned int code = 0u; code < WEBP_CODES; code += 1u)
        {
            webp_code_put(writer, image->room, &image->codes[group][code], s_symbols[code]);
        }
    }
    webp_tokens_put(writer, image);
}

// The `width` by `height` pixels of a transform, or the groups of the blocks, made and put. `tokens` has room for them
static void webp_part_put(WebpBits *writer, const WebpImage *image, const Color *pixels, embed_u32 *tokens,
                          unsigned int width, unsigned int height)
{
    WebpImage part = {.room = image->room,
                      .codes = &image->room->part,
                      .pixels = pixels,
                      .tokens = tokens,
                      .width = width,
                      .height = height,
                      .effort = image->effort};
    (void)webp_image_made(&part, 0);
    // no cache of colors
    webp_bits_put(writer, 0u, 1u);
    webp_image_put(writer, &part);
}

// the groups of `image` put after its cache of colors, which is not there
static void webp_groups_put(WebpBits *writer, const WebpImage *image)
{
    webp_bits_put(writer, 0u, 1u);
    webp_bits_put(writer, (image->groups > 1u) ? 1u : 0u, 1u);
    if (image->groups > 1u)
    {
        webp_bits_put(writer, image->block_bits - 2u, 3u);
        webp_part_put(writer, image, image->room->groups, image->room->group_tokens, webp_blocks(image, image->width),
                      webp_blocks(image, image->height));
    }
}

// The pixels of the form `form` made in `image`. `tiles` takes the modes of the prediction
static void webp_formed(const WebpLosslessCfg *args, WebpImage *image, Color *pixels, Color *tiles, unsigned int form)
{
    image->width = args->width;
    if (form == WEBP_FORM_PALETTE)
    {
        image->width = webp_palette_placed(args, &image->room->palette, pixels);
        return;
    }
    webp_green_taken(args, pixels);
    if (form == WEBP_FORM_PREDICTED)
    {
        webp_modes_picked(pixels, args->width, args->height, args->effort, tiles);
        webp_differences(pixels, args->width, args->height, tiles);
    }
}

// the transforms of the form `form` put, each before the pixels that it changed
static void webp_transforms_put(const WebpLosslessCfg *args, const WebpImage *image, const Color *tiles,
                                unsigned int form)
{
    WebpBits *const writer = args->writer;
    WebpRoom *const room = image->room;
    if (form == WEBP_FORM_PALETTE)
    {
        // each color goes as its difference from the one before it, from the last to the first
        for (unsigned int at = room->palette.count - 1u; at > 0u; at -= 1u)
        {
            room->palette.colors[at] = webp_apart(room->palette.colors[at], room->palette.colors[at - 1u]);
        }
        webp_bits_put(writer, 1u | (WEBP_TRANSFORM_PALETTE << 1u), 3u);
        webp_bits_put(writer, room->palette.count - 1u, 8u);
        webp_part_put(writer, image, room->palette.colors, image->tokens, room->palette.count, 1u);
    }
    else
    {
        webp_bits_put(writer, 1u | (WEBP_TRANSFORM_GREEN << 1u), 3u);
    }
    if (form == WEBP_FORM_PREDICTED)
    {
        webp_bits_put(writer, 1u | (WEBP_TRANSFORM_PREDICT << 1u), 3u);
        webp_bits_put(writer, WEBP_TILE_BITS - 2u, 3u);
        webp_part_put(writer, image, tiles, image->tokens, webp_tiles(args->width), webp_tiles(args->height));
    }
    webp_bits_put(writer, 0u, 1u);
}

// The form of the raster that takes the fewest bits. An effort below 4 tries no other form where there is a palette
static unsigned int webp_form_picked(const WebpLosslessCfg *args, WebpImage *image, Color *pixels, Color *tiles)
{
    const int palette = image->room->palette.count != 0u;
    if ((palette && (args->effort < 4u)) || (args->effort == 0u))
    {
        return palette ? WEBP_FORM_PALETTE : WEBP_FORM_PREDICTED;
    }
    unsigned int best = WEBP_FORM_PREDICTED;
    unsigned long long least = ~0ULL;
    for (unsigned int form = palette ? WEBP_FORM_PALETTE : WEBP_FORM_PREDICTED; form < WEBP_FORMS; form += 1u)
    {
        webp_formed(args, image, pixels, tiles, form);
        const unsigned long long bits = webp_image_made(image, 1);
        best = (bits < least) ? form : best;
        least = (bits < least) ? bits : least;
    }
    return best;
}

unsigned long long webp_lossless_bound(const WebpLosslessCfg *args)
{
    // A pixel takes four codes, and the best code of an alphabet takes 9 bits for a symbol at most. The codes and the
    // palette fit the rest
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    const unsigned long long tiles = (unsigned long long)webp_tiles(args->width) * webp_tiles(args->height);
    return (5ULL * (pixels + tiles)) + 8192ULL;
}

unsigned int webp_lossless_put(const WebpLosslessCfg *args)
{
    const unsigned long long count = (unsigned long long)args->width * args->height;
    const unsigned long long tiles_count = (unsigned long long)webp_tiles(args->width) * webp_tiles(args->height);
    // the pixels and their tokens, then the modes of the tiles. A transform can have more pixels than a small image
    const unsigned long long tokens_count = (count > WEBP_COLORS) ? count : WEBP_COLORS;
    const unsigned long long bytes =
        EMBED_SIZEOF(WebpRoom) +
        ((count + tokens_count + tiles_count + (2ULL * WEBP_AFTER)) * (unsigned long long)EMBED_SIZEOF(embed_u32));
    // a side is at most 16383, and the bytes fit a size
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return WEBP_NO_CELL;
    }
    // the cell starts at a multiple of the widest type, and each part of it holds whole words
    WebpRoom *const room = (WebpRoom *)(void *)cell;
    Color *const pixels = (Color *)(void *)(cell + EMBED_SIZEOF(WebpRoom));
    Color *const tiles = pixels + count + WEBP_AFTER;
    embed_u32 *const tokens = tiles + tiles_count + WEBP_AFTER;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = pixels + count, .val = 0, .bytes = WEBP_AFTER * EMBED_SIZEOF(Color));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tiles + tiles_count, .val = 0, .bytes = WEBP_AFTER * EMBED_SIZEOF(Color));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &room->palette, .val = 0, .bytes = EMBED_SIZEOF(room->palette));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = room->groups, .val = 0, .bytes = EMBED_SIZEOF(room->groups));
    webp_room_begun(room);
    webp_palette_read(args, &room->palette);

    WebpBits *const writer = args->writer;
    if (args->headed)
    {
        // The signature, the two sides less 1, and the hint of the alpha. The version of three bits is 0
        webp_bits_put(writer, 0x2fu, 8u);
        webp_bits_put(writer, args->width - 1u, 14u);
        webp_bits_put(writer, args->height - 1u, 14u);
        webp_bits_put(writer, 1u, 4u);
    }
    WebpImage image = {.room = room,
                       .codes = room->codes,
                       .pixels = pixels,
                       .tokens = tokens,
                       .height = args->height,
                       .effort = args->effort};
    const unsigned int form = webp_form_picked(args, &image, pixels, tiles);
    webp_formed(args, &image, pixels, tiles, form);
    webp_transforms_put(args, &image, tiles, form);
    (void)webp_image_made(&image, 1);
    webp_groups_put(writer, &image);
    webp_image_put(writer, &image);
    webp_bits_ended(writer);
    g_platform_guard->buf_release(cell, args->owner);
    return writer->overflow ? WEBP_LARGE : WEBP_WRITTEN;
}
