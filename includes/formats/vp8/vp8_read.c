// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8_read.c: a key frame of VP8 read into a raster, as RFC 6386 gives it. The first partition has the header and the
// modes of each macroblock. The others have the tokens, and the rows of the macroblocks take them in turn.
//
// Each macroblock takes its prediction from the pixels round it, and then its differences. The filter of the edges goes
// over the frame after the last macroblock, because a prediction reads pixels with no filter. Last, the three planes
// become colors (vp8_filter.c, vp8_colors.c).
//
// A frame comes from outside the program. A size in its header stays inside its bytes, and a read past the end of a
// partition gives zeros. The frame is then not whole, and the call refuses it
#include "vp8.h"

#include "../../platform/platform.h"
#include "../../platform/platform_pool.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "vp8_internal.h"
#include "vp8_tables.h"

// the partitions of tokens at most, and the bytes of the size of one
#define VP8_PARTS 8u
#define VP8_PART_BYTES 3ULL
// the segments of a frame, and the chances of the tree that gives a macroblock its segment
#define VP8_SEGMENTS 4u
#define VP8_SEGMENT_CHANCES 3u
// the most strength of the filter, and the last step of the quantizer for the first coefficient of chroma
#define VP8_STRENGTH_MOST 63
#define VP8_CHROMA_STEP_MOST 117
// an even chance of a bit
#define VP8_EVEN_CHANCE 128u

// The two steps of a kind of block: that of its first coefficient, and that of the others
typedef struct
{
    int luma[2];
    int firsts[2];
    int chroma[2];
} Vp8ReadSteps;

// A frame in work. `first` reads the header and the modes, and `parts` the tokens. `made` has the planes. `above` has
// for each column of macroblocks which columns of blocks end in a block with a token, and `left` the same for the rows.
// `modes` has the mode of the block over each column of blocks, and `sides` that to the left of each row.
//
// Then come the segments. `absolute` is 1 where their steps and strengths stand for those of the frame, and else they
// add to them. Then come the settings of the filter. `edges` has the strength of each macroblock
typedef struct
{
    unsigned int across;
    unsigned int down;
    Vp8Reader first;
    Vp8Reader parts[VP8_PARTS];
    unsigned int parts_count;
    Vp8Plane made[3];
    unsigned char *above;
    unsigned char left[VP8_FULLS];
    unsigned char *modes;
    unsigned char sides[4];
    unsigned int segmented;
    unsigned int mapped;
    unsigned int absolute;
    int segment_steps[VP8_SEGMENTS];
    int segment_strengths[VP8_SEGMENTS];
    unsigned int segment_chances[VP8_SEGMENT_CHANCES];
    unsigned int simple;
    int strength;
    unsigned int sharpness;
    unsigned int shifted;
    int shift_whole;
    int shift_blocks;
    Vp8ReadSteps steps[VP8_SEGMENTS];
    unsigned int skips;
    unsigned int skip_chance;
    Vp8Chances chances;
    Vp8Edge *edges;
} Vp8Read;

// A macroblock in work: its place, its segment and its modes, and the first pixel of each plane. `coefficients` has
// those of its blocks, and `full` is 1 for each block that has some
typedef struct
{
    unsigned int x;
    unsigned int y;
    unsigned int segment;
    unsigned int mode;
    unsigned int chroma;
    unsigned char blocks[16];
    short coefficients[VP8_BLOCKS][16];
    unsigned char full[VP8_BLOCKS];
} Vp8ReadMacro;

// the number of `count` bits of the header, with its sign after it
static int vp8_signed_read(Vp8Reader *reader, unsigned int count)
{
    // a number of the header has 7 bits at most
    const int size = (int)vp8_number_read(reader, count);
    return (vp8_bit_read(reader, VP8_EVEN_CHANCE) != 0u) ? -size : size;
}

