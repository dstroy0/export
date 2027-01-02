// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// clipboard_units.h: the UTF-16 units of a copy read out of the pool, for the clipboard of each system
#ifndef CLIPBOARD_UNITS_H
#define CLIPBOARD_UNITS_H

#include "base/pool/pool.h"
#include "embed_types.h"
#include "platform/platform_services.h"

#define CLIPBOARD_UNIT_BYTES 2u

// The bytes of `args` read behind the `*at` units that `units` holds, of the `capacity` that it has room for. `*at`
// moves past them. 1, or 0 where they do not fit or the read fails
static inline int clipboard_units_read(const CarcerMovableCfg *args, void *units, unsigned long long capacity,
                                       unsigned long long *at)
{
    const unsigned long long count = args->bytes / CLIPBOARD_UNIT_BYTES;
    if ((units == EMBED_NULL) || (count > (capacity - *at)))
    {
        return 0;
    }
    // Explicit cast steps over the units before by their bytes
    const int read = g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->cell,
                            .offset = args->offset,
                            .dst = (unsigned char *)units + (*at * CLIPBOARD_UNIT_BYTES),
                            .bytes = count * CLIPBOARD_UNIT_BYTES});
    *at += read ? count : 0ULL;
    return read;
}

#endif
