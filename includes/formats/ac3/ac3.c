// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ac3.c: the frames of AC-3 of ETSI TS 102 366, for two channels. A frame has six blocks and goes through these steps,
// which clause 7.2 of the standard names:
// - A window takes 512 samples, and the cosine transform gives the 256 lines of a block. A sharp sound gets two short
//   transforms in place of the long one.
// - In each of four bands, the sum and the difference of the channels replace them where that has less energy.
// - Each line becomes an exponent and a mantissa. Blocks whose exponents are near each other share one set.
// - The exponents give a mask. One offset moves it for the whole frame, up to the last bit that the frame has.
//
// The channels do not couple. The standard has no fixed rule for the time of a new set of exponents (ac3_sets_made)
#include "ac3_internal.h"

#include "../ogg/vorbis_internal.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define AC3_CHANNELS 2u
#define AC3_BLOCKS 6u
// the samples of a window, and the bits of a line as a whole number
#define AC3_WINDOW 512u
#define AC3_LINE_BITS 24u
// the bands of the sum and the difference, with their first lines (table 6.25)
#define AC3_PAIRS 4u
// the ways to send a set of exponents: none, or one exponent for 1, 2 or 4 lines (table 6.4)
#define AC3_REUSED 0u
#define AC3_EACH 1u
#define AC3_TWOS 2u
#define AC3_FOURS 3u
// The most that the exponents of a block can be apart from those of the set, as a sum over the lines in quarters
#define AC3_APART 6u
// the word at the start of a frame, and the polynomial of its two check sums without the highest power
#define AC3_SYNC 0x0b77u
#define AC3_POLYNOMIAL 0x8005u
// the bits after the last block: no data of others, a bit of the check sum, and the check sum
#define AC3_END_BITS 18u
// the most bytes that a block can skip
#define AC3_SKIP_MOST 511u
// The level below which a block has no sharp sound, and the shares of a peak for the three sizes of a part (7.2.2)
#define AC3_SILENCE (100.0f / 32768.0f)

// The writer of the bits of a frame, the high bit of a byte first. `bits` holds the last `count` bits
typedef struct
{
    unsigned char *out;
    unsigned int at;
    unsigned long long bits;
    unsigned int count;
} Ac3Line;

// A stream. `code` is that of the samples in a second, and `size` that of the bit rate. `words` is the least count of
// words of a frame, and `part` the rest of it in parts of `rate`, whose sum `owed` gives a frame one word more.
//
// `before` has the last samples of each channel, and `peaks` the peaks of the parts of their last block. The rest is
// the work of a frame
typedef struct
{
    unsigned int rate;
    unsigned int code;
    unsigned int size;
    unsigned int words;
    unsigned int part;
    unsigned int owed;
    unsigned int end;
    unsigned int sharp_before[AC3_CHANNELS];
    float peaks[AC3_CHANNELS][3];
    float past[AC3_CHANNELS][2];
    float samples[AC3_CHANNELS][AC3_LINES + AC3_SAMPLES];
    unsigned char sharp[AC3_CHANNELS][AC3_BLOCKS];
    unsigned char dither[AC3_CHANNELS][AC3_BLOCKS];
    unsigned char paired[AC3_BLOCKS][AC3_PAIRS];
    float lines[AC3_CHANNELS][AC3_BLOCKS][AC3_LINES];
    int whole[AC3_CHANNELS][AC3_BLOCKS][AC3_LINES];
    unsigned char exponents[AC3_CHANNELS][AC3_BLOCKS][AC3_LINES];
    unsigned char way[AC3_CHANNELS][AC3_BLOCKS];
    unsigned char set[AC3_CHANNELS][AC3_BLOCKS];
    short masks[AC3_CHANNELS][AC3_BLOCKS][AC3_BANDS];
    unsigned char pointers[AC3_CHANNELS][AC3_BLOCKS][AC3_LINES];
    unsigned char sides[AC3_FRAME];
    float window[AC3_WINDOW];
    VorbisSetup setup;
    VorbisWork work;
} Ac3Stream;