// the same where the bit before it says that it is there, and else 0
static int vp8_change_read(Vp8Reader *reader, unsigned int count)
{
    return (vp8_bit_read(reader, VP8_EVEN_CHANCE) != 0u) ? vp8_signed_read(reader, count) : 0;
}

// the segments of the header
static void vp8_segments_read(Vp8Read *frame)
{
    Vp8Reader *const reader = &frame->first;
    for (unsigned int at = 0u; at < VP8_SEGMENT_CHANCES; at += 1u)
    {
        frame->segment_chances[at] = 255u;
    }
    frame->segmented = vp8_number_read(reader, 1u);
    if (frame->segmented == 0u)
    {
        return;
    }
    frame->mapped = vp8_number_read(reader, 1u);
    if (vp8_number_read(reader, 1u) != 0u)
    {
        frame->absolute = vp8_number_read(reader, 1u);
        for (unsigned int at = 0u; at < VP8_SEGMENTS; at += 1u)
        {
            frame->segment_steps[at] = vp8_change_read(reader, 7u);
        }
        for (unsigned int at = 0u; at < VP8_SEGMENTS; at += 1u)
        {
            frame->segment_strengths[at] = vp8_change_read(reader, 6u);
        }
    }
    for (unsigned int at = 0u; (frame->mapped != 0u) && (at < VP8_SEGMENT_CHANCES); at += 1u)
    {
        frame->segment_chances[at] = (vp8_number_read(reader, 1u) != 0u) ? vp8_number_read(reader, 8u) : 255u;
    }
}

// The settings of the filter of the header. A key frame has no other frame to predict from, and thus only the first
// change of each list is for it
static void vp8_filter_read(Vp8Read *frame)
{
    Vp8Reader *const reader = &frame->first;
    frame->simple = vp8_number_read(reader, 1u);
    // the strength has 6 bits
    frame->strength = (int)vp8_number_read(reader, 6u);
    frame->sharpness = vp8_number_read(reader, 3u);
    frame->shifted = vp8_number_read(reader, 1u);
    if ((frame->shifted == 0u) || (vp8_number_read(reader, 1u) == 0u))
    {
        return;
    }
    int changes[8];
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        changes[at] = vp8_change_read(reader, 6u);
    }
    frame->shift_whole = changes[0];
    frame->shift_blocks = changes[4];
}

// `value` between 0 and `most`
static int vp8_held(int value, int most)
{
    return (value < 0) ? 0 : ((value > most) ? most : value);
}

// the steps of the quantizer of each segment, from the header
static void vp8_steps_read(Vp8Read *frame)
{
    Vp8Reader *const reader = &frame->first;
    const int last = (int)VP8_STEPS - 1;
    // the step has 7 bits
    const int step = (int)vp8_number_read(reader, 7u);
    // the first coefficient of luma, both of the firsts, and both of chroma
    int changes[5];
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        changes[at] = vp8_change_read(reader, 4u);
    }
    for (unsigned int at = 0u; at < VP8_SEGMENTS; at += 1u)
    {
        const int own = (frame->segmented != 0u) ? frame->segment_steps[at] : 0;
        const int base = (frame->absolute != 0u) ? own : (step + own);
        const int rest = (int)s_vp8_ac[vp8_held(base + changes[2], last)] * 155 / 100;
        frame->steps[at] = (Vp8ReadSteps){
            .luma = {(int)s_vp8_dc[vp8_held(base + changes[0], last)], (int)s_vp8_ac[vp8_held(base, last)]},
            .firsts = {(int)s_vp8_dc[vp8_held(base + changes[1], last)] * 2, (rest < 8) ? 8 : rest},
            .chroma = {(int)s_vp8_dc[vp8_held(base + changes[3], VP8_CHROMA_STEP_MOST)],
                       (int)s_vp8_ac[vp8_held(base + changes[4], last)]}};
    }
}

