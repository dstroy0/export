// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_refusals.c: what the calls of the POSIX files give where the kernel refuses one of theirs. The files are
// posix_interface.c, posix_transfer.c, posix_query.c and posix_system.c of includes/platform/posix, and
// linux/linux_system.c. Each case runs in a child of the suite, in which the kernel refuses the call
#include "base/system_calls/query_internal.h"
#include "network/interface/interface_calls.h"
#include "network/transfer/transfer.h"
#include "platform/platform.h"
#include "program/program_names.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"

static char s_folder[PATH_MAX_LEN];
static char s_path[PATH_MAX_LEN];
static char s_other[PATH_MAX_LEN];
static char s_address[PATH_MAX_LEN];
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg;

// the code of the first check of a child that failed
#define CHILD_NEEDS(code_, condition_)                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition_))                                                                                             \
        {                                                                                                              \
            return (code_);                                                                                            \
        }                                                                                                              \
    } while (0)

// 1 where the last call gave its reason, and the reason is then empty for the next one
static int reason_given(void)
{
    const int given = s_err_msg.at != 0u;
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    return given;
}

static int refused(long call, int error, int (*run)(void))
{
    const CliUnityRefusal refusal = {.call = call, .error = error};
    return cli_unity_refused(&refusal, 1u, run);
}

// ---- the interface ----

static int child_without_a_listener(void)
{
    IpcListener listener = {0};
    CHILD_NEEDS(1, !ipc_listening(
                       &(IpcListenerAddressCtx){.listener = &listener, .address = s_address, .err_msg = &s_err_msg}));
    CHILD_NEEDS(2, reason_given());
    return 0;
}

static int child_without_a_connection(void)
{
    IpcEnd end = {0};
    CHILD_NEEDS(1, !ipc_connect(&(IpcCtx){.address_read = s_path, .end = &end, .err_msg = &s_err_msg}));
    CHILD_NEEDS(2, reason_given() && !end.open);
    return 0;
}

static int child_with_a_long_address(void)
{
    static char s_long[PATH_MAX_LEN];
    IpcEnd end = {0};
    IpcListener listener = {0};
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = 200u});
    CHILD_NEEDS(1,
                !ipc_connect(&(IpcCtx){.address_read = s_long, .end = &end, .err_msg = &s_err_msg}) && reason_given());
    // a folder for temporary files whose name leaves no room for a socket
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = s_long, .joined = s_other);
    CHILD_NEEDS(2, kernel_mkdir(s_other, 0755u) == 0);
    CHILD_NEEDS(3, platform_environment_set("TMPDIR", s_other));
    CHILD_NEEDS(4, !ipc_listening(
                       &(IpcListenerAddressCtx){.listener = &listener, .address = s_address, .err_msg = &s_err_msg}));
    CHILD_NEEDS(5, reason_given());
    return 0;
}

static int child_without_an_accept(void)
{
    IpcListener listener = {0};
    IpcEnd end = {0};
    int has_peer = 0;
    unsigned int peer = 0u;
    CHILD_NEEDS(
        1, ipc_listening(&(IpcListenerAddressCtx){.listener = &listener, .address = s_address, .err_msg = &s_err_msg}));
    CHILD_NEEDS(2,
                !ipc_accept(&(IpcListenerCtx){
                    .listener = &listener, .err_msg = &s_err_msg, .end = &end, .has_peer = &has_peer, .peer = &peer}));
    CHILD_NEEDS(3, reason_given() && !end.open);
    return 0;
}

