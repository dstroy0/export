// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vp8.h: a raster written as a key frame of VP8, as RFC 6386 gives it, and such a frame read back. The rasters of a
// video go into a row of frames. A lossy WebP image holds one such frame, and a WebM video holds a row of them. The
// frame has no alpha. The write reads the red, the green and the blue of each pixel alone, and the read makes each
// pixel opaque (vp8.c, vp8_read.c)
#ifndef VP8_H
#define VP8_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct Vp8Cfg Vp8Cfg;

// the most pixels of a side of a frame, the most quality, and the most effort
#define VP8_SIDE 16383u
#define VP8_QUALITY_MOST 100u
#define VP8_EFFORT_MOST 6u

// The answers of a write. The first is a write that put the frame. Then a value outside its range, bytes that do not
// fit the room or the format, and no cell for the work
#define VP8_WRITTEN 0u
#define VP8_RANGE 1u
#define VP8_LARGE 2u
#define VP8_NO_CELL 3u
// The answers of a read. The first is a read that put the pixels. The next is a frame that is not whole, or not a key
// frame. A raster of another size is VP8_LARGE, and VP8_NO_CELL is as for a write
#define VP8_READ 0u
#define VP8_UNREAD 1u

// the bytes that a frame of `width` by `height` takes at most, 0 where a side is 0 or past VP8_SIDE
unsigned long long vp8_bound(const Vp8Cfg *args);
// The raster put into `out` as a key frame. `quality` is 0 to VP8_QUALITY_MOST, and `effort` 0 to VP8_EFFORT_MOST. The
// call takes its cell from `owner` and gives it back before it returns
unsigned int vp8_frame(const Vp8Cfg *args);
// the size of the key frame of `coded_bytes` bytes at `coded` into `width_out` and `height_out`
unsigned int vp8_sized(const Vp8Cfg *args);
// The key frame read into the pixels of `picture`, whose sides are those of the frame. The call takes its cell from
// `owner` and gives it back before it returns
unsigned int vp8_read(const Vp8Cfg *args);

// The bytes of the cell of a video of `width` by `height`, 0 where vp8_bound gives 0. The caller has the cell from the
// first frame to the last one
unsigned long long vp8_video_bytes(const Vp8Cfg *args);
// a video of `width` by `height` with `quality` and `effort` begun in the cell `video`
unsigned int vp8_video_begun(const Vp8Cfg *args);
// The raster put into `out` as the next frame of `video`. `key` is 1 for a key frame, and the first frame is one. A
// frame that is not has the pixels that changed since the frame before it. `out` has the bytes of vp8_bound. After a
// refusal, the next frame is a key frame, as a decoder has no frame to start from.
//
// Where `mask` is 1, the frame is the alpha of the raster as a luma. Else the call changes the colors of the clear
// pixels of the raster to those beside them, or to none
unsigned int vp8_video_frame(const Vp8Cfg *args);

// The write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct Vp8Cfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned int quality;
    unsigned int effort;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const unsigned char *coded;
    unsigned long long coded_bytes;
    unsigned int *width_out;
    unsigned int *height_out;
    const Raster *picture;
    void *video;
    unsigned int key;
    unsigned int mask;
    const CellOwner *owner;
};

typedef struct
{
    unsigned long long (*bound)(const Vp8Cfg *args);
    unsigned int (*frame)(const Vp8Cfg *args);
    unsigned int (*sized)(const Vp8Cfg *args);
    unsigned int (*read)(const Vp8Cfg *args);
    unsigned long long (*video_bytes)(const Vp8Cfg *args);
    unsigned int (*video_begun)(const Vp8Cfg *args);
    unsigned int (*video_frame)(const Vp8Cfg *args);
} Vp8Ns;
EMBED_TABLE_LAYOUT(Vp8Ns, bound, frame, sized, read, video_bytes, video_begun, video_frame);
EMBED_TABLE_STORAGE Vp8Ns formats_vp8 EMBED_UNUSED = {
    .bound = vp8_bound,
    .frame = vp8_frame,
    .sized = vp8_sized,
    .read = vp8_read,
    .video_bytes = vp8_video_bytes,
    .video_begun = vp8_video_begun,
    .video_frame = vp8_video_frame,
};

#endif
