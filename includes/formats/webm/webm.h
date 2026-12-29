// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// webm.h: a WebM file, which is Matroska (RFC 9559) with VP8 or AV1 video and Vorbis sound. A frame of VP8 can have a
// second frame of VP8 with its alpha. The caller puts each part into the file, and has one frame at a time.
//
// The order of a write:
// - The caller leaves the bytes of webm_head_bytes for the head.
// - It begins a cluster with WEBM_CLUSTER_BYTES bytes, at each key frame and before WEBM_CLUSTER_TIME passes.
// - It puts the frames and the sound of the cluster after them, and then the bytes of the cluster into its head.
// - The time of a cluster is that of its first frame or of its first sound, and no part of it lies before that.
// - The cues follow the last cluster, with the place of each key frame.
// - The head goes into its place last, as it has the size and the time of the file (webm.c)
#ifndef WEBM_H
#define WEBM_H
#include "embed_dispatch_layout.h"
#include "embed_types.h"

typedef struct WebmCfg WebmCfg;

// The bytes of the head of a cluster. The next two are the bytes before a frame, and those between it and its alpha.
// Then come the bytes after the last of them at most, and the bytes before a sound
#define WEBM_CLUSTER_BYTES 22u
#define WEBM_FRAME_BEFORE 22u
#define WEBM_ALPHA_BEFORE 31u
#define WEBM_FRAME_AFTER 10u
#define WEBM_SOUND_BEFORE 13u
// the bytes of the cues, and those of each cue beside them
#define WEBM_CUES_BYTES 12u
#define WEBM_CUE_BYTES 41u
// the most time of a frame or a sound after its cluster, in milliseconds
#define WEBM_CLUSTER_TIME 32767u

// the answers of a write: its bytes are there, a value is outside its range, or the bytes do not fit the room
#define WEBM_WRITTEN 0u
#define WEBM_RANGE 1u
#define WEBM_LARGE 2u

// A place in a file that a player can start from: its time in milliseconds, and the place of its cluster in the file
typedef struct
{
    unsigned long long time;
    unsigned long long place;
} WebmCue;

// The bytes of the head of a file with the sound of `args`, whose head packets take `setup_bytes` bytes. 0 where
// webm_head refuses the count of the bytes of `coded`
unsigned long long webm_head_bytes(const WebmCfg *args);
// The head of a file of `width` by `height` that lasts `time` milliseconds. `file_bytes` is the size of the whole file,
// and `cues_place` the place of its cues in it. `alpha` is 1 where the frames have one. A file with sound has a
// `sound_rate` above 0, its channels, and the three head packets of Vorbis in the order of webm_setup.
//
// The video is AV1 where `coded` has its setup of `coded_bytes` bytes, as av1_setup gives it. It is VP8 where the count
// is 0. A video of AV1 has no alpha
unsigned int webm_head(const WebmCfg *args);
// The head of a cluster at `time` milliseconds, whose frames and sounds take `bytes` bytes after it
unsigned int webm_cluster(const WebmCfg *args);
// The bytes round a frame put into `out`. The frame is there already: its `bytes` bytes start at WEBM_FRAME_BEFORE.
// The `alpha_bytes` bytes of its alpha start WEBM_ALPHA_BEFORE bytes after its end, or the count is 0.
//
// `time` is its time after the cluster. `key` is 1 for a key frame. Another frame follows the one `gone` milliseconds
// before it. `lasts` is the time that it shows, or 0 where it shows until the next one
unsigned int webm_frame(const WebmCfg *args);
// the bytes before the sound at WEBM_SOUND_BEFORE of `out`, which has `bytes` bytes and the time `time`
unsigned int webm_sound(const WebmCfg *args);
// the `count` cues at `cues` put into `out`
unsigned int webm_cues(const WebmCfg *args);
// The three head packets of Vorbis at `setup`, one after another with the bytes `packets`, as a WebM file has them. The
// bytes go into `out`
unsigned int webm_setup(const WebmCfg *args);

// Each write puts its bytes into `out` of `room` bytes, and their count into `size_out`. A refusal writes no count
struct WebmCfg
{
    unsigned int width;
    unsigned int height;
    unsigned int alpha;
    unsigned long long time;
    unsigned long long file_bytes;
    unsigned long long cues_place;
    unsigned int sound_rate;
    unsigned int channels;
    const unsigned char *setup;
    unsigned int setup_bytes;
    const unsigned int *packets;
    const unsigned char *coded;
    unsigned int coded_bytes;
    unsigned long long bytes;
    unsigned long long alpha_bytes;
    unsigned int key;
    unsigned int gone;
    unsigned long long lasts;
    const WebmCue *cues;
    unsigned int count;
    unsigned char *out;
    unsigned long long room;
    unsigned long long *size_out;
};

typedef struct
{
    unsigned long long (*head_bytes)(const WebmCfg *args);
    unsigned int (*head)(const WebmCfg *args);
    unsigned int (*cluster)(const WebmCfg *args);
    unsigned int (*frame)(const WebmCfg *args);
    unsigned int (*sound)(const WebmCfg *args);
    unsigned int (*cues)(const WebmCfg *args);
    unsigned int (*setup)(const WebmCfg *args);
} WebmNs;
EMBED_TABLE_LAYOUT(WebmNs, head_bytes, head, cluster, frame, sound, cues, setup);
EMBED_TABLE_STORAGE WebmNs formats_webm EMBED_UNUSED = {
    .head_bytes = webm_head_bytes,
    .head = webm_head,
    .cluster = webm_cluster,
    .frame = webm_frame,
    .sound = webm_sound,
    .cues = webm_cues,
    .setup = webm_setup,
};

#endif
