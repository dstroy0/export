// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_net.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/net.c
//
// Its cases come from the first suite test_net.
//
// The host of an address comes from a URL, from an ssh address, and from a host with a port. The names of localhost
// are local. A folder or a file on this machine is a path
#include "platform/platform.h"
#include "program/machine/net.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

// the host parsed from `address` is `required`
static void assert_host(const char *required, const char *address)
{
    char host[PATH_MAX_LEN];
    EMBED_CALL(net_address_host.host_get, NetAddressHostCfg, .address = address, .host = host);
    TEST_ASSERT_EQUAL_STRING(required, host);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

static char s_home[PATH_MAX_LEN];
static char s_log[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];

// a home of its own for the log of the addresses
static void home_made(void)
{
    cli_unity_folder("net_home", s_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_home));
    VerbaLinea line = mmgr_line_over(s_log, sizeof(s_log));
    mmgr_line_put(&line, s_home);
    mmgr_line_put(&line, "/network.jsonl");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
}

static int reached(const char *address)
{
    VerbaLinea err_msg = mmgr_line_over(s_why, sizeof(s_why));
    const int may = net_reach(&(NetAddressCfg){.address = address, .purpose = "a case", .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    return may;
}

// The first case, as a later one sets the switch for good: the settings say whether the network is off until then
void test_the_settings_say_whether_the_network_is_off_until_the_window_does(void)
{
    home_made();
    TEST_ASSERT_FALSE(net_is_disable());
    cli_unity_file(s_home, "settings.json", "{ // a comment\n \"network\": \"off\", }");
    TEST_ASSERT_TRUE(net_is_disable());
    cli_unity_file(s_home, "settings.json", "{\"network\": \"on\"}");
    TEST_ASSERT_FALSE(net_is_disable());
    cli_unity_file(s_home, "settings.json", "{\"network\": 5}");
    TEST_ASSERT_FALSE(net_is_disable());
    cli_unity_file(s_home, "settings.json", "{\"other\": \"off\"}");
    TEST_ASSERT_FALSE(net_is_disable());
    cli_unity_file(s_home, "settings.json", "no json");
    TEST_ASSERT_FALSE(net_is_disable());
}

#if defined(__linux__)
// a program with no folder of its own: no settings switch the network off, and no log takes a line
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    return (!net_is_disable() && reached("https://example.com/")) ? 0 : 1;
}
#endif

#if defined(__linux__)
// a program whose folder has a path with no room for the name of a file of it
static int child_with_a_long_home(void)
{
    static char s_deep[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(s_deep, sizeof(s_deep));
    mmgr_line_put(&line, s_home);
    while ((line.at + 6ULL) < sizeof(s_deep))
    {
        mmgr_line_put(&line, "/.");
    }
    (void)mmgr_line_finish(&line);
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", s_deep);
    return (!net_is_disable() && reached("https://example.com/")) ? 0 : 1;
}
#endif

// before a case that sets the switch for good, as the settings count until then
void test_a_program_with_no_path_for_its_settings_has_the_network_on(void)
{
#if defined(__linux__)
    home_made();
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_a_long_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

#if defined(__linux__)
// the settings of the user have the network off, and no refusal of the system or of the pool lets it on
static int child_network_off(void)
{
    return (net_is_disable() && !reached("https://example.com/")) ? 0 : 1;
}
#endif

// before a case that sets the switch for good, as the settings count until then
void test_a_network_that_is_off_stays_off_where_the_settings_do_not_read(void)
{
#if defined(__linux__)
    home_made();
    cli_unity_file(s_home, "settings.json", "{\"network\": \"off\"}");
    cli_unity_takes_swept_apart(child_network_off);
    const CliUnityRefusal reads = {.call = LINUX_CALL_READ, .error = KERNEL_EIO};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&reads, 1u, child_network_off));
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_host_of_a_url_drops_scheme_port_path_and_query(void)
{
    assert_host("api.example.com", "https://api.example.com:8443/v1/items?x=1");
}

void test_host_of_a_scp_style_ssh_address(void)
{
    assert_host("github.com", "git@github.com:dstroy0/orior.git");
}

void test_host_of_an_ssh_url_drops_the_user_and_port(void)
{
    assert_host("build.example.org", "ssh://me@build.example.org:2222/srv");
}

void test_host_with_a_port(void)
{
    assert_host("db.example.net", "db.example.net:5432");
    // more than one colon is an address of version 6, which has no port here
    assert_host("2001:db8::1", "https://2001:db8::1/path");
}

void test_host_of_a_bracketed_ipv6_address(void)
{
    assert_host("::1", "[::1]:8080");
}

void test_host_of_a_url_on_an_ipv4_address(void)
{
    assert_host("127.0.0.1", "http://127.0.0.1:3000/echo");
}

void test_loopback_names_are_local(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "127.0.0.1"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "localhost"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "::1"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "tauri.localhost"));
}

