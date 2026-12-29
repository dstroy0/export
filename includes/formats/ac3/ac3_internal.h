// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ac3_internal.h: the tables of AC-3 and the allocation of its bits, between ac3.c, ac3_allocate.c and ac3_tables.c.
// The numbers of the tables and of the clauses are those of ETSI TS 102 366 V1.4.1
#ifndef AC3_INTERNAL_H
#define AC3_INTERNAL_H
#include "ac3.h"

// the coefficients of a block, the bands of the mask, and the bit rates
#define AC3_LINES 256u
#define AC3_BANDS 50u
#define AC3_RATES 19u
// the exponent of a coefficient of 0, the greatest one of all
#define AC3_EXPONENT_MOST 24u

// The parameters of the mask that each frame has, as clause 7.2.12 gives them for a basic writer. They are the codes
// of the slow decay, the fast decay, the slow gain, the knee, the floor and the fast gain
#define AC3_SLOW_DECAY 2u
#define AC3_FAST_DECAY 1u
#define AC3_SLOW_GAIN 1u
#define AC3_KNEE 2u
#define AC3_FLOOR 4u
#define AC3_FAST_GAIN 4u
// the values of the offset of the mask, whose high 6 bits are the coarse part and whose low 4 bits are the fine one
#define AC3_OFFSETS 1024u

extern const unsigned short ac3_rates[AC3_RATES];
extern const unsigned char ac3_bands[AC3_BANDS + 1u];
extern const unsigned char ac3_added[256];
extern const short ac3_hearing[3][AC3_BANDS];
extern const unsigned char ac3_pointers[64];
extern const float ac3_window[256];

// the mask of a channel whose first `end` coefficients have the exponents `exponents`, for the code `rate` of the
// samples in a second (clauses 6.2.2.2 to 6.2.2.5). A reader makes the same one
void ac3_mask_made(const unsigned char *exponents, unsigned int end, unsigned int rate, short *mask);
// The quantizer of each of the first `end` coefficients into `pointers`, where the mask goes down by the offset
// `offset` (clause 6.2.2.7)
void ac3_allocated(const unsigned char *exponents, unsigned int end, const short *mask, unsigned int offset,
                   unsigned char *pointers);

#endif