// two ends joined in one process, and what each call of an end gives after the close of the other
static int child_with_two_ends(void)
{
    IpcListener listener = {0};
    IpcEnd near = {0};
    IpcEnd far = {0};
    int has_peer = 0;
    unsigned int peer = 0u;
    char held[8];
    CHILD_NEEDS(
        1, ipc_listening(&(IpcListenerAddressCtx){.listener = &listener, .address = s_address, .err_msg = &s_err_msg}));
    CHILD_NEEDS(2, ipc_connect(&(IpcCtx){.address_read = s_address, .end = &near, .err_msg = &s_err_msg}));
    CHILD_NEEDS(3,
                ipc_accept(&(IpcListenerCtx){
                    .listener = &listener, .err_msg = &s_err_msg, .end = &far, .has_peer = &has_peer, .peer = &peer}));
    CHILD_NEEDS(4, has_peer && (peer == process_own()));
    CHILD_NEEDS(5, ipc_write(&(IpcEndSizeCtx){.end = &near, .size = 5ULL, .bytes_read = "hello"}));
    CHILD_NEEDS(6, ipc_read(&(IpcEndBytesCtx){.end = &far, .bytes = held, .size = 5ULL}));
    CHILD_NEEDS(7, memor.cmp(&(MemoriaCfg){.src = held, .other = "hello", .bytes = 5u}) == 0);
    // no descriptor came with the bytes
    Region region = {0};
    CHILD_NEEDS(8, !ipc_transferred_over(
                       &(IpcErrMsgCtx){.err_msg = &s_err_msg, .end = &far, .length = 1ULL, .region_out = &region}));
    CHILD_NEEDS(9, reason_given());
    ipc_shut(&(IpcCtx){.end = &near});
    ipc_close(&(IpcCtx){.end = &near});
    CHILD_NEEDS(10, !ipc_read(&(IpcEndBytesCtx){.end = &far, .bytes = held, .size = 1ULL}));
    CHILD_NEEDS(11, !ipc_write(&(IpcEndSizeCtx){.end = &far, .size = 5ULL, .bytes_read = "hello"}));
    ipc_close(&(IpcCtx){.end = &far});
    // a second close of an end changes nothing
    ipc_shut(&(IpcCtx){.end = &far});
    ipc_close(&(IpcCtx){.end = &far});
    return 0;
}
#endif

void test_an_interface_says_which_step_the_kernel_refused(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_OPENAT, KERNEL_EACCES, child_without_a_listener));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_MKDIRAT, KERNEL_EACCES, child_without_a_listener));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_SOCKET, KERNEL_EMFILE, child_without_a_listener));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_BIND, KERNEL_EACCES, child_without_a_listener));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_LISTEN, KERNEL_EADDRINUSE, child_without_a_listener));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_SOCKET, KERNEL_EMFILE, child_without_a_connection));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_connection));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_ACCEPT4, KERNEL_EMFILE, child_without_an_accept));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_a_long_address));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_two_ends));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

// ---- a region ----

#if defined(__linux__)
static int child_without_a_region(void)
{
    Region region = {0};
    CHILD_NEEDS(1, !platform_region_with(&(TransferRegionBytesCfg){
                       .region = &region, .bytes = "text", .size = 4ULL, .err_msg = &s_err_msg}));
    CHILD_NEEDS(2, reason_given() && !region.mapped);
    return 0;
}

static int child_with_regions_that_do_not_fit(void)
{
    Region region = {0};
    Region taken = {0};
    CHILD_NEEDS(1, !platform_region_with(&(TransferRegionBytesCfg){
                       .region = &region, .bytes = "text", .size = TRANSFER_MAX + 1ULL, .err_msg = &s_err_msg}) &&
                       reason_given());
    // a region of no bytes is a region
    CHILD_NEEDS(2, platform_region_with(
                       &(TransferRegionBytesCfg){.region = &region, .bytes = "", .size = 0ULL, .err_msg = &s_err_msg}));
    const int copy = kernel_dup((int)region.section);
    CHILD_NEEDS(3, platform_region_receive(&(TransferRegionCfg){
                       .region = &taken, .err_msg = &s_err_msg, .handle = (unsigned long long)copy, .length = 0ULL}));
    platform_region_close(&(TransferRegionBytesCfg){.region = &taken});
    platform_region_close(&(TransferRegionBytesCfg){.region = &region});
    platform_region_close(&(TransferRegionBytesCfg){.region = &region});
    // a length past the most that a region has, and a descriptor that is no file
    CHILD_NEEDS(4, !platform_region_receive(
                       &(TransferRegionCfg){.region = &taken,
                                            .err_msg = &s_err_msg,
                                            .handle = (unsigned long long)kernel_open(s_path, KERNEL_O_RDONLY, 0u),
                                            .length = TRANSFER_MAX + 1ULL}) &&
                       reason_given());
    CHILD_NEEDS(5, !platform_region_receive(&(TransferRegionCfg){
                       .region = &taken, .err_msg = &s_err_msg, .handle = 999ULL, .length = 1ULL}) &&
                       reason_given());
    return 0;
}

static int child_with_a_region_that_it_cannot_take(void)
{
    Region region = {0};
    CHILD_NEEDS(1, !platform_region_receive(
                       &(TransferRegionCfg){.region = &region,
                                            .err_msg = &s_err_msg,
                                            .handle = (unsigned long long)kernel_open(s_path, KERNEL_O_RDONLY, 0u),
                                            .length = 4ULL}));
    CHILD_NEEDS(2, reason_given() && !region.mapped);
    return 0;
}

