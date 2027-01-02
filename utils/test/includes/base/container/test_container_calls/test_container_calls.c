// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_container_calls.c: the cases of the calls that the container of each system gives the command line
// (includes/base/container/posix_container.c, windows_container.c). They are the words, the folder and the files of
// this process, and its connections
#include "base/system_calls/query_calls.h"
#include "platform/platform.h"
#include "platform/platform_internal.h"
#include "program/command_line/command_line_calls.h"
#include "utils/test/support/suite.h"
#if !defined(_WIN32)
#include "base/container/container.h"
#include "platform/posix/posix_kernel.h"
#include "platform/posix/posix_systems.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#endif
#endif

static char s_folder[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg;

// the path of `name` in the folder of the suite, into `path`
static const char *path_of(const char *name, char path[PATH_MAX_LEN])
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    return path;
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("container_calls", s_folder);
    s_why[0] = '\0';
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
}

void tearDown(void)
{
}

void test_the_words_given_are_read_past_the_first(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the system gives each program of Windows its own words");
#else
    char one[] = "program";
    char two[] = "two";
    char three[] = "three";
    char *supplied[3] = {one, two, three};
    const char *read[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    TEST_ASSERT_EQUAL_UINT(2u, command_line_arguments(&(CapacityCountCtx){
                                   .capacity_u32 = 3u, .count_i32 = 3, .supplied = supplied, .words_read = read}));
    TEST_ASSERT_EQUAL_STRING("two", read[0]);
    TEST_ASSERT_EQUAL_STRING("three", read[1]);
    TEST_ASSERT_EQUAL_UINT(1u, command_line_arguments(&(CapacityCountCtx){
                                   .capacity_u32 = 1u, .count_i32 = 3, .supplied = supplied, .words_read = read}));
    // with no words given, the system gives those of the process, and it runs with no more than the room
    TEST_ASSERT_TRUE(command_line_arguments(&(CapacityCountCtx){.capacity_u32 = 3u, .words_read = read}) <= 3u);
#endif
}

void test_the_folder_of_the_process_is_a_folder(void)
{
    char folder[PATH_MAX_LEN];
    char small[2];
    TEST_ASSERT_EQUAL_INT(
        1, platform_folder_current(&(PathCapacityCtx){.path_out = folder, .capacity_bytes = sizeof(folder)}));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folder));
    TEST_ASSERT_EQUAL_INT(
        0, platform_folder_current(&(PathCapacityCtx){.path_out = small, .capacity_bytes = sizeof(small)}));
}

void test_the_machine_has_a_name(void)
{
    char name[256];
    char small[1];
    VerbaLinea line = mmgr_line_over(name, sizeof(name));
    VerbaLinea no_room = mmgr_line_over(small, sizeof(small));
    TEST_ASSERT_EQUAL_INT(1, platform_machine_name(&line));
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(0, platform_machine_name(&no_room));
}

void test_a_port_that_no_one_uses_comes_back(void)
{
    unsigned int port = 0u;
    TEST_ASSERT_EQUAL_INT(1, command_line_port_free(&(ErrMsgPortCtx){.err_msg = &s_err_msg, .port_pointer = &port}));
    TEST_ASSERT_TRUE((port > 0u) && (port < 65536u));
}

void test_a_connection_that_no_one_takes_is_refused_with_its_reason(void)
{
    unsigned int port = 0u;
    Socket sock = {7ULL};
    TEST_ASSERT_EQUAL_INT(1, command_line_port_free(&(ErrMsgPortCtx){.err_msg = &s_err_msg, .port_pointer = &port}));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_connect(&(ErrMsgCtx){
                                 .err_msg = &s_err_msg, .sock_out = &sock, .host = "127.0.0.1", .port = port}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, sock.handle);
    // no connection: its end and its close change nothing
    command_line_socket_end(&(SockCtx){.sock = &sock});
    platform_socket_close(&(ErrMsgCtx){.sock_out = &sock});
    TEST_ASSERT_EQUAL_UINT64(0ULL, sock.handle);
}

