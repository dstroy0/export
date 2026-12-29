// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// flac.h: PCM sound written as frames of FLAC, as RFC 9639 gives them. A reader gets each sample back with no loss. The
// sound has 16 bits and two channels. An MP4 video holds a row of such frames, with the setup before them (mp4.h)
#ifndef FLAC_H
#define FLAC_H
#include "embed_dispatch_layout.h"

typedef struct FlacCfg FlacCfg;

// the samples of a frame in each channel, which each frame but the last one has
#define FLAC_BLOCK 4096u
// the bytes of a frame at most, of the setup, and of the cell for the work of a frame
#define FLAC_FRAME 16416u
#define FLAC_SETUP 38u
#define FLAC_CELL 98368u
// the most samples of a channel in a second
#define FLAC_RATE 65535u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define FLAC_WRITTEN 0u
#define FLAC_RANGE 1u
#define FLAC_LARGE 2u

// The setup of a sound of `total` samples in each channel, `rate` of them a second, put into `out`. It is the metadata
// block that each file of FLAC starts with
unsigned int flac_setup(const FlacCfg *args);
// The `count` samples of each channel at `samples` put into `out` as the frame `frame`. The left sample comes before
// the right one. `cell` has FLAC_CELL bytes at a multiple of 16, and holds nothing between two calls
unsigned int flac_frame(const FlacCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct FlacCfg
{
    unsigned int rate;
    unsigned long long total;
    const short *samples;
    unsigned int count;
    unsigned int frame;
    void *cell;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned int (*setup)(const FlacCfg *args);
    unsigned int (*frame)(const FlacCfg *args);
} FlacNs;
EMBED_TABLE_LAYOUT(FlacNs, setup, frame);
EMBED_TABLE_STORAGE FlacNs formats_flac EMBED_UNUSED = {
    .setup = flac_setup,
    .frame = flac_frame,
};

#endif