// the first line of each band of the sum and the difference, and the end of the last one
static const unsigned short s_pairs[AC3_PAIRS + 1u] = {13u, 25u, 37u, 61u, 253u};
// the bits of a mantissa for each quantizer from 5 on, and for the 3rd one. The rest have theirs in groups (table 6.17)
static const unsigned char s_bits[16] = {0u, 0u, 0u, 3u, 0u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 14u, 16u};
// the levels of the first quantizers
static const unsigned char s_levels[6] = {0u, 3u, 5u, 7u, 11u, 15u};

// the low `count` bits of `value` put, 32 at most
static void ac3_put(Ac3Line *line, unsigned int value, unsigned int count)
{
    line->bits = (line->bits << count) | (value & (unsigned int)((1ULL << count) - 1ULL));
    line->count += count;
    while (line->count >= 8u)
    {
        line->count -= 8u;
        // the cast keeps the whole byte above the bits that wait
        line->out[line->at] = (unsigned char)((line->bits >> line->count) & 255ULL);
        line->at += 1u;
    }
}

EMBED_INLINE unsigned int ac3_bits_put(const Ac3Line *line)
{
    return (line->at * 8u) + line->count;
}

// ---- the lines -----------------------------------------------------------------------------------------------------

// 1 where a sharp sound starts in the 256 samples at `from` of the channel `channel` (clause 7.2.2). The high tones of
// the samples are the steps between their steps. The peaks of the parts stay for the next block
static unsigned int ac3_sharp(Ac3Stream *stream, unsigned int channel, const float *from)
{
    static const float s_shares[3] = {0.1f, 0.075f, 0.05f};
    // the peaks of the four parts, and then those of the halves and of the whole block
    float quarters[4] = {0.0f};
    float *const past = stream->past[channel];
    for (unsigned int at = 0u; at < AC3_LINES; at += 1u)
    {
        const float step = from[at] - past[0];
        const float value = (step - past[1]) * 0.25f;
        const float size = (value < 0.0f) ? -value : value;
        past[0] = from[at];
        past[1] = step;
        quarters[at / 64u] = (size > quarters[at / 64u]) ? size : quarters[at / 64u];
    }
    const float halves[2] = {(quarters[0] > quarters[1]) ? quarters[0] : quarters[1],
                             (quarters[2] > quarters[3]) ? quarters[2] : quarters[3]};
    const float all = (halves[0] > halves[1]) ? halves[0] : halves[1];
    float *const before = stream->peaks[channel];
    unsigned int sharp = ((all * s_shares[0]) > before[0]) ? 1u : 0u;
    sharp |= (((halves[0] * s_shares[1]) > before[1]) || ((halves[1] * s_shares[1]) > halves[0])) ? 1u : 0u;
    sharp |= ((quarters[0] * s_shares[2]) > before[2]) ? 1u : 0u;
    for (unsigned int at = 1u; at < 4u; at += 1u)
    {
        sharp |= ((quarters[at] * s_shares[2]) > quarters[at - 1u]) ? 1u : 0u;
    }
    before[0] = all;
    before[1] = halves[1];
    before[2] = quarters[3];
    return (all < AC3_SILENCE) ? 0u : sharp;
}

// The lines of the 512 samples at `from` into `lines`. The equation of clause 7.2.3.2 is a cosine transform of the
// fourth kind over samples that fold
static void ac3_lines_made(Ac3Stream *stream, const float *from, unsigned int sharp, float *lines)
{
    float *const window = stream->window;
    for (unsigned int at = 0u; at < AC3_LINES; at += 1u)
    {
        window[at] = from[at] * ac3_window[at];
        window[AC3_WINDOW - 1u - at] = from[AC3_WINDOW - 1u - at] * ac3_window[at];
    }
    if (sharp == 0u)
    {
        const float by = -2.0f / (float)AC3_WINDOW;
        for (unsigned int at = 0u; at < 128u; at += 1u)
        {
            lines[at] = by * (-window[383u - at] - window[384u + at]);
            lines[128u + at] = by * (window[at] - window[255u - at]);
        }
        vorbis_cosines(&stream->work, lines, 1u, AC3_LINES, lines);
        return;
    }
    const float by = -4.0f / (float)AC3_WINDOW;
    float halves[2][128];
    for (unsigned int at = 0u; at < 128u; at += 1u)
    {
        halves[0][at] = by * (window[at] - window[255u - at]);
        halves[1][at] = by * (-window[383u - at] - window[384u + at]);
    }
    vorbis_cosines(&stream->work, halves[0], 0u, 128u, halves[0]);
    vorbis_cosines(&stream->work, halves[1], 0u, 128u, halves[1]);
    for (unsigned int at = 0u; at < 128u; at += 1u)
    {
        lines[2u * at] = halves[0][at];
        lines[(2u * at) + 1u] = halves[1][at];
    }
}