void test_a_host_with_no_address_is_refused_with_its_reason(void)
{
    Socket sock = {7ULL};
    TEST_ASSERT_EQUAL_INT(0, platform_socket_connect(&(ErrMsgCtx){
                                 .err_msg = &s_err_msg, .sock_out = &sock, .host = "no such host", .port = 1u}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    CLI_TEST_ASSERT_CONTAINS("no such host", s_why);
}

#if !defined(_WIN32)
// a socket that listens on a port of the loopback, and its port
static int listener_made(unsigned int *port)
{
    const int listener = kernel_socket(KERNEL_AF_INET, KERNEL_SOCK_STREAM, 0);
    KernelAddressIp address = {.sin_family = KERNEL_AF_INET, .sin_addr = {kernel_htonl(KERNEL_INADDR_LOOPBACK)}};
    kernel_socklen size = (kernel_socklen)sizeof(address);
    TEST_ASSERT_TRUE(listener >= 0);
    TEST_ASSERT_EQUAL_INT(0, kernel_bind(listener, &address, size));
    TEST_ASSERT_EQUAL_INT(0, kernel_getsockname(listener, &address, &size));
    TEST_ASSERT_EQUAL_INT(0, kernel_listen(listener, 1));
    *port = kernel_ntohs(address.sin_port);
    return listener;
}
#endif

void test_bytes_go_over_a_connection_both_ways(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    unsigned int port = 0u;
    char text[8];
    Socket sock = {0ULL};
    const int listener = listener_made(&port);
    TEST_ASSERT_EQUAL_INT(1, platform_socket_connect(&(ErrMsgCtx){
                                 .err_msg = &s_err_msg, .sock_out = &sock, .host = "127.0.0.1", .port = port}));
    const int peer = kernel_accept(listener, EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_TRUE(peer >= 0);
    TEST_ASSERT_EQUAL_INT(1, platform_socket_write(&(BytesSizeCtx){.bytes = "hello", .size = 5u, .sock = &sock}));
    TEST_ASSERT_EQUAL_INT64(5, kernel_recv(peer, text, sizeof(text), 0));
    TEST_ASSERT_EQUAL_MEMORY("hello", text, 5u);
    // two sends of the peer make one read that is whole
    TEST_ASSERT_EQUAL_INT64(3, kernel_send(peer, "abc", 3u, 0));
    TEST_ASSERT_EQUAL_INT64(4, kernel_send(peer, "defg", 4u, 0));
    TEST_ASSERT_EQUAL_INT(1, platform_socket_read(&(SizeBytesCtx){.size = 5u, .bytes_out = text, .sock = &sock}));
    TEST_ASSERT_EQUAL_MEMORY("abcde", text, 5u);
    TEST_ASSERT_EQUAL_INT64(2, platform_socket_some(&(CapacityCtx){.capacity = 8u, .bytes_out = text, .sock = &sock}));
    TEST_ASSERT_EQUAL_MEMORY("fg", text, 2u);
    // a wait that runs out is not an end
    command_line_socket_wait(&(SockCtx){.sock = &sock, .milliseconds = 20u});
    command_line_socket_write_wait(&(SockCtx){.sock = &sock, .milliseconds = 1020u});
    TEST_ASSERT_EQUAL_INT64(SOCKET_WAITED,
                            platform_socket_some(&(CapacityCtx){.capacity = 8u, .bytes_out = text, .sock = &sock}));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_read(&(SizeBytesCtx){.size = 1u, .bytes_out = text, .sock = &sock}));
    // the end goes both ways while the other side is open: a read is at its end, and no write goes
    command_line_socket_wait(&(SockCtx){.sock = &sock, .milliseconds = 0u});
    command_line_socket_end(&(SockCtx){.sock = &sock});
    TEST_ASSERT_EQUAL_INT64(SOCKET_CLOSED,
                            platform_socket_some(&(CapacityCtx){.capacity = 8u, .bytes_out = text, .sock = &sock}));
    TEST_ASSERT_EQUAL_INT(0, platform_socket_write(&(BytesSizeCtx){.bytes = "x", .size = 1u, .sock = &sock}));
    TEST_ASSERT_EQUAL_INT64(0, kernel_recv(peer, text, sizeof(text), 0));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(peer));
    platform_socket_close(&(ErrMsgCtx){.sock_out = &sock});
    TEST_ASSERT_EQUAL_UINT64(0ULL, sock.handle);
    TEST_ASSERT_EQUAL_INT(0, kernel_close(listener));
#endif
}

void test_a_read_of_a_handle_that_is_no_socket_fails(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    char text[8];
    char path[PATH_MAX_LEN];
    cli_unity_file(s_folder, "one.txt", "text");
    const int file = kernel_open(path_of("one.txt", path), KERNEL_O_RDONLY, 0u);
    TEST_ASSERT_TRUE(file >= 0);
    const Socket sock = {(unsigned long long)file + 1ULL};
    TEST_ASSERT_EQUAL_INT64(SOCKET_FAILED,
                            platform_socket_some(&(CapacityCtx){.capacity = 8u, .bytes_out = text, .sock = &sock}));
    TEST_ASSERT_EQUAL_INT(0, kernel_close(file));
#endif
}

void test_a_port_is_refused_with_its_reason_where_no_descriptor_is_left(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    // the case takes each descriptor, until the kernel gives no more
    static int s_taken[65536];
    unsigned int count = 0u;
    unsigned int port = 0u;
    Socket sock = {7ULL};
    for (int made = kernel_open("/", KERNEL_O_RDONLY, 0u); (made >= 0) && (count < 65535u);
         made = kernel_open("/", KERNEL_O_RDONLY, 0u))
    {
        s_taken[count] = made;
        count += 1u;
    }
    const int refused = kernel_error_last();
    const int found = command_line_port_free(&(ErrMsgPortCtx){.err_msg = &s_err_msg, .port_pointer = &port});
    const int connected = platform_socket_connect(
        &(ErrMsgCtx){.err_msg = &s_err_msg, .sock_out = &sock, .host = "127.0.0.1", .port = 1u});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        (void)kernel_close(s_taken[at]);
    }
    if (refused != KERNEL_EMFILE)
    {
        TEST_IGNORE_MESSAGE("this process can have more descriptors than the case takes");
    }
    TEST_ASSERT_EQUAL_INT(0, found);
    TEST_ASSERT_EQUAL_INT(0, connected);
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
#endif
}

