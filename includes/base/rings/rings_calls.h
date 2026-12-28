// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rings_calls.h: the part of rings.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef RINGS_CALLS_H
#define RINGS_CALLS_H
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

// the boundary each part starts on, and `bytes` rounded up to it
#define RINGS_ALIGN 64ULL
#define RINGS_ALIGNED(bytes_) ((((unsigned long long)(bytes_)) + RINGS_ALIGN - 1ULL) & ~(RINGS_ALIGN - 1ULL))

// The parts of base. They are the notices' list, the comms channels' last messages, the run's kept errors, the
// interface's client and joined places, and the reach interface's places. A program numbers its own parts from
// RINGS_COUNT on, and gives them through the calls rings_own_part, rings_own_bytes and rings_own_positioned (rings.h)
#define RINGS_PARTS(part_)                                                                                             \
    part_(NOTICES) part_(COMMS) part_(REPORT_ERRORS) part_(INTERFACE_CLIENTS) part_(INTERFACE_JOINED) part_(REACH)
#define RINGS_PART_NAMED(name_) RINGS_##name_,
enum
{
    RINGS_PARTS(RINGS_PART_NAMED) RINGS_COUNT
};

#endif
