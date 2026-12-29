// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// prores.h: a raster written as a frame of ProRes 4444, as SMPTE RDD 36 gives it. The frame has each color at the full
// size, and an alpha with no loss. Each frame stands alone, and a video editor can thus cut between any two. A
// QuickTime file has a row of them (prores.c, mov.h)
#ifndef PRORES_H
#define PRORES_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct ProresCfg ProresCfg;

// the most pixels of a side of a frame, and the most quality
#define PRORES_SIDE 16384u
#define PRORES_QUALITY_MOST 100u

// The answers of a write. Its bytes are there, a value is outside its range, or the bytes fit neither the room nor the
// format. The last one is no cell for the work
#define PRORES_WRITTEN 0u
#define PRORES_RANGE 1u
#define PRORES_LARGE 2u
#define PRORES_NO_CELL 3u

// the bytes that a frame of `width` by `height` takes at most, 0 where a side is 0 or past PRORES_SIDE
unsigned long long prores_bound(const ProresCfg *args);
// The raster, whose colors are straight, put into `out` as a frame. `quality` is 0 to PRORES_QUALITY_MOST. A clear
// pixel takes a color near it, as its own does not show. The colors that a reader makes of the frame go into `shown`
// where that is there, and it can be the raster itself. The call takes its cell from `owner` and gives it back
unsigned int prores_frame(const ProresCfg *args);

// The write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct ProresCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    const Raster *shown;
    unsigned int quality;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned long long (*bound)(const ProresCfg *args);
    unsigned int (*frame)(const ProresCfg *args);
} ProresNs;
EMBED_TABLE_LAYOUT(ProresNs, bound, frame);
EMBED_TABLE_STORAGE ProresNs formats_prores EMBED_UNUSED = {
    .bound = prores_bound,
    .frame = prores_frame,
};

#endif
