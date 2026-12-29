// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// flac.c: the frames of FLAC of RFC 9639. A frame has a subframe for each of its two channels. Those two are the
// left channel and the right one, or their difference with one of them or with their mean (section 4.2).
//
// A fixed predictor guesses each sample from the ones before it (section 9.2.5). The rest goes out in Rice codes, with
// a parameter for each partition (section 9.2.7). The write counts the bits of each choice, and takes the least count
#include "flac.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// left, right, their mean and their difference
#define FLAC_LANES 4u
#define FLAC_MEAN 2u
#define FLAC_APART 3u
// the most samples before one that a fixed predictor reads
#define FLAC_ORDERS 4u
// The most partitions as a power of two, as the subset for streams has it, and the most of the Rice parameter. The
// value after that one says that a partition has no code
#define FLAC_PARTS_POWER 8u
#define FLAC_PARTS (1u << FLAC_PARTS_POWER)
#define FLAC_RICE 15u
// the bits of a sample
#define FLAC_DEPTH 16u

// the kinds of a subframe: one value, each sample as it is, or a fixed predictor, whose order adds to the last code
#define FLAC_CONSTANT 0u
#define FLAC_VERBATIM 1u
#define FLAC_FIXED 8u

// The choice for a channel. `kind` is its code in the head of the subframe, and `order` that of its predictor. `power`
// says the count of its partitions, whose parameters are at `rice`. `bits` counts all of the subframe
typedef struct
{
    unsigned int bits;
    unsigned int kind;
    unsigned int order;
    unsigned int power;
    unsigned char rice[FLAC_PARTS];
} FlacChoice;

// The work of a frame. It has the samples of each channel, and the folded rest of the channel in work. Then come the
// bits that a partition takes with each parameter, and the choices
typedef struct
{
    int lanes[FLAC_LANES][FLAC_BLOCK];
    unsigned int folded[FLAC_BLOCK];
    unsigned int prices[FLAC_PARTS][FLAC_RICE];
    FlacChoice choices[FLAC_LANES];
} FlacWork;
_Static_assert(sizeof(FlacWork) <= FLAC_CELL, "flac.c: the cell of a caller must hold the work of a frame");

// the writer of the bits of a frame, the high bit of a byte first. `bits` holds the last `count` bits, 7 at most
// between two puts
typedef struct
{
    unsigned char *out;
    unsigned long long at;
    unsigned long long bits;
    unsigned int count;
} FlacBits;

// the low `count` bits of `value` put, 32 at most. The bits of `value` above them do not count
static void flac_put(FlacBits *line, unsigned long long value, unsigned int count)
{
    line->bits = (line->bits << count) | (value & ((1ULL << count) - 1ULL));
    line->count += count;
    while (line->count >= 8u)
    {
        line->count -= 8u;
        // the cast keeps the whole byte above the bits that wait
        line->out[line->at] = (unsigned char)((line->bits >> line->count) & 255ULL);
        line->at += 1ULL;
    }
}

// the CRC of `bytes` bytes at `data` with the polynomial of `table`, `width` bits wide, four bits a step
static unsigned int flac_crc(const unsigned char *data, unsigned long long bytes, const unsigned short *table,
                             unsigned int width)
{
    const unsigned int mask = (1u << width) - 1u;
    unsigned int crc = 0u;
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        crc = ((crc << 4u) & mask) ^ table[((crc >> (width - 4u)) ^ (data[at] >> 4u)) & 15u];
        crc = ((crc << 4u) & mask) ^ table[((crc >> (width - 4u)) ^ data[at]) & 15u];
    }
    return crc;
}

// the rows of the CRC of a head, x^8 + x^2 + x + 1, and of that of a frame, x^16 + x^15 + x^2 + 1
static const unsigned short s_head_crc[16] = {0x00u, 0x07u, 0x0eu, 0x09u, 0x1cu, 0x1bu, 0x12u, 0x15u,
                                              0x38u, 0x3fu, 0x36u, 0x31u, 0x24u, 0x23u, 0x2au, 0x2du};
static const unsigned short s_frame_crc[16] = {0x0000u, 0x8005u, 0x800fu, 0x000au, 0x801bu, 0x001eu, 0x0014u, 0x8011u,
                                               0x8033u, 0x0036u, 0x003cu, 0x8039u, 0x0028u, 0x802du, 0x8027u, 0x0022u};