// The sum and the difference of the channels in the block `block` for each band where one of them has the least energy
// (clause 6.5.3)
static void ac3_paired(Ac3Stream *stream, unsigned int block)
{
    float *const left = stream->lines[0][block];
    float *const right = stream->lines[1][block];
    for (unsigned int pair = 0u; pair < AC3_PAIRS; pair += 1u)
    {
        const unsigned int end = (s_pairs[pair + 1u] < stream->end) ? s_pairs[pair + 1u] : stream->end;
        float own[2] = {0.0f, 0.0f};
        float joined[2] = {0.0f, 0.0f};
        for (unsigned int at = s_pairs[pair]; at < end; at += 1u)
        {
            const float sum = left[at] + right[at];
            const float apart = left[at] - right[at];
            own[0] += left[at] * left[at];
            own[1] += right[at] * right[at];
            joined[0] += sum * sum;
            joined[1] += apart * apart;
        }
        const float own_least = (own[0] < own[1]) ? own[0] : own[1];
        const float joined_least = (joined[0] < joined[1]) ? joined[0] : joined[1];
        const int is_paired = joined_least < own_least;
        stream->paired[block][pair] = is_paired ? 1u : 0u;
        for (unsigned int at = s_pairs[pair]; is_paired && (at < end); at += 1u)
        {
            const float sum = 0.5f * (left[at] + right[at]);
            right[at] = 0.5f * (left[at] - right[at]);
            left[at] = sum;
        }
    }
}

// ---- the exponents -------------------------------------------------------------------------------------------------

// The lines of a block as whole numbers of 24 bits, and their exponents: the zeros before the first one bit
static void ac3_whole_made(Ac3Stream *stream, unsigned int channel, unsigned int block)
{
    const float *const lines = stream->lines[channel][block];
    int *const whole = stream->whole[channel][block];
    for (unsigned int at = 0u; at < stream->end; at += 1u)
    {
        const int most = (1 << AC3_LINE_BITS) - 1;
        const float value = lines[at] * (float)(1 << AC3_LINE_BITS);
        // a line is below 1 but for the rounding, and the number has 25 bits at most
        const int number = (int)(value + ((value < 0.0f) ? -0.5f : 0.5f));
        whole[at] = (number > most) ? most : ((number < -most) ? -most : number);
        // the size of the number is not below 0
        unsigned int left = (unsigned int)((whole[at] < 0) ? -whole[at] : whole[at]);
        unsigned int width = 0u;
        for (unsigned int step = 16u; step != 0u; step /= 2u)
        {
            const unsigned int over = ((left >> step) != 0u) ? step : 0u;
            width += over;
            left >>= over;
        }
        // an exponent is 0 to 24
        stream->exponents[channel][block][at] = (unsigned char)(AC3_LINE_BITS - width - left);
    }
}

// The exponents of a set as a reader has them, for one exponent in each `size` lines (clause 7.2.10). An exponent goes
// down until each step to the next one is 2 at most
static void ac3_exponents_kept(unsigned char *exponents, unsigned int end, unsigned int size)
{
    unsigned char values[AC3_LINES + 12u];
    unsigned int count = 1u;
    values[0] = (exponents[0] < 15u) ? exponents[0] : 15u;
    for (unsigned int from = 1u; from < end; from += size)
    {
        unsigned char least = AC3_EXPONENT_MOST;
        for (unsigned int at = from; (at < (from + size)) && (at < end); at += 1u)
        {
            least = (exponents[at] < least) ? exponents[at] : least;
        }
        values[count] = least;
        count += 1u;
    }
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        // each value is 26 at most
        const unsigned char most = (unsigned char)(values[at - 1u] + 2u);
        values[at] = (values[at] < most) ? values[at] : most;
    }
    for (unsigned int at = count - 1u; at != 0u; at -= 1u)
    {
        // as above
        const unsigned char most = (unsigned char)(values[at] + 2u);
        values[at - 1u] = (values[at - 1u] < most) ? values[at - 1u] : most;
    }
    exponents[0] = values[0];
    for (unsigned int at = 1u; at < end; at += 1u)
    {
        exponents[at] = values[1u + ((at - 1u) / size)];
    }
}