// The partitions of tokens in the `size` bytes at `bytes`, after the sizes of all but the last. 1, or 0 where the sizes
// go past the bytes
static int vp8_parts_begun(Vp8Read *frame, const unsigned char *bytes, unsigned long long size)
{
    const unsigned long long sizes = (frame->parts_count - 1ULL) * VP8_PART_BYTES;
    if (size < sizes)
    {
        return 0;
    }
    unsigned long long at = sizes;
    for (unsigned int part = 0u; part < frame->parts_count; part += 1u)
    {
        const unsigned long long left = size - at;
        const unsigned char *const head = bytes + (part * VP8_PART_BYTES);
        const int last = (part + 1u) == frame->parts_count;
        // each byte widens before its shift
        const unsigned long long own =
            last ? left : (head[0] | ((unsigned long long)head[1] << 8u) | ((unsigned long long)head[2] << 16u));
        if (own > left)
        {
            return 0;
        }
        vp8_reader_begun(&frame->parts[part], bytes + at, own);
        at += own;
    }
    return 1;
}

// The header of the frame from the first partition, then the partitions of tokens at `rest`. 1, or 0 where those do not
// fit the bytes
static int vp8_header_read(Vp8Read *frame, const unsigned char *rest, unsigned long long rest_bytes)
{
    Vp8Reader *const reader = &frame->first;
    // the color space, and whether a pixel can pass its range. The read holds each pixel in its range always
    (void)vp8_number_read(reader, 2u);
    vp8_segments_read(frame);
    vp8_filter_read(frame);
    frame->parts_count = 1u << vp8_number_read(reader, 2u);
    vp8_steps_read(frame);
    // whether the chances stay for the next frame
    (void)vp8_number_read(reader, 1u);
    unsigned char *const chances = &frame->chances.chances[0][0][0][0];
    const unsigned char *const updates = &s_vp8_updates[0][0][0][0];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chances, .src = s_vp8_tokens, .bytes = EMBED_SIZEOF(frame->chances));
    for (unsigned int at = 0u; at < EMBED_SIZEOF(frame->chances); at += 1u)
    {
        if (vp8_bit_read(reader, updates[at]) != 0u)
        {
            // the chance has 8 bits
            chances[at] = (unsigned char)vp8_number_read(reader, 8u);
        }
    }
    frame->skips = vp8_number_read(reader, 1u);
    frame->skip_chance = (frame->skips != 0u) ? vp8_number_read(reader, 8u) : 0u;
    return vp8_parts_begun(frame, rest, rest_bytes);
}

// the mode of a block of 4 by 4 pixels, by the tree of section 11.2 with the chances `chances`
static unsigned int vp8_block_mode_read(Vp8Reader *reader, const unsigned char *chances)
{
    static const unsigned char s_first[3] = {VP8_BLOCK_DC, VP8_BLOCK_MOTION, VP8_BLOCK_ABOVE};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (vp8_bit_read(reader, chances[at]) == 0u)
        {
            return s_first[at];
        }
    }
    if (vp8_bit_read(reader, chances[3]) == 0u)
    {
        if (vp8_bit_read(reader, chances[4]) == 0u)
        {
            return VP8_BLOCK_LEFT;
        }
        return (vp8_bit_read(reader, chances[5]) == 0u) ? VP8_BLOCK_RIGHT_DOWN : VP8_BLOCK_VERTICAL_RIGHT;
    }
    if (vp8_bit_read(reader, chances[6]) == 0u)
    {
        return VP8_BLOCK_LEFT_DOWN;
    }
    if (vp8_bit_read(reader, chances[7]) == 0u)
    {
        return VP8_BLOCK_VERTICAL_LEFT;
    }
    return (vp8_bit_read(reader, chances[8]) == 0u) ? VP8_BLOCK_HORIZONTAL_DOWN : VP8_BLOCK_HORIZONTAL_UP;
}

