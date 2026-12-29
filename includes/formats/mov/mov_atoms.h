// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mov_atoms.h: the writer of the atoms of a QuickTime file, which an MP4 file has too under the name of boxes. An atom
// is its size, its name and its data (mov.c, mp4.c)
#ifndef MOV_ATOMS_H
#define MOV_ATOMS_H
#include "embed_dispatch_layout.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// a whole number with 16 bits after the point, and the density of 72 dots to the inch in it
#define MOV_ONE 0x00010000u
#define MOV_DENSITY 0x00480000u

// where the next bytes of an atom go
typedef struct
{
    unsigned char *out;
    unsigned long long at;
} MovLine;

EMBED_INLINE void mov_word(MovLine *line, unsigned int value)
{
    line->at +=
        EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value, .width = MMGR_ENDIAN_32);
}

EMBED_INLINE void mov_half(MovLine *line, unsigned int value)
{
    line->at +=
        EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value, .width = MMGR_ENDIAN_16);
}

// the four letters of a name
EMBED_INLINE void mov_name(MovLine *line, const char *name)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = name, .bytes = 4u);
    line->at += 4ULL;
}

EMBED_INLINE void mov_zeros(MovLine *line, unsigned int bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = line->out + line->at, .val = 0, .bytes = bytes);
    line->at += bytes;
}

// the atom `name` begun. The answer is its place, for its end
EMBED_INLINE unsigned long long mov_begun(MovLine *line, const char *name)
{
    const unsigned long long place = line->at;
    mov_word(line, 0u);
    mov_name(line, name);
    return place;
}

// the atom at `place` ended, with its size put at its start
EMBED_INLINE void mov_ended(const MovLine *line, unsigned long long place)
{
    // the description of a track is far below 4 GiB
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + place, .val = line->at - place,
                     .width = MMGR_ENDIAN_32);
}

// the matrix that leaves an image as it is, whose last number has 30 bits after the point
EMBED_INLINE void mov_matrix(MovLine *line)
{
    for (unsigned int place = 0u; place < 9u; place += 1u)
    {
        mov_word(line, (place == 8u) ? 0x40000000u : (((place % 4u) == 0u) ? MOV_ONE : 0u));
    }
}

#endif
