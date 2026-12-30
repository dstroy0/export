// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// match_agree.h: the length of a match in the input of an encoder. The encoders of Deflate and of zstd share it
#ifndef MATCH_AGREE_H
#define MATCH_AGREE_H

#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_compiler_directives.h"
#include "memoria_operor/memoria_operor.h"
#include "verbum_scrutor/verbum_scrutor.h"

// The count of the bytes at `earlier` and at `at` of the `in_bytes` bytes at `in` that agree, `limit` at most. The
// function cellul.diff gives it, a word at a time. Its read passes its extent by a word less one byte. It reads in place
// up to a word short of the input's end. The few bytes after that go through it from copies with room after them
EMBED_INLINE unsigned long long match_agree(const unsigned char *in, unsigned long long in_bytes,
                                            unsigned long long earlier, unsigned long long at, unsigned long long limit)
{
    const unsigned long long over = MMGR_SWAR_BYTES - 1ULL;
    const unsigned long long readable = in_bytes - at;
    const unsigned long long in_place =
        (readable > (limit + over)) ? limit : ((readable > over) ? (readable - over) : 0ULL);
    const unsigned long long agreed =
        EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = (const char *)&in[earlier],
                   .other = (const char *)&in[at], .cap = in_place);
    if ((agreed < in_place) || (in_place == limit))
    {
        return agreed;
    }
    // the bytes left are fewer than a word, copied with a word of room after them
    char first[2u * MMGR_SWAR_BYTES] = {0};
    char second[2u * MMGR_SWAR_BYTES] = {0};
    const unsigned long long left = limit - in_place;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first, .src = &in[earlier + in_place], .bytes = left);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = second, .src = &in[at + in_place], .bytes = left);
    return in_place + EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = first, .other = second, .cap = left);
}

#endif
