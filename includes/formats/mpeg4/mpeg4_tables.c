// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mpeg4_tables.c: the codes of MPEG-4 Visual, as Annex B of the format gives them. The codes of the levels
// go by the end of the block first. The zeros before a level come next, and then the level. No code has the bit of its
// sign
#include "mpeg4_internal.h"

// the levels of an intra block (table B-16)
static const Mpeg4Code s_intra[102] = {
    {0x2u, 2u},   {0x6u, 3u},   {0xfu, 4u},   {0xdu, 5u},   {0xcu, 5u},   {0x15u, 6u},  {0x13u, 6u},  {0x12u, 6u},
    {0x17u, 7u},  {0x1fu, 8u},  {0x1eu, 8u},  {0x1du, 8u},  {0x25u, 9u},  {0x24u, 9u},  {0x23u, 9u},  {0x21u, 9u},
    {0x21u, 10u}, {0x20u, 10u}, {0xfu, 10u},  {0xeu, 10u},  {0x7u, 11u},  {0x6u, 11u},  {0x20u, 11u}, {0x21u, 11u},
    {0x50u, 12u}, {0x51u, 12u}, {0x52u, 12u}, {0xeu, 4u},   {0x14u, 6u},  {0x16u, 7u},  {0x1cu, 8u},  {0x20u, 9u},
    {0x1fu, 9u},  {0xdu, 10u},  {0x22u, 11u}, {0x53u, 12u}, {0x55u, 12u}, {0xbu, 5u},   {0x15u, 7u},  {0x1eu, 9u},
    {0xcu, 10u},  {0x56u, 12u}, {0x11u, 6u},  {0x1bu, 8u},  {0x1du, 9u},  {0xbu, 10u},  {0x10u, 6u},  {0x22u, 9u},
    {0xau, 10u},  {0xdu, 6u},   {0x1cu, 9u},  {0x8u, 10u},  {0x12u, 7u},  {0x1bu, 9u},  {0x54u, 12u}, {0x14u, 7u},
    {0x1au, 9u},  {0x57u, 12u}, {0x19u, 8u},  {0x9u, 10u},  {0x18u, 8u},  {0x23u, 11u}, {0x17u, 8u},  {0x19u, 9u},
    {0x18u, 9u},  {0x7u, 10u},  {0x58u, 12u}, {0x7u, 4u},   {0xcu, 6u},   {0x16u, 8u},  {0x17u, 9u},  {0x6u, 10u},
    {0x5u, 11u},  {0x4u, 11u},  {0x59u, 12u}, {0xfu, 6u},   {0x16u, 9u},  {0x5u, 10u},  {0xeu, 6u},   {0x4u, 10u},
    {0x11u, 7u},  {0x24u, 11u}, {0x10u, 7u},  {0x25u, 11u}, {0x13u, 7u},  {0x5au, 12u}, {0x15u, 8u},  {0x5bu, 12u},
    {0x14u, 8u},  {0x13u, 8u},  {0x1au, 8u},  {0x15u, 9u},  {0x14u, 9u},  {0x13u, 9u},  {0x12u, 9u},  {0x11u, 9u},
    {0x26u, 11u}, {0x27u, 11u}, {0x5cu, 12u}, {0x5du, 12u}, {0x5eu, 12u}, {0x5fu, 12u}};
