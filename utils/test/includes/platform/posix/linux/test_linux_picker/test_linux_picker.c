// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_linux_picker.c: the cases of the picker of Linux (includes/platform/posix/linux/linux_picker.c). A thread of the
// suite is the session bus and the portal. It takes the connection of the picker and gives it the messages of the case
#include "platform/owners.h"
#include "text/text.h"
#include "utils/test/support/suite.h"

#if defined(__linux__)
#include "platform/posix/posix_kernel.h"

#define MESSAGES_ROOM (256u << 10u)
#define HANDLE "/org/freedesktop/portal/desktop/request/1_1/t"

// the messages that the bus gives, and the bytes that the picker sends
static unsigned char s_given[MESSAGES_ROOM];
static unsigned int s_given_bytes;
static unsigned char s_taken[MESSAGES_ROOM];
static unsigned int s_taken_bytes;
static const char *s_authorized;
static int s_listener = -1;

// the start of the message that the case writes, and of its body
static unsigned int s_start;
static unsigned int s_body;
static char s_path[PATH_MAX_LEN];

static void put_bytes(const void *bytes, unsigned int count)
{
    TEST_ASSERT_TRUE((s_given_bytes + count) <= MESSAGES_ROOM);
    memor.cpy(&(MemoriaCfg){.dst = s_given + s_given_bytes, .src = bytes, .bytes = count});
    s_given_bytes += count;
}

static void put_byte(unsigned int value)
{
    const unsigned char byte = (unsigned char)value;
    put_bytes(&byte, 1u);
}

// zeros to a multiple of `alignment` from `from`
static void put_aligned(unsigned int from, unsigned int alignment)
{
    while (((s_given_bytes - from) % alignment) != 0u)
    {
        put_byte(0u);
    }
}

static void number_at(unsigned int at, unsigned int value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        s_given[at + byte] = (unsigned char)((value >> (8u * byte)) & 0xffu);
    }
}

static void put_number(unsigned int from, unsigned int value)
{
    put_aligned(from, 4u);
    static const unsigned char s_none[4];
    put_bytes(s_none, 4u);
    number_at(s_given_bytes - 4u, value);
}

static void put_text(unsigned int from, const char *text)
{
    const unsigned int length = (unsigned int)CLI_UNITY_LENGTH(text);
    put_number(from, length);
    put_bytes(text, length + 1u);
}

static void put_signature(const char *signature)
{
    const unsigned int length = (unsigned int)CLI_UNITY_LENGTH(signature);
    put_byte(length);
    put_bytes(signature, length + 1u);
}

static void put_field(unsigned int code, const char *type, const char *text)
{
    put_aligned(s_start, 8u);
    put_byte(code);
    put_signature(type);
    if (type[0] == 'g')
    {
        put_signature(text);
    }
    else
    {
        put_text(s_start, text);
    }
}

// The head of a message of `type`, an answer to `answers` where that is no 0. It has fields that the picker passes over
// too
static void message_begun(unsigned int type, unsigned int answers, const char *path, const char *member)
{
    s_start = s_given_bytes;
    const unsigned char head[4] = {'l', (unsigned char)type, 0u, 1u};
    put_bytes(head, 4u);
    put_number(s_start, 0u);
    put_number(s_start, 7u);
    put_number(s_start, 0u);
    put_field(7u, "s", ":1.5");
    if (answers != 0u)
    {
        put_aligned(s_start, 8u);
        put_byte(5u);
        put_signature("u");
        put_number(s_start, answers);
    }
    if (path[0] != '\0')
    {
        put_field(1u, "o", path);
    }
    if (member[0] != '\0')
    {
        put_field(3u, "s", member);
    }
    put_field(8u, "g", "ua{sv}");
    number_at(s_start + 12u, s_given_bytes - s_start - 16u);
    put_aligned(s_start, 8u);
    s_body = s_given_bytes;
}

static void message_ended(void)
{
    number_at(s_start + 4u, s_given_bytes - s_body);
}

// the answers to the three calls of the picker, and the last one names the request
static void calls_answered(const char *handle)
{
    message_begun(2u, 1u, "", "");
    put_text(s_body, ":1.9");
    message_ended();
    message_begun(2u, 2u, "", "");
    message_ended();
    message_begun(2u, 3u, "", "");
    put_text(s_body, handle);
    message_ended();
}

static unsigned int s_results;
static unsigned int s_items;

static void response_begun(const char *path, unsigned int answer)
{
    message_begun(4u, 0u, path, "Response");
    put_number(s_body, answer);
    put_number(s_body, 0u);
    s_results = s_given_bytes - 4u;
    s_items = s_given_bytes;
}