// The segment, the skip and the modes of the macroblock `macro` read. The answer is 1 where it has no tokens
static unsigned int vp8_modes_read(Vp8Read *frame, Vp8ReadMacro *macro)
{
    Vp8Reader *const reader = &frame->first;
    unsigned char *const above = &frame->modes[macro->x * 4u];
    macro->segment = 0u;
    if (frame->mapped != 0u)
    {
        const unsigned int high = vp8_bit_read(reader, frame->segment_chances[0]);
        macro->segment = (2u * high) + vp8_bit_read(reader, frame->segment_chances[1u + high]);
    }
    const unsigned int skip = (frame->skips != 0u) ? vp8_bit_read(reader, frame->skip_chance) : 0u;
    macro->mode = VP8_MODE_BLOCKS;
    if (vp8_bit_read(reader, s_vp8_luma_modes[0]) != 0u)
    {
        const unsigned int high = vp8_bit_read(reader, s_vp8_luma_modes[1]);
        macro->mode = (2u * high) + vp8_bit_read(reader, s_vp8_luma_modes[2u + high]);
        const unsigned char stands = s_vp8_stands[macro->mode];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = above, .val = stands, .bytes = 4u);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->sides, .val = stands, .bytes = 4u);
    }
    for (unsigned int block = 0u; (macro->mode == VP8_MODE_BLOCKS) && (block < 16u); block += 1u)
    {
        unsigned char *const over = &above[block % 4u];
        unsigned char *const side = &frame->sides[block / 4u];
        // a mode is below VP8_BLOCK_MODES
        const unsigned char mode = (unsigned char)vp8_block_mode_read(reader, s_vp8_block_modes[*over][*side]);
        macro->blocks[block] = mode;
        *over = mode;
        *side = mode;
    }
    macro->chroma = VP8_MODE_DC;
    if (vp8_bit_read(reader, s_vp8_chroma_modes[0]) != 0u)
    {
        macro->chroma = VP8_MODE_ABOVE;
        if (vp8_bit_read(reader, s_vp8_chroma_modes[1]) != 0u)
        {
            macro->chroma = (vp8_bit_read(reader, s_vp8_chroma_modes[2]) != 0u) ? VP8_MODE_MOTION : VP8_MODE_LEFT;
        }
    }
    return skip;
}

// The tokens of the block `block` read into the coefficients of `macro`, with the marks of the block over it and of the
// block to its left. The answer is 1 where the block has a token
static unsigned int vp8_tokens_read(const Vp8Read *frame, Vp8Reader *reader, Vp8ReadMacro *macro, unsigned int block,
                                    unsigned int kind, const int *steps, unsigned char *over, unsigned char *side)
{
    // two marks of 0 or 1
    const unsigned int context = (unsigned int)*over + *side;
    const unsigned int first = (kind == VP8_LUMA_REST) ? 1u : 0u;
    const unsigned int end = vp8_block_read(reader, &frame->chances, kind, context, steps, macro->coefficients[block]);
    const unsigned int full = (end > first) ? 1u : 0u;
    // the mark is 0 or 1
    macro->full[block] = (unsigned char)full;
    *over = (unsigned char)full;
    *side = (unsigned char)full;
    return full;
}

// The tokens of `macro` read. The answer is 1 where a block of it has a token
static unsigned int vp8_macro_tokens_read(Vp8Read *frame, Vp8ReadMacro *macro)
{
    Vp8Reader *const reader = &frame->parts[macro->y % frame->parts_count];
    const Vp8ReadSteps *const steps = &frame->steps[macro->segment];
    unsigned char *const above = &frame->above[macro->x * VP8_FULLS];
    unsigned char *const left = frame->left;
    unsigned int any = 0u;
    unsigned int kind = VP8_LUMA_WHOLE;
    if (macro->mode != VP8_MODE_BLOCKS)
    {
        kind = VP8_LUMA_REST;
        any = vp8_tokens_read(frame, reader, macro, VP8_FIRSTS, VP8_LUMA_FIRST, steps->firsts, &above[VP8_FULL_FIRSTS],
                              &left[VP8_FULL_FIRSTS]);
    }
    for (unsigned int block = 0u; block < 16u; block += 1u)
    {
        any |= vp8_tokens_read(frame, reader, macro, block, kind, steps->luma, &above[block % 4u], &left[block / 4u]);
    }
    for (unsigned int block = 0u; block < 8u; block += 1u)
    {
        const unsigned int plane = 4u + (2u * (block / 4u));
        any |= vp8_tokens_read(frame, reader, macro, 16u + block, VP8_CHROMA, steps->chroma,
                               &above[plane + (block % 2u)], &left[plane + ((block % 4u) / 2u)]);
    }
    if (macro->mode != VP8_MODE_BLOCKS)
    {
        short firsts[16];
        vp8_firsts_backward(macro->coefficients[VP8_FIRSTS], firsts);
        for (unsigned int block = 0u; block < 16u; block += 1u)
        {
            macro->coefficients[block][0] = firsts[block];
            macro->full[block] |= (firsts[block] != 0) ? 1u : 0u;
        }
    }
    return any;
}

