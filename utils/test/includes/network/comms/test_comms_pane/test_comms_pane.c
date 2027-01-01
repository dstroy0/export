// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_pane.c: the cases of the view of the comms layer, and of the bounds of the layer
// (includes/network/comms/comms.c, comms_view.c, comms_grants.c). Each case starts with an empty layer and an empty
// view
#include "network/comms/comms.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

#define PARTS_MOST 256u
#define LISTENERS_MOST 512u
#define CHANNELS_MOST 256u
#define STORED_MOST 20u

static CommsRow s_row;
static char s_why[(4u * NAME_MAX_LEN) + 256u];
static char s_key[COMMS_KEY];
static unsigned int s_received;
static int s_answer;

static int message_received(const CommsRecvCfg *args)
{
    (void)args;
    s_received += 1u;
    return s_answer;
}

// a part with at most one grant to listen and one to send, EMBED_NULL for none: 1 with its key in s_key
static int registered(const char *name, const char *listen, const char *send)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int made = comms_comms_register(&(CommsNameCfg){.name = name,
                                                          .listen = &listen,
                                                          .listens = (listen != EMBED_NULL) ? 1u : 0u,
                                                          .send_grant = &send,
                                                          .send_grants = (send != EMBED_NULL) ? 1u : 0u,
                                                          .key_out = s_key,
                                                          .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return made;
}

static int listened(const char *key, const char *channel, int queued, unsigned int *listener)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int made = comms_listen(&(CommsChannelCfg){.key = key,
                                                     .channel = channel,
                                                     .queued = queued,
                                                     .recv = message_received,
                                                     .listener = listener,
                                                     .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return made;
}

// `body` sent on `channel`: how many received it, or -1 for a refusal
static long long sent(const char *key, const char *channel, const char *body)
{
    unsigned long long delivered = 0ULL;
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    const int went = comms_send(&(CommsChannelErrMsgCfg){.key = key,
                                                         .channel = channel,
                                                         .body = body,
                                                         .size = CLI_UNITY_LENGTH(body),
                                                         .delivered = &delivered,
                                                         .err_msg = &why});
    (void)mmgr_line_finish(&why);
    // a count of listeners is far inside a long long
    return went ? (long long)delivered : -1LL;
}

static int stepped(int force)
{
    return comms_pane_step(&(CommsPaneCfg){.displayed = 1, .force = force, .now_ms = 5000ULL});
}

// the row `at` has these texts
static void row_is(unsigned int at, unsigned int type, const char *name, const char *status, const char *detail)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, comms_pane_row(&(CommsPaneCfg){.at = at, .row = &s_row}), name);
    TEST_ASSERT_EQUAL_UINT_MESSAGE(type, s_row.type, name);
    TEST_ASSERT_EQUAL_STRING(name, s_row.name);
    TEST_ASSERT_EQUAL_STRING(status, s_row.status);
    TEST_ASSERT_EQUAL_STRING(detail, s_row.detail);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(name), s_row.name_length);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(status), s_row.status_length);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(detail), s_row.detail_length);
}

static const char *summary(void)
{
    unsigned long long length = 99ULL;
    const char *const text = comms_pane_summary(&(CommsPaneCfg){.length_out = &length});
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(text), length);
    return text;
}

// the name `word` and the number `number` after it, into `name`
static void numbered(char *name, const char *word, unsigned int number)
{
    VerbaLinea line = mmgr_line_over(name, 32u);
    mmgr_line_put(&line, word);
    mmgr_line_decimal(&line, number, 3u);
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
}

void setUp(void)
{
    cli_unity_begun();
    comms_end();
    comms_pane_end();
    s_received = 0u;
    s_answer = 1;
}

void tearDown(void)
{
}

