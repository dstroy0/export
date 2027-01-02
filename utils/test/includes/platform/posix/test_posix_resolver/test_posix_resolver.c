// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_resolver.c: the cases of the address of a host (includes/platform/posix/posix_resolver.c). Two sockets of
// this machine stand for the resolver and the server of names, and no case asks a server of the internet. The messages
// are in the form of RFC 1035. The suite includes the source for its static calls. The question to the port of DNS goes
// to a socket of the suite, as no program without rights can have that port
#include "platform/platform.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"
#if !defined(KERNEL_IOS)
// the socket of the suite that stands for a server of names, or -1
static int s_server = -1;

static void question_answered(void);

// the socket `socket` connected to the address. Where that has the port of DNS, the server of the suite takes its place
static int connect_given(int socket, const void *address, kernel_socklen length)
{
    KernelAddressIp to;
    memor.cpy(&(MemoriaCfg){.dst = &to, .src = address, .bytes = sizeof(to)});
    if ((s_server < 0) || (to.sin_port != kernel_htons(53u)))
    {
        return kernel_connect(socket, address, length);
    }
    kernel_socklen bytes = sizeof(to);
    if ((kernel_getsockname(s_server, &to, &bytes) != 0) || (kernel_connect(socket, &to, bytes) != 0))
    {
        return -1;
    }
    bytes = sizeof(to);
    return (kernel_getsockname(socket, &to, &bytes) == 0) ? kernel_connect(s_server, &to, bytes) : -1;
}

// the bytes sent, and then the answers of the server of the suite to them
static kernel_ssize send_given(int socket, const void *bytes, embed_word count, int flags)
{
    const kernel_ssize wrote = kernel_send(socket, bytes, count, flags);
    if ((s_server >= 0) && (socket != s_server))
    {
        question_answered();
    }
    return wrote;
}
#define kernel_connect connect_given
#define kernel_send send_given
#endif
#include "platform/posix/posix_resolver.c"

#define COUNT_OF(items) ((unsigned int)(sizeof(items) / sizeof((items)[0])))

static char s_folder[PATH_MAX_LEN];

static embed_word text_length(const char *text)
{
    return cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1024u});
}

// the 4 bytes of `address` as one number, the first part first
static embed_u32 address_number(embed_u32 address)
{
    unsigned char bytes[4];
    memor.cpy(&(MemoriaCfg){.dst = bytes, .src = &address, .bytes = 4u});
    return ((embed_u32)bytes[0] << 24u) | ((embed_u32)bytes[1] << 16u) | ((embed_u32)bytes[2] << 8u) | bytes[3];
}

// iOS asks its own system for a name, and the source has no question of its own there
#if !defined(KERNEL_IOS)
#define RESOLVER_ASKS 1

static char s_path[PATH_MAX_LEN];

// the file of the suite with `text`, its path in s_path
static void file_made(const char *text)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "names", .joined = s_path);
    TEST_ASSERT_EQUAL_INT(1, platform_file_written(s_path, text, cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 4096u})));
}

static int hosts_give(const char *host, embed_u32 *number)
{
    embed_u32 address = 0u;
    const int found = resolver_hosts(s_path, host, text_length(host), &address);
    *number = address_number(address);
    return found;
}

// an answer of `count` bytes at the end of a page, with no page after it that a read can touch
static const unsigned char *at_the_end(const unsigned char *bytes, embed_word count)
{
    const embed_word page = kernel_page_bytes();
    static unsigned char *s_pages;
    if (s_pages == EMBED_NULL)
    {
        // Explicit cast takes the pages of the system as bytes
        s_pages = (unsigned char *)kernel_mmap(EMBED_NULL, page * 2u, KERNEL_PROT_READ | KERNEL_PROT_WRITE,
                                               KERNEL_MAP_PRIVATE | KERNEL_MAP_ANONYMOUS, -1, 0);
        TEST_ASSERT_TRUE((void *)s_pages != KERNEL_MAP_FAILED);
        TEST_ASSERT_EQUAL_INT(0, kernel_munmap(s_pages + page, page));
    }
    unsigned char *const at = s_pages + (page - count);
    memor.cpy(&(MemoriaCfg){.dst = at, .src = bytes, .bytes = count});
    return at;
}

