// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_write_setup.c: the three head packets of a Vorbis stream. The third one has the codebooks, the floors and the
// residues of the stream.
//
// The lengths of the codes come from a rule. A value of a book is the rarer the larger it is, and its count falls by
// one factor for each step. The code of Huffman for these counts gives the lengths. The writer then reads its own head
// packets through the reader, and thus both have the same codes
#include "vorbis_write_internal.h"

#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

// the longest code of a book, and the least count of an entry beside a largest one of 1
#define VORBIS_WRITE_RARE 1.0e-7
// the places of the two floors
#define VORBIS_WRITE_SHORT_PLACES 8u
#define VORBIS_WRITE_LONG_PLACES 28u
#define VORBIS_WRITE_BITS_SHORT 7u
#define VORBIS_WRITE_BITS_LONG 10u
// the lines of a part of a residue of a short block and of a long one
#define VORBIS_WRITE_PART_SHORT 16u
#define VORBIS_WRITE_PART_LONG 32u
// a book for each value, whose first one has the number 1
#define VORBIS_WRITE_NONE 0u

const VorbisWriteBook vorbis_write_books[VORBIS_WRITE_BOOKS] = {
    {1u, 256u, 0u, 0u, 1.3}, {1u, 8u, 0u, 0u, 3.0},   {1u, 32u, 0u, 0u, 9.0}, {1u, 128u, 0u, 0u, 30.0},
    {2u, 64u, 0u, 0u, 1.6},  {4u, 81u, 1u, 1u, 0.45}, {4u, 81u, 1u, 1u, 0.9}, {4u, 625u, 2u, 1u, 0.9},
    {2u, 81u, 4u, 1u, 1.8},  {2u, 225u, 7u, 1u, 3.3}, {2u, 81u, 4u, 9u, 1.3}, {2u, 81u, 4u, 81u, 0.8},
    {2u, 81u, 4u, 1u, 12.0}};
const unsigned char vorbis_write_passes[VORBIS_WRITE_CLASSES][3] = {{0u, 0u, 0u},   {6u, 0u, 0u},   {7u, 0u, 0u},
                                                                    {8u, 0u, 0u},   {9u, 0u, 0u},   {10u, 0u, 0u},
                                                                    {11u, 13u, 0u}, {12u, 11u, 13u}};
const short vorbis_write_sizes[VORBIS_WRITE_CLASSES] = {0, 1, 1, 2, 4, 7, 40, VORBIS_WRITE_LINE_MOST};

// The places of the floors, in the order of the packets. Each one takes its line from the two places round it that came
// before, and thus the places with much between them come first
static const unsigned short s_short_places[VORBIS_WRITE_SHORT_PLACES] = {16u, 4u, 48u, 84u, 8u, 28u, 2u, 64u};
static const unsigned short s_long_places[VORBIS_WRITE_LONG_PLACES] = {
    96u,  28u,  288u, 576u, 12u, 56u, 168u, 416u, 4u,  20u,  40u,  76u,  128u, 224u,
    352u, 480u, 760u, 8u,   16u, 24u, 34u,  48u,  66u, 110u, 196u, 256u, 680u, 880u};

void vorbis_bits_put(VorbisLine *line, unsigned int value, unsigned int count)
{
    // at most 7 bits wait, and 32 more fit
    line->value |= (unsigned long long)value << line->count;
    line->count += count;
    while (line->count >= 8u)
    {
        if (line->at < line->room)
        {
            // the mask leaves a byte
            line->out[line->at] = (unsigned char)(line->value & 255ULL);
            line->at += 1ULL;
        }
        else
        {
            line->over = 1;
        }
        line->value >>= 8u;
        line->count -= 8u;
    }
}

unsigned long long vorbis_bits_ended(VorbisLine *line)
{
    if (line->count != 0u)
    {
        vorbis_bits_put(line, 0u, 8u - line->count);
    }
    return line->at;
}

