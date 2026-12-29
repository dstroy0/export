// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_write_internal.h: what vorbis_write_setup.c and vorbis_write.c share: the bits of a packet, the parts of the
// setup of each stream, and the codes of its books
#ifndef VORBIS_WRITE_INTERNAL_H
#define VORBIS_WRITE_INTERNAL_H
#include "vorbis_internal.h"
#include "vorbis_write.h"

// the samples of a short block and of a long one
#define VORBIS_WRITE_SHORT 256u
#define VORBIS_WRITE_LONG 2048u
// The books of a stream: the choices of a part of a floor, its three sizes of values, and the classes of a residue.
// Then come the books of the lines, and the two books of the high digits
#define VORBIS_WRITE_BOOKS 13u
#define VORBIS_WRITE_CHOICE 0u
#define VORBIS_WRITE_HEIGHTS 1u
#define VORBIS_WRITE_CLASS 4u
#define VORBIS_WRITE_LINES 5u
// the most entries of a book, and of all books
#define VORBIS_WRITE_ENTRIES 625u
#define VORBIS_WRITE_CODES 2048u
// the places of a part of a floor, the choices of each place, and the heights of a floor
#define VORBIS_WRITE_PLACES 4u
#define VORBIS_WRITE_CHOICES 4u
#define VORBIS_WRITE_RANGE 128
#define VORBIS_WRITE_RANGE_BITS 7u
// the classes of a residue, and the parts that one code gives the classes of
#define VORBIS_WRITE_CLASSES 8u
#define VORBIS_WRITE_WORDS 2u
// the most size of a line in steps of its floor: three digits of 9 each side of 0
#define VORBIS_WRITE_LINE_MOST 364

// the bits of a packet in work, low bit first
typedef struct
{
    unsigned char *out;
    unsigned long long room;
    unsigned long long at;
    unsigned long long value;
    unsigned int count;
    int over;
} VorbisLine;

// One book of the stream: the values of a vector, and its entries. `numbers` is the count of the numbers on each side
// of 0, or 0 for a book of whole values. `step` is what a number stands for. `fall` says how fast the count of a value
// falls with its size
typedef struct
{
    unsigned int dimensions;
    unsigned int entries;
    unsigned int numbers;
    unsigned int step;
    double fall;
} VorbisWriteBook;

extern const VorbisWriteBook vorbis_write_books[VORBIS_WRITE_BOOKS];
// The books of each class of a residue in the order of their passes, less 1, or 0 for no more. Then the most size of a
// line in each class
extern const unsigned char vorbis_write_passes[VORBIS_WRITE_CLASSES][3];
extern const short vorbis_write_sizes[VORBIS_WRITE_CLASSES];

// the low `count` bits of `value`, 32 at most
void vorbis_bits_put(VorbisLine *line, unsigned int value, unsigned int count);
// the last bits of the packet, with zeros up to a byte. The answer is the bytes of the packet
unsigned long long vorbis_bits_ended(VorbisLine *line);
// The three head packets into `out` one after another, with their bytes into `packets`. `lines` is the lines that a
// short block and a long one code. The answer is VORBIS_WRITTEN or VORBIS_LARGE
unsigned int vorbis_heads_put(const VorbisWriteCfg *args, const unsigned int *lines);

#endif
