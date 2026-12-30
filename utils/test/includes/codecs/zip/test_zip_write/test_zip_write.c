// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_zip_write.c: the cases of the writer of a ZIP archive (includes/codecs/zip/zip_write.c). The fields of the format
// give the archive below, and the module zipfile of Python opens it
#include "codecs/deflate/deflate.h"
#include "codecs/inflate/inflate.h"
#include "codecs/zip/zip.h"
#include "codecs/zip/zip_write.h"
#include "platform/owners.h"
#include "utils/test/support/suite.h"

#define ROOM 8192u
#define LONG_BYTES 4000u

static const unsigned char s_archive[] = {
    0x50u, 0x4bu, 0x03u, 0x04u, 0x14u, 0x00u, 0x00u, 0x08u, 0x00u, 0x00u, 0xa0u, 0x8du, 0x9eu, 0x5du, 0x86u, 0xa6u,
    0x10u, 0x36u, 0x05u, 0x00u, 0x00u, 0x00u, 0x05u, 0x00u, 0x00u, 0x00u, 0x07u, 0x00u, 0x00u, 0x00u, 0x6fu, 0x6eu,
    0x65u, 0x2eu, 0x74u, 0x78u, 0x74u, 0x68u, 0x65u, 0x6cu, 0x6cu, 0x6fu, 0x50u, 0x4bu, 0x03u, 0x04u, 0x14u, 0x00u,
    0x00u, 0x08u, 0x00u, 0x00u, 0xa0u, 0x8du, 0x9eu, 0x5du, 0x3bu, 0xf6u, 0xa6u, 0x13u, 0x0eu, 0x00u, 0x00u, 0x00u,
    0x0eu, 0x00u, 0x00u, 0x00u, 0x0bu, 0x00u, 0x00u, 0x00u, 0x66u, 0x6fu, 0x6cu, 0x64u, 0x2fu, 0xc3u, 0xa9u, 0x2eu,
    0x74u, 0x78u, 0x74u, 0x74u, 0x68u, 0x65u, 0x20u, 0x73u, 0x65u, 0x63u, 0x6fu, 0x6eu, 0x64u, 0x20u, 0x6fu, 0x6eu,
    0x65u, 0x50u, 0x4bu, 0x01u, 0x02u, 0x14u, 0x00u, 0x14u, 0x00u, 0x00u, 0x08u, 0x00u, 0x00u, 0xa0u, 0x8du, 0x9eu,
    0x5du, 0x86u, 0xa6u, 0x10u, 0x36u, 0x05u, 0x00u, 0x00u, 0x00u, 0x05u, 0x00u, 0x00u, 0x00u, 0x07u, 0x00u, 0x00u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x6fu,
    0x6eu, 0x65u, 0x2eu, 0x74u, 0x78u, 0x74u, 0x50u, 0x4bu, 0x01u, 0x02u, 0x14u, 0x00u, 0x14u, 0x00u, 0x00u, 0x08u,
    0x00u, 0x00u, 0xa0u, 0x8du, 0x9eu, 0x5du, 0x3bu, 0xf6u, 0xa6u, 0x13u, 0x0eu, 0x00u, 0x00u, 0x00u, 0x0eu, 0x00u,
    0x00u, 0x00u, 0x0bu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
    0x2au, 0x00u, 0x00u, 0x00u, 0x66u, 0x6fu, 0x6cu, 0x64u, 0x2fu, 0xc3u, 0xa9u, 0x2eu, 0x74u, 0x78u, 0x74u, 0x50u,
    0x4bu, 0x05u, 0x06u, 0x00u, 0x00u, 0x00u, 0x00u, 0x02u, 0x00u, 0x02u, 0x00u, 0x6eu, 0x00u, 0x00u, 0x00u, 0x61u,
    0x00u, 0x00u, 0x00u, 0x00u, 0x00u,
};

static const char *const s_names[2] = {"one.txt", "fold/\xc3\xa9.txt"};
static const char *const s_texts[2] = {"hello", "the second one"};

static unsigned char s_out[ROOM];
static unsigned char s_packed[ROOM];
static unsigned char s_in[LONG_BYTES];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the text `text` as bytes
static const unsigned char *bytes_of(const char *text)
{
    // Explicit cast reads characters as bytes
    return (const unsigned char *)text;
}

static void member_dated(ZipMember *member, unsigned int year)
{
    zip_write.dated(
        &(ZipWriteCfg){.member = member, .year = year, .month = 12u, .day = 30u, .hour = 17u, .minute = 45u});
}

void test_an_archive_has_the_bytes_of_the_format(void)
{
    ZipMember members[2] = {0};
    unsigned long long at = 0ULL;
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        const unsigned long long length = CLI_UNITY_LENGTH(s_texts[each]);
        member_dated(&members[each], 2026u);
        members[each].at = at;
        const unsigned char *const bytes = zip_write.made(&(ZipWriteCfg){.member = &members[each],
                                                                         .bytes = bytes_of(s_texts[each]),
                                                                         .length = length,
                                                                         .out = s_packed,
                                                                         .room = deflate_raw_bound(length)});
        // the deflate of a few bytes is no smaller, and the member keeps them as they are
        TEST_ASSERT_EQUAL_PTR(s_texts[each], bytes);
        TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_STORED, members[each].method);
        at += zip_write.head(&(ZipWriteCfg){.member_read = &members[each],
                                            .name = s_names[each],
                                            .length = CLI_UNITY_LENGTH(s_names[each]),
                                            .out = s_out + at,
                                            .room = ROOM - at});
        memor.cpy(&(MemoriaCfg){.dst = s_out + at, .src = bytes, .bytes = members[each].packed});
        at += members[each].packed;
    }
    const unsigned long long records = at;
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        at += zip_write.record(&(ZipWriteCfg){.member_read = &members[each],
                                              .name = s_names[each],
                                              .length = CLI_UNITY_LENGTH(s_names[each]),
                                              .out = s_out + at,
                                              .room = ROOM - at});
    }
    at += zip_write.end(
        &(ZipWriteCfg){.count = 2u, .at = records, .length = at - records, .out = s_out + at, .room = ROOM - at});
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_archive), at);
    TEST_ASSERT_EQUAL_MEMORY(s_archive, s_out, sizeof(s_archive));
}