// The sets of exponents of a channel. A block starts a new set where its exponents are far from those of the set, or
// where the kind of its transform changes. The count of the blocks of a set gives its way (clause 7.2.8)
static void ac3_sets_made(Ac3Stream *stream, unsigned int channel)
{
    unsigned int from = 0u;
    while (from < AC3_BLOCKS)
    {
        unsigned char *const own = stream->exponents[channel][from];
        const unsigned int sharp = stream->sharp[channel][from];
        unsigned int next = from + 1u;
        for (; (next < AC3_BLOCKS) && (stream->sharp[channel][next] == sharp); next += 1u)
        {
            const unsigned char *const other = stream->exponents[channel][next];
            unsigned int apart = 0u;
            for (unsigned int at = 0u; at < stream->end; at += 1u)
            {
                // the exponents are 0 to 24
                apart += (unsigned int)((own[at] > other[at]) ? (own[at] - other[at]) : (other[at] - own[at]));
            }
            if ((apart * 4u) > (stream->end * AC3_APART))
            {
                break;
            }
        }
        // the greatest line of all blocks of the set says the exponent
        for (unsigned int block = from + 1u; block < next; block += 1u)
        {
            const unsigned char *const other = stream->exponents[channel][block];
            for (unsigned int at = 0u; at < stream->end; at += 1u)
            {
                own[at] = (other[at] < own[at]) ? other[at] : own[at];
            }
        }
        const unsigned int blocks = next - from;
        const unsigned int way = ((sharp != 0u) || (blocks == 1u)) ? AC3_FOURS : ((blocks <= 3u) ? AC3_TWOS : AC3_EACH);
        ac3_exponents_kept(own, stream->end, 1u << (way - 1u));
        ac3_mask_made(own, stream->end, stream->code, stream->masks[channel][from]);
        for (unsigned int block = from; block < next; block += 1u)
        {
            // a way is 0 to 3, and a block 0 to 5
            stream->way[channel][block] = (unsigned char)((block == from) ? way : AC3_REUSED);
            stream->set[channel][block] = (unsigned char)from;
        }
        from = next;
    }
}

// the exponents of the block `block` of a channel, which starts a set
static void ac3_exponents_put(const Ac3Stream *stream, Ac3Line *line, unsigned int channel, unsigned int block)
{
    const unsigned char *const exponents = stream->exponents[channel][block];
    const unsigned int size = 1u << (stream->way[channel][block] - 1u);
    ac3_put(line, exponents[0], 4u);
    unsigned int before = exponents[0];
    for (unsigned int from = 1u; from < stream->end; from += 3u * size)
    {
        unsigned int group = 0u;
        for (unsigned int part = 0u; part < 3u; part += 1u)
        {
            const unsigned int at = from + (part * size);
            // a part past the last line keeps the exponent
            const unsigned int own = (at < stream->end) ? exponents[at] : before;
            group = (group * 5u) + ((own + 2u) - before);
            before = own;
        }
        ac3_put(line, group, 7u);
    }
    // the reader has no need to scale the block
    ac3_put(line, 0u, 2u);
}

// ---- the mantissas -------------------------------------------------------------------------------------------------

// the bits of the mantissas of the block `block`
static unsigned int ac3_mantissas_bits(const Ac3Stream *stream, unsigned int block)
{
    unsigned int counts[16] = {0u};
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        const unsigned char *const pointers = stream->pointers[channel][stream->set[channel][block]];
        for (unsigned int at = 0u; at < stream->end; at += 1u)
        {
            counts[pointers[at]] += 1u;
        }
    }
    unsigned int bits =
        (((counts[1] + 2u) / 3u) * 5u) + (((counts[2] + 2u) / 3u) * 7u) + (((counts[4] + 1u) / 2u) * 7u);
    for (unsigned int kind = 3u; kind < 16u; kind += 1u)
    {
        bits += counts[kind] * s_bits[kind];
    }
    return bits;
}