// the 4 by 4 pixels at `to` from the prediction `guess` and the block `block` of `macro`
static void vp8_block_put_back(const Vp8ReadMacro *macro, unsigned int block, const unsigned char *guess,
                               unsigned char *to, unsigned int stride)
{
    if (macro->full[block] != 0u)
    {
        vp8_backward(macro->coefficients[block], guess, to, stride);
        return;
    }
    for (unsigned int row = 0u; row < 4u; row += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to + ((unsigned long long)row * stride),
                   .src = &guess[row * VP8_MACRO], .bytes = 4u);
    }
}

// the first pixel of `macro` in the plane `plane` of the frame
static unsigned char *vp8_macro_pixels(const Vp8Read *frame, const Vp8ReadMacro *macro, unsigned int plane)
{
    const unsigned int side = (plane == 0u) ? VP8_MACRO : VP8_HALF;
    return frame->made[plane].pixels + ((unsigned long long)macro->y * side * frame->made[plane].stride) +
           ((unsigned long long)macro->x * side);
}

// the pixels of the macroblock `macro` in each plane
static void vp8_macro_put_back(const Vp8Read *frame, const Vp8ReadMacro *macro)
{
    unsigned char guess[VP8_MACRO * VP8_MACRO];
    // a comparison gives 0 or 1
    const int above = macro->y != 0u;
    const int left = macro->x != 0u;
    const unsigned int stride = frame->made[0].stride;
    unsigned char *const luma = vp8_macro_pixels(frame, macro, 0u);
    if (macro->mode != VP8_MODE_BLOCKS)
    {
        vp8_part_predicted(guess, luma, stride, VP8_MACRO, macro->mode, above, left);
    }
    for (unsigned int block = 0u; block < 16u; block += 1u)
    {
        const unsigned int column = block % 4u;
        const unsigned int row = block / 4u;
        unsigned char *const to = luma + ((unsigned long long)row * 4ULL * stride) + (4u * column);
        const unsigned char *from = &guess[(row * 4u * VP8_MACRO) + (4u * column)];
        if (macro->mode == VP8_MODE_BLOCKS)
        {
            // the blocks at the right edge all read the row over the macroblock
            const unsigned char *const beyond = (column == 3u) ? (luma - stride + VP8_MACRO) : (to - stride + 4);
            vp8_block_predicted(guess, to, stride, beyond, macro->blocks[block]);
            from = guess;
        }
        vp8_block_put_back(macro, block, from, to, stride);
    }
    for (unsigned int plane = 1u; plane < 3u; plane += 1u)
    {
        const unsigned int half = frame->made[plane].stride;
        unsigned char *const chroma = vp8_macro_pixels(frame, macro, plane);
        vp8_part_predicted(guess, chroma, half, VP8_HALF, macro->chroma, above, left);
        for (unsigned int block = 0u; block < 4u; block += 1u)
        {
            const unsigned int column = 4u * (block % 2u);
            const unsigned int row = 4u * (block / 2u);
            vp8_block_put_back(macro, 12u + (4u * plane) + block, &guess[(row * VP8_MACRO) + column],
                               chroma + ((unsigned long long)row * half) + column, half);
        }
    }
}

