// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_tables.h: the tables of the specification of AV1 that are not chances (av1_tables.c)
#ifndef AV1_TABLES_H
#define AV1_TABLES_H

// the steps of the quantizer for the first coefficient of a transform and for the others, for samples of 8 bits
extern const unsigned short av1_first_steps[256];
extern const unsigned short av1_rest_steps[256];
// the cosine of each 128th of a half turn from 0 to 64, times 4096
extern const unsigned short av1_cosines[65];
// The weights of the smooth predictions for the sides 4, 8, 16, 32 and 64, one after another. A side of n starts at n -
// 4
extern const unsigned char av1_smooth[124];
// The places of the coefficients in the order of the tokens, for the sides 4, 8, 16 and 32. The names with two sides
// have the width first
extern const unsigned short av1_scan_4[16];
extern const unsigned short av1_scan_8[64];
extern const unsigned short av1_scan_16[256];
extern const unsigned short av1_scan_32[1024];
extern const unsigned short av1_scan_4_8[32];
extern const unsigned short av1_scan_8_4[32];
extern const unsigned short av1_scan_8_16[128];
extern const unsigned short av1_scan_16_8[128];
extern const unsigned short av1_scan_16_32[512];
extern const unsigned short av1_scan_32_16[512];
// the price of a symbol in 256ths of a bit, by its chance in 512ths
extern const unsigned short av1_prices[512];

#endif