// the mantissa of the line `whole` with the exponent `exponent`, for the quantizer `kind` (clause 7.2.13)
static unsigned int ac3_mantissa(int whole, unsigned int exponent, unsigned int kind)
{
    // The exponent is not above the zeros of the number. Thus the product stays inside 24 bits and a sign
    const int value = whole * (1 << exponent);
    if (kind < 6u)
    {
        const long long levels = s_levels[kind];
        // the code is 0 up to the levels less 1
        const long long code = ((value + (1LL << AC3_LINE_BITS)) * levels) >> (AC3_LINE_BITS + 1u);
        return (unsigned int)((code < levels) ? code : (levels - 1LL));
    }
    const unsigned int down = AC3_LINE_BITS + 1u - s_bits[kind];
    const int most = (1 << (s_bits[kind] - 1u)) - 1;
    const int code = (value + (1 << (down - 1u))) >> down;
    // the put keeps the low bits of the number, its sign among them
    return (unsigned int)((code < most) ? code : most);
}

// The mantissas of the block `block`. A group goes out at the place of its first mantissa (clause 6.3.5)
static void ac3_mantissas_put(const Ac3Stream *stream, Ac3Line *line, unsigned int block)
{
    unsigned int values[AC3_CHANNELS * AC3_LINES];
    unsigned char widths[AC3_CHANNELS * AC3_LINES];
    unsigned int count = 0u;
    // the place of the open group of each quantizer, and the mantissas that it still takes
    unsigned int places[6] = {0u};
    unsigned int left[6] = {0u};
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        const unsigned int set = stream->set[channel][block];
        const unsigned char *const pointers = stream->pointers[channel][set];
        const unsigned char *const exponents = stream->exponents[channel][set];
        for (unsigned int at = 0u; at < stream->end; at += 1u)
        {
            const unsigned int kind = pointers[at];
            if (kind == 0u)
            {
                continue;
            }
            const unsigned int code = ac3_mantissa(stream->whole[channel][block][at], exponents[at], kind);
            if ((kind != 1u) && (kind != 2u) && (kind != 4u))
            {
                values[count] = code;
                widths[count] = s_bits[kind];
                count += 1u;
                continue;
            }
            if (left[kind] == 0u)
            {
                left[kind] = (kind == 4u) ? 2u : 3u;
                places[kind] = count;
                values[count] = 0u;
                widths[count] = (kind == 1u) ? 5u : 7u;
                count += 1u;
            }
            left[kind] -= 1u;
            const unsigned int levels = s_levels[kind];
            const unsigned int by = (left[kind] == 2u) ? (levels * levels) : ((left[kind] == 1u) ? levels : 1u);
            values[places[kind]] += code * by;
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        ac3_put(line, values[at], widths[at]);
    }
}

// ---- the frame -----------------------------------------------------------------------------------------------------

// the fields before the first block (clauses 4.3.1 and 4.3.2). `more` is 1 for a frame with a word more
static void ac3_head_put(const Ac3Stream *stream, Ac3Line *line, unsigned int more)
{
    ac3_put(line, AC3_SYNC, 16u);
    // the first check sum comes last
    ac3_put(line, 0u, 16u);
    ac3_put(line, stream->code, 2u);
    ac3_put(line, (2u * stream->size) + more, 6u);
    // the version 8, a complete main sound, and two channels
    ac3_put(line, 8u, 5u);
    ac3_put(line, 0u, 3u);
    ac3_put(line, 2u, 3u);
    // no word on surround sound, and no channel for low tones
    ac3_put(line, 0u, 3u);
    // The level 31, which a reader does not turn down. Then no gain, no language, no word on the room, and no copyright
    ac3_put(line, 31u, 5u);
    ac3_put(line, 0u, 4u);
    // an original stream, with no time code and no other fields
    ac3_put(line, 1u, 1u);
    ac3_put(line, 0u, 3u);
}

