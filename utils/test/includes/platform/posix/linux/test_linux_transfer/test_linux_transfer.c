// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_transfer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/platform/posix/linux/linux_transfer.c
//
// Its cases come from the first suite test_transfer.
//
// test_transfer.c: the shared regions. A region that goes over has the bytes of its writer. A region with fewer bytes
// than its transfer says does not go over. A reader on Windows cannot write a region. The seals of a region on Linux
// stop each change
#include "embed_types.h"
#include "network/transfer/transfer.h"
#include "utils/test/support/suite.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include "platform/posix/posix_kernel.h"
#include "platform/posix/posix_systems.h"
#endif

#define REGION_BYTES (TRANSFER_SMALL * 3u + 7u)

static unsigned char s_bytes[REGION_BYTES];

static char s_error[512];

static VerbaLinea s_err_msg;

static Region s_region;

static Region s_opened;

// `length` bytes of the pattern into s_bytes
static void pattern_written(unsigned long long length)
{
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // the pattern's byte is below 251
        s_bytes[at] = (unsigned char)((at * 31ULL) % 251ULL);
    }
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_region, .val = 0, .bytes = EMBED_SIZEOF(s_region)});
    memor.set(&(MemoriaCfg){.dst = &s_opened, .val = 0, .bytes = EMBED_SIZEOF(s_opened)});
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    pattern_written(REGION_BYTES);
    TEST_ASSERT_TRUE(EMBED_CALL(transfer_region_bytes.region_with, TransferRegionBytesCfg, .region = &s_region,
                                .bytes = s_bytes, .size = REGION_BYTES, .err_msg = &s_err_msg));
}

void tearDown(void)
{
    EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &s_region);
    EMBED_CALL(transfer_region_bytes.region_close, TransferRegionBytesCfg, .region = &s_opened);
}

void test_linux_a_sealed_region_cannot_shrink(void)
{
#if defined(__linux__)
    // the section of a region on Linux is its descriptor, which fits an int
    TEST_ASSERT_NOT_EQUAL(0, kernel_ftruncate((int)s_region.section, 10));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}

void test_linux_a_sealed_region_cannot_grow(void)
{
#if defined(__linux__)
    // the section of a region on Linux is its descriptor, which fits an int
    TEST_ASSERT_NOT_EQUAL(0, kernel_ftruncate((int)s_region.section, (kernel_offset)REGION_BYTES + 4096));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}

void test_linux_a_sealed_region_cannot_be_written(void)
{
#if defined(__linux__)
    // the section of a region on Linux is its descriptor, which fits an int
    TEST_ASSERT_EQUAL_INT(-1, (int)kernel_pwrite((int)s_region.section, s_bytes, 1u, 0));
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}

void test_linux_a_region_with_no_seals_is_not_taken(void)
{
#if defined(__linux__)
    // the process that made it could change it under the reader
    const int fd = transfer_memory_opened(&s_err_msg);
    TEST_ASSERT_TRUE(fd >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_ftruncate(fd, (kernel_offset)REGION_BYTES));
    TEST_ASSERT_FALSE(platform_region_receive(&(TransferRegionCfg){
        .region = &s_opened, .handle = (unsigned long long)fd, .length = REGION_BYTES, .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0ULL);
    TEST_ASSERT_FALSE(s_opened.mapped);
#else
    TEST_IGNORE_MESSAGE("a Linux memfd seal");
#endif
}