void test_a_view_before_its_first_step_is_empty(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_INT(0, comms_pane_row(&(CommsPaneCfg){.at = 0u, .row = &s_row}));
    TEST_ASSERT_EQUAL_INT(-1, comms_pane_current(&(CommsPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_STRING("", summary());
    comms_pane_toggle(&(CommsPaneCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(0u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    // a view that does not show takes no step and has no next look
    TEST_ASSERT_EQUAL_INT(0, comms_pane_step(&(CommsPaneCfg){.displayed = 0, .force = 1}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, comms_pane_deadline_ms(&(CommsPaneCfg){.displayed = 0}));
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_UINT64(5000ULL + COMMS_REFRESH_MS, comms_pane_deadline_ms(&(CommsPaneCfg){.displayed = 1}));
    TEST_ASSERT_EQUAL_UINT(2u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    row_is(0u, COMMS_ROW_GROUP, "Parts", "0", "");
    row_is(1u, COMMS_ROW_GROUP, "Channels", "0", "");
    TEST_ASSERT_EQUAL_INT(0, comms_pane_row(&(CommsPaneCfg){.at = 2u, .row = &s_row}));
    TEST_ASSERT_EQUAL_STRING("0 parts, 0 channels", summary());
    // with no change of the layer, only a forced step lists it again
    TEST_ASSERT_EQUAL_INT(0, stepped(0));
    TEST_ASSERT_EQUAL_INT(1, stepped(1));
}

void test_the_view_lists_the_parts_and_the_channels_by_name(void)
{
    static const char *const s_listens[] = {"a/*", "b"};
    static const char *const s_sends[] = {"b"};
    char zeta[COMMS_KEY];
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(1, comms_comms_register(&(CommsNameCfg){.name = "zeta",
                                                                  .has_process = 1,
                                                                  .process = 42u,
                                                                  .listen = s_listens,
                                                                  .listens = 2u,
                                                                  .send_grant = s_sends,
                                                                  .send_grants = 1u,
                                                                  .key_out = zeta,
                                                                  .err_msg = &why}));
    TEST_ASSERT_EQUAL_INT(1, registered("alpha", EMBED_NULL, EMBED_NULL));
    unsigned int listener = 0u;
    TEST_ASSERT_EQUAL_INT(1, listened(zeta, "b", 0, &listener));
    TEST_ASSERT_EQUAL_INT(1, listened(zeta, "b", 0, &listener));
    TEST_ASSERT_EQUAL_INT64(2LL, sent(zeta, "b", "{\"x\":1}"));
    TEST_ASSERT_EQUAL_INT64(-1LL, sent(s_key, "a/q", "1"));
    TEST_ASSERT_EQUAL_STRING("alpha cannot send on a/q", s_why);
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_UINT(6u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    row_is(0u, COMMS_ROW_GROUP, "Parts", "2", "");
    row_is(1u, COMMS_ROW_PART, "alpha", "0 sent, 1 refused", "in the program; listens on none; sends on none");
    TEST_ASSERT_EQUAL_INT(1, s_row.refused);
    row_is(2u, COMMS_ROW_PART, "zeta", "1 sent", "process 42; listens on a/*, b; sends on b");
    TEST_ASSERT_EQUAL_INT(0, s_row.refused);
    row_is(3u, COMMS_ROW_GROUP, "Channels", "2", "");
    row_is(4u, COMMS_ROW_CHANNEL, "a/q", "0 messages, 1 refused", "0 bytes; listeners: none");
    TEST_ASSERT_EQUAL_INT(1, s_row.refused);
    // a part that listens two times has its name one time
    row_is(5u, COMMS_ROW_CHANNEL, "b", "1 message", "7 bytes; listeners: zeta");
    TEST_ASSERT_EQUAL_STRING("2 parts, 2 channels", summary());
    comms_transfer(&(CommsChannelBytesCfg){.channel = "b", .bytes = 5000ULL});
    comms_unlisten(&(CommsListenerCfg){.listener_value = listener});
    comms_unlisten(&(CommsListenerCfg){.listener_value = LISTENERS_MOST});
    comms_bind(&(CommsProcessCfg){.key = s_key, .process = 7u});
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    row_is(1u, COMMS_ROW_PART, "alpha", "0 sent, 1 refused", "process 7; listens on none; sends on none");
    row_is(5u, COMMS_ROW_CHANNEL, "b", "1 message", "7 bytes, 5000 through the transfer layer; listeners: zeta");
    comms_leave(&(CommsProcessCfg){.key = zeta});
    comms_leave(&(CommsProcessCfg){.key = zeta});
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_UINT(5u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    row_is(4u, COMMS_ROW_CHANNEL, "b", "1 message", "7 bytes, 5000 through the transfer layer; listeners: none");
    TEST_ASSERT_EQUAL_STRING("1 part, 2 channels", summary());
}

void test_an_open_channel_has_its_last_messages(void)
{
    TEST_ASSERT_EQUAL_INT(1, registered("one", EMBED_NULL, "*"));
    char body[32];
    for (unsigned int at = 0u; at < (STORED_MOST + 5u); at += 1u)
    {
        numbered(body, "m", at);
        TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "b", body));
    }
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "a", ""));
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    // the rows: two of the parts, the group of the channels, a and b
    comms_pane_toggle(&(CommsPaneCfg){.at = 4u});
    TEST_ASSERT_EQUAL_INT(4, comms_pane_current(&(CommsPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_UINT(5u + STORED_MOST, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    row_is(4u, COMMS_ROW_CHANNEL, "b", "25 messages", "100 bytes; listeners: none");
    TEST_ASSERT_TRUE(s_row.open && s_row.current);
    for (unsigned int at = 0u; at < STORED_MOST; at += 1u)
    {
        numbered(body, "m", at + 5u);
        row_is(5u + at, COMMS_ROW_MESSAGE, "one", body, "");
    }
    // a press on a message, on a part and on a group changes nothing
    comms_pane_toggle(&(CommsPaneCfg){.at = 6u});
    comms_pane_toggle(&(CommsPaneCfg){.at = 1u});
    comms_pane_toggle(&(CommsPaneCfg){.at = 2u});
    comms_pane_toggle(&(CommsPaneCfg){.at = 99u});
    TEST_ASSERT_EQUAL_UINT(5u + STORED_MOST, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    // an open channel before it moves the row of the current one, and a message with no body has a row too
    comms_pane_toggle(&(CommsPaneCfg){.at = 3u});
    TEST_ASSERT_EQUAL_INT(3, comms_pane_current(&(CommsPaneCfg){.at = 0u}));
    row_is(4u, COMMS_ROW_MESSAGE, "one", "", "");
    row_is(5u, COMMS_ROW_CHANNEL, "b", "25 messages", "100 bytes; listeners: none");
    TEST_ASSERT_TRUE(s_row.open && !s_row.current);
    // a body past the bound stays as its size, and a larger body takes the place of the oldest one
    static char s_long[3001];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = 3000u});
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "b", s_long));
    s_long[2047] = '\0';
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "b", s_long));
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    row_is(6u, COMMS_ROW_MESSAGE, "one", "m007", "");
    row_is(4u + STORED_MOST, COMMS_ROW_MESSAGE, "one", "\"body of 3000 bytes\"", "");
    row_is(5u + STORED_MOST, COMMS_ROW_MESSAGE, "one", s_long, "");
    // a second press closes it
    comms_pane_toggle(&(CommsPaneCfg){.at = 5u});
    TEST_ASSERT_EQUAL_UINT(6u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_INT(5, comms_pane_current(&(CommsPaneCfg){.at = 0u}));
}

void test_the_other_views_take_no_step(void)
{
    TEST_ASSERT_EQUAL_UINT(COMMS_VIEW_CHANNELS, comms_pane_view(&(CommsPaneCfg){.at = 0u}));
    comms_pane_choose(&(CommsPaneCfg){.view = COMMS_VIEW_REPORT});
    comms_pane_choose(&(CommsPaneCfg){.view = COMMS_VIEWS});
    TEST_ASSERT_EQUAL_UINT(COMMS_VIEW_REPORT, comms_pane_view(&(CommsPaneCfg){.at = 0u}));
    TEST_ASSERT_EQUAL_INT(0, stepped(1));
    TEST_ASSERT_EQUAL_UINT64(0ULL, comms_pane_deadline_ms(&(CommsPaneCfg){.displayed = 1}));
    static const char *const s_labels[] = {"", "Channels", "Requests", "Network", "Report", "Refresh", ""};
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        unsigned long long length = 99ULL;
        TEST_ASSERT_EQUAL_STRING(s_labels[at], comms_pane_label(&(CommsPaneCfg){.at = at, .length_out = &length}));
        TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_labels[at]), length);
    }
}

void test_a_layer_that_starts_again_is_a_change_each_time(void)
{
    // the layer ends with a stamp, and no step of the next layer has that stamp again
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, registered("before", EMBED_NULL, EMBED_NULL));
    }
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    comms_end();
    char name[32];
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        numbered(name, "p", at);
        TEST_ASSERT_EQUAL_INT(1, registered(name, EMBED_NULL, EMBED_NULL));
        if (at >= 4u)
        {
            TEST_ASSERT_EQUAL_INT(1, stepped(0));
            row_is(1u + at, COMMS_ROW_PART, name, "0 sent", "in the program; listens on none; sends on none");
        }
    }
    // the end of a layer with nothing in it is no error
    comms_end();
    comms_end();
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_UINT(2u, comms_pane_rows(&(CommsPaneCfg){.at = 0u}));
}