void test_who_may_read_a_file_may_run_it_after_the_call(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    char path[PATH_MAX_LEN];
    cli_unity_file(s_folder, "run.sh", "text");
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(path_of("run.sh", path), 0640u));
    TEST_ASSERT_EQUAL_INT(0, platform_file_runs(&(PathFileCtx){.path = path}));
    TEST_ASSERT_EQUAL_INT(1, platform_file_runnable(&(PathFileCtx){.path = path}));
    TEST_ASSERT_EQUAL_INT(1, platform_file_runs(&(PathFileCtx){.path = path}));
    KernelFacts facts;
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(path, &facts));
    TEST_ASSERT_EQUAL_HEX32(0750u, facts.st_mode & 07777u);
    (void)path_of("none", path);
    TEST_ASSERT_EQUAL_INT(0, platform_file_runs(&(PathFileCtx){.path = path}));
    TEST_ASSERT_EQUAL_INT(0, platform_file_runnable(&(PathFileCtx){.path = path}));
#endif
}

void test_a_link_is_a_link_and_its_file_is_not(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    char path[PATH_MAX_LEN];
    char link[PATH_MAX_LEN];
    cli_unity_file(s_folder, "one.txt", "text");
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(path_of("one.txt", path), path_of("link", link)));
    TEST_ASSERT_EQUAL_INT(1, platform_is_link(&(PathFileCtx){.path = link}));
    TEST_ASSERT_EQUAL_INT(0, platform_is_link(&(PathFileCtx){.path = path}));
    TEST_ASSERT_EQUAL_INT(0, platform_is_link(&(PathFileCtx){.path = path_of("none", link)}));
#endif
}

void test_a_standard_stream_is_a_terminal_where_the_kernel_says_so(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the case is for a system with the calls of POSIX");
#else
    TEST_ASSERT_EQUAL_INT(kernel_isatty(2), errors_terminal());
    TEST_ASSERT_EQUAL_INT(kernel_isatty(1), output_terminal());
    const char *own[2] = {EMBED_NULL, EMBED_NULL};
    char path[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(arguments_own_read(own, 2u) <= 2u);
    TEST_ASSERT_EQUAL_INT(1,
                          platform_program_own(&(PathCapacityCtx){.path_out = path, .capacity_bytes = sizeof(path)}));
    TEST_ASSERT_EQUAL_UINT64(1ULL, standard_input());
    TEST_ASSERT_EQUAL_UINT64(2ULL, standard_output());
    console_let_go();
#endif
}

#if defined(__linux__)
// the folder of the suite first on the PATH, with a program `pkexec` there that ends with `code`
static void raiser_made(const char *code)
{
    char path[PATH_MAX_LEN];
    char text[64];
    VerbaLinea line = mmgr_line_over(text, sizeof(text));
    mmgr_line_put(&line, "#!/bin/sh\nexit ");
    mmgr_line_put(&line, code);
    mmgr_line_put(&line, "\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    cli_unity_file(s_folder, "pkexec", text);
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(path_of("pkexec", path), 0755u));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("PATH", s_folder));
}