// The fields of the block `block` up to its mantissas (clause 4.3.3), with the offset `offset` of the mask. The block
// skips `skip` bytes
static void ac3_side_put(const Ac3Stream *stream, Ac3Line *line, unsigned int block, unsigned int offset,
                         unsigned int skip)
{
    const unsigned int first = (block == 0u) ? 1u : 0u;
    ac3_put(line, stream->sharp[0][block], 1u);
    ac3_put(line, stream->sharp[1][block], 1u);
    ac3_put(line, stream->dither[0][block], 1u);
    ac3_put(line, stream->dither[1][block], 1u);
    // no gain, and the first block says that no channels couple
    ac3_put(line, 0u, 1u);
    ac3_put(line, first * 2u, 1u + first);
    const unsigned char *const paired = stream->paired[block];
    unsigned int changed = first;
    for (unsigned int pair = 0u; (block != 0u) && (pair < AC3_PAIRS); pair += 1u)
    {
        changed |= (unsigned int)(paired[pair] ^ stream->paired[block - 1u][pair]);
    }
    ac3_put(line, changed, 1u);
    for (unsigned int pair = 0u; (changed != 0u) && (pair < AC3_PAIRS); pair += 1u)
    {
        ac3_put(line, paired[pair], 1u);
    }
    ac3_put(line, stream->way[0][block], 2u);
    ac3_put(line, stream->way[1][block], 2u);
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        // the code of the last line that the channel has
        ac3_put(line, ((stream->end - 37u) / 3u) - 12u, (stream->way[channel][block] != AC3_REUSED) ? 6u : 0u);
    }
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        if (stream->way[channel][block] != AC3_REUSED)
        {
            ac3_exponents_put(stream, line, channel, block);
        }
    }
    // the parameters of the mask, and then its offset
    ac3_put(line, first, 1u);
    if (first != 0u)
    {
        ac3_put(line, AC3_SLOW_DECAY, 2u);
        ac3_put(line, AC3_FAST_DECAY, 2u);
        ac3_put(line, AC3_SLOW_GAIN, 2u);
        ac3_put(line, AC3_KNEE, 2u);
        ac3_put(line, AC3_FLOOR, 3u);
    }
    ac3_put(line, first, 1u);
    if (first != 0u)
    {
        ac3_put(line, offset >> 4u, 6u);
        for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
        {
            ac3_put(line, offset & 15u, 4u);
            ac3_put(line, AC3_FAST_GAIN, 3u);
        }
    }
    // no change of the mask by hand
    ac3_put(line, 0u, 1u);
    ac3_put(line, (skip != 0u) ? 1u : 0u, 1u);
    ac3_put(line, skip, (skip != 0u) ? 9u : 0u);
    for (unsigned int at = 0u; at < skip; at += 1u)
    {
        ac3_put(line, 0u, 8u);
    }
}

// The quantizers of each set of the frame for the offset `offset`, and the bits of the mantissas of each block
static void ac3_frame_allocated(Ac3Stream *stream, unsigned int offset, unsigned int *bits)
{
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
        {
            if (stream->set[channel][block] == block)
            {
                ac3_allocated(stream->exponents[channel][block], stream->end, stream->masks[channel][block], offset,
                              stream->pointers[channel][block]);
            }
        }
    }
    for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
    {
        bits[block] = ac3_mantissas_bits(stream, block);
    }
}

// the words of the first five eighths of a frame of `words` words
EMBED_INLINE unsigned int ac3_front(unsigned int words)
{
    return (words / 2u) + (words / 8u);
}

// 1 where the blocks fit a frame of `words` words. The first two blocks go into the first five eighths, and the
// mantissas of the last one into the rest (clause 4.5). The rest keeps room for the fields of the bytes that skip
static int ac3_fits(unsigned int head, const unsigned int *sides, const unsigned int *bits, unsigned int words)
{
    unsigned int all = head + AC3_END_BITS;
    for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
    {
        all += sides[block] + bits[block];
    }
    const unsigned int front = ac3_front(words) * 16u;
    return (all <= (words * 16u)) && ((head + sides[0] + bits[0] + sides[1] + bits[1]) <= front) &&
           ((bits[AC3_BLOCKS - 1u] + AC3_END_BITS + 48u) <= ((words * 16u) - front));
}

// `one` times `other`, both polynomials of 16 bits, modulo the polynomial of the check sums
static unsigned int ac3_product(unsigned int one, unsigned int other)
{
    unsigned int product = 0u;
    for (unsigned int bit = 16u; bit != 0u; bit -= 1u)
    {
        const unsigned int over = (product >> 15u) & 1u;
        product = ((product << 1u) & 0xffffu) ^ (over * AC3_POLYNOMIAL);
        product ^= ((other >> (bit - 1u)) & 1u) * one;
    }
    return product;
}