void test_a_name_and_a_grant_of_one_byte_less_than_the_room_go_in(void)
{
    static char s_name[NAME_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = NAME_MAX_LEN - 1u});
    TEST_ASSERT_EQUAL_INT(1, registered(s_name, s_name, s_name));
    char name[NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, comms_name_get(&(CommsKeyCfg){.key = s_key, .name_out = name}));
    TEST_ASSERT_EQUAL_STRING(s_name, name);
    // the grants are whole, to listen and to send
    unsigned int listener = 0u;
    TEST_ASSERT_EQUAL_INT(1, listened(s_key, s_name, 0, &listener));
    TEST_ASSERT_EQUAL_INT64(1LL, sent(s_key, s_name, "x"));
}

void test_a_name_or_a_grant_of_the_room_is_refused_and_registers_no_part(void)
{
    // one byte more than what fits, and then many more
    static char s_name[(4u * NAME_MAX_LEN) + 1u];
    static const unsigned int s_lengths[] = {NAME_MAX_LEN, NAME_MAX_LEN + 1u, 4u * NAME_MAX_LEN};
    TEST_ASSERT_EQUAL_INT(1, registered("there", EMBED_NULL, EMBED_NULL));
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = s_name, .val = 0, .bytes = sizeof(s_name)});
        memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = s_lengths[each]});
        for (unsigned int way = 0u; way < 3u; way += 1u)
        {
            memor.set(&(MemoriaCfg){.dst = s_key, .val = 0x5A, .bytes = COMMS_KEY});
            TEST_ASSERT_EQUAL_INT(
                0, registered((way == 0u) ? s_name : "short", (way == 1u) ? s_name : "a", (way == 2u) ? s_name : "a"));
            if (way == 0u)
            {
                CLI_TEST_ASSERT_CONTAINS("too long", s_why);
            }
            else
            {
                TEST_ASSERT_EQUAL_STRING(command_line_message("comms.channel-too-long"), s_why);
            }
            // the refusal gives no key
            for (unsigned int at = 0u; at < COMMS_KEY; at += 1u)
            {
                TEST_ASSERT_EQUAL_INT(0x5A, s_key[at]);
            }
        }
    }
    comms_transfer(&(CommsChannelBytesCfg){.channel = s_name, .bytes = 1ULL});
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_STRING("1 part, 0 channels", summary());
    row_is(1u, COMMS_ROW_PART, "there", "0 sent", "in the program; listens on none; sends on none");
}

