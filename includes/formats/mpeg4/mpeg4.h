// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4.h: the rasters of a video written as frames of MPEG-4 Visual, ISO/IEC 14496-2, in its Simple profile. An AVI
// and a MOV hold such a row of frames, and players of each age read them. The frames have 8 bits for a value, and one
// value of chroma for four pixels. The write reads the red, the green and the blue of each pixel alone, and the frames
// have no alpha. The colors go through the matrix of BT.601, with luma from 16 to 235 (mpeg4_video.c)
#ifndef MPEG4_H
#define MPEG4_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"

typedef struct Mpeg4Cfg Mpeg4Cfg;

// the most pixels of a side of a frame, the most frames in a second, and the most quality
#define MPEG4_SIDE 8190u
#define MPEG4_RATE 1000u
#define MPEG4_QUALITY_MOST 100u
// The side of the frames of a video for the side `side_` of its rasters. Each side of a frame is even, as the reader of
// Windows takes no other one. A raster with an odd side has its last row or its last column twice. The head of the file
// has these sides
#define MPEG4_EVEN(side_) (((side_) + 1u) & ~1u)
// the bytes of a setup at most
#define MPEG4_SETUP 48u

// The answers of a write. The first is a write that put the frame. Then a value outside its range, and bytes that do
// not fit the room
#define MPEG4_WRITTEN 0u
#define MPEG4_RANGE 1u
#define MPEG4_LARGE 2u

// the bytes that a frame of `width` by `height` takes at most, 0 where a side is 0 or past MPEG4_SIDE
unsigned long long mpeg4_bound(const Mpeg4Cfg *args);
// The bytes of the cell of a video of `width` by `height`, 0 where mpeg4_bound gives 0. The caller has the cell from
// the first frame to the last one
unsigned long long mpeg4_video_bytes(const Mpeg4Cfg *args);
// a video of `width` by `height` at `rate` frames each second, with `quality`, begun in the cell `video`
unsigned int mpeg4_video_begun(const Mpeg4Cfg *args);
// The raster put into `out` as the next frame of `video`. `key` is 1 for a key frame, and the first frame is one. A key
// frame has the setup before it. A frame that is not takes its pixels from the frame before it where it can. Where the
// call has `shown`, a raster of the same sides, it gets the colors that a reader shows for the frame. It can be the
// raster of the call
unsigned int mpeg4_video_frame(const Mpeg4Cfg *args);
// a frame that shows the one before it once more, in a few bytes. A video that has no frame yet refuses
unsigned int mpeg4_video_held(const Mpeg4Cfg *args);
// The setup of `video` put into `out`: the heads of the sequence, of the video and of its layer. A MOV has it beside
// the frames. It takes MPEG4_SETUP bytes at most
unsigned int mpeg4_setup(const Mpeg4Cfg *args);

// The write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct Mpeg4Cfg
{
    unsigned int width;
    unsigned int height;
    unsigned int rate;
    const Raster *raster;
    unsigned int quality;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    void *video;
    unsigned int key;
    const Raster *shown;
};

typedef struct
{
    unsigned long long (*bound)(const Mpeg4Cfg *args);
    unsigned long long (*video_bytes)(const Mpeg4Cfg *args);
    unsigned int (*video_begun)(const Mpeg4Cfg *args);
    unsigned int (*video_frame)(const Mpeg4Cfg *args);
    unsigned int (*video_held)(const Mpeg4Cfg *args);
    unsigned int (*setup)(const Mpeg4Cfg *args);
} Mpeg4Ns;
EMBED_TABLE_LAYOUT(Mpeg4Ns, bound, video_bytes, video_begun, video_frame, video_held, setup);
EMBED_TABLE_STORAGE Mpeg4Ns formats_mpeg4 EMBED_UNUSED = {
    .bound = mpeg4_bound,
    .video_bytes = mpeg4_video_bytes,
    .video_begun = mpeg4_video_begun,
    .video_frame = mpeg4_video_frame,
    .video_held = mpeg4_video_held,
    .setup = mpeg4_setup,
};

#endif