unsigned int flac_setup(const FlacCfg *args)
{
    if ((args->rate == 0u) || (args->rate > FLAC_RATE) || (args->total == 0ULL) || (args->total >= (1ULL << 36u)))
    {
        return FLAC_RANGE;
    }
    if (args->room < FLAC_SETUP)
    {
        return FLAC_LARGE;
    }
    FlacBits line = {.out = args->out};
    // the last block of its kind, the kind 0, and its bytes
    flac_put(&line, 1u, 1u);
    flac_put(&line, 0u, 7u);
    flac_put(&line, FLAC_SETUP - 4u, 24u);
    // the least and the most samples of a frame, and their bytes, which 0 leaves open
    flac_put(&line, FLAC_BLOCK, 16u);
    flac_put(&line, FLAC_BLOCK, 16u);
    flac_put(&line, 0u, 24u);
    flac_put(&line, 0u, 24u);
    flac_put(&line, args->rate, 20u);
    // the channels less 1, and the bits of a sample less 1
    flac_put(&line, 1u, 3u);
    flac_put(&line, FLAC_DEPTH - 1u, 5u);
    flac_put(&line, args->total >> 32u, 4u);
    flac_put(&line, args->total, 32u);
    // the digest of the sound, which 0 leaves open
    for (unsigned int word = 0u; word < 4u; word += 1u)
    {
        flac_put(&line, 0u, 32u);
    }
    *args->size_out = line.at;
    return FLAC_WRITTEN;
}

// The sample `at` of `lane` less what the fixed predictor of `order` guesses for it. 17 bits grow to 21 at most
EMBED_INLINE int flac_rest(const int *lane, unsigned int at, unsigned int order)
{
    switch (order)
    {
    case 0u:
        return lane[at];
    case 1u:
        return lane[at] - lane[at - 1u];
    case 2u:
        return lane[at] - (2 * lane[at - 1u]) + lane[at - 2u];
    case 3u:
        return lane[at] - (3 * lane[at - 1u]) + (3 * lane[at - 2u]) - lane[at - 3u];
    default:
        return lane[at] - (4 * lane[at - 1u]) + (6 * lane[at - 2u]) - (4 * lane[at - 3u]) + lane[at - 4u];
    }
}

// a signed number with its sign in the low bit
EMBED_INLINE unsigned int flac_folded(int value)
{
    // the double of the number wraps in no case, as the number has 21 bits
    return ((unsigned int)value << 1u) ^ ((value < 0) ? 0xffffffffu : 0u);
}

// the order of the predictor that leaves the least sum over the `count` samples of `lane`
static unsigned int flac_order(const int *lane, unsigned int count)
{
    unsigned int best = 0u;
    unsigned long long least = 0xffffffffffffffffULL;
    for (unsigned int order = 0u; (order <= FLAC_ORDERS) && (order < count); order += 1u)
    {
        unsigned long long sum = 0ULL;
        for (unsigned int at = FLAC_ORDERS; at < count; at += 1u)
        {
            sum += flac_folded(flac_rest(lane, at, order));
        }
        best = (sum < least) ? order : best;
        least = (sum < least) ? sum : least;
    }
    return best;
}

// The best parameter of a partition whose prices are at `prices`. The answer is its bits with the parameter itself
static unsigned int flac_rice(const unsigned int *prices, unsigned char *rice)
{
    unsigned int best = 0u;
    for (unsigned int at = 1u; at < FLAC_RICE; at += 1u)
    {
        best = (prices[at] < prices[best]) ? at : best;
    }
    // a parameter is at most 14
    *rice = (unsigned char)best;
    return prices[best] + 4u;
}