// the check sum of `bytes` bytes at `data`, four bits a step
static unsigned int ac3_sum(const unsigned char *data, unsigned int bytes)
{
    static const unsigned short s_rows[16] = {0x0000u, 0x8005u, 0x800fu, 0x000au, 0x801bu, 0x001eu, 0x0014u, 0x8011u,
                                              0x8033u, 0x0036u, 0x003cu, 0x8039u, 0x0028u, 0x802du, 0x8027u, 0x0022u};
    unsigned int sum = 0u;
    for (unsigned int at = 0u; at < bytes; at += 1u)
    {
        sum = ((sum << 4u) & 0xffffu) ^ s_rows[((sum >> 12u) ^ (data[at] >> 4u)) & 15u];
        sum = ((sum << 4u) & 0xffffu) ^ s_rows[((sum >> 12u) ^ data[at]) & 15u];
    }
    return sum;
}

// The two check sums of the frame of `words` words at `out` (clause 6.10.1). The first one stands before its data, and
// the sum over both must be 0. Thus it is the sum of the data over the power of x that the bits after it give
static void ac3_checked(unsigned char *out, unsigned int words)
{
    const unsigned int front = 2u * ac3_front(words);
    unsigned int over = 1u;
    // 1 over x, whose square stands for each next bit of the power
    unsigned int step = 0xc002u;
    for (unsigned int left = ((front - 4u) * 8u) + 16u; left != 0u; left >>= 1u)
    {
        over = ((left & 1u) != 0u) ? ac3_product(over, step) : over;
        step = ac3_product(step, step);
    }
    const unsigned int first = ac3_product(ac3_sum(&out[4], front - 4u), over);
    // both halves are bytes
    out[2] = (unsigned char)(first >> 8u);
    out[3] = (unsigned char)(first & 255u);
    unsigned int last = ac3_sum(&out[2], (2u * words) - 4u);
    if (last == AC3_SYNC)
    {
        // the free bit before the sum turns, as the sum must not look like the start of a frame
        out[(2u * words) - 3u] ^= 1u;
        last = ac3_sum(&out[2], (2u * words) - 4u);
    }
    // as above
    out[(2u * words) - 2u] = (unsigned char)(last >> 8u);
    out[(2u * words) - 1u] = (unsigned char)(last & 255u);
}

unsigned long long ac3_bytes(const Ac3Cfg *args)
{
    (void)args;
    return EMBED_SIZEOF(Ac3Stream);
}

unsigned int ac3_begun(const Ac3Cfg *args)
{
    unsigned int size = 0u;
    while ((size < AC3_RATES) && (ac3_rates[size] != args->kbits))
    {
        size += 1u;
    }
    if ((size == AC3_RATES) || (args->kbits < AC3_KBITS_LEAST) ||
        ((args->rate != 48000u) && (args->rate != 44100u) && (args->rate != 32000u)))
    {
        return AC3_RANGE;
    }
    // the cell starts at a multiple of 16
    Ac3Stream *const stream = (Ac3Stream *)args->cell;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stream, .val = 0, .bytes = EMBED_SIZEOF(Ac3Stream));
    stream->rate = args->rate;
    stream->code = (args->rate == 48000u) ? 0u : ((args->rate == 44100u) ? 1u : 2u);
    stream->size = size;
    // 1536 samples at a thousand bits, in words of 16 bits
    stream->words = (args->kbits * 96000u) / args->rate;
    stream->part = (args->kbits * 96000u) % args->rate;
    // the lines that a frame has room for, up to the one of the code 60 at most
    const unsigned int band = (args->kbits >= 256u) ? 60u : ((args->kbits >= 160u) ? 48u : 32u);
    stream->end = ((band + 12u) * 3u) + 37u;
    stream->setup.block[0] = AC3_LINES;
    stream->setup.block[1] = AC3_WINDOW;
    vorbis_work_begun(&stream->setup, &stream->work);
    return AC3_WRITTEN;
}

