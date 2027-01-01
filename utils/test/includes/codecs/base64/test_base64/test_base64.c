// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_base64.c: the cases of the decode and the encode of base64 (includes/codecs/base64/base64.c). The vectors are
// those of RFC 4648, section 10
#include "codecs/base64/base64.h"
#include "utils/test/support/suite.h"

// the texts of the RFC and the base64 of each
static const char *const s_plain[7] = {"", "f", "fo", "foo", "foob", "fooba", "foobar"};
static const char *const s_coded[7] = {"", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"};

static unsigned char s_out[1024];

// the decode of a text into `capacity` bytes of s_out
static long long decoded(const char *text, unsigned long long capacity)
{
    return base64_decode(&(EngineBytesRequest){
        .in = (const unsigned char *)text, .in_bytes = CLI_UNITY_LENGTH(text), .out = s_out, .out_capacity = capacity});
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_out, .val = 0xEE, .bytes = sizeof(s_out)});
}

void tearDown(void)
{
}

void test_the_vectors_of_the_rfc_go_both_ways(void)
{
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        const unsigned long long plain = CLI_UNITY_LENGTH(s_plain[at]);
        const unsigned long long coded = CLI_UNITY_LENGTH(s_coded[at]);
        TEST_ASSERT_EQUAL_UINT64(coded, base64_encode_bound(plain));
        TEST_ASSERT_EQUAL_INT64(
            (long long)coded,
            base64_encode(&(EngineBytesRequest){
                .in = (const unsigned char *)s_plain[at], .in_bytes = plain, .out = s_out, .out_capacity = coded}));
        CLI_TEST_ASSERT_TEXT(s_coded[at], s_out, coded);
        TEST_ASSERT_TRUE(base64_decode_bound(coded) >= plain);
        TEST_ASSERT_EQUAL_INT64((long long)plain, decoded(s_coded[at], plain));
        CLI_TEST_ASSERT_TEXT(s_plain[at], s_out, plain);
    }
}

void test_every_byte_comes_back(void)
{
    unsigned char bytes[256];
    unsigned char text[344];
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        bytes[at] = (unsigned char)(at ^ 0x5Au);
    }
    TEST_ASSERT_EQUAL_INT64(344LL, base64_encode(&(EngineBytesRequest){
                                       .in = bytes, .in_bytes = 256u, .out = text, .out_capacity = sizeof(text)}));
    TEST_ASSERT_EQUAL_INT64(256LL, base64_decode(&(EngineBytesRequest){
                                       .in = text, .in_bytes = 344u, .out = s_out, .out_capacity = sizeof(s_out)}));
    TEST_ASSERT_EQUAL_MEMORY(bytes, s_out, 256u);
}

void test_blanks_are_passed_over(void)
{
    TEST_ASSERT_EQUAL_INT64(3LL, decoded(" Zm\r\n9\tv\f", 3u));
    CLI_TEST_ASSERT_TEXT("foo", s_out, 3u);
}

void test_a_byte_that_is_no_digit_is_an_error(void)
{
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, decoded("Zm*v", 16u));
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, decoded("Zm\x80v", 16u));
}

void test_a_digit_after_a_pad_is_an_error(void)
{
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, decoded("Zg==Zg==", 16u));
    TEST_ASSERT_EQUAL_INT64(1LL, decoded("Zg== \n=", 16u));
}

void test_an_output_too_small_is_an_error(void)
{
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR, decoded("Zm9v", 2u));
    s_out[0] = 0xEEu;
    TEST_ASSERT_EQUAL_INT64(ENGINE_BYTES_ERROR,
                            base64_encode(&(EngineBytesRequest){
                                .in = (const unsigned char *)"foo", .in_bytes = 3u, .out = s_out, .out_capacity = 3u}));
    // the encode that has no room writes nothing
    TEST_ASSERT_EQUAL_UINT8(0xEEu, s_out[0]);
}