// the kind of a head packet and the name of the codec
static void vorbis_kind_put(VorbisLine *line, unsigned int kind)
{
    static const char s_name[] = "vorbis";
    vorbis_bits_put(line, kind, 8u);
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        // a letter is below 128
        vorbis_bits_put(line, (unsigned char)s_name[at], 8u);
    }
}

// the count of the entry `entry` of `book` beside the others, as the rule at the head of this file gives it
static double vorbis_weight(const VorbisWriteBook *book, unsigned int entry)
{
    // The size of the entry: the sum of its digits. A book of lines has its digits round 0. The choices of a floor have
    // four digits of 4, and the classes of a residue two of 8
    const unsigned int own = (book->entries == 256u) ? VORBIS_WRITE_CHOICES : VORBIS_WRITE_CLASSES;
    const unsigned int base = (book->numbers != 0u)                                   ? ((2u * book->numbers) + 1u)
                              : ((book->entries == 256u) || (book->dimensions == 2u)) ? own
                                                                                      : book->entries;
    unsigned int size = 0u;
    for (unsigned int rest = entry; rest != 0u; rest /= base)
    {
        size += (book->numbers == 0u) ? (rest % base) : 0u;
    }
    unsigned int rest = entry;
    for (unsigned int at = 0u; (book->numbers != 0u) && (at < book->dimensions); at += 1u)
    {
        const unsigned int digit = rest % base;
        size += (digit > book->numbers) ? (digit - book->numbers) : (book->numbers - digit);
        rest /= base;
    }
    // a size is at most 256
    const double weight = arith_exp(-(double)size / book->fall);
    return (weight < VORBIS_WRITE_RARE) ? VORBIS_WRITE_RARE : weight;
}

// The lengths of the codes of `book` into `lengths`, through the code of Huffman. The two rarest nodes join again and
// again, until one stays
static void vorbis_lengths_made(const VorbisWriteBook *book, unsigned char *lengths)
{
    double weights[2u * VORBIS_WRITE_ENTRIES];
    unsigned short parents[2u * VORBIS_WRITE_ENTRIES];
    for (unsigned int at = 0u; at < book->entries; at += 1u)
    {
        weights[at] = vorbis_weight(book, at);
    }
    const unsigned int nodes = (2u * book->entries) - 1u;
    for (unsigned int node = book->entries; node < nodes; node += 1u)
    {
        double joined = 0.0;
        // the walk names the node itself until it finds a node with no parent
        weights[node] = 0.0;
        for (unsigned int turn = 0u; turn < 2u; turn += 1u)
        {
            unsigned int least = node;
            for (unsigned int at = 0u; at < node; at += 1u)
            {
                least = ((weights[at] >= 0.0) && ((least == node) || (weights[at] < weights[least]))) ? at : least;
            }
            joined += weights[least];
            // a node that has a parent has a weight below 0
            weights[least] = -1.0;
            // a node is below 2 * VORBIS_WRITE_ENTRIES
            parents[least] = (unsigned short)node;
        }
        weights[node] = joined;
    }
    for (unsigned int at = 0u; at < book->entries; at += 1u)
    {
        unsigned int length = 0u;
        for (unsigned int node = at; node != (nodes - 1u); node = parents[node])
        {
            length += 1u;
        }
        // the least weight bounds a length far below 32
        lengths[at] = (unsigned char)length;
    }
}

// the whole number `value` as a number of the format: 21 bits, and the power of 2 in 10 bits round 788
static void vorbis_real_put(VorbisLine *line, unsigned int value, unsigned int below)
{
    vorbis_bits_put(line, (below << 31u) | (788u << 21u) | value, 32u);
}