static void response_ended(void)
{
    number_at(s_results, s_given_bytes - s_items);
    message_ended();
}

static void result_begun(const char *key, const char *signature)
{
    put_aligned(s_body, 8u);
    put_text(s_body, key);
    put_signature(signature);
}

static void uris_put(const char *uri)
{
    result_begun("uris", "as");
    put_number(s_body, 0u);
    const unsigned int length = s_given_bytes - 4u;
    if (uri != EMBED_NULL)
    {
        put_text(s_body, uri);
    }
    number_at(length, s_given_bytes - length - 4u);
}

// the whole talk of a picker that gets `uri`
static void talk_put(const char *uri)
{
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    uris_put(uri);
    response_ended();
}

// The bus: one connection taken, its start read, and the messages given. Then all that the picker sends goes into
// `s_taken` to the end of the connection. The bus shuts its own side first, which tells the picker that no more comes
static void bus_run(void *context)
{
    (void)context;
    const int peer = kernel_accept(s_listener, EMBED_NULL, EMBED_NULL);
    s_taken_bytes = 0u;
    kernel_ssize got = 1;
    int answered = 0;
    while (got > 0)
    {
        const embed_word left = MESSAGES_ROOM - s_taken_bytes;
        got = kernel_recv(peer, s_taken + s_taken_bytes, left, 0);
        s_taken_bytes += (got > 0) ? (unsigned int)got : 0u;
        if (!answered && (s_taken_bytes > 2u) && (s_taken[s_taken_bytes - 1u] == '\n'))
        {
            answered = 1;
            (void)kernel_send(peer, s_authorized, CLI_UNITY_LENGTH(s_authorized), 0);
            unsigned int at = 0u;
            kernel_ssize wrote = 1;
            while ((at < s_given_bytes) && (wrote > 0))
            {
                wrote = kernel_send(peer, s_given + at, s_given_bytes - at, 0);
                at += (wrote > 0) ? (unsigned int)wrote : 0u;
            }
            (void)kernel_shutdown(peer, KERNEL_SHUT_WR);
        }
    }
    (void)kernel_close(peer);
}

// the picker run against the bus: 1 with the path in `s_path`, or 0
static int picked_into(unsigned int type, embed_word capacity)
{
    KernelThread *bus = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(0, kernel_thread_started(&bus, bus_run, EMBED_NULL, 256u << 10u, 0));
    const int chosen =
        platform_file_pick(&(PathCapacityCtx){.path_out = s_path, .capacity_bytes = capacity, .type = type});
    kernel_thread_joined(bus);
    return chosen;
}

static int picked(unsigned int type)
{
    return picked_into(type, sizeof(s_path));
}

// whether the picker sent `text`
static int sent(const char *text)
{
    const embed_word length = CLI_UNITY_LENGTH(text);
    int found = 0;
    for (unsigned int at = 0u; !found && ((at + length) <= s_taken_bytes); at += 1u)
    {
        found = memor.cmp(&(MemoriaCfg){.src = s_taken + at, .other = text, .bytes = length}) == 0;
    }
    return found;
}

// a listener at the first `length` bytes of the name `name`
static int listener_at(const char *name, unsigned int length)
{
    KernelAddressLocal address;
    memor.set(&(MemoriaCfg){.dst = &address, .val = 0, .bytes = sizeof(address)});
    address.sun_family = KERNEL_AF_UNIX;
    memor.cpy(&(MemoriaCfg){.dst = address.sun_path, .src = name, .bytes = length});
    const int listener = kernel_socket(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0);
    const kernel_socklen bytes = (kernel_socklen)(EMBED_OFFSETOF(KernelAddressLocal, sun_path) + length);
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(listener, &address, bytes));
    TEST_ASSERT_EQUAL_INT(0, kernel_listen(listener, 4));
    return listener;
}
#endif

void setUp(void)
{
    cli_unity_begun();
#if defined(__linux__)
    // an abstract name has a 0 before it and no file
    char name[64] = {'\0'};
    VerbaLinea line = mmgr_line_over(name + 1, sizeof(name) - 1u);
    mmgr_line_put(&line, "export-picker-");
    mmgr_line_decimal(&line, (embed_word)kernel_getpid(), 1u);
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    s_listener = listener_at(name, (unsigned int)line.at + 1u);
    char address[128];
    VerbaLinea named = mmgr_line_over(address, sizeof(address));
    mmgr_line_put(&named, "unix:abstract=");
    mmgr_line_put(&named, name + 1);
    mmgr_line_put(&named, ",guid=0");
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&named));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("DBUS_SESSION_BUS_ADDRESS", address));
    s_authorized = "OK 1234\r\n";
