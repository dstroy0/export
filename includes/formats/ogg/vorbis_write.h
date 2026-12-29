// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_write.h: samples of 16 bits written as the packets of a Vorbis stream, as the Vorbis I specification gives
// them. A container such as WebM or Ogg has the packets.
//
// The caller has the cell of the stream, and puts its samples in runs. After each run it takes the packets that are
// ready, until there is none. At the end it says so, and takes the rest (vorbis_write.c, vorbis_write_setup.c)
#ifndef VORBIS_WRITE_H
#define VORBIS_WRITE_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct VorbisWriteCfg VorbisWriteCfg;

// The most samples of each channel of one run, and the most channels. Then the rates that a stream takes
#define VORBIS_WRITE_RUN 4096u
#define VORBIS_WRITE_CHANNELS 2u
#define VORBIS_WRITE_RATE_LEAST 8000u
#define VORBIS_WRITE_RATE_MOST 48000u
// the most quality, and the bytes that a packet and the three head packets take at most
#define VORBIS_WRITE_QUALITY_MOST 10u
#define VORBIS_WRITE_PACKET 65536u
#define VORBIS_WRITE_HEAD 16384u

// The answers of a write. The first has its bytes. The next two are a value outside its range, and a room or a run that
// does not fit. The last says that no packet is ready
#define VORBIS_WRITTEN 0u
#define VORBIS_RANGE 1u
#define VORBIS_LARGE 2u
#define VORBIS_WAITS 3u

// the bytes of the cell of a stream, at the alignment of a double
unsigned long long vorbis_write_bytes(const VorbisWriteCfg *args);
// A stream of `rate` samples a second in `channels` channels begun in `cell`. `quality` is 0 to
// VORBIS_WRITE_QUALITY_MOST. The three head packets go into `out` one after another, and their bytes into `packets`
unsigned int vorbis_write_begun(const VorbisWriteCfg *args);
// the `count` samples of each channel at `samples`, side by side, put after those before
unsigned int vorbis_write_put(const VorbisWriteCfg *args);
// The next packet put into `out`. `time_out` takes the first sample that it ends, with each answer. `ends` is 1 where
// no more samples come. The answer is VORBIS_WAITS where the next packet needs more samples, or where the stream is at
// its end
unsigned int vorbis_write_packet(const VorbisWriteCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct VorbisWriteCfg
{
    void *cell;
    unsigned int rate;
    unsigned int channels;
    unsigned int quality;
    const embed_i16 *samples;
    unsigned int count;
    int ends;
    unsigned int *packets;
    unsigned long long *time_out;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*bytes)(const VorbisWriteCfg *args);
    unsigned int (*begun)(const VorbisWriteCfg *args);
    unsigned int (*put)(const VorbisWriteCfg *args);
    unsigned int (*packet)(const VorbisWriteCfg *args);
} VorbisWriteNs;
EMBED_TABLE_LAYOUT(VorbisWriteNs, bytes, begun, put, packet);
EMBED_TABLE_STORAGE VorbisWriteNs formats_vorbis_write EMBED_UNUSED = {
    .bytes = vorbis_write_bytes,
    .begun = vorbis_write_begun,
    .put = vorbis_write_put,
    .packet = vorbis_write_packet,
};

#endif