void test_the_tables_have_a_bound_and_a_reason(void)
{
    char part_key[COMMS_KEY];
    TEST_ASSERT_EQUAL_INT(1, registered("first", "*", "*"));
    memor.cpy(&(MemoriaCfg){.dst = part_key, .src = s_key, .bytes = COMMS_KEY});
    char name[32];
    for (unsigned int at = 1u; at < PARTS_MOST; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, registered("more", EMBED_NULL, EMBED_NULL));
    }
    TEST_ASSERT_EQUAL_INT(0, registered("past", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("comms.comms-layer-maximum-number"), s_why);
    static const char *const s_grants[COMMS_GRANTS + 1u] = {"a"};
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(
        0, comms_comms_register(&(CommsNameCfg){
               .name = "many", .listen = s_grants, .listens = COMMS_GRANTS + 1u, .key_out = s_key, .err_msg = &why}));
    (void)mmgr_line_finish(&why);
    TEST_ASSERT_EQUAL_STRING(command_line_message("comms.part-max-16-grants"), s_why);
    unsigned int listener = 0u;
    for (unsigned int at = 0u; at < LISTENERS_MOST; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, listened(part_key, "last", 0, &listener));
        TEST_ASSERT_EQUAL_UINT(at, listener);
    }
    TEST_ASSERT_EQUAL_INT(0, listened(part_key, "last", 0, &listener));
    TEST_ASSERT_EQUAL_STRING(command_line_message("comms.comms-layer-maximum-number-2"), s_why);
    // the channels past the most go to their listeners, and the view does not have them
    for (unsigned int at = 0u; at < CHANNELS_MOST; at += 1u)
    {
        numbered(name, "c", at);
        TEST_ASSERT_EQUAL_INT64(0LL, sent(part_key, name, "x"));
    }
    s_received = 0u;
    TEST_ASSERT_EQUAL_INT64((long long)LISTENERS_MOST, sent(part_key, "last", "x"));
    TEST_ASSERT_EQUAL_UINT(LISTENERS_MOST, s_received);
    TEST_ASSERT_EQUAL_INT64(-1LL, sent("no key", "last", "x"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("comms.no-part-key"), s_why);
    TEST_ASSERT_EQUAL_INT(1, stepped(0));
    TEST_ASSERT_EQUAL_STRING("256 parts, 256 channels", summary());
}