// the strength of the filter of `macro`, and whether the edges inside it have one
static Vp8Edge vp8_edge_of(const Vp8Read *frame, const Vp8ReadMacro *macro, unsigned int any)
{
    const int blocks = macro->mode == VP8_MODE_BLOCKS;
    const int own = (frame->segmented != 0u) ? frame->segment_strengths[macro->segment] : 0;
    int strength = vp8_held((frame->absolute != 0u) ? own : (frame->strength + own), VP8_STRENGTH_MOST);
    if (frame->shifted != 0u)
    {
        strength = vp8_held(strength + frame->shift_whole + (blocks ? frame->shift_blocks : 0), VP8_STRENGTH_MOST);
    }
    // a frame with no strength has no filter, whatever a segment says
    strength = (frame->strength == 0) ? 0 : strength;
    // the strength is 0 to 63
    return (Vp8Edge){.strength = (unsigned char)strength, .inner = (blocks || (any != 0u)) ? 1u : 0u};
}

// each macroblock of the frame read, and its pixels put into the planes
static void vp8_macros_read(Vp8Read *frame)
{
    const unsigned int stride = frame->made[0].stride;
    Vp8ReadMacro macro;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->above, .val = 0u, .bytes = (embed_word)frame->across * VP8_FULLS);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->modes, .val = VP8_BLOCK_DC,
               .bytes = (embed_word)frame->across * 4u);
    for (unsigned int y = 0u; y < frame->down; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->left, .val = 0u, .bytes = VP8_FULLS);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->sides, .val = VP8_BLOCK_DC, .bytes = 4u);
        for (unsigned int x = 0u; x < frame->across; x += 1u)
        {
            macro.x = x;
            macro.y = y;
            const unsigned int skip = vp8_modes_read(frame, &macro);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = macro.full, .val = 0u, .bytes = VP8_BLOCKS);
            unsigned int any = 0u;
            if (skip != 0u)
            {
                // the mark of the firsts stays where the macroblock has none of them
                const unsigned int marks = (macro.mode != VP8_MODE_BLOCKS) ? VP8_FULLS : VP8_FULL_FIRSTS;
                EMBED_CALL(memor.set, MemoriaCfg, .dst = &frame->above[x * VP8_FULLS], .val = 0u, .bytes = marks);
                EMBED_CALL(memor.set, MemoriaCfg, .dst = frame->left, .val = 0u, .bytes = marks);
            }
            else
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = macro.coefficients, .val = 0u,
                           .bytes = EMBED_SIZEOF(macro.coefficients));
                any = vp8_macro_tokens_read(frame, &macro);
            }
            vp8_macro_put_back(frame, &macro);
            frame->edges[((unsigned long long)y * frame->across) + x] = vp8_edge_of(frame, &macro, any);
        }
        // the four pixels past the last row of the macroblocks are its last pixel again
        unsigned char *const last = frame->made[0].pixels +
                                    (((((unsigned long long)y + 1ULL) * VP8_MACRO) - 1ULL) * stride) +
                                    ((unsigned long long)frame->across * VP8_MACRO);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = last, .val = last[-1], .bytes = 4u);
    }
}

unsigned int vp8_sized(const Vp8Cfg *args)
{
    const unsigned char *const bytes = args->coded;
    if (args->coded_bytes < VP8_HEAD_BYTES)
    {
        return VP8_UNREAD;
    }
    // the low bit is 0 for a key frame, and the next three are the version of the format, 3 at most
    const int key = ((bytes[0] & 1u) == 0u) && (((bytes[0] >> 1u) & 7u) <= 3u);
    if (!key || (bytes[3] != 0x9du) || (bytes[4] != 0x01u) || (bytes[5] != 0x2au))
    {
        return VP8_UNREAD;
    }
    // a side has 14 bits, and the two bits over it ask the program to scale the picture
    *args->width_out =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 6u, .width = MMGR_ENDIAN_16) & 0x3fffu;
    *args->height_out =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + 8u, .width = MMGR_ENDIAN_16) & 0x3fffu;
    return ((*args->width_out != 0u) && (*args->height_out != 0u)) ? VP8_READ : VP8_UNREAD;
}