// The answer 0x1234 to one question for "a.bc". Its first record gives another name, by its kind 5. The second is one of
// type A with the address 192.0.2.33. The first name is a pointer of compression, and the second has its labels
static const unsigned char s_answer[] = {
    0x12u, 0x34u, 0x81u, 0x80u, 0u, 1u, 0u, 2u, 0u, 0u, 0u, 0u,
    1u, 'a', 2u, 'b', 'c', 0u, 0u, 1u, 0u, 1u,
    0xC0u, 12u, 0u, 5u, 0u, 1u, 0u, 0u, 0u, 60u, 0u, 4u, 1u, 'x', 0xC0u, 14u,
    1u, 'x', 2u, 'b', 'c', 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 60u, 0u, 4u, 192u, 0u, 2u, 33u};

// two sockets of UDP on this machine, each connected to the other
static void pair_made(int pair[2])
{
    KernelAddressIp address[2];
    for (unsigned int each = 0u; each < 2u; each += 1u)
    {
        pair[each] = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_DGRAM, KERNEL_IPPROTO_UDP);
        TEST_ASSERT_TRUE(pair[each] >= 0);
        // a dotted address needs no file and no server
        TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 0u, &address[each]));
        TEST_ASSERT_EQUAL_INT(0, kernel_bind(pair[each], &address[each], sizeof(address[each])));
        kernel_socklen length = sizeof(address[each]);
        TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(pair[each], &address[each], &length));
    }
    TEST_ASSERT_EQUAL_INT(0, kernel_connect(pair[0], &address[1], sizeof(address[1])));
    TEST_ASSERT_EQUAL_INT(0, kernel_connect(pair[1], &address[0], sizeof(address[0])));
}
#endif
#endif

void setUp(void)
{
    cli_unity_begun();
#if !defined(_WIN32)
    cli_unity_folder("resolver", s_folder);
#endif
}

void tearDown(void)
{
}