void test_a_queued_listener_counts_what_it_takes(void)
{
    TEST_ASSERT_EQUAL_INT(1, registered("one", "a", "a"));
    unsigned int listener = 0u;
    TEST_ASSERT_EQUAL_INT(1, listened(s_key, "a", 1, &listener));
    TEST_ASSERT_EQUAL_INT64(1LL, sent(s_key, "a", "x"));
    // a full queue takes no message, and its listener stays
    s_answer = -1;
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "a", "x"));
    // a listener that no longer exists goes out of the table
    s_answer = 0;
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "a", "x"));
    TEST_ASSERT_EQUAL_UINT(3u, s_received);
    s_answer = 1;
    TEST_ASSERT_EQUAL_INT64(0LL, sent(s_key, "a", "x"));
    TEST_ASSERT_EQUAL_UINT(3u, s_received);
    TEST_ASSERT_EQUAL_INT(0, listened(s_key, "b", 1, &listener));
    TEST_ASSERT_EQUAL_STRING("one cannot listen on b", s_why);
    TEST_ASSERT_EQUAL_INT(0, listened("no key", "a", 1, &listener));
}

void test_a_key_says_what_its_part_is(void)
{
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    static const char *const s_grant[] = {"a"};
    char key[COMMS_KEY];
    TEST_ASSERT_EQUAL_INT(1, comms_register_persistent(&(CommsNameCfg){
                                 .name = "kept", .listen = s_grant, .listens = 1u, .key_out = key, .err_msg = &why}));
    TEST_ASSERT_EQUAL_INT(1, comms_is_persistent(&(CommsProcessCfg){.key = key}));
    unsigned int process = 9u;
    TEST_ASSERT_EQUAL_INT(0, comms_process_get(&(CommsKeyProcessCfg){.key = key, .process_pointer = &process}));
    TEST_ASSERT_EQUAL_UINT(0u, process);
    comms_bind(&(CommsProcessCfg){.key = key, .process = 31u});
    comms_bind(&(CommsProcessCfg){.key = "no key", .process = 32u});
    TEST_ASSERT_EQUAL_INT(1, comms_process_get(&(CommsKeyProcessCfg){.key = key, .process_pointer = &process}));
    TEST_ASSERT_EQUAL_UINT(31u, process);
    char name[NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(0, comms_name_get(&(CommsKeyCfg){.key = "no key", .name_out = name}));
    // a part under one that is not there, and a persistent one with too many grants
    TEST_ASSERT_EQUAL_INT(
        0, comms_register_under(&(CommsNameCfg){.parent = "no key", .name = "under", .key_out = key, .err_msg = &why}));
    TEST_ASSERT_EQUAL_INT(
        0, comms_register_persistent(&(CommsNameCfg){
               .name = "many", .listen = s_grant, .listens = COMMS_GRANTS + 1u, .key_out = key, .err_msg = &why}));
}

#if defined(__linux__)
// A layer with a part that listens and sends, its messages, and the view over them. Each send gives its count of listeners
static int swept_run(void)
{
    static char s_body[1200];
    char key[COMMS_KEY];
    unsigned int listener = 0u;
    int wrong = 0;
    memor.set(&(MemoriaCfg){.dst = s_body, .val = 'x', .bytes = sizeof(s_body) - 1u});
    comms_transfer(&(CommsChannelBytesCfg){.channel = "a", .bytes = 9ULL});
    if (registered("one", "a", "*"))
    {
        memor.cpy(&(MemoriaCfg){.dst = key, .src = s_key, .bytes = COMMS_KEY});
        const int listens = listened(key, "a", 0, &listener);
        for (unsigned int at = 0u; at < (STORED_MOST + 2u); at += 1u)
        {
            s_received = 0u;
            s_body[sizeof(s_body) - 1u] = '\0';
            // the last bodies are longer than the cells of the first ones
            const long long went = sent(key, "a", (at < STORED_MOST) ? "short" : s_body);
            wrong = ((went == (listens ? 1LL : 0LL)) && (s_received == (listens ? 1u : 0u))) ? wrong : 1;
        }
    }
    const int did = stepped(1);
    comms_pane_toggle(&(CommsPaneCfg){.at = 3u});
    const unsigned int rows = comms_pane_rows(&(CommsPaneCfg){.at = 0u});
    for (unsigned int at = 0u; did && (at < rows); at += 1u)
    {
        wrong = comms_pane_row(&(CommsPaneCfg){.at = at, .row = &s_row}) ? wrong : 2;
    }
    comms_end();
    comms_pane_end();
    return wrong;
}

static int child_without_random_bytes(void)
{
    return (!registered("one", "a", "a") && (s_why[0] != '\0')) ? 0 : 1;
}
#endif

void test_each_cell_of_the_layer_that_the_pool_refuses(void)
{
#if defined(__linux__)
    (void)swept_run();
    cli_unity_takes_swept(g_comms_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_a_part_has_no_key_where_the_system_gives_no_random_bytes(void)
{
#if defined(__linux__)
    const CliUnityRefusal refused[2] = {{.call = LINUX_CALL_GETRANDOM, .error = KERNEL_EIO},
                                        {.call = LINUX_CALL_OPENAT, .error = KERNEL_EIO}};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(refused, 2u, child_without_random_bytes));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_refusal_and_a_transfer_past_the_most_channels_count_nowhere(void)
{
    char key[COMMS_KEY];
    char name[32];
    TEST_ASSERT_EQUAL_INT(1, registered("sends", EMBED_NULL, "*"));
    memor.cpy(&(MemoriaCfg){.dst = key, .src = s_key, .bytes = COMMS_KEY});
    TEST_ASSERT_EQUAL_INT(1, registered("silent", EMBED_NULL, EMBED_NULL));
    for (unsigned int at = 0u; at < CHANNELS_MOST; at += 1u)
    {
        numbered(name, "c", at);
        TEST_ASSERT_EQUAL_INT64(0LL, sent(key, name, "x"));
    }
    TEST_ASSERT_EQUAL_INT64(-1LL, sent(s_key, "past", "x"));
    comms_transfer(&(CommsChannelBytesCfg){.channel = "past", .bytes = 9ULL});
    TEST_ASSERT_EQUAL_INT(1, comms_pane_step(&(CommsPaneCfg){.displayed = 1, .force = 1, .now_ms = 0ULL}));
    TEST_ASSERT_EQUAL_STRING("2 parts, 256 channels", summary());
    // a part with more grants to send than a part can have, and a key of no part
    static const char *const s_grants[COMMS_GRANTS + 1u] = {"a"};
    VerbaLinea why = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_EQUAL_INT(0, comms_comms_register(&(CommsNameCfg){.name = "many",
                                                                  .send_grant = s_grants,
                                                                  .send_grants = COMMS_GRANTS + 1u,
                                                                  .key_out = s_key,
                                                                  .err_msg = &why}));
    unsigned int process = 9u;
    TEST_ASSERT_EQUAL_INT(0, comms_is_persistent(&(CommsProcessCfg){.key = "no key"}));
    TEST_ASSERT_EQUAL_INT(0, comms_process_get(&(CommsKeyProcessCfg){.key = "no key", .process_pointer = &process}));
    TEST_ASSERT_EQUAL_UINT(0u, process);
}

void test_two_parts_that_listen_on_a_channel_are_both_its_listeners(void)
{
    char one[COMMS_KEY];
    unsigned int listener = 0u;
    TEST_ASSERT_EQUAL_INT(1, registered("one", "a/*", "a/b"));
    memor.cpy(&(MemoriaCfg){.dst = one, .src = s_key, .bytes = COMMS_KEY});
    TEST_ASSERT_EQUAL_INT(1, registered("two", "a/*", EMBED_NULL));
    // a listener of the first part on another channel, and one that stays as the other part leaves
    TEST_ASSERT_EQUAL_INT(1, listened(one, "a/c", 0, &listener));
    TEST_ASSERT_EQUAL_INT(1, listened(one, "a/b", 0, &listener));
    TEST_ASSERT_EQUAL_INT(1, listened(s_key, "a/b", 0, &listener));
    TEST_ASSERT_EQUAL_INT64(2LL, sent(one, "a/b", "x"));
    TEST_ASSERT_EQUAL_INT(1, stepped(1));
    row_is(4u, COMMS_ROW_CHANNEL, "a/b", "1 message", "1 byte; listeners: one, two");
    comms_leave(&(CommsProcessCfg){.key = s_key});
    TEST_ASSERT_EQUAL_INT64(1LL, sent(one, "a/b", "x"));
}
