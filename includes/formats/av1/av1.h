// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1.h: the rasters of a video written as frames of AV1, as the specification of the Alliance for Open Media gives
// them. A WebM video or an MP4 video holds such a row of frames. The frames have 8 bits for a value, and one value of
// chroma for four pixels. The write reads the red, the green and the blue of each pixel alone, and the frames have no
// alpha. The colors go through the matrix of BT.709, with luma from 16 to 235 (av1_video.c)
#ifndef AV1_H
#define AV1_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct Av1Cfg Av1Cfg;

// the most pixels of a side of a frame, the most quality, and the most effort
#define AV1_SIDE 16384u
#define AV1_QUALITY_MOST 100u
#define AV1_EFFORT_MOST 6u
// the bytes of a setup at most
#define AV1_SETUP 32u

// The answers of a write. The first is a write that put the frame. Then a value outside its range, and bytes that do
// not fit the room
#define AV1_WRITTEN 0u
#define AV1_RANGE 1u
#define AV1_LARGE 2u

// the bytes that a frame of `width` by `height` takes at most, 0 where a side is 0 or past AV1_SIDE
unsigned long long av1_bound(const Av1Cfg *args);
// The bytes of the cell of a video of `width` by `height`, 0 where av1_bound gives 0. The caller has the cell from the
// first frame to the last one
unsigned long long av1_video_bytes(const Av1Cfg *args);
// a video of `width` by `height` at `rate` frames each second, with `quality` and `effort`, begun in the cell `video`
unsigned int av1_video_begun(const Av1Cfg *args);
// The raster put into `out` as the next frame of `video`. `key` is 1 for a key frame, and the first frame is one. A
// frame that is not takes its pixels from the frame before it where it can. `out` has the bytes of av1_bound. After a
// refusal, the next frame is a key frame, as a decoder has no frame to start from
//
// Where the call has `shown`, a raster of the same sides, it gets the colors that a reader shows for the frame. It can
// be the raster of the call
unsigned int av1_video_frame(const Av1Cfg *args);
// The setup of `video` put into `out`, as a WebM file and an MP4 file have it before the first frame. That is the
// configuration record of the format with the head of the video. It takes AV1_SETUP bytes at most
unsigned int av1_setup(const Av1Cfg *args);

// The write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct Av1Cfg
{
    unsigned int width;
    unsigned int height;
    unsigned int rate;
    const Raster *raster;
    unsigned int quality;
    unsigned int effort;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    void *video;
    unsigned int key;
    const Raster *shown;
};

typedef struct
{
    unsigned long long (*bound)(const Av1Cfg *args);
    unsigned long long (*video_bytes)(const Av1Cfg *args);
    unsigned int (*video_begun)(const Av1Cfg *args);
    unsigned int (*video_frame)(const Av1Cfg *args);
    unsigned int (*setup)(const Av1Cfg *args);
} Av1Ns;
EMBED_TABLE_LAYOUT(Av1Ns, bound, video_bytes, video_begun, video_frame, setup);
EMBED_TABLE_STORAGE Av1Ns formats_av1 EMBED_UNUSED = {
    .bound = av1_bound,
    .video_bytes = av1_video_bytes,
    .video_begun = av1_video_begun,
    .video_frame = av1_video_frame,
    .setup = av1_setup,
};

#endif