// The partitions of the rest of `count` samples with the predictor of `choice`, whose folded rest is in `work`. The
// price of a partition is the sum of those of its two halves
static void flac_parted(FlacWork *work, unsigned int count, FlacChoice *choice)
{
    unsigned int power = 0u;
    while ((power < FLAC_PARTS_POWER) && ((count & ((2u << power) - 1u)) == 0u) &&
           ((count >> (power + 1u)) > choice->order))
    {
        power += 1u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->prices, .val = 0, .bytes = EMBED_SIZEOF(work->prices));
    const unsigned int size = count >> power;
    for (unsigned int part = 0u; part < (1u << power); part += 1u)
    {
        const unsigned int from = (part == 0u) ? choice->order : (part * size);
        const unsigned int end = (part + 1u) * size;
        for (unsigned int rice = 0u; rice < FLAC_RICE; rice += 1u)
        {
            // The order leaves less than the samples do, thus the sum is below 2 to the power 31
            unsigned int sum = (end - from) * (rice + 1u);
            for (unsigned int at = from; at < end; at += 1u)
            {
                sum += work->folded[at] >> rice;
            }
            work->prices[part][rice] = sum;
        }
    }
    unsigned int least = 0xffffffffu;
    for (unsigned int left = power + 1u; left != 0u; left -= 1u)
    {
        const unsigned int parts = 1u << (left - 1u);
        unsigned char rices[FLAC_PARTS];
        unsigned int bits = 0u;
        for (unsigned int part = 0u; part < parts; part += 1u)
        {
            bits += flac_rice(work->prices[part], &rices[part]);
        }
        if (bits < least)
        {
            least = bits;
            choice->power = left - 1u;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = choice->rice, .src = rices, .bytes = parts);
        }
        for (unsigned int at = 0u; at < ((parts / 2u) * FLAC_RICE); at += 1u)
        {
            const unsigned int part = at / FLAC_RICE;
            const unsigned int rice = at % FLAC_RICE;
            work->prices[part][rice] = work->prices[2u * part][rice] + work->prices[(2u * part) + 1u][rice];
        }
    }
    // the method and the power of the partitions take 6 bits
    choice->bits = least + 6u;
}

// the bits of a sample of the channel `lane`: a difference has one more
EMBED_INLINE unsigned int flac_depth(unsigned int lane)
{
    return (lane == FLAC_APART) ? (FLAC_DEPTH + 1u) : FLAC_DEPTH;
}

// the folded rest of `count` samples of `lane` with the predictor of `order`, into the work
static void flac_rested(FlacWork *work, const int *lane, unsigned int count, unsigned int order)
{
    for (unsigned int at = order; at < count; at += 1u)
    {
        work->folded[at] = flac_folded(flac_rest(lane, at, order));
    }
}

// the choice for the channel `lane` of `count` samples
static void flac_chosen(FlacWork *work, unsigned int lane, unsigned int count)
{
    const int *const samples = work->lanes[lane];
    FlacChoice *const choice = &work->choices[lane];
    const unsigned int depth = flac_depth(lane);
    unsigned int apart = 0u;
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        // the bits that a sample has apart from the first one
        apart |= (unsigned int)(samples[at] ^ samples[0]);
    }
    if (apart == 0u)
    {
        *choice = (FlacChoice){.bits = 8u + depth, .kind = FLAC_CONSTANT};
        return;
    }
    const unsigned int order = flac_order(samples, count);
    *choice = (FlacChoice){.kind = FLAC_FIXED + order, .order = order};
    flac_rested(work, samples, count, order);
    flac_parted(work, count, choice);
    choice->bits += 8u + (order * depth);
    if (choice->bits >= (8u + (count * depth)))
    {
        *choice = (FlacChoice){.bits = 8u + (count * depth), .kind = FLAC_VERBATIM};
    }
}

// The rest of the channel in work put, partition by partition. The high part of a number goes out as zeros up to a one,
// and its low bits follow
static void flac_rest_put(FlacBits *line, const FlacWork *work, unsigned int count, const FlacChoice *choice)
{
    // the method with parameters of 4 bits
    flac_put(line, 0u, 2u);
    flac_put(line, choice->power, 4u);
    const unsigned int size = count >> choice->power;
    for (unsigned int part = 0u; part < (1u << choice->power); part += 1u)
    {
        const unsigned int rice = choice->rice[part];
        flac_put(line, rice, 4u);
        for (unsigned int at = (part == 0u) ? choice->order : (part * size); at < ((part + 1u) * size); at += 1u)
        {
            const unsigned int value = work->folded[at];
            unsigned int zeros = value >> rice;
            for (; zeros > 31u; zeros -= 32u)
            {
                flac_put(line, 0u, 32u);
            }
            flac_put(line, 1u, zeros + 1u);
            flac_put(line, value, rice);
        }
    }
}

// the subframe of the channel `lane` of `count` samples put
static void flac_lane_put(FlacBits *line, FlacWork *work, unsigned int lane, unsigned int count)
{
    const FlacChoice *const choice = &work->choices[lane];
    const int *const samples = work->lanes[lane];
    // a zero, the kind, and no bits that each sample leaves empty
    flac_put(line, choice->kind << 1u, 8u);
    const unsigned int whole =
        (choice->kind == FLAC_CONSTANT) ? 1u : ((choice->kind == FLAC_VERBATIM) ? count : choice->order);
    for (unsigned int at = 0u; at < whole; at += 1u)
    {
        // the put keeps the low bits of the number, its sign among them
        flac_put(line, (unsigned long long)samples[at], flac_depth(lane));
    }
    if (choice->kind >= FLAC_FIXED)
    {
        flac_rested(work, samples, count, choice->order);
        flac_rest_put(line, work, count, choice);
    }
}

