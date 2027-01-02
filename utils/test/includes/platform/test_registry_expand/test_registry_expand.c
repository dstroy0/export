// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_registry_expand.c: a text of the registry with its variables expanded (posix_registry.c, windows_registry.c).
//
// Each system takes the room that the caller gives. A text that does not fit it leaves an empty text, and no byte past
// the room changes.
#include "platform/platform_services.h"
#include "utils/test/support/suite.h"

static char s_out[16];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// `text` expanded into the first `room` bytes of s_out, the rest of which must stay
static void expanded(const char *text, unsigned int room)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_out, .bytes = EMBED_SIZEOF(s_out), .val = '#');
    EMBED_CALL(out_internal.registry_expand, OutCtx, .text = text, .out = s_out, .capacity = room);
    // the bytes past the room are as before
    for (unsigned int at = room; at < EMBED_SIZEOF(s_out); at += 1u)
    {
        TEST_ASSERT_EQUAL_CHAR('#', s_out[at]);
    }
}

void test_a_text_with_no_variable_stays(void)
{
    expanded("plain", 16u);
    TEST_ASSERT_EQUAL_STRING("plain", s_out);
    expanded("", 16u);
    TEST_ASSERT_EQUAL_STRING("", s_out);
}

void test_a_text_that_takes_the_whole_room_fits(void)
{
    expanded("plain", 6u);
    TEST_ASSERT_EQUAL_STRING("plain", s_out);
}

void test_a_text_past_the_room_leaves_an_empty_text(void)
{
    expanded("plain", 5u);
    TEST_ASSERT_EQUAL_STRING("", s_out);
    expanded("plain and more than the room", 1u);
    TEST_ASSERT_EQUAL_STRING("", s_out);
}