static void vorbis_book_put(VorbisLine *line, const VorbisWriteBook *book)
{
    unsigned char lengths[VORBIS_WRITE_ENTRIES];
    vorbis_lengths_made(book, lengths);
    vorbis_bits_put(line, 0x564342u, 24u);
    vorbis_bits_put(line, book->dimensions, 16u);
    vorbis_bits_put(line, book->entries, 24u);
    // the lengths are in no order, and each entry has one
    vorbis_bits_put(line, 0u, 2u);
    for (unsigned int at = 0u; at < book->entries; at += 1u)
    {
        vorbis_bits_put(line, lengths[at] - 1u, 5u);
    }
    vorbis_bits_put(line, (book->numbers != 0u) ? 1u : 0u, 4u);
    if (book->numbers == 0u)
    {
        return;
    }
    // each value of a vector is one of the same few numbers
    const unsigned int numbers = (2u * book->numbers) + 1u;
    vorbis_real_put(line, book->numbers * book->step, 1u);
    vorbis_real_put(line, book->step, 0u);
    vorbis_bits_put(line, 3u, 4u);
    vorbis_bits_put(line, 0u, 1u);
    for (unsigned int at = 0u; at < numbers; at += 1u)
    {
        vorbis_bits_put(line, at, 4u);
    }
}

// a floor over `count` places of `bits` bits. All its parts have one class of four places
static void vorbis_floor_put(VorbisLine *line, const unsigned short *places, unsigned int count, unsigned int bits)
{
    vorbis_bits_put(line, 1u, 16u);
    const unsigned int parts = count / VORBIS_WRITE_PLACES;
    vorbis_bits_put(line, parts, 5u);
    vorbis_bits_put(line, 0u, 4u * parts);
    vorbis_bits_put(line, VORBIS_WRITE_PLACES - 1u, 3u);
    vorbis_bits_put(line, 2u, 2u);
    vorbis_bits_put(line, VORBIS_WRITE_CHOICE, 8u);
    vorbis_bits_put(line, VORBIS_WRITE_NONE, 8u);
    for (unsigned int choice = 1u; choice < VORBIS_WRITE_CHOICES; choice += 1u)
    {
        vorbis_bits_put(line, VORBIS_WRITE_HEIGHTS + choice, 8u);
    }
    // a height counts two of the 256 steps
    vorbis_bits_put(line, 1u, 2u);
    vorbis_bits_put(line, bits, 4u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        vorbis_bits_put(line, places[at], bits);
    }
}

// a residue over the first `end` lines of all channels side by side, in parts of `part` lines
static void vorbis_residue_put(VorbisLine *line, unsigned int end, unsigned int part)
{
    vorbis_bits_put(line, 2u, 16u);
    vorbis_bits_put(line, 0u, 24u);
    vorbis_bits_put(line, end, 24u);
    vorbis_bits_put(line, part - 1u, 24u);
    vorbis_bits_put(line, VORBIS_WRITE_CLASSES - 1u, 6u);
    vorbis_bits_put(line, VORBIS_WRITE_CLASS, 8u);
    for (unsigned int own = 0u; own < VORBIS_WRITE_CLASSES; own += 1u)
    {
        unsigned int passes = 0u;
        for (unsigned int pass = 0u; pass < 3u; pass += 1u)
        {
            passes |= (vorbis_write_passes[own][pass] != 0u) ? (1u << pass) : 0u;
        }
        // the three low bits, and no high ones
        vorbis_bits_put(line, passes, 3u);
        vorbis_bits_put(line, 0u, 1u);
    }
    for (unsigned int own = 0u; own < VORBIS_WRITE_CLASSES; own += 1u)
    {
        for (unsigned int pass = 0u; (pass < 3u) && (vorbis_write_passes[own][pass] != 0u); pass += 1u)
        {
            vorbis_bits_put(line, vorbis_write_passes[own][pass] - 1u, 8u);
        }
    }
}

