// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mp4.h: frames of AV1 as an MP4 file, with a track of sound in FLAC where it has one. Two documents bind AV1 and
// FLAC to the ISO base media file format, and each track is as its document gives it.
//
// The order of a write:
// - The caller leaves the bytes of mp4_head_bytes for the head.
// - It puts the data of the frames and of the packets of sound after them, in any order, and keeps the place of each.
// - The head goes into its place last. It has the whole description, thus a player can start before it has the rest of
//   the file (mp4.c)
#ifndef MP4_H
#define MP4_H
#include "embed_dispatch_layout.h"

typedef struct Mp4Cfg Mp4Cfg;

// the most pixels of a side of a frame, the most frames in a second, and the most samples of a sound in a second
#define MP4_SIDE 16384u
#define MP4_RATE 1000u
#define MP4_SOUND_RATE 65535u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define MP4_WRITTEN 0u
#define MP4_RANGE 1u
#define MP4_LARGE 2u

// The most bytes that the head of a file takes. They depend on the counts of `args` alone: its frames, its key frames,
// its packets of sound and the bytes of the setups. A caller can thus ask with the most of each count
unsigned long long mp4_head_bytes(const Mp4Cfg *args);
// The head of a file put into `out`. It takes the `head` bytes that the caller left for it, those of mp4_head_bytes at
// least, and an empty box has the rest of them. `bytes` counts the data after the head
unsigned int mp4_head(const Mp4Cfg *args);

// The `frames` frames of `width` by `height` have the bytes `sizes` at the places `places` of the file. The time of the
// file has `rate` units a second, and each frame lasts the units at `lasts`, 1 at least. `keys` has the numbers of the
// key frames, the first one 0, and `setup` the configuration record of AV1.
//
// A file with sound has the bytes and the places of its `packets` packets. Each has `packet_samples` samples but the
// last one, and `samples` counts all of them. The sound has `sound_rate` samples a second in `channels` channels of 16
// bits. `sound_setup` is the metadata block of FLAC.
//
// The write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal gives no count
struct Mp4Cfg
{
    unsigned int width;
    unsigned int height;
    unsigned int rate;
    unsigned int frames;
    const unsigned int *sizes;
    const unsigned long long *places;
    const unsigned int *lasts;
    const unsigned int *keys;
    unsigned int keys_count;
    const unsigned char *setup;
    unsigned int setup_bytes;
    unsigned int packets;
    const unsigned int *packet_sizes;
    const unsigned long long *packet_places;
    unsigned int packet_samples;
    unsigned long long samples;
    unsigned int sound_rate;
    unsigned int channels;
    const unsigned char *sound_setup;
    unsigned int sound_setup_bytes;
    unsigned long long head;
    unsigned long long bytes;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*head_bytes)(const Mp4Cfg *args);
    unsigned int (*head)(const Mp4Cfg *args);
} Mp4Ns;
EMBED_TABLE_LAYOUT(Mp4Ns, head_bytes, head);
EMBED_TABLE_STORAGE Mp4Ns formats_mp4 EMBED_UNUSED = {
    .head_bytes = mp4_head_bytes,
    .head = mp4_head,
};

#endif
