// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lz4_internal.h: the numbers of the block format of LZ4 that its two sources share
#ifndef LZ4_INTERNAL_H
#define LZ4_INTERNAL_H

// The two lengths of a token have four bits each. A length of all four goes on in the bytes after it, and each byte of
// 255 has one more after it
#define LZ4_TOKEN_BITS 4u
#define LZ4_TOKEN_FULL 15u
#define LZ4_LENGTH_FULL 255u
// the bytes of an offset, the farthest that one goes back, and the shortest match
#define LZ4_OFFSET_BYTES 2ULL
#define LZ4_OFFSET_CEILING 65535ULL
#define LZ4_MATCH_FLOOR 4ULL
// The last match starts this many bytes before the end or more. The last bytes are literals always
#define LZ4_MATCH_LAST 12ULL
#define LZ4_LITERALS_LAST 5ULL

#endif