#endif
}

void tearDown(void)
{
#if defined(__linux__)
    (void)kernel_close(s_listener);
    s_listener = -1;
#endif
}

void test_a_pick_gives_the_path_and_asks_for_what_the_caller_wants(void)
{
#if defined(__linux__)
    talk_put("file://host/a%20folder/f.txt");
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    TEST_ASSERT_EQUAL_STRING("/a folder/f.txt", s_path);
    TEST_ASSERT_TRUE(sent("OpenFile"));
    TEST_ASSERT_FALSE(sent("directory"));
    TEST_ASSERT_TRUE(picked(PICK_FOLDER));
    TEST_ASSERT_TRUE(sent("OpenFile"));
    TEST_ASSERT_TRUE(sent("directory"));
    TEST_ASSERT_TRUE(picked(PICK_SAVE));
    TEST_ASSERT_TRUE(sent("SaveFile"));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_the_messages_for_others_go_by(void)
{
#if defined(__linux__)
    s_given_bytes = 0u;
    message_begun(4u, 0u, "/org/freedesktop/DBus", "NameAcquired");
    put_text(s_body, ":1.9");
    message_ended();
    message_begun(3u, 9u, "", "");
    message_ended();
    calls_answered(HANDLE);
    response_begun("/another/request", 0u);
    uris_put("file:///another");
    response_ended();
    message_begun(4u, 0u, HANDLE, "Closed");
    message_ended();
    message_begun(2u, 4u, HANDLE, "Response");
    message_ended();
    response_begun(HANDLE, 0u);
    uris_put("file:///mine");
    response_ended();
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    TEST_ASSERT_EQUAL_STRING("/mine", s_path);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_the_results_before_the_files_go_by_whatever_their_type(void)
{
#if defined(__linux__)
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    result_begun("a", "y");
    put_byte(3u);
    result_begun("b", "q");
    put_aligned(s_body, 2u);
    put_byte(1u);
    put_byte(0u);
    static const char *const s_words[] = {"b", "i", "u", "h"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        result_begun("c", s_words[at]);
        put_number(s_body, 1u);
    }
    static const char *const s_doubles[] = {"x", "t", "d"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        result_begun("d", s_doubles[at]);
        put_aligned(s_body, 8u);
        put_number(s_body, 1u);
        put_number(s_body, 0u);
    }
    result_begun("e", "g");
    put_signature("as");
    result_begun("f", "v");
    put_signature("s");
    put_text(s_body, "inside");
    result_begun("g", "(sa{s(uy)}ao)");
    put_aligned(s_body, 8u);
    put_text(s_body, "choice");
    put_number(s_body, 0u);
    put_aligned(s_body, 8u);
    put_number(s_body, 0u);
    result_begun("uris", "s");
    put_text(s_body, "file:///no-list");
    result_begun("uris", "au");
    put_number(s_body, 4u);
    put_number(s_body, 1u);
    uris_put("file:///after");
    response_ended();
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    TEST_ASSERT_EQUAL_STRING("/after", s_path);
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_an_answer_with_no_file_picks_none(void)
{
#if defined(__linux__)
    static const char *const s_none[] = {"http://host/a", "file://host"};
    talk_put(s_none[0]);
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    talk_put(s_none[1]);
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    talk_put(EMBED_NULL);
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // the reader closed the dialog
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 1u);
    uris_put("file:///a");
    response_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // an answer with no results, and one with no body
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    response_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    message_begun(4u, 0u, HANDLE, "Response");
    message_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // a path that the room of the caller does not hold
    talk_put("file:///a/long/path");
    TEST_ASSERT_FALSE(picked_into(PICK_FILE, 8u));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_an_error_of_the_bus_picks_none(void)
{
#if defined(__linux__)
    for (unsigned int failed = 1u; failed <= 3u; failed += 1u)
    {
        s_given_bytes = 0u;
        for (unsigned int call = 1u; call <= failed; call += 1u)
        {
            message_begun((call == failed) ? 3u : 2u, call, "", "");
            message_ended();
        }
        TEST_ASSERT_FALSE(picked(PICK_FILE));
    }
    // a name of a request that is longer than any
    static char s_long[400];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = sizeof(s_long) - 1u});
    s_given_bytes = 0u;
    calls_answered(s_long);
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    talk_put("file:///a");
    s_authorized = "REJECTED EXTERNAL\r\n";
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    s_authorized = "OH no\r\n";
    TEST_ASSERT_FALSE(picked(PICK_FILE));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_the_bus_is_at_each_address_that_the_session_can_give(void)
{
#if defined(__linux__)
    talk_put("file:///there");
    const int abstract = s_listener;
    static const char s_name[] = "./bus";
    (void)kernel_unlink(s_name);
    s_listener = listener_at(s_name, sizeof(s_name) - 1u);
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=./bus;unix:path=/none"));
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    // no address, and one with no socket: the folder of the session has the bus
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("XDG_RUNTIME_DIR", "."));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("DBUS_SESSION_BUS_ADDRESS", ""));
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("DBUS_SESSION_BUS_ADDRESS", "tcp:host=none"));
    TEST_ASSERT_TRUE(picked(PICK_FILE));
    (void)kernel_close(s_listener);
    (void)kernel_unlink(s_name);
    s_listener = abstract;
    // no bus there, and an address longer than a socket has
    const PathCapacityCtx asked = {.path_out = s_path, .capacity_bytes = sizeof(s_path), .type = PICK_FILE};
    TEST_ASSERT_FALSE(platform_file_pick(&asked));
    char address[256];
    VerbaLinea line = mmgr_line_over(address, sizeof(address));
    mmgr_line_put(&line, "unix:path=/");
    for (unsigned int at = 0u; at < 120u; at += 1u)
    {
        mmgr_line_ch(&line, 'a');
    }
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&line));
    TEST_ASSERT_EQUAL_INT(0, kernel_setenv("DBUS_SESSION_BUS_ADDRESS", address));
    TEST_ASSERT_FALSE(platform_file_pick(&asked));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_message_that_says_more_than_it_has_picks_none(void)
{
#if defined(__linux__)
    // a value whose type has no end, in a message as long as one can be
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    result_begun("a", "v");
    put_byte(255u);
    while ((s_given_bytes - s_start) < ((64u << 10u) - 8u))
    {
        put_byte('a');
    }
    response_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // values inside values, deeper than any
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    result_begun("a", "v");
    for (unsigned int depth = 0u; depth < 60u; depth += 1u)
    {
        put_signature("v");
    }
    put_signature("y");
    put_byte(1u);
    uris_put("file:///deep");
    response_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // types that are none, or that have no end
    static const char *const s_types[] = {"", "a", "(", "(s", "{", "z", "a(", "a(s", "aaz", ")"};
    for (unsigned int at = 0u; at < (sizeof(s_types) / sizeof(s_types[0])); at += 1u)
    {
        s_given_bytes = 0u;
        calls_answered(HANDLE);
        response_begun(HANDLE, 0u);
        result_begun("a", s_types[at]);
        put_number(s_body, 0u);
        response_ended();
        TEST_ASSERT_FALSE(picked(PICK_FILE));
    }
    // a list of files with no count in the message
    s_given_bytes = 0u;
    calls_answered(HANDLE);
    response_begun(HANDLE, 0u);
    result_begun("uris", "as");
    response_ended();
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    // more bytes than a message can have, and numbers in the other order
    talk_put("file:///a");
    number_at(4u, 64u << 10u);
    TEST_ASSERT_FALSE(picked(PICK_FILE));
    talk_put("file:///a");
    s_given[0] = 'B';
    TEST_ASSERT_FALSE(picked(PICK_FILE));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_talk_that_ends_at_any_byte_picks_none(void)
{
#if defined(__linux__)
    talk_put("file:///a");
    const unsigned int whole = s_given_bytes;
    for (unsigned int bytes = 0u; bytes < whole; bytes += 1u)
    {
        s_given_bytes = bytes;
        TEST_ASSERT_FALSE(picked(PICK_FILE));
    }
    s_given_bytes = whole;
    TEST_ASSERT_TRUE(picked(PICK_FILE));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}

void test_a_talk_with_any_byte_changed_ends(void)
{
#if defined(__linux__)
    static const unsigned char s_values[] = {0u, 1u, 0x7fu, 0xffu, 'a', '(', 'v', 'g'};
    talk_put("file:///a");
    unsigned int ended = 0u;
    for (unsigned int at = 0u; at < s_given_bytes; at += 1u)
    {
        const unsigned char before = s_given[at];
        for (unsigned int value = 0u; value < sizeof(s_values); value += 1u)
        {
            s_given[at] = s_values[value];
            (void)picked(PICK_FILE);
            ended += 1u;
        }
        s_given[at] = before;
    }
    TEST_ASSERT_EQUAL_UINT(s_given_bytes * (unsigned int)sizeof(s_values), ended);
    TEST_ASSERT_TRUE(picked(PICK_FILE));
#else
    TEST_IGNORE_MESSAGE("a Linux call");
#endif
}