static int child_without_sends(void)
{
    int ends[2] = {-1, -1};
    CHILD_NEEDS(1, kernel_socketpair(KERNEL_AF_UNIX, KERNEL_SOCK_STREAM, 0, ends) == 0);
    CHILD_NEEDS(2, socket_sent_with(&(TransferSizeCfg){.size = 0ULL, .socket = ends[0], .frame = "", .fd = 0}));
    CHILD_NEEDS(3, !socket_sent_with(&(TransferSizeCfg){.size = 4ULL, .socket = ends[0], .frame = "text", .fd = 0}));
    return 0;
}
#endif

void test_a_region_says_which_step_the_kernel_refused(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_MEMFD_CREATE, KERNEL_EMFILE, child_without_a_region));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_FTRUNCATE, KERNEL_ENOSPC, child_without_a_region));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_MMAP, KERNEL_ENOMEM, child_without_a_region));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_FCNTL, KERNEL_EPERM, child_without_a_region));
    // the view that only reads, after the seals
    const CliUnityRefusal view = {
        .call = LINUX_CALL_MMAP, .error = KERNEL_ENOMEM, .argument = 3u, .value = KERNEL_PROT_READ};
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&view, 1u, child_without_a_region));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_regions_that_do_not_fit));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_MMAP, KERNEL_ENOMEM, child_with_a_region_that_it_cannot_take));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_SENDMSG, KERNEL_EPERM, child_without_sends));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_SENDTO, KERNEL_EPERM, child_without_sends));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

// ---- files and the terminal ----

#if defined(__linux__)
static int child_without_writes(void)
{
    CHILD_NEEDS(1, !query_file_write(&(QueryPathBytesSizeCtx){.path = s_other, .bytes = "text", .size = 4ULL}));
    CHILD_NEEDS(2, !query_file_copy(&(QueryFromCtx){.from = s_path, .to = s_other}));
    CHILD_NEEDS(3, !command_line_private_file_write(&(PathBytesCtx){.path = s_other, .bytes = "text", .size = 4ULL}));
    query_terminal_write(&(QueryErrorsCtx){.errors = 0, .text = "x", .length = 1ULL});
    return 0;
}

static int child_without_closes(void)
{
    CHILD_NEEDS(1, !query_file_write(&(QueryPathBytesSizeCtx){.path = s_other, .bytes = "text", .size = 4ULL}));
    CHILD_NEEDS(2, !command_line_private_file_write(&(PathBytesCtx){.path = s_other, .bytes = "text", .size = 4ULL}));
    return 0;
}

static int child_without_reads(void)
{
    unsigned char random[8];
    CHILD_NEEDS(1, !query_file_copy(&(QueryFromCtx){.from = s_path, .to = s_other}));
    CHILD_NEEDS(2, !platform_random_bytes(&(SizeBytesCtx){.size = 8ULL, .bytes_out = random}));
    CHILD_NEEDS(3, booted_seconds() == 0ULL);
    return 0;
}

static int child_without_files(void)
{
    unsigned char random[8];
    unsigned long long seconds = 0ULL;
    CHILD_NEEDS(1, !query_file_copy(&(QueryFromCtx){.from = s_path, .to = s_other}));
    CHILD_NEEDS(2, !query_file_write(&(QueryPathBytesSizeCtx){.path = s_other, .bytes = "", .size = 0ULL}));
    CHILD_NEEDS(3, !platform_random_bytes(&(SizeBytesCtx){.size = 8ULL, .bytes_out = random}));
    CHILD_NEEDS(4, !command_line_private_file_write(&(PathBytesCtx){.path = s_other, .bytes = "", .size = 0ULL}));
    CHILD_NEEDS(5, booted_seconds() == 0ULL);
    CHILD_NEEDS(6, query_modify(&(QueryPathSecondsCtx){.path = s_path, .seconds = &seconds}));
    return 0;
}

static int child_in_no_folder(void)
{
    char full[PATH_MAX_LEN];
    CHILD_NEEDS(1, !query_path_full(&(QueryCapacityPathCtx){.path = "none", .full = full, .capacity = sizeof(full)}));
    return 0;
}

