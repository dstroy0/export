// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// av1_chances.h: the chances of each symbol of AV1 that the writer uses, as section 10 of the specification has them. A
// row has the sum of the chances up to each value, out of 32768. The last number of a row counts how often the row went
// out, up to 32. A row learns fast at first and then more slowly (av1_symbols.c)
#ifndef AV1_CHANCES_H
#define AV1_CHANCES_H

// the chances of the modes and the vectors of a block
typedef struct
{
    // the luma mode in a key frame, by the modes above and to the left
    unsigned short key_modes[5][5][14];
    // the luma mode in another frame, by the size of the block
    unsigned short modes[4][14];
    // the chroma mode of a block of 32 at most, by its luma mode
    unsigned short chroma[13][15];
    // the same for a block of 64
    unsigned short chroma_wide[13][14];
    // the turn of a mode with a direction
    unsigned short angles[8][8];
    // the partition of a square of 8, 16, 32 and 64, by the sizes above and to the left
    unsigned short split_8[4][5];
    unsigned short split_16[4][11];
    unsigned short split_32[4][11];
    unsigned short split_64[4][11];
    // whether a block has no coefficients
    unsigned short skip[3][3];
    // the transform of a block from this frame, by its size and its mode
    unsigned short turned[3][13][6];
    // the transform of a block from another frame, by its size
    unsigned short turned_moved[4][3];
    // the signs and the sizes of the chroma from the luma
    unsigned short luma_signs[9];
    unsigned short luma_sizes[6][17];
    // whether a block comes from another frame
    unsigned short moved[4][3];
    // which frame it comes from
    unsigned short frames[3][6][3];
    // the ways to a vector, and the choice among the near ones
    unsigned short new_vector[6][3];
    unsigned short zero_vector[2][3];
    unsigned short near_vector[6][3];
    unsigned short near_place[3][3];
    // a vector: which components are not 0, then the sign, the class and the bits of each one
    unsigned short joint[5];
    unsigned short sign[2][3];
    unsigned short class_of[2][12];
    unsigned short low_bit[2][3];
    unsigned short low_part[2][2][5];
    unsigned short low_half[2][3];
    unsigned short bits[2][10][3];
    unsigned short part[2][5];
    unsigned short half[2][3];
    // whether the luma of a block has a palette, by its size and the blocks round it, and the same for its chroma
    unsigned short palette[7][3][3];
    unsigned short palette_chroma[2][3];
    // the values of a palette, by the size of the block, and a pixel for each count of them
    unsigned short palette_size[7][8];
    unsigned short pixels_2[5][3];
    unsigned short pixels_3[5][4];
    unsigned short pixels_4[5][5];
    unsigned short pixels_5[5][6];
    unsigned short pixels_6[5][7];
    unsigned short pixels_7[5][8];
    unsigned short pixels_8[5][9];
} Av1ModeChances;

// the chances of the coefficients of a transform
typedef struct
{
    // whether a transform has no level, by its size
    unsigned short empty[5][13][3];
    // the range of the end, by the count of the places
    unsigned short ends_16[2][2][6];
    unsigned short ends_32[2][2][7];
    unsigned short ends_64[2][2][8];
    unsigned short ends_128[2][2][9];
    unsigned short ends_256[2][2][10];
    unsigned short ends_512[2][11];
    unsigned short ends_1024[2][12];
    // the high bit of the end in its range
    unsigned short ends_more[5][2][9][3];
    // the sign of the first level
    unsigned short signs[2][3][3];
    // the last level, up to 3
    unsigned short last[5][2][4][4];
    // the other levels, up to 3
    unsigned short levels[5][2][42][5];
    // three more steps of a level
    unsigned short more[5][2][21][5];
} Av1TokenChances;

// the chances of a frame
typedef struct
{
    Av1ModeChances modes;
    Av1TokenChances tokens;
} Av1Chances;

// the rows of one member of a struct of chances: its first number, the numbers of a row, and the count of the rows
typedef struct
{
    unsigned short first;
    unsigned short length;
    unsigned short count;
} Av1Rows;

#define AV1_MODE_ROWS 39u
#define AV1_TOKEN_ROWS 13u
// the first chances, those of the coefficients by the step of the quantizer
#define AV1_TOKEN_STEPS 4u
extern const Av1ModeChances av1_mode_chances;
extern const Av1TokenChances av1_token_chances[AV1_TOKEN_STEPS];
extern const Av1Rows av1_mode_rows[AV1_MODE_ROWS];
extern const Av1Rows av1_token_rows[AV1_TOKEN_ROWS];

#endif