// the third packet: the books, the floors, the residues, and the mapping and the mode of each size of a block
static void vorbis_setup_put(VorbisLine *line, unsigned int channels, const unsigned int *lines)
{
    vorbis_kind_put(line, 5u);
    vorbis_bits_put(line, VORBIS_WRITE_BOOKS - 1u, 8u);
    for (unsigned int at = 0u; at < VORBIS_WRITE_BOOKS; at += 1u)
    {
        vorbis_book_put(line, &vorbis_write_books[at]);
    }
    // the transforms of the time, which the format keeps for later
    vorbis_bits_put(line, 0u, 6u);
    vorbis_bits_put(line, 0u, 16u);
    vorbis_bits_put(line, 1u, 6u);
    vorbis_floor_put(line, s_short_places, VORBIS_WRITE_SHORT_PLACES, VORBIS_WRITE_BITS_SHORT);
    vorbis_floor_put(line, s_long_places, VORBIS_WRITE_LONG_PLACES, VORBIS_WRITE_BITS_LONG);
    vorbis_bits_put(line, 1u, 6u);
    vorbis_residue_put(line, lines[0] * channels, VORBIS_WRITE_PART_SHORT);
    vorbis_residue_put(line, lines[1] * channels, VORBIS_WRITE_PART_LONG);
    vorbis_bits_put(line, 1u, 6u);
    for (unsigned int is_long = 0u; is_long < 2u; is_long += 1u)
    {
        // one submap, and one couple where there are two channels
        const unsigned int couples = channels - 1u;
        vorbis_bits_put(line, 0u, 17u);
        vorbis_bits_put(line, couples, 1u);
        // the count of the couples less 1 is 0. The magnitude is the first channel, and the angle the second
        vorbis_bits_put(line, (couples != 0u) ? (1u << 9u) : 0u, 10u * couples);
        vorbis_bits_put(line, 0u, 2u);
        vorbis_bits_put(line, 0u, 8u);
        vorbis_bits_put(line, is_long, 8u);
        vorbis_bits_put(line, is_long, 8u);
    }
    vorbis_bits_put(line, 1u, 6u);
    for (unsigned int is_long = 0u; is_long < 2u; is_long += 1u)
    {
        vorbis_bits_put(line, is_long, 1u);
        vorbis_bits_put(line, 0u, 32u);
        vorbis_bits_put(line, is_long, 8u);
    }
    vorbis_bits_put(line, 1u, 1u);
}

unsigned int vorbis_heads_put(const VorbisWriteCfg *args, const unsigned int *lines)
{
    unsigned long long at = 0ULL;
    int over = 0;
    for (unsigned int packet = 0u; packet < 3u; packet += 1u)
    {
        VorbisLine line = {.out = args->out + at, .room = args->room - at};
        if (packet == 0u)
        {
            vorbis_kind_put(&line, 1u);
            vorbis_bits_put(&line, 0u, 32u);
            vorbis_bits_put(&line, args->channels, 8u);
            vorbis_bits_put(&line, args->rate, 32u);
            // the bits of a second, which the stream does not promise
            vorbis_bits_put(&line, 0u, 32u);
            vorbis_bits_put(&line, 0u, 32u);
            vorbis_bits_put(&line, 0u, 32u);
            // the two sizes of a block as powers of 2
            vorbis_bits_put(&line, vorbis_width(VORBIS_WRITE_SHORT) - 1u, 4u);
            vorbis_bits_put(&line, vorbis_width(VORBIS_WRITE_LONG) - 1u, 4u);
            vorbis_bits_put(&line, 1u, 1u);
        }
        else if (packet == 1u)
        {
            // the name of the writer, and no comments
            static const char s_writer[] = "export";
            vorbis_kind_put(&line, 3u);
            vorbis_bits_put(&line, 6u, 32u);
            for (unsigned int letter = 0u; letter < 6u; letter += 1u)
            {
                // a letter is below 128
                vorbis_bits_put(&line, (unsigned char)s_writer[letter], 8u);
            }
            vorbis_bits_put(&line, 0u, 32u);
            vorbis_bits_put(&line, 1u, 1u);
        }
        else
        {
            vorbis_setup_put(&line, args->channels, lines);
        }
        // a head packet is far below 4 GiB
        args->packets[packet] = (unsigned int)vorbis_bits_ended(&line);
        at += args->packets[packet];
        over |= line.over;
    }
    return over ? VORBIS_LARGE : VORBIS_WRITTEN;
}