void test_other_hosts_are_not_local(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "github.com"));
    TEST_ASSERT_FALSE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "10.0.0.5"));
}

void test_folders_and_files_on_this_machine_are_paths(void)
{
    // a drive is the top of a whole path on Windows alone (path_top)
#if defined(_WIN32)
    TEST_ASSERT_TRUE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "D:/repos/settings"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "C:\\remote.git"));
#endif
    TEST_ASSERT_TRUE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "/srv/git/one.git"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "../shared"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "file:///srv/one.git"));
}

void test_remote_addresses_are_not_paths(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "git@github.com:dstroy0/orior.git"));
    TEST_ASSERT_FALSE(EMBED_CALL(net_address.path, NetAddressCfg, .address = "https://github.com/dstroy0/orior"));
}

void test_impero_is_blocked_from_the_network_as_the_window_sets_it_and_let_on_again(void)
{
    EMBED_CALL(machine_net.disable, NetCfg, .off = 1);
    TEST_ASSERT_TRUE(net_is_disable());
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    TEST_ASSERT_FALSE(net_is_disable());
}

void test_an_address_reached_has_a_line_in_the_log(void)
{
    unsigned long long size = 0ULL;
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    TEST_ASSERT_EQUAL_INT(1, reached("https://example.com/\"one\""));
    TEST_ASSERT_EQUAL_INT(1, reached("http://localhost:80/"));
    TEST_ASSERT_EQUAL_INT(1, reached("../shared"));
    char *const log = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_log,
                                         .size_pointer = &size, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(log);
    TEST_ASSERT_EQUAL_MEMORY("{\"at\":", log, 6u);
    CLI_TEST_ASSERT_CONTAINS(",\"address\":\"https://example.com/\\\"one\\\"\",\"for\":\"a case\"}\n", log);
    CLI_TEST_ASSERT_NOT_CONTAINS("localhost", log);
    g_platform_guard->buf_release(log, g_platform_owner);
}

void test_an_address_is_refused_with_its_purpose_where_the_network_is_off(void)
{
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 1);
    TEST_ASSERT_EQUAL_INT(0, reached("https://example.com/"));
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    CLI_TEST_ASSERT_CONTAINS("a case", s_why);
    CLI_TEST_ASSERT_CONTAINS("https://example.com/", s_why);
}

void test_the_log_keeps_its_last_lines(void)
{
    static char s_lines[2100u * 8u];
    unsigned long long size = 0ULL;
    VerbaLinea line = mmgr_line_over(s_lines, sizeof(s_lines));
    for (unsigned int at = 0u; at < 2005u; at += 1u)
    {
        mmgr_line_decimal(&line, at, 4u);
        mmgr_line_ch(&line, '\n');
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    home_made();
    cli_unity_file(s_home, "network.jsonl", s_lines);
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    TEST_ASSERT_EQUAL_INT(1, reached("https://example.com/"));
    char *const log = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_log,
                                         .size_pointer = &size, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(log);
    unsigned int lines = 0u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        lines += (log[at] == '\n') ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1000u, lines);
    TEST_ASSERT_EQUAL_MEMORY("1006\n", log, 5u);
    g_platform_guard->buf_release(log, g_platform_owner);
}

