// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ac3.h: PCM sound written as frames of AC-3, as ETSI TS 102 366 gives them. The sound has 16 bits and two channels.
// Each frame has AC3_SAMPLES samples of each channel and stands alone, and an AVI video holds a row of them (avi.h).
//
// A reader gives the sound AC3_DELAY samples late, as the first block of a stream has no block before it
#ifndef AC3_H
#define AC3_H
#include "embed_dispatch_layout.h"

typedef struct Ac3Cfg Ac3Cfg;

// the samples of a frame in each channel, and those that a reader gives before the first one of the sound
#define AC3_SAMPLES 1536u
#define AC3_DELAY 256u
// the bytes of a frame at most, which one of 640 thousand bits at 32000 samples a second has
#define AC3_FRAME 3840u
// the least and the most thousands of bits in a second for two channels
#define AC3_KBITS_LEAST 96u
#define AC3_KBITS_MOST 640u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define AC3_WRITTEN 0u
#define AC3_RANGE 1u
#define AC3_LARGE 2u

// the bytes of the cell of a stream
unsigned long long ac3_bytes(const Ac3Cfg *args);
// A stream of `rate` samples in a second begun in `cell`. The rate is 32000, 44100 or 48000. `kbits` is one of the
// rates of table 4.13 of the standard, from AC3_KBITS_LEAST on
unsigned int ac3_begun(const Ac3Cfg *args);
// The next `count` samples of each channel at `samples` put into `out` as one frame. The left sample comes before the
// right one. Silence fills a frame with fewer samples than AC3_SAMPLES
unsigned int ac3_frame(const Ac3Cfg *args);

// `cell` has ac3_bytes() bytes at a multiple of 16, and holds the stream between two calls. A write puts its bytes into
// `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct Ac3Cfg
{
    unsigned int rate;
    unsigned int kbits;
    const short *samples;
    unsigned int count;
    void *cell;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*bytes)(const Ac3Cfg *args);
    unsigned int (*begun)(const Ac3Cfg *args);
    unsigned int (*frame)(const Ac3Cfg *args);
} Ac3Ns;
EMBED_TABLE_LAYOUT(Ac3Ns, bytes, begun, frame);
EMBED_TABLE_STORAGE Ac3Ns formats_ac3 EMBED_UNUSED = {
    .bytes = ac3_bytes,
    .begun = ac3_begun,
    .frame = ac3_frame,
};

#endif
