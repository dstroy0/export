// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef INFLATE_H
#define INFLATE_H

#include "../../base/ingest/ingest.h"

#ifdef __cplusplus
extern "C"
{
#endif

    long long inflate_raw_decode(const EngineBytesRequest *request);

    long long inflate_zlib_decode(const EngineBytesRequest *request);

    long long inflate_gzip_decode(const EngineBytesRequest *request);

    // The bytes of the header of the gzip member at `member`, of `available` bytes (RFC 1952, Section 2.3). The raw
    // Deflate stream starts past them. The answer is -1 where the header is not one of a Deflate member. It is -1 also
    // where the header does not end inside the bytes, or its own CRC-16 differs
    long long inflate_gzip_header(const unsigned char *member, unsigned long long available);

    // The bytes that damaged zlib data gives, into `out` of `request`. The read goes up to the first fault of the data,
    // or to the end of the room. The answer is the count of the bytes, 0 for data with no zlib header. The call does
    // not test the sum of the data
    long long inflate_zlib_part(const EngineBytesRequest *request);

#ifdef __cplusplus
}
#endif

#endif