// the lines of an input: one of its own, one past the room, one with a return, and the last with no end
static int child_with_an_input(void)
{
    char line[5];
    cli_unity_file(s_folder, "input.txt", "one\nlong line\ntwo\r\nend");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "input.txt", .joined = s_other);
    CHILD_NEEDS(1, kernel_dup2(kernel_open(s_other, KERNEL_O_RDONLY, 0u), 0) == 0);
    const QueryCapacityLineCtx read = {.capacity = sizeof(line), .line = line};
    CHILD_NEEDS(2, (query_terminal_line_read(&read) == 3ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = line, .other = "one", .cap = 5u}));
    // the answer is the whole length, and the line has what fits
    CHILD_NEEDS(3, (query_terminal_line_read(&read) == 9ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = line, .other = "long", .cap = 5u}));
    CHILD_NEEDS(4, (query_terminal_line_read(&read) == 3ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = line, .other = "two", .cap = 5u}));
    CHILD_NEEDS(5, (query_terminal_line_read(&read) == 3ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = line, .other = "end", .cap = 5u}));
    CHILD_NEEDS(6, query_terminal_line_read(&read) == PLATFORM_UNREAD);
    CHILD_NEEDS(7, !query_terminal_is());
    return 0;
}
#endif

void test_a_file_call_gives_the_refusal_of_the_kernel(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_WRITE, KERNEL_ENOSPC, child_without_writes));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_CLOSE, KERNEL_EIO, child_without_closes));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_READ, KERNEL_EIO, child_without_reads));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_OPENAT, KERNEL_EACCES, child_without_files));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_GETCWD, KERNEL_ENOENT, child_in_no_folder));
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_with_an_input));
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_the_facts_of_a_file_are_those_of_the_system(void)
{
#if defined(__linux__)
    unsigned long long seconds = 0ULL;
    TEST_ASSERT_EQUAL_INT(
        1, query_modified_set(&(QueryPathSecondsTypeCtx){.path = s_path, .seconds_value = 1700000000ULL}));
    TEST_ASSERT_EQUAL_INT(1, query_modify(&(QueryPathSecondsCtx){.path = s_path, .seconds = &seconds}));
    TEST_ASSERT_EQUAL_UINT64(1700000000ULL, seconds);
    TEST_ASSERT_EQUAL_INT(0, query_modify(&(QueryPathSecondsCtx){.path = "/no/such/file", .seconds = &seconds}));
    TEST_ASSERT_EQUAL_INT(
        0, query_modified_set(&(QueryPathSecondsTypeCtx){.path = "/no/such/file", .seconds_value = 1ULL}));
    // a time of 1970 counts as its start
    TEST_ASSERT_EQUAL_INT(1, query_modified_set(&(QueryPathSecondsTypeCtx){.path = s_path, .seconds_value = 0ULL}));
    TEST_ASSERT_EQUAL_INT(1, query_modify(&(QueryPathSecondsCtx){.path = s_path, .seconds = &seconds}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, seconds);
#else
    TEST_IGNORE_MESSAGE("the case is for the files of POSIX");
#endif
}

void test_a_thread_with_a_sink_has_no_terminal(void)
{
    char sunk[32];
    char line[8] = "before";
    VerbaLinea sink = mmgr_line_over(sunk, sizeof(sunk));
    query_terminal_sink(&(QueryErrorsCtx){.sink = &sink});
    query_terminal_write(&(QueryErrorsCtx){.errors = 0, .text = "out ", .length = 4ULL});
    query_terminal_write(&(QueryErrorsCtx){.errors = 1, .text = "err", .length = 3ULL});
    const int terminal = query_terminal_is();
    const unsigned long long read =
        query_terminal_line_read(&(QueryCapacityLineCtx){.capacity = sizeof(line), .line = line});
    query_terminal_sink(&(QueryErrorsCtx){.sink = EMBED_NULL});
    TEST_ASSERT_TRUE(mmgr_line_finish(&sink) != 0u);
    TEST_ASSERT_EQUAL_STRING("out err", sunk);
    TEST_ASSERT_EQUAL_INT(0, terminal);
    TEST_ASSERT_EQUAL_UINT64(PLATFORM_UNREAD, read);
    TEST_ASSERT_EQUAL_STRING("", line);
}

void test_the_link_of_the_engine_names_its_folder(void)
{
#if defined(__linux__)
    static QueryWords s_words;
    static char s_long[QUERY_WORD_TEXT_MAX + 1u];
    char *text = s_why;
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    const QueryNvccCtx link = {.words = &s_words, .engine = "/the/engine", .text = &text};
    TEST_ASSERT_EQUAL_INT(1, query_nvcc_host(&link));
    TEST_ASSERT_EQUAL_UINT(0u, query_engine_objects(&link));
    TEST_ASSERT_NULL(text);
    TEST_ASSERT_EQUAL_INT(1, query_engine_link(&link));
    TEST_ASSERT_EQUAL_UINT(6u, s_words.count);
    TEST_ASSERT_EQUAL_STRING("-L/the/engine", s_words.word_text[0]);
    TEST_ASSERT_EQUAL_STRING("/the/engine", s_words.word_text[5]);
    // a folder past the room of a word goes into no list
    memor.set(&(MemoriaCfg){.dst = &s_words, .val = 0, .bytes = sizeof(s_words)});
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'e', .bytes = QUERY_WORD_TEXT_MAX});
    TEST_ASSERT_EQUAL_INT(0, query_engine_link(&(QueryNvccCtx){.words = &s_words, .engine = s_long, .text = &text}));