static int child_nameless(void)
{
    char name[64];
    VerbaLinea line = mmgr_line_over(name, sizeof(name));
    return platform_machine_name(&line) ? 1 : 0;
}

static int child_without_processes(void)
{
    static Process s_all[4];
    // with no /proc the call takes each process as one that runs, and the list has none
    return (command_line_process_running(&(PidCtx){.pid = 1u}) &&
            (platform_processes_list(&(CapacityProcessesCtx){.processes = s_all, .capacity_u32 = 4u}) == 0u))
               ? 0
               : 1;
}

static int child_without_ports(void)
{
    unsigned int port = 0u;
    return command_line_port_free(&(ErrMsgPortCtx){.err_msg = &s_err_msg, .port_pointer = &port}) ? 1 : 0;
}
#endif

void test_a_raised_copy_says_why_it_failed(void)
{
#if defined(__linux__)
    static char s_kept[QUERY_ENVIRONMENT_MAX_LEN];
    const ErrMsgFromCtx copy = {.err_msg = &s_err_msg, .from_text = "/from", .to = "/the/place"};
    TEST_ASSERT_TRUE(platform_environment("PATH", s_kept, sizeof(s_kept)) != 0ULL);
    raiser_made("0");
    const int copied = command_line_raised_platform(&copy);
    raiser_made("5");
    const int failed = command_line_raised_platform(&copy);
    const unsigned long long named = mmgr_line_finish(&s_err_msg);
    const int names_place =
        cellul.find(&(CatenaFinitaCfg){.src = s_why, .cap = sizeof(s_why), .other = "/the/place", .other_cap = 16u}) !=
        EMBED_NULL;
    raiser_made("126");
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    const int refused = command_line_raised_platform(&copy);
    const unsigned long long cancelled = mmgr_line_finish(&s_err_msg);
    // the rights that the user does not have
    raiser_made("127");
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    TEST_ASSERT_FALSE(command_line_raised_platform(&copy));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0ULL);
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    (void)platform_environment_set("PATH", "/no/such/folder");
    const int missing = command_line_raised_platform(&copy);
    const unsigned long long not_started = mmgr_line_finish(&s_err_msg);
    (void)platform_environment_set("PATH", s_kept);
    TEST_ASSERT_EQUAL_INT(1, copied);
    TEST_ASSERT_EQUAL_INT(0, failed);
    TEST_ASSERT_TRUE((named != 0ULL) && names_place);
    TEST_ASSERT_EQUAL_INT(0, refused);
    TEST_ASSERT_TRUE(cancelled != 0ULL);
    TEST_ASSERT_EQUAL_INT(0, missing);
    TEST_ASSERT_TRUE(not_started != 0ULL);
    TEST_ASSERT_EQUAL_INT(kernel_getuid() == 0u, raised_held());
#else
    TEST_IGNORE_MESSAGE("the raised copy of the system asks the person at the machine");
#endif
}

void test_the_container_gives_the_refusals_of_the_kernel(void)
{
#if defined(__linux__)
    const CliUnityRefusal name = {.call = LINUX_CALL_UNAME, .error = KERNEL_EPERM};
    const CliUnityRefusal facts = {.call = LINUX_CALL_STATX, .error = KERNEL_EACCES};
    const CliUnityRefusal bound = {.call = LINUX_CALL_BIND, .error = KERNEL_EACCES};
    const CliUnityRefusal owned = {.call = LINUX_CALL_GETSOCKNAME, .error = KERNEL_EACCES};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&name, 1u, child_nameless));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&facts, 1u, child_without_processes));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&bound, 1u, child_without_ports));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&owned, 1u, child_without_ports));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