// The head of the frame `args` put, whose channels have the code `channels`
static void flac_head_put(FlacBits *line, const FlacCfg *args, unsigned int channels)
{
    // the sync code, for a sound whose frames all have the same count of samples
    flac_put(line, 0xfff8u, 16u);
    // 4096 samples, or a count of 16 bits at the end of the head
    const int whole = args->count == FLAC_BLOCK;
    flac_put(line, whole ? 12u : 7u, 4u);
    // the rate as a number of 16 bits, or the code of a common one
    const unsigned int rate = (args->rate == 44100u) ? 9u : ((args->rate == 48000u) ? 10u : 13u);
    flac_put(line, rate, 4u);
    flac_put(line, channels, 4u);
    // 16 bits for a sample, and an empty bit
    flac_put(line, 8u, 4u);
    // the number of the frame in a code like UTF-8, with 6 bits in each byte after the first one
    unsigned int after = 0u;
    while ((args->frame >> ((after == 0u) ? 7u : ((5u * after) + 6u))) != 0u)
    {
        after += 1u;
    }
    if (after == 0u)
    {
        flac_put(line, args->frame, 8u);
    }
    else
    {
        // the ones of the first byte count all the bytes
        flac_put(line, (0xff00u >> (after + 1u)) | (args->frame >> (6u * after)), 8u);
        for (unsigned int left = after; left != 0u; left -= 1u)
        {
            flac_put(line, 0x80u | ((args->frame >> (6u * (left - 1u))) & 0x3fu), 8u);
        }
    }
    flac_put(line, args->count - 1u, whole ? 0u : 16u);
    flac_put(line, args->rate, (rate == 13u) ? 16u : 0u);
    flac_put(line, flac_crc(line->out, line->at, s_head_crc, 8u), 8u);
}

unsigned int flac_frame(const FlacCfg *args)
{
    if ((args->rate == 0u) || (args->rate > FLAC_RATE) || (args->count == 0u) || (args->count > FLAC_BLOCK) ||
        (args->frame >= (1u << 31u)))
    {
        return FLAC_RANGE;
    }
    if (args->room < FLAC_FRAME)
    {
        return FLAC_LARGE;
    }
    // the cell starts at a multiple of 16
    FlacWork *const work = (FlacWork *)args->cell;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int left = args->samples[2u * at];
        const int right = args->samples[(2u * at) + 1u];
        work->lanes[0][at] = left;
        work->lanes[1][at] = right;
        // the shift goes down for a sum below 0 too
        work->lanes[FLAC_MEAN][at] = (left + right) >> 1;
        work->lanes[FLAC_APART][at] = left - right;
    }
    for (unsigned int lane = 0u; lane < FLAC_LANES; lane += 1u)
    {
        flac_chosen(work, lane, args->count);
    }
    // the pairs of channels that a frame can have, with their codes
    static const unsigned char s_pairs[4][3] = {
        {0u, 1u, 1u}, {0u, FLAC_APART, 8u}, {FLAC_APART, 1u, 9u}, {FLAC_MEAN, FLAC_APART, 10u}};
    unsigned int best = 0u;
    unsigned int least = 0xffffffffu;
    for (unsigned int pair = 0u; pair < 4u; pair += 1u)
    {
        const unsigned int bits = work->choices[s_pairs[pair][0]].bits + work->choices[s_pairs[pair][1]].bits;
        best = (bits < least) ? pair : best;
        least = (bits < least) ? bits : least;
    }
    FlacBits line = {.out = args->out};
    flac_head_put(&line, args, s_pairs[best][2]);
    flac_lane_put(&line, work, s_pairs[best][0], args->count);
    flac_lane_put(&line, work, s_pairs[best][1], args->count);
    // zeros up to a whole byte
    flac_put(&line, 0u, (8u - line.count) & 7u);
    flac_put(&line, flac_crc(args->out, line.at, s_frame_crc, 16u), 16u);
    *args->size_out = line.at;
    return FLAC_WRITTEN;
}
