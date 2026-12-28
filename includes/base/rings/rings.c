// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings.c: the block of the rings of base, one static cell of the linker's, each part's size its module's own count
// (rings.h)
#include "rings.h"
#include "../../network/comms/comms_internal.h"
#include "../../network/comms/interface_internal.h"
#include "../../network/comms/interface_serve.h"
#include "../../program/command_line/notices_internal.h"
#include "../../program/machine/reach.h"
#include "../../program/machine/report.h"

// each part's bytes, in the parts' order
static const unsigned long long s_bytes[RINGS_COUNT] = {
    NOTICES_PART_BYTES,          COMMS_RING_BYTES, REPORT_ERRORS_RING_BYTES, INTERFACE_CLIENTS_RING_BYTES,
    INTERFACE_JOINED_RING_BYTES, REACH_RING_BYTES,
};

// the block, every part's bytes rounded to the boundary, one after another in the parts' order
#define RINGS_BLOCK_BYTES                                                                                              \
    (RINGS_ALIGNED(NOTICES_PART_BYTES) + RINGS_ALIGNED(COMMS_RING_BYTES) + RINGS_ALIGNED(REPORT_ERRORS_RING_BYTES) +   \
     RINGS_ALIGNED(INTERFACE_CLIENTS_RING_BYTES) + RINGS_ALIGNED(INTERFACE_JOINED_RING_BYTES) +                        \
     RINGS_ALIGNED(REACH_RING_BYTES))
EMBED_ALIGN(RINGS_ALIGN) static unsigned char s_block[RINGS_BLOCK_BYTES];

unsigned char *rings_part(const RingsPartCfg *args)
{
    if (args->part >= RINGS_COUNT)
    {
        return rings_own_part(args);
    }
    unsigned long long at = 0ULL;
    for (unsigned int part = 0u; part < args->part; part += 1u)
    {
        at += RINGS_ALIGNED(s_bytes[part]);
    }
    return s_block + at;
}

unsigned long long rings_bytes(const RingsPartCfg *args)
{
    return (args->part < RINGS_COUNT) ? s_bytes[args->part] : rings_own_bytes(args);
}

void rings_positioned(void)
{
    rings_own_positioned();
}