void test_an_address_with_no_cell_or_no_home_has_no_line(void)
{
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    cli_unity_pool_filled(g_machine_owner);
    const int may = reached("https://example.com/");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(1, may);
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(0, platform_file_size(s_log, &size));
    // no name of a host is this machine
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = " \t"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = "0.0.0.0"));
    TEST_ASSERT_TRUE(EMBED_CALL(net_host.local, NetHostCfg, .host_read = " LocalHost "));
}

#if defined(__linux__)
static int child_without_reads(void)
{
    return reached("https://example.com/second") ? 0 : 1;
}
#endif

void test_a_log_that_does_not_read_keeps_its_lines(void)
{
#if defined(__linux__)
    unsigned long long size = 0ULL;
    const CliUnityRefusal reads = {.call = LINUX_CALL_READ, .error = KERNEL_EIO};
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    TEST_ASSERT_EQUAL_INT(1, reached("https://example.com/first"));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&reads, 1u, child_without_reads));
    char *const log = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_log,
                                         .size_pointer = &size, .owner = g_platform_owner);
    TEST_ASSERT_NOT_NULL(log);
    CLI_TEST_ASSERT_CONTAINS("example.com/first", log);
    CLI_TEST_ASSERT_CONTAINS("example.com/second", log);
    g_platform_guard->buf_release(log, g_platform_owner);
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_program_with_no_folder_reaches_out_with_no_log(void)
{
#if defined(__linux__)
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

// the log, with its NUL
static char s_logged[64u * 1024u];

static unsigned long long log_read(void)
{
    const unsigned long long size = platform_file_sized_read(s_log, (unsigned char *)s_logged, sizeof(s_logged) - 1u);
    TEST_ASSERT_NOT_EQUAL(PLATFORM_UNREAD, size);
    s_logged[size] = '\0';
    return size;
}

void test_an_address_of_any_length_has_its_line(void)
{
    static char s_address[8000];
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    VerbaLinea line = mmgr_line_over(s_address, sizeof(s_address));
    mmgr_line_put(&line, "https://example.com/");
    // JSON writes this byte as 6, and a line of it is the longest one
    while (line.at < 7000ULL)
    {
        mmgr_line_put(&line, "\x01");
    }
    mmgr_line_put(&line, "last");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    TEST_ASSERT_EQUAL_INT(1, reached(s_address));
    TEST_ASSERT_TRUE(log_read() > (6ULL * 6900ULL));
    CLI_TEST_ASSERT_CONTAINS("last\",\"for\":\"a case\"}\n", s_logged);
}

void test_a_log_that_no_cell_holds_still_takes_the_line(void)
{
    static char s_lines[48u * 1024u];
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    VerbaLinea line = mmgr_line_over(s_lines, sizeof(s_lines));
    while ((line.at + 64ULL) < sizeof(s_lines))
    {
        mmgr_line_put(&line, "{\"address\":\"a line that was in the log\"}\n");
    }
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0u);
    cli_unity_file(s_home, "network.jsonl", s_lines);
    // the one gap of the pool holds the line and not the log
    void *const gap = g_platform_guard->temporary_buf_alloc((embed_word)1u << 14u, g_checks_owner);
    TEST_ASSERT_NOT_NULL(gap);
    cli_unity_pool_filled(g_checks_owner);
    g_platform_guard->buf_release(gap, g_checks_owner);
    const int may = reached("https://example.com/late");
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(1, may);
    TEST_ASSERT_TRUE(log_read() > line.at);
    TEST_ASSERT_EQUAL_MEMORY(s_lines, s_logged, line.at);
    CLI_TEST_ASSERT_CONTAINS("https://example.com/late", s_logged);
}

void test_a_log_that_takes_no_byte_keeps_its_lines(void)
{
#if defined(__linux__)
    const CliUnityRefusal writes = {.call = LINUX_CALL_WRITE, .error = KERNEL_ENOSPC};
    home_made();
    EMBED_CALL(machine_net.disable, NetCfg, .off = 0);
    cli_unity_file(s_home, "network.jsonl", "{\"a line\": 1}\n");
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&writes, 1u, child_without_reads));
    (void)log_read();
    TEST_ASSERT_EQUAL_STRING("{\"a line\": 1}\n", s_logged);
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