#else
    TEST_IGNORE_MESSAGE("the case is for the words of the compiler of POSIX");
#endif
}

void test_the_civil_clock_starts_at_1970(void)
{
    Civil civil = {0};
    clock_civil(&(ClockCivilCtx){.seconds = 1700000000LL, .civil_out = &civil});
    TEST_ASSERT_EQUAL_UINT(2023u, civil.year);
    TEST_ASSERT_EQUAL_UINT(11u, civil.month);
    clock_civil(&(ClockCivilCtx){.seconds = -5LL, .civil_out = &civil});
    TEST_ASSERT_TRUE((civil.year == 1970u) || (civil.year == 1969u));
    TEST_ASSERT_NOT_NULL(system_facts());
}

// ---- the system ----

#if defined(__linux__)
static int child_without_a_mode(void)
{
    char folder[PATH_MAX_LEN];
    // a home that is not there yet, so that the folder in it is new
    CHILD_NEEDS(1, platform_environment_set("TMPDIR", "") && platform_environment_set("XDG_RUNTIME_DIR", "") &&
                       platform_environment_set(PROGRAM_SETTING "_HOME", s_other));
    platform_temp_folder(&(FolderCtx){.folder_out = folder});
    CHILD_NEEDS(2, cellul.eq(&(CatenaFinitaCfg){.src = folder, .other = ".", .cap = 4u}));
    CHILD_NEEDS(3, !command_line_private_folder_init(&(WordsErrMsgCtx){.folder = s_other}));
    return 0;
}
#endif

void test_the_folder_of_temporary_files_is_the_readers_own(void)
{
#if defined(__linux__)
    char folder[PATH_MAX_LEN];
    char logon[64];
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("TMPDIR", "/tmp//"));
    platform_temp_folder(&(FolderCtx){.folder_out = folder});
    TEST_ASSERT_EQUAL_STRING("/tmp", folder);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("TMPDIR", ""));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("XDG_RUNTIME_DIR", "/"));
    platform_temp_folder(&(FolderCtx){.folder_out = folder});
    TEST_ASSERT_EQUAL_STRING("/", folder);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("XDG_RUNTIME_DIR", ""));
    platform_temp_folder(&(FolderCtx){.folder_out = folder});
    CLI_TEST_ASSERT_CONTAINS("/temp", folder);
    TEST_ASSERT_TRUE(platform_folder_is(folder));
    TEST_ASSERT_TRUE(booted_seconds() > 1000000000ULL);
    command_line_logon_by_name(&(CapacityLogonCtx){.capacity_bytes = sizeof(logon), .logon = logon});
    TEST_ASSERT_TRUE(CLI_UNITY_LENGTH(logon) < sizeof(logon));
    // an event that a program inherits is for Windows alone
    TEST_ASSERT_EQUAL_UINT64(0ULL, event_inheritable());
    TEST_ASSERT_EQUAL_INT(0, platform_event_set(&(EventCtx){.event = 1ULL}));
    platform_event_close(&(EventCtx){.event = 1ULL});
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_MKDIRAT, KERNEL_EPERM, child_without_a_mode));
    TEST_ASSERT_EQUAL_INT(0, refused(LINUX_CALL_FCHMODAT, KERNEL_EPERM, child_without_a_mode));
#else
    TEST_IGNORE_MESSAGE("the folder of temporary files on Windows comes from the system");
#endif
}

void setUp(void)
{
    cli_unity_begun();
#if defined(__linux__)
    cli_unity_folder("posix_refusals", s_folder);
    cli_unity_file(s_folder, "one.txt", "text");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "one.txt", .joined = s_path);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "other.txt", .joined = s_other);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set(PROGRAM_SETTING "_HOME", s_folder));
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("TMPDIR", "/tmp"));
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
#endif
}

void tearDown(void)
{
}