void test_a_member_that_packs_reads_back(void)
{
    memor.set(&(MemoriaCfg){.dst = s_in, .val = 'a', .bytes = LONG_BYTES});
    s_in[17] = 'b';
    ZipMember member = {0};
    const unsigned char *const packed = zip_write.made(&(ZipWriteCfg){
        .member = &member, .bytes = s_in, .length = LONG_BYTES, .out = s_packed, .room = deflate_raw_bound(LONG_BYTES)});
    TEST_ASSERT_EQUAL_PTR(s_packed, packed);
    TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_DEFLATED, member.method);
    TEST_ASSERT_EQUAL_UINT64(LONG_BYTES, member.bytes);
    TEST_ASSERT_LESS_THAN_UINT64(LONG_BYTES, member.packed);
    TEST_ASSERT_EQUAL_UINT64(zip_crc32(s_in, LONG_BYTES), member.crc);
    const EngineBytesRequest request = {
        .in = s_packed, .in_bytes = member.packed, .out = s_out, .out_capacity = LONG_BYTES};
    TEST_ASSERT_EQUAL_INT64(LONG_BYTES, inflate_raw_decode(&request));
    TEST_ASSERT_EQUAL_MEMORY(s_in, s_out, LONG_BYTES);
}

void test_a_member_with_no_byte_or_no_cell_goes_as_it_is(void)
{
    ZipMember member = {0};
    TEST_ASSERT_EQUAL_PTR(s_in, zip_write.made(&(ZipWriteCfg){.member = &member, .bytes = s_in, .out = s_packed}));
    TEST_ASSERT_EQUAL_UINT64(0u, member.packed);
    TEST_ASSERT_EQUAL_UINT(0u, member.crc);
    // a room too small for the stream, as a pool with no cell, leaves the bytes as they are
    TEST_ASSERT_EQUAL_PTR(
        s_in,
        zip_write.made(&(ZipWriteCfg){.member = &member, .bytes = s_in, .length = 100ULL, .out = s_packed, .room = 1ULL}));
    TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_STORED, member.method);
    // the length alone is past the format, and the call reads no byte
    TEST_ASSERT_NULL(zip_write.made(&(ZipWriteCfg){.member = &member, .bytes = s_in, .length = ZIP_WRITE_BYTES + 1ULL}));
}

void test_a_year_outside_the_format_is_the_first_day_of_1980(void)
{
    static const unsigned int s_years[2] = {1979u, 2108u};
    ZipMember member = {0};
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        member_dated(&member, s_years[each]);
        TEST_ASSERT_EQUAL_UINT(0x21u, member.date);
        TEST_ASSERT_EQUAL_UINT(0u, member.clock);
    }
    member_dated(&member, 1980u);
    TEST_ASSERT_EQUAL_UINT(0x19eu, member.date);
    member_dated(&member, 2107u);
    TEST_ASSERT_EQUAL_UINT(0xff9eu, member.date);
}

void test_a_value_past_the_format_or_the_room_refuses(void)
{
    const ZipMember good = {.packed = 5ULL, .bytes = 5ULL};
    const ZipMember wrong[3] = {{.at = ZIP_WRITE_BYTES + 1ULL}, {.packed = ZIP_WRITE_BYTES + 1ULL}, {.bytes = ZIP_WRITE_BYTES + 1ULL}};
    ZipWriteCfg call = {.member_read = &good, .name = "a", .length = 1ULL, .out = s_out, .room = ZIP_WRITE_RECORD + 1ULL};
    TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_HEAD + 1u, zip_write.head(&call));
    TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_RECORD + 1u, zip_write.record(&call));
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        call.member_read = &wrong[each];
        TEST_ASSERT_EQUAL_UINT(0u, zip_write.head(&call));
        TEST_ASSERT_EQUAL_UINT(0u, zip_write.record(&call));
    }
    call.member_read = &good;
    call.length = 0ULL;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.head(&call));
    call.length = ZIP_WRITE_NAME + 1ULL;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.head(&call));
    call.length = 1ULL;
    call.room = ZIP_WRITE_HEAD;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.head(&call));
    ZipWriteCfg end = {.count = ZIP_WRITE_MEMBERS, .out = s_out, .room = ZIP_WRITE_END};
    TEST_ASSERT_EQUAL_UINT(ZIP_WRITE_END, zip_write.end(&end));
    end.room = ZIP_WRITE_END - 1ULL;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.end(&end));
    end.room = ZIP_WRITE_END;
    end.count = ZIP_WRITE_MEMBERS + 1u;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.end(&end));
    end.count = 1u;
    end.at = ZIP_WRITE_BYTES + 1ULL;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.end(&end));
    end.at = 0ULL;
    end.length = ZIP_WRITE_BYTES + 1ULL;
    TEST_ASSERT_EQUAL_UINT(0u, zip_write.end(&end));
}
