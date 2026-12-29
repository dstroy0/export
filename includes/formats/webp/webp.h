// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp.h: a raster written as a WebP file, or as a frame of an animated one. The raster holds straight colors. In the
// lossless form each pixel of the file is the pixel of the raster. In the lossy form the colors are near those of the
// raster, and the alpha stays as it is.
//
// A file reads back too: a lossless one, a lossy one with its alpha, and the first frame of an animation (webp_read.c).
//
// An animation goes frame by frame. The caller leaves the room of the head and puts each frame. The head goes last, as
// it has the bytes of all the frames (webp.c)
#ifndef WEBP_H
#define WEBP_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"

typedef struct WebpCfg WebpCfg;

// the most pixels of a side of an image that the write takes
#define WEBP_SIDE 16383u
// the most effort of the write. More effort takes more time and gives fewer bytes
#define WEBP_EFFORT_MOST 6u
// the most quality of the lossy form
#define WEBP_QUALITY_MOST 100u
// the bytes of the head of an animation, and the longest delay of a frame in thousandths of a second
#define WEBP_HEAD_BYTES 44u
#define WEBP_DELAY_MAX 0xffffffu

// The answers of a write. The first is a write that put its bytes. Then a value outside its range, bytes that do not
// fit the room or the format, and no cell for the work
#define WEBP_WRITTEN 0u
#define WEBP_RANGE 1u
#define WEBP_LARGE 2u
#define WEBP_NO_CELL 3u
// The answers of a read. The first is a read that put the picture. The next is a file that is no whole WebP. A picture
// past the room of the raster is WEBP_LARGE, and WEBP_NO_CELL is as for a write
#define WEBP_READ 0u
#define WEBP_UNREAD 1u

// what the head of a file gives: the sides of its picture and the count of its frames, 1 for a still one
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int frames;
} WebpPicture;

// the bytes that a file or a frame of `width` by `height` takes at most, 0 where a side is 0 or past WEBP_SIDE
unsigned long long webp_bound(const WebpCfg *args);
// The raster written as a whole file into `out`. `effort` is 0 to WEBP_EFFORT_MOST. Where `lossy` is 1, `quality` is 0
// to WEBP_QUALITY_MOST. The lossy form gives a clear pixel the color beside it, which takes fewer bits. Where
// `multiplied` is 1, the colors carry their alpha, and a clear pixel then keeps its own color. The call takes its cells
// from `owner` and gives them back before it returns
unsigned int webp_written(const WebpCfg *args);
// The raster written into `out` as a frame that stays for `delay` thousandths of a second. It takes the place of the
// whole frame before it
unsigned int webp_frame(const WebpCfg *args);
// The head of an animation of `width` by `height`, whose frames have `bytes` bytes in all. Where `forever` is 1, the
// frames repeat with no end. `alpha` is 1 where a frame can have a pixel that is not opaque
unsigned int webp_head(const WebpCfg *args);
// what the head of the `file_bytes` bytes of a file at `file` gives into `image`. The answer is WEBP_READ or
// WEBP_UNREAD
unsigned int webp_sized(const WebpCfg *args);
// The picture of the file read into `picture` with straight colors, its rows one after the other. The pixels of the
// raster hold `capacity` pixels, and it takes the sides of the picture. The call takes its cells from `owner` and gives
// them back before it returns. A refusal leaves the sides of the raster as before
unsigned int webp_read(const WebpCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct WebpCfg
{
    unsigned int width;
    unsigned int height;
    const Raster *raster;
    unsigned int effort;
    int lossy;
    unsigned int quality;
    int multiplied;
    unsigned int delay;
    int forever;
    int alpha;
    unsigned long long bytes;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
    const unsigned char *file;
    unsigned long long file_bytes;
    WebpPicture *image;
    Raster *picture;
    unsigned long long capacity;
    const CellOwner *owner;
};

typedef struct
{
    unsigned long long (*bound)(const WebpCfg *args);
    unsigned int (*written)(const WebpCfg *args);
    unsigned int (*frame)(const WebpCfg *args);
    unsigned int (*head)(const WebpCfg *args);
    unsigned int (*sized)(const WebpCfg *args);
    unsigned int (*read)(const WebpCfg *args);
} WebpNs;
EMBED_TABLE_LAYOUT(WebpNs, bound, written, frame, head, sized, read);
EMBED_TABLE_STORAGE WebpNs formats_webp EMBED_UNUSED = {
    .bound = webp_bound,
    .written = webp_written,
    .frame = webp_frame,
    .head = webp_head,
    .sized = webp_sized,
    .read = webp_read,
};

#endif