// the samples of `args` behind the last ones of the frame before, and the lines of each block
static void ac3_taken(Ac3Stream *stream, const Ac3Cfg *args)
{
    for (unsigned int channel = 0u; channel < AC3_CHANNELS; channel += 1u)
    {
        float *const samples = stream->samples[channel];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = samples, .src = &samples[AC3_SAMPLES],
                   .bytes = AC3_LINES * EMBED_SIZEOF(float));
        for (unsigned int at = 0u; at < AC3_SAMPLES; at += 1u)
        {
            samples[AC3_LINES + at] =
                (at < args->count) ? ((float)args->samples[(2u * at) + channel] / 32768.0f) : 0.0f;
        }
        for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
        {
            const float *const from = &samples[block * AC3_LINES];
            const unsigned int sharp = ac3_sharp(stream, channel, &from[AC3_LINES]);
            // both are 0 or 1
            stream->sharp[channel][block] = (unsigned char)sharp;
            stream->dither[channel][block] = ((sharp | stream->sharp_before[channel]) != 0u) ? 0u : 1u;
            stream->sharp_before[channel] = sharp;
            ac3_lines_made(stream, from, sharp, stream->lines[channel][block]);
        }
    }
}

unsigned int ac3_frame(const Ac3Cfg *args)
{
    // the cell starts at a multiple of 16
    Ac3Stream *const stream = (Ac3Stream *)args->cell;
    if ((stream->rate == 0u) || (args->count > AC3_SAMPLES))
    {
        return AC3_RANGE;
    }
    if (args->room < AC3_FRAME)
    {
        return AC3_LARGE;
    }
    ac3_taken(stream, args);
    for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
    {
        ac3_paired(stream, block);
        ac3_whole_made(stream, 0u, block);
        ac3_whole_made(stream, 1u, block);
    }
    ac3_sets_made(stream, 0u);
    ac3_sets_made(stream, 1u);
    stream->owed += stream->part;
    const unsigned int more = (stream->owed >= stream->rate) ? 1u : 0u;
    stream->owed -= more * stream->rate;
    const unsigned int words = stream->words + more;

    // the bits of the fields, which the offset does not change
    Ac3Line line = {.out = stream->sides};
    ac3_head_put(stream, &line, more);
    const unsigned int head = ac3_bits_put(&line);
    unsigned int sides[AC3_BLOCKS];
    for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
    {
        line = (Ac3Line){.out = stream->sides};
        ac3_side_put(stream, &line, block, 0u, 0u);
        sides[block] = ac3_bits_put(&line);
    }
    // the greatest offset whose mantissas fit, from the high bit of the offset down
    unsigned int bits[AC3_BLOCKS];
    unsigned int offset = 0u;
    for (unsigned int step = AC3_OFFSETS / 2u; step != 0u; step /= 2u)
    {
        ac3_frame_allocated(stream, offset + step, bits);
        offset += ac3_fits(head, sides, bits, words) ? step : 0u;
    }
    ac3_frame_allocated(stream, offset, bits);
    if (!ac3_fits(head, sides, bits, words))
    {
        return AC3_RANGE;
    }

    // The mantissas of the last block start after five eighths of the frame. The blocks skip bytes up to there, the
    // first blocks first
    unsigned int before = head + sides[AC3_BLOCKS - 1u];
    for (unsigned int block = 0u; block < (AC3_BLOCKS - 1u); block += 1u)
    {
        before += sides[block] + bits[block];
    }
    line = (Ac3Line){.out = args->out};
    ac3_head_put(stream, &line, more);
    for (unsigned int block = 0u; block < AC3_BLOCKS; block += 1u)
    {
        const unsigned int front = ac3_front(words) * 16u;
        const unsigned int lack = (front > before) ? (front - before) : 0u;
        // the count of the bytes takes 9 bits itself, and a block that skips has one byte at least
        const unsigned int wanted = (lack > 17u) ? ((lack - 9u + 7u) / 8u) : ((lack != 0u) ? 1u : 0u);
        const unsigned int skip = (wanted < AC3_SKIP_MOST) ? wanted : AC3_SKIP_MOST;
        before += (skip != 0u) ? (9u + (8u * skip)) : 0u;
        ac3_side_put(stream, &line, block, offset, skip);
        ac3_mantissas_put(stream, &line, block);
    }
    // zeros up to the end of the frame, which say that it has no data of others
    while (ac3_bits_put(&line) < (words * 16u))
    {
        const unsigned int left = (words * 16u) - ac3_bits_put(&line);
        ac3_put(&line, 0u, (left < 8u) ? left : 8u);
    }
    ac3_checked(args->out, words);
    *args->size_out = 2ULL * words;
    return AC3_WRITTEN;
}
