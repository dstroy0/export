// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webp.c: the file of a WebP image, a RIFF file as section 2 of RFC 9649 gives it. A still image is one chunk. An
// animation has the chunks VP8X and ANIM, then a chunk ANMF for each frame with the chunk of its image
#include "webp.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"
#include "webp_internal.h"

// the bytes of the head of a chunk, of the head of the file, and of a frame before its image
#define WEBP_CHUNK_BYTES 8ULL
#define WEBP_RIFF_BYTES 12ULL
#define WEBP_FRAME_BYTES 16ULL
// the bytes of the chunks VP8X and ANIM with no head
#define WEBP_EXTENDED_BYTES 10u
#define WEBP_ANIM_BYTES 6u
_Static_assert((WEBP_RIFF_BYTES + (2ULL * WEBP_CHUNK_BYTES) + WEBP_EXTENDED_BYTES + WEBP_ANIM_BYTES) == WEBP_HEAD_BYTES,
               "webp.c: the head of an animation must have the bytes that webp.h gives");
// the flags of the chunk VP8X, and the flag of a frame that covers the frame before it with no blend
#define WEBP_FLAG_ALPHA 0x10u
#define WEBP_FLAG_ANIMATED 0x02u
#define WEBP_FLAG_COVERS 0x02u
// the most bytes that the head of a RIFF file can give, which is even
#define WEBP_FILE_MOST 0xfffffff6ULL

// `value` put at `out` in 32 bits, the low byte first
static void webp_long_put(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_32);
}

// `value` put at `out` in 24 bits, the low byte first
static void webp_three_put(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value & 0xffffu, .width = MMGR_ENDIAN_16);
    // the value is below 2^24
    out[2] = (unsigned char)(value >> 16u);
}

// the head of a chunk put at `out`: its four letters and the count of its bytes
static void webp_chunk_put(unsigned char *out, const char *letters, unsigned int bytes)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = letters, .bytes = 4u);
    webp_long_put(out + 4u, bytes);
}

unsigned long long webp_bound(const WebpCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > WEBP_SIDE) || (args->height > WEBP_SIDE))
    {
        return 0ULL;
    }
    // a frame has more bytes round its image than a file has
    return EMBED_CALL(webp_lossless_bound, WebpLosslessCfg, .width = args->width, .height = args->height) +
           WEBP_RIFF_BYTES + (2ULL * WEBP_CHUNK_BYTES) + WEBP_FRAME_BYTES + 1ULL;
}

// The chunk of the image of `args` put at `at` of the room, with its bytes into `size`. They are an even count
static unsigned int webp_image_chunk(const WebpCfg *args, unsigned long long at, unsigned long long *size)
{
    if ((webp_bound(args) == 0ULL) || (args->effort > WEBP_EFFORT_MOST))
    {
        return WEBP_RANGE;
    }
    if (args->room < (at + WEBP_CHUNK_BYTES + 1ULL))
    {
        return WEBP_LARGE;
    }
    unsigned char *const data = args->out + at + WEBP_CHUNK_BYTES;
    // the last byte of the room is for an odd count
    WebpBits writer = {.out = data, .room = args->room - at - WEBP_CHUNK_BYTES - 1ULL};
    const unsigned int answer = EMBED_CALL(webp_lossless_put, WebpLosslessCfg, .width = args->width,
                                           .height = args->height, .raster = args->raster, .effort = args->effort,
                                           .headed = 1, .writer = &writer, .owner = args->owner);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    const unsigned long long odd = writer.at & 1ULL;
    if ((WEBP_HEAD_BYTES + writer.at) > WEBP_FILE_MOST)
    {
        return WEBP_LARGE;
    }
    // the count of the bytes is below 2^32
    webp_chunk_put(args->out + at, "VP8L", (unsigned int)writer.at);
    data[writer.at] = 0u;
    *size = WEBP_CHUNK_BYTES + writer.at + odd;
    return WEBP_WRITTEN;
}

// the head of a RIFF file put at `out`, whose chunks have `bytes` bytes
static void webp_riff_put(unsigned char *out, unsigned long long bytes)
{
    // the caller holds the count below 2^32
    webp_chunk_put(out, "RIFF", (unsigned int)(bytes + 4ULL));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + 8u, .src = "WEBP", .bytes = 4u);
}

unsigned int webp_written(const WebpCfg *args)
{
    unsigned long long size = 0ULL;
    const unsigned int answer = webp_image_chunk(args, WEBP_RIFF_BYTES, &size);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    webp_riff_put(args->out, size);
    *args->size_out = WEBP_RIFF_BYTES + size;
    return WEBP_WRITTEN;
}

unsigned int webp_frame(const WebpCfg *args)
{
    if (args->delay > WEBP_DELAY_MAX)
    {
        return WEBP_RANGE;
    }
    unsigned long long size = 0ULL;
    const unsigned int answer = webp_image_chunk(args, WEBP_CHUNK_BYTES + WEBP_FRAME_BYTES, &size);
    if (answer != WEBP_WRITTEN)
    {
        return answer;
    }
    unsigned char *const data = args->out + WEBP_CHUNK_BYTES;
    // the image chunk is below 2^32 with the bytes of its frame
    webp_chunk_put(args->out, "ANMF", (unsigned int)(WEBP_FRAME_BYTES + size));
    webp_three_put(data, 0u);
    webp_three_put(data + 3u, 0u);
    webp_three_put(data + 6u, args->width - 1u);
    webp_three_put(data + 9u, args->height - 1u);
    webp_three_put(data + 12u, args->delay);
    data[15] = WEBP_FLAG_COVERS;
    *args->size_out = WEBP_CHUNK_BYTES + WEBP_FRAME_BYTES + size;
    return WEBP_WRITTEN;
}

unsigned int webp_head(const WebpCfg *args)
{
    if (webp_bound(args) == 0ULL)
    {
        return WEBP_RANGE;
    }
    if ((args->room < WEBP_HEAD_BYTES) || (args->bytes > (WEBP_FILE_MOST - WEBP_HEAD_BYTES)))
    {
        return WEBP_LARGE;
    }
    unsigned char *const out = args->out;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = WEBP_HEAD_BYTES);
    webp_riff_put(out, (WEBP_HEAD_BYTES - WEBP_RIFF_BYTES) + args->bytes);
    unsigned char *const extended = out + WEBP_RIFF_BYTES;
    webp_chunk_put(extended, "VP8X", WEBP_EXTENDED_BYTES);
    // the two flags fit a byte
    extended[8] = (unsigned char)(WEBP_FLAG_ANIMATED | (args->alpha ? WEBP_FLAG_ALPHA : 0u));
    webp_three_put(extended + 12u, args->width - 1u);
    webp_three_put(extended + 15u, args->height - 1u);
    unsigned char *const animated = extended + WEBP_CHUNK_BYTES + WEBP_EXTENDED_BYTES;
    webp_chunk_put(animated, "ANIM", WEBP_ANIM_BYTES);
    // the ground is clear, and a count of 0 repeats with no end
    animated[12] = args->forever ? 0u : 1u;
    *args->size_out = WEBP_HEAD_BYTES;
    return WEBP_WRITTEN;
}