void test_a_dotted_address_is_its_own_address(void)
{
#if !defined(_WIN32)
    embed_u32 address = 0u;
    TEST_ASSERT_EQUAL_INT(0, kernel_address_found("192.0.2.255", &address));
    TEST_ASSERT_EQUAL_HEX32(0xC00002FFu, address_number(address));
    TEST_ASSERT_EQUAL_INT(0, kernel_address_found("0.0.0.0", &address));
    TEST_ASSERT_EQUAL_HEX32(0u, address);
    static const char *const s_none[] = {"256.0.0.1", "1.2.3", "1.2.3.", "1.2.3.4.", "1.2.3.4x", "1..2.3", "1234.1.1.1", "1,2,3,4", ".1.2.3", "a"};
    for (unsigned int each = 0u; each < COUNT_OF(s_none); each += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, resolver_dotted(s_none[each], text_length(s_none[each]), &address), s_none[each]);
    }
    KernelAddressIp whole;
    TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 8080u, &whole));
    TEST_ASSERT_EQUAL_UINT(8080u, kernel_ntohs(whole.sin_port));
    TEST_ASSERT_EQUAL_HEX32(0x7F000001u, address_number(whole.sin_addr.s_addr));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_name_that_no_host_can_have_is_refused(void)
{
#if !defined(_WIN32)
    embed_u32 address = 0u;
    static char s_long[300];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = 254u});
    TEST_ASSERT_EQUAL_INT(-1, kernel_address_found("", &address));
    TEST_ASSERT_EQUAL_INT(-1, kernel_address_found(s_long, &address));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_file_of_hosts_gives_the_address_of_each_of_its_names(void)
{
#if defined(RESOLVER_ASKS)
    embed_u32 number = 0u;
    file_made("# 9.9.9.9 commented\n\n::1 six\n10.0.0.1\tone  One.example # 9.9.9.9\r\n  10.0.0.2 two alias\nbad.address three\n10.0.0.3 last");
    TEST_ASSERT_EQUAL_INT(1, hosts_give("one", &number));
    TEST_ASSERT_EQUAL_HEX32(0x0A000001u, number);
    // the case of a letter does not count, and each name of the line serves
    TEST_ASSERT_EQUAL_INT(1, hosts_give("ONE.EXAMPLE", &number));
    TEST_ASSERT_EQUAL_HEX32(0x0A000001u, number);
    TEST_ASSERT_EQUAL_INT(1, hosts_give("alias", &number));
    TEST_ASSERT_EQUAL_HEX32(0x0A000002u, number);
    // a last line with no end
    TEST_ASSERT_EQUAL_INT(1, hosts_give("last", &number));
    TEST_ASSERT_EQUAL_HEX32(0x0A000003u, number);
    static const char *const s_none[] = {"commented", "six", "three", "on", "onee", "9.9.9.9"};
    for (unsigned int each = 0u; each < COUNT_OF(s_none); each += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, hosts_give(s_none[each], &number), s_none[each]);
    }
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(s_path));
    TEST_ASSERT_EQUAL_INT(0, hosts_give("one", &number));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_question_has_the_form_of_dns(void)
{
#if defined(RESOLVER_ASKS)
    static unsigned char s_message[RESOLVER_MESSAGE_BYTES];
    static const unsigned char s_want[] = {0x12u, 0x34u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u,
                                           1u, 'a', 2u, 'b', 'c', 0u, 0u, 1u, 0u, 1u};
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_want), resolver_question("a.bc", 4u, 0x1234u, s_message));
    TEST_ASSERT_EQUAL_MEMORY(s_want, s_message, sizeof(s_want));
    // a dot at the end names the root, which the question ends with in any case
    TEST_ASSERT_EQUAL_UINT64(sizeof(s_want), resolver_question("a.bc.", 5u, 0x1234u, s_message));
    TEST_ASSERT_EQUAL_MEMORY(s_want, s_message, sizeof(s_want));
    static char s_label[600];
    memor.set(&(MemoriaCfg){.dst = s_label, .val = 'a', .bytes = sizeof(s_label)});
    TEST_ASSERT_EQUAL_UINT64(12u + 64u + 5u, resolver_question(s_label, 63u, 1u, s_message));
    TEST_ASSERT_EQUAL_UINT64(0u, resolver_question(s_label, 64u, 1u, s_message));
    TEST_ASSERT_EQUAL_UINT64(0u, resolver_question("a..b", 4u, 1u, s_message));
    // labels of 63 bytes until the message has no room
    for (unsigned int at = 63u; at < sizeof(s_label); at += 64u)
    {
        s_label[at] = '.';
    }
    TEST_ASSERT_EQUAL_UINT64(0u, resolver_question(s_label, 511u, 1u, s_message));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_an_answer_gives_its_first_address(void)
{
#if defined(RESOLVER_ASKS)
    embed_u32 address = 0u;
    TEST_ASSERT_EQUAL_INT(1, resolver_answer_read(at_the_end(s_answer, sizeof(s_answer)), sizeof(s_answer), 0x1234u, &address));
    TEST_ASSERT_EQUAL_HEX32(0xC0000221u, address_number(address));
    // the number of another question
    TEST_ASSERT_EQUAL_INT(0, resolver_answer_read(s_answer, sizeof(s_answer), 0x1235u, &address));
    // each length below the whole reads inside the answer, and gives no address
    for (embed_word count = 0u; count < sizeof(s_answer); count += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, resolver_answer_read(at_the_end(s_answer, count), count, 0x1234u, &address));
    }
    // each byte changed to each of a few values: the read stays inside the answer, whatever it says
    static const unsigned char s_values[] = {0u, 1u, 0x3Fu, 0x7Fu, 0x80u, 0xC0u, 0xFFu};
    for (embed_word at = 0u; at < sizeof(s_answer); at += 1u)
    {
        for (unsigned int each = 0u; each < COUNT_OF(s_values); each += 1u)
        {
            unsigned char changed[sizeof(s_answer)];
            memor.cpy(&(MemoriaCfg){.dst = changed, .src = s_answer, .bytes = sizeof(changed)});
            changed[at] = s_values[each];
            (void)resolver_answer_read(at_the_end(changed, sizeof(changed)), sizeof(changed), 0x1234u, &address);
        }
    }
    // an error of the server, and an answer with no record
    unsigned char other[sizeof(s_answer)];
    memor.cpy(&(MemoriaCfg){.dst = other, .src = s_answer, .bytes = sizeof(other)});
    other[3] = 0x83u;
    TEST_ASSERT_EQUAL_INT(0, resolver_answer_read(other, sizeof(other), 0x1234u, &address));
    other[3] = 0x80u;
    other[7] = 0u;
    TEST_ASSERT_EQUAL_INT(0, resolver_answer_read(other, sizeof(other), 0x1234u, &address));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_server_that_answers_gives_the_address(void)
{
#if defined(RESOLVER_ASKS)
    int pair[2];
    pair_made(pair);
    // the answer waits in the socket before the question goes out
    TEST_ASSERT_EQUAL_INT((int)sizeof(s_answer), (int)kernel_send(pair[1], s_answer, sizeof(s_answer), 0));
    embed_u32 address = 0u;
    TEST_ASSERT_EQUAL_INT(1, resolver_talked(pair[0], "a.bc", 4u, 0x1234u, &address));
    TEST_ASSERT_EQUAL_HEX32(0xC0000221u, address_number(address));
    unsigned char asked[RESOLVER_MESSAGE_BYTES];
    TEST_ASSERT_EQUAL_INT(22, (int)kernel_recv(pair[1], asked, sizeof(asked), 0));
    TEST_ASSERT_EQUAL_HEX8(0x12u, asked[0]);
    TEST_ASSERT_EQUAL_HEX8('b', asked[15]);
    // an answer with no byte is no answer
    TEST_ASSERT_EQUAL_INT(0, (int)kernel_send(pair[1], asked, 0u, 0));
    TEST_ASSERT_EQUAL_INT(0, resolver_talked(pair[0], "a.bc", 4u, 0x1234u, &address));
    // a name with no form of DNS asks nothing. A server that says nothing costs one wait
    TEST_ASSERT_EQUAL_INT(0, resolver_talked(pair[0], "a..b", 4u, 0x1234u, &address));
    const unsigned long long began = platform_clock_ns();
    TEST_ASSERT_EQUAL_INT(0, resolver_talked(pair[0], "a.bc", 4u, 0x1234u, &address));
    TEST_ASSERT_TRUE((platform_clock_ns() - began) >= 1900000000ULL);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[1]));
    TEST_ASSERT_EQUAL_INT(0, resolver_talked(pair[0], "a.bc", 4u, 0x1234u, &address));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_the_system_gives_the_address_of_this_machine_by_its_name(void)
{
#if !defined(_WIN32)
    embed_u32 address = 0u;
    // /etc/hosts of each system names this machine, on 127.0.0.0/8
    TEST_ASSERT_EQUAL_INT(0, kernel_address_found("localhost", &address));
    TEST_ASSERT_EQUAL_HEX32(0x7Fu, address_number(address) >> 24u);
    // a name with an empty label has no form of DNS. No server gets a question
    TEST_ASSERT_EQUAL_INT(-1, kernel_address_found("no..name", &address));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_a_file_of_servers_with_none_that_answers_gives_no_address(void)
{
#if defined(RESOLVER_ASKS)
    embed_u32 address = 0u;
    // no line names a server that the resolver can ask
    file_made("# nameserver 127.0.0.1\nsearch example\nnameserver\nnameserver ::1\nnameservers 127.0.0.1\nNAMESERVER 127.0.0.1\n");
    TEST_ASSERT_EQUAL_INT(0, resolver_servers(s_path, "a.bc", 4u, &address));
    // a question that DNS cannot hold gets no answer from any server, and the resolver asks three of them at most
    file_made("nameserver 127.0.0.1\nnameserver 127.0.0.1\nnameserver 127.0.0.1\nnameserver 127.0.0.1\n");
    TEST_ASSERT_EQUAL_INT(0, resolver_servers(s_path, "a..b", 4u, &address));
    TEST_ASSERT_EQUAL_INT(1, platform_file_removed(s_path));
    TEST_ASSERT_EQUAL_INT(0, resolver_servers(s_path, "a.bc", 4u, &address));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

#if defined(RESOLVER_ASKS)
// The question at the server of the suite answered two times. The first answer has another number and another address,
// as a program that guesses the number sends it
static void question_answered(void)
{
    unsigned char asked[RESOLVER_MESSAGE_BYTES];
    unsigned char answer[sizeof(s_answer)];
    TEST_ASSERT_EQUAL_INT(22, (int)kernel_recv(s_server, asked, sizeof(asked), 0));
    memor.cpy(&(MemoriaCfg){.dst = answer, .src = s_answer, .bytes = sizeof(answer)});
    answer[0] = asked[0];
    answer[1] = (unsigned char)(asked[1] ^ 1u);
    answer[sizeof(answer) - 1u] = 99u;
    TEST_ASSERT_EQUAL_INT((int)sizeof(answer), (int)kernel_send(s_server, answer, sizeof(answer), 0));
    answer[1] = asked[1];
    answer[sizeof(answer) - 1u] = 33u;
    TEST_ASSERT_EQUAL_INT((int)sizeof(answer), (int)kernel_send(s_server, answer, sizeof(answer), 0));
}
#endif

void test_a_server_of_the_file_gives_the_address_past_an_answer_with_another_number(void)
{
#if defined(RESOLVER_ASKS)
    KernelAddressIp address;
    embed_u32 found = 0u;
    s_server = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_DGRAM, KERNEL_IPPROTO_UDP);
    TEST_ASSERT_TRUE(s_server >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_host_address("127.0.0.1", 0u, &address));
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(s_server, &address, sizeof(address)));
    file_made("nameserver not.an.address.1\nnameserver 127.0.0.1\n");
    const int answered = resolver_servers(s_path, "a.bc", 4u, &found);
    (void)kernel_close(s_server);
    s_server = -1;
    TEST_ASSERT_EQUAL_INT(1, answered);
    TEST_ASSERT_EQUAL_HEX32(0xC0000221u, address_number(found));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}

void test_answers_with_other_numbers_alone_give_no_address(void)
{
#if defined(RESOLVER_ASKS)
    int pair[2];
    embed_u32 address = 0u;
    pair_made(pair);
    for (unsigned int each = 0u; each < RESOLVER_ANSWERS_MOST; each += 1u)
    {
        TEST_ASSERT_EQUAL_INT((int)sizeof(s_answer), (int)kernel_send(pair[1], s_answer, sizeof(s_answer), 0));
    }
    TEST_ASSERT_EQUAL_INT(0, resolver_talked(pair[0], "a.bc", 4u, 0x4321u, &address));
    TEST_ASSERT_EQUAL_HEX32(0u, address);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[0]));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(pair[1]));
#else
    TEST_IGNORE_MESSAGE("a POSIX call");
#endif
}