unsigned int vp8_read(const Vp8Cfg *args)
{
    unsigned int width = 0u;
    unsigned int height = 0u;
    if (EMBED_CALL(vp8_sized, Vp8Cfg, .coded = args->coded, .coded_bytes = args->coded_bytes, .width_out = &width,
                   .height_out = &height) != VP8_READ)
    {
        return VP8_UNREAD;
    }
    if ((width != args->picture->width) || (height != args->picture->height))
    {
        return VP8_LARGE;
    }
    const unsigned char *const bytes = args->coded;
    // the size of the first partition has 19 bits after the 5 bits of the kind of the frame
    const unsigned long long first = ((unsigned long long)bytes[0] >> 5u) | ((unsigned long long)bytes[1] << 3u) |
                                     ((unsigned long long)bytes[2] << 11u);
    const unsigned long long left = args->coded_bytes - VP8_HEAD_BYTES;
    if (first > left)
    {
        return VP8_UNREAD;
    }
    const unsigned int across = (width + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned int down = (height + VP8_MACRO - 1u) / VP8_MACRO;
    const unsigned int wide = across * VP8_MACRO;
    const unsigned int high = down * VP8_MACRO;
    // the work, the planes, the contexts, the modes over each column and the strengths
    const unsigned long long luma = ((unsigned long long)wide + VP8_BORDER) * (high + 1ULL);
    const unsigned long long chroma = ((wide / 2ULL) + VP8_BORDER) * ((high / 2ULL) + 1ULL);
    const unsigned long long room = EMBED_SIZEOF(Vp8Read) + luma + (2ULL * chroma) +
                                    ((unsigned long long)across * (VP8_FULLS + 4ULL)) +
                                    ((unsigned long long)across * down * EMBED_SIZEOF(Vp8Edge));
    // a side is at most 16383, and the bytes fit a size
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc((embed_word)room, args->owner);
    if (cell == EMBED_NULL)
    {
        return VP8_NO_CELL;
    }
    // the cell starts at a multiple of the widest type
    Vp8Read *const frame = (Vp8Read *)(void *)cell;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = frame, .val = 0u, .bytes = EMBED_SIZEOF(*frame));
    frame->across = across;
    frame->down = down;
    unsigned char *next = cell + EMBED_SIZEOF(Vp8Read);
    vp8_plane_begun(&frame->made[0], next, wide, high);
    next += luma;
    vp8_plane_begun(&frame->made[1], next, wide / 2u, high / 2u);
    next += chroma;
    vp8_plane_begun(&frame->made[2], next, wide / 2u, high / 2u);
    next += chroma;
    frame->above = next;
    next += (unsigned long long)across * VP8_FULLS;
    frame->modes = next;
    next += (unsigned long long)across * 4ULL;
    // a strength is two bytes, and has no place to keep
    frame->edges = (Vp8Edge *)(void *)next;
    vp8_reader_begun(&frame->first, bytes + VP8_HEAD_BYTES, first);
    int whole = vp8_header_read(frame, bytes + VP8_HEAD_BYTES + first, left - first);
    if (whole)
    {
        vp8_macros_read(frame);
        whole = !vp8_reader_past(&frame->first);
        for (unsigned int part = 0u; part < frame->parts_count; part += 1u)
        {
            whole = whole && !vp8_reader_past(&frame->parts[part]);
        }
    }
    if (whole)
    {
        vp8_filtered(frame->made, frame->edges, across, down, frame->simple, frame->sharpness, 0u);
        vp8_colored(frame->made, args->picture);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return whole ? VP8_READ : VP8_UNREAD;
}