static const Mpeg4Run s_intra_runs[128] = {
    {0u, 27u}, {27u, 10u}, {37u, 5u}, {42u, 4u},  {46u, 3u},  {49u, 3u}, {52u, 3u}, {55u, 3u}, {58u, 2u}, {60u, 2u},
    {62u, 1u}, {63u, 1u},  {64u, 1u}, {65u, 1u},  {66u, 1u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {67u, 8u},  {75u, 3u}, {78u, 2u}, {80u, 2u}, {82u, 2u}, {84u, 2u},
    {86u, 2u}, {88u, 1u},  {89u, 1u}, {90u, 1u},  {91u, 1u},  {92u, 1u}, {93u, 1u}, {94u, 1u}, {95u, 1u}, {96u, 1u},
    {97u, 1u}, {98u, 1u},  {99u, 1u}, {100u, 1u}, {101u, 1u}, {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},   {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u}};
static const signed char s_intra_reach[2][28] = {
    {-1, 14, 9, 7, 3, 2, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {-1, 20, 6, 1, 0, 0, 0, 0, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}};
const Mpeg4Codes mpeg4_intra_codes = {s_intra, s_intra_runs, s_intra_reach};

// the levels of another block (table B-17)
static const Mpeg4Code s_inter[102] = {
    {0x2u, 2u},   {0xfu, 4u},   {0x15u, 6u},  {0x17u, 7u},  {0x1fu, 8u},  {0x25u, 9u},  {0x24u, 9u},  {0x21u, 10u},
    {0x20u, 10u}, {0x7u, 11u},  {0x6u, 11u},  {0x20u, 11u}, {0x6u, 3u},   {0x14u, 6u},  {0x1eu, 8u},  {0xfu, 10u},
    {0x21u, 11u}, {0x50u, 12u}, {0xeu, 4u},   {0x1du, 8u},  {0xeu, 10u},  {0x51u, 12u}, {0xdu, 5u},   {0x23u, 9u},
    {0xdu, 10u},  {0xcu, 5u},   {0x22u, 9u},  {0x52u, 12u}, {0xbu, 5u},   {0xcu, 10u},  {0x53u, 12u}, {0x13u, 6u},
    {0xbu, 10u},  {0x54u, 12u}, {0x12u, 6u},  {0xau, 10u},  {0x11u, 6u},  {0x9u, 10u},  {0x10u, 6u},  {0x8u, 10u},
    {0x16u, 7u},  {0x55u, 12u}, {0x15u, 7u},  {0x14u, 7u},  {0x1cu, 8u},  {0x1bu, 8u},  {0x21u, 9u},  {0x20u, 9u},
    {0x1fu, 9u},  {0x1eu, 9u},  {0x1du, 9u},  {0x1cu, 9u},  {0x1bu, 9u},  {0x1au, 9u},  {0x22u, 11u}, {0x23u, 11u},
    {0x56u, 12u}, {0x57u, 12u}, {0x7u, 4u},   {0x19u, 9u},  {0x5u, 11u},  {0xfu, 6u},   {0x4u, 11u},  {0xeu, 6u},
    {0xdu, 6u},   {0xcu, 6u},   {0x13u, 7u},  {0x12u, 7u},  {0x11u, 7u},  {0x10u, 7u},  {0x1au, 8u},  {0x19u, 8u},
    {0x18u, 8u},  {0x17u, 8u},  {0x16u, 8u},  {0x15u, 8u},  {0x14u, 8u},  {0x13u, 8u},  {0x18u, 9u},  {0x17u, 9u},
    {0x16u, 9u},  {0x15u, 9u},  {0x14u, 9u},  {0x13u, 9u},  {0x12u, 9u},  {0x11u, 9u},  {0x7u, 10u},  {0x6u, 10u},
    {0x5u, 10u},  {0x4u, 10u},  {0x24u, 11u}, {0x25u, 11u}, {0x26u, 11u}, {0x27u, 11u}, {0x58u, 12u}, {0x59u, 12u},
    {0x5au, 12u}, {0x5bu, 12u}, {0x5cu, 12u}, {0x5du, 12u}, {0x5eu, 12u}, {0x5fu, 12u}};
static const Mpeg4Run s_inter_runs[128] = {
    {0u, 12u}, {12u, 6u}, {18u, 4u}, {22u, 3u},  {25u, 3u},  {28u, 3u}, {31u, 3u}, {34u, 2u}, {36u, 2u}, {38u, 2u},
    {40u, 2u}, {42u, 1u}, {43u, 1u}, {44u, 1u},  {45u, 1u},  {46u, 1u}, {47u, 1u}, {48u, 1u}, {49u, 1u}, {50u, 1u},
    {51u, 1u}, {52u, 1u}, {53u, 1u}, {54u, 1u},  {55u, 1u},  {56u, 1u}, {57u, 1u}, {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {58u, 3u},  {61u, 2u}, {63u, 1u}, {64u, 1u}, {65u, 1u}, {66u, 1u},
    {67u, 1u}, {68u, 1u}, {69u, 1u}, {70u, 1u},  {71u, 1u},  {72u, 1u}, {73u, 1u}, {74u, 1u}, {75u, 1u}, {76u, 1u},
    {77u, 1u}, {78u, 1u}, {79u, 1u}, {80u, 1u},  {81u, 1u},  {82u, 1u}, {83u, 1u}, {84u, 1u}, {85u, 1u}, {86u, 1u},
    {87u, 1u}, {88u, 1u}, {89u, 1u}, {90u, 1u},  {91u, 1u},  {92u, 1u}, {93u, 1u}, {94u, 1u}, {95u, 1u}, {96u, 1u},
    {97u, 1u}, {98u, 1u}, {99u, 1u}, {100u, 1u}, {101u, 1u}, {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},
    {0u, 0u},  {0u, 0u},  {0u, 0u},  {0u, 0u},   {0u, 0u},   {0u, 0u},  {0u, 0u},  {0u, 0u}};
static const signed char s_inter_reach[2][28] = {
    {-1, 26, 10, 6, 2, 1, 1, 0, 0, 0, 0, 0, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, 40, 1, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}};
const Mpeg4Codes mpeg4_inter_codes = {s_inter, s_inter_runs, s_inter_reach};

const Mpeg4Code mpeg4_vector_codes[33] = {
    {0x1u, 1u},   {0x2u, 3u},   {0x2u, 4u},   {0x2u, 5u},   {0x6u, 7u},   {0xau, 8u},   {0x8u, 8u},
    {0x6u, 8u},   {0x16u, 10u}, {0x14u, 10u}, {0x12u, 10u}, {0x22u, 11u}, {0x20u, 11u}, {0x1eu, 11u},
    {0x1cu, 11u}, {0x1au, 11u}, {0x18u, 11u}, {0x16u, 11u}, {0x14u, 11u}, {0x12u, 11u}, {0x10u, 11u},
    {0xeu, 11u},  {0xcu, 11u},  {0xau, 11u},  {0x8u, 11u},  {0xeu, 12u},  {0xcu, 12u},  {0xau, 12u},
    {0x8u, 12u},  {0x6u, 12u},  {0x4u, 12u},  {0x6u, 13u},  {0x4u, 13u}};
const Mpeg4Code mpeg4_first_codes[2][13] = {{{0x3u, 3u},
                                             {0x3u, 2u},
                                             {0x2u, 2u},
                                             {0x2u, 3u},
                                             {0x1u, 3u},
                                             {0x1u, 4u},
                                             {0x1u, 5u},
                                             {0x1u, 6u},
                                             {0x1u, 7u},
                                             {0x1u, 8u},
                                             {0x1u, 9u},
                                             {0x1u, 10u},
                                             {0x1u, 11u}},
                                            {{0x3u, 2u},
                                             {0x2u, 2u},
                                             {0x1u, 2u},
                                             {0x1u, 3u},
                                             {0x1u, 4u},
                                             {0x1u, 5u},
                                             {0x1u, 6u},
                                             {0x1u, 7u},
                                             {0x1u, 8u},
                                             {0x1u, 9u},
                                             {0x1u, 10u},
                                             {0x1u, 11u},
                                             {0x1u, 12u}}};
const Mpeg4Code mpeg4_kind_codes[3][4] = {{{0x1u, 1u}, {0x1u, 3u}, {0x2u, 3u}, {0x3u, 3u}},
                                          {{0x1u, 1u}, {0x3u, 4u}, {0x2u, 4u}, {0x5u, 6u}},
                                          {{0x3u, 5u}, {0x4u, 8u}, {0x3u, 8u}, {0x3u, 7u}}};
const Mpeg4Code mpeg4_pattern_codes[16] = {{0x3u, 4u}, {0x5u, 5u}, {0x4u, 5u}, {0x9u, 4u}, {0x3u, 5u}, {0x7u, 4u},
                                           {0x2u, 6u}, {0xbu, 4u}, {0x2u, 5u}, {0x3u, 6u}, {0x5u, 4u}, {0xau, 4u},
                                           {0x4u, 4u}, {0x8u, 4u}, {0x6u, 4u}, {0x3u, 2u}};

const unsigned char mpeg4_orders[3][MPEG4_VALUES] = {
    {0u,  1u,  8u,  16u, 9u,  2u,  3u,  10u, 17u, 24u, 32u, 25u, 18u, 11u, 4u,  5u,  12u, 19u, 26u, 33u, 40u, 48u,
     41u, 34u, 27u, 20u, 13u, 6u,  7u,  14u, 21u, 28u, 35u, 42u, 49u, 56u, 57u, 50u, 43u, 36u, 29u, 22u, 15u, 23u,
     30u, 37u, 44u, 51u, 58u, 59u, 52u, 45u, 38u, 31u, 39u, 46u, 53u, 60u, 61u, 54u, 47u, 55u, 62u, 63u},
    {0u,  1u,  2u,  3u,  8u,  9u,  16u, 17u, 10u, 11u, 4u,  5u,  6u,  7u,  15u, 14u, 13u, 12u, 19u, 18u, 24u, 25u,
     32u, 33u, 26u, 27u, 20u, 21u, 22u, 23u, 28u, 29u, 30u, 31u, 34u, 35u, 40u, 41u, 48u, 49u, 42u, 43u, 36u, 37u,
     38u, 39u, 44u, 45u, 46u, 47u, 50u, 51u, 56u, 57u, 58u, 59u, 52u, 53u, 54u, 55u, 60u, 61u, 62u, 63u},
    {0u,  8u,  16u, 24u, 1u,  9u,  2u,  10u, 17u, 25u, 32u, 40u, 48u, 56u, 57u, 49u, 41u, 33u, 26u, 18u, 3u,  11u,
     4u,  12u, 19u, 27u, 34u, 42u, 50u, 58u, 35u, 43u, 51u, 59u, 20u, 28u, 5u,  13u, 6u,  14u, 21u, 29u, 36u, 44u,
     52u, 60u, 37u, 45u, 53u, 61u, 22u, 30u, 7u,  15u, 23u, 31u, 38u, 46u, 54u, 62u, 39u, 47u, 55u, 63u}};
