// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_error_frame.c: the cases of the error record and its checks (includes/base/error_frame/error_frame.h). The first
// error of a call stays in the record, and each caller on the way out adds its own address
#include "base/error_frame/error_frame.h"
#include "utils/test/support/suite.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_check_that_holds_leaves_the_record_as_it_was(void)
{
    EngineError error = {.type = ENGINE_ERROR_NONE};
    TEST_ASSERT_EQUAL_INT(1, engine_error_check(5, ENGINE_ERROR_LOGIC, ENGINE_MODULE_ZIP, 1u, &error, &error));
    TEST_ASSERT_EQUAL_INT(1, engine_status_check(0, ENGINE_MODULE_ZIP, 2u, &error, &error));
    TEST_ASSERT_EQUAL_INT(1, engine_io_check(-1, ENGINE_MODULE_ZIP, 3u, &error, &error));
    engine_error_frame(&error);
    TEST_ASSERT_EQUAL_INT(ENGINE_ERROR_NONE, error.type);
    TEST_ASSERT_EQUAL_UINT(0u, error.frame_count);
    TEST_ASSERT_NULL(error.execaddr);
}

void test_the_first_error_stays_in_the_record(void)
{
    int object = 0;
    EngineError error = {.type = ENGINE_ERROR_NONE, .frame_count = 9u};
    TEST_ASSERT_EQUAL_INT(0, engine_error_check(0, ENGINE_ERROR_REQUEST, ENGINE_MODULE_NPY, 41u, &object, &error));
    TEST_ASSERT_EQUAL_INT(ENGINE_ERROR_REQUEST, error.type);
    TEST_ASSERT_EQUAL_INT(ENGINE_MODULE_NPY, error.module);
    TEST_ASSERT_EQUAL_UINT(41u, error.site);
    TEST_ASSERT_EQUAL_INT(0, error.status);
    TEST_ASSERT_NOT_NULL(error.execaddr);
    TEST_ASSERT_NOT_NULL(error.imagebase);
    // Explicit cast takes the address as the number that the record keeps
    TEST_ASSERT_TRUE(error.evacaddr == (embed_word)(embed_address)&object);
    TEST_ASSERT_EQUAL_UINT(0u, error.frame_count);
    // a later error of the same call changes nothing
    TEST_ASSERT_EQUAL_INT(0, engine_status_check(7, ENGINE_MODULE_ZIP, 42u, EMBED_NULL, &error));
    TEST_ASSERT_EQUAL_INT(0, engine_io_check(0, ENGINE_MODULE_ZIP, 43u, EMBED_NULL, &error));
    TEST_ASSERT_EQUAL_INT(ENGINE_MODULE_NPY, error.module);
    TEST_ASSERT_EQUAL_UINT(41u, error.site);
}

void test_a_status_and_a_call_of_the_system_are_of_the_resources(void)
{
    EngineError error = {.type = ENGINE_ERROR_NONE};
    TEST_ASSERT_EQUAL_INT(0, engine_status_check(-12, ENGINE_MODULE_TIFF, 1u, EMBED_NULL, &error));
    TEST_ASSERT_EQUAL_INT(ENGINE_ERROR_RESOURCE, error.type);
    TEST_ASSERT_EQUAL_INT(-12, error.status);
    TEST_ASSERT_TRUE(error.evacaddr == 0u);
    error = (EngineError){.type = ENGINE_ERROR_NONE};
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(0, engine_io_check(platform_file_size("no/such/file", &size), ENGINE_MODULE_FITS, 2u,
                                             EMBED_NULL, &error));
    TEST_ASSERT_EQUAL_INT(ENGINE_ERROR_RESOURCE, error.type);
    TEST_ASSERT_EQUAL_INT(ENGINE_MODULE_FITS, error.module);
    TEST_ASSERT_NOT_EQUAL(0, error.status);
}

void test_the_record_has_room_for_some_callers_and_drops_the_rest(void)
{
    EngineError error = {.type = ENGINE_ERROR_NONE};
    (void)engine_error_check(0, ENGINE_ERROR_LOGIC, ENGINE_MODULE_CYCLE, 1u, EMBED_NULL, &error);
    for (unsigned int caller = 1u; caller <= (ENGINE_ERROR_FRAMES + 3u); caller += 1u)
    {
        engine_error_frame(&error);
        TEST_ASSERT_EQUAL_UINT((caller < ENGINE_ERROR_FRAMES) ? caller : ENGINE_ERROR_FRAMES, error.frame_count);
    }
    for (unsigned int at = 0u; at < ENGINE_ERROR_FRAMES; at += 1u)
    {
        TEST_ASSERT_NOT_NULL(error.frames[at]);
    }
}
