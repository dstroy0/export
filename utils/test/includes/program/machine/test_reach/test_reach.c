// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_reach.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/program/machine/reach.c
//
// A command line finds the window on its tree, and the window answers. The first command line that finds the interface
// of a window closed takes away the file of that window. On POSIX, only its owner can read the stored file
#include "base/callback_cfg/callback_cfg.h"
#include "base/job_ring/job_ring.h"
#include "base/job_ring/job_workers.h"
#include "network/comms/comms.h"
#include "network/comms/interface.h"
#include "network/comms/interface_internal.h"
#include "program/machine/reach.h"
#include "program/program_names.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"
#endif

#if !defined(_WIN32)
#include "platform/posix/posix_kernel.h"
#endif

static const char *const s_on[1] = {"on"};

static const char *const s_off[1] = {"off"};

static char s_window[COMMS_KEY];

static char s_persistent_key[COMMS_KEY];

static char s_address[PATH_MAX_LEN];

static char s_home[PATH_MAX_LEN];

static char s_tree[PATH_MAX_LEN];

static char s_error[512];

static VerbaLinea s_err_msg;

// the listener of the window that answers, and whether it listens. Each number is a listener, 0 among them
static unsigned int s_listener;
static int s_listens;

static ReachAnswer s_answer;

// the first byte of the answer of the window, and whether the answer has any byte
static char s_mark;
static int s_says_nothing;

// The answer of the window to a command, on `answer/` and the id of the command. Its text is the menu, the command and
// the first word. The bytes of a command are its id, menu, command and words, each with a 0 at its end
static int command_answered(const CommsRecvCfg *args)
{
    const char *const id = args->body;
    const char *const menu = id + CLI_UNITY_LENGTH(id) + 1u;
    const char *const command = menu + CLI_UNITY_LENGTH(menu) + 1u;
    const char *const first = command + CLI_UNITY_LENGTH(command) + 1u;
    char answer_channel[NAME_MAX_LEN];
    VerbaLinea channel_line = {answer_channel, EMBED_SIZEOF(answer_channel), 0ULL};
    mmgr_line_put(&channel_line, "answer/");
    mmgr_line_put(&channel_line, id);
    (void)mmgr_line_finish(&channel_line);
    char reply[512];
    VerbaLinea out = {reply, EMBED_SIZEOF(reply), 0ULL};
    mmgr_line_ch(&out, s_mark);
    mmgr_line_put(&out, menu);
    mmgr_line_ch(&out, ' ');
    mmgr_line_put(&out, command);
    mmgr_line_ch(&out, ' ');
    mmgr_line_put(&out, first);
    unsigned long long delivered = 0ULL;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_window, .channel = answer_channel,
                     .body = reply, .size = s_says_nothing ? 0ULL : out.at, .delivered = &delivered,
                     .err_msg = &err_msg);
    return 1;
}

// a file of the folder counted
static void file_counted(const EachNameIsFolderCfg *args)
{
    unsigned int *const count = args->context;
    *count += args->is_folder ? 0u : 1u;
}

// the windows stored in the home: how many
static unsigned int stored_windows(void)
{
    char windows[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows", .joined = windows);
    unsigned int count = 0u;
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = windows,
                     .each = file_counted, .context_bytess = &count);
    return count;
}

// the interface opened and the window and the command line registered, once for the process
static void ipc_opened(void)
{
    static const char *const s_command[1] = {"command"};
    static const char *const s_answers[1] = {"answer/*"};
    static int s_opened;
    if (!s_opened)
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = s_address, .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "window", .has_process = 0,
                                    .process = 0u, .listen = s_command, .listens = 1u, .send_grant = s_answers,
                                    .send_grants = 1u, .key_out = s_window, .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line",
                                    .listen = s_answers, .listens = 1u, .send_grant = s_command, .send_grants = 1u,
                                    .key_out = s_persistent_key, .err_msg = &s_err_msg));
        s_opened = 1;
    }
}

// a window stored on the tree, which answers commands
static void window_answering(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 1u, .root = s_tree,
                                .address = s_address, .key = s_persistent_key, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = s_window, .channel = "command",
                                .queued = 0, .recv = command_answered, .context = EMBED_NULL, .listener = &s_listener,
                                .err_msg = &s_err_msg));
    s_listens = 1;
}

// a window on the tree stored behind a closed interface
static void window_closed(void)
{
    char closed[PATH_MAX_LEN];
#if defined(_WIN32)
    static const char s_pipe[] = "\\\\.\\pipe\\orior-comms-gone-0";
    memor.cpy(&(MemoriaCfg){.dst = closed, .src = s_pipe, .bytes = EMBED_SIZEOF(s_pipe)});
#else
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "interface", .joined = closed);
#endif
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 2u, .root = s_tree, .address = closed,
                     .key = "00", .err_msg = &s_err_msg);
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    memor.set(&(MemoriaCfg){.dst = &s_answer, .val = 0, .bytes = EMBED_SIZEOF(s_answer)});
    ipc_opened();
    cli_unity_folder("reach", s_home);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "tree", .joined = s_tree);
    s_mark = REACH_DONE;
    s_says_nothing = 0;
}

void tearDown(void)
{
    if (s_listens)
    {
        s_listens = 0;
        EMBED_CALL(comms_listener.unlisten, CommsListenerCfg, .listener_value = s_listener);
    }
}

void test_a_window_on_the_tree_answers(void)
{
    window_answering();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                             .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                             .answer = &s_answer, .err_msg = &s_err_msg),
                                  s_error);
    TEST_ASSERT_TRUE(s_answer.done);
    TEST_ASSERT_EQUAL_STRING("view word-wrap on", s_answer.text);
}

void test_a_command_of_another_program_is_none_of_the_window(void)
{
    window_answering();
    s_mark = REACH_OTHER;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                        .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                        .answer = &s_answer, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(s_answer.other);
    TEST_ASSERT_FALSE(s_answer.done);
    s_mark = REACH_REFUSED;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                        .menu = "view", .command = "word-wrap", .request = s_on, .count = 1u,
                                        .answer = &s_answer, .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(s_answer.other);
}

void test_no_window_answers_on_another_tree(void)
{
    char other[PATH_MAX_LEN];
    window_answering();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "other", .joined = other);
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = other,
                                         .menu = "view", .command = "word-wrap", .request = EMBED_NULL, .count = 0u,
                                         .answer = &s_answer, .err_msg = &s_err_msg));
}

void test_the_only_window_answers_with_no_tree_named(void)
{
    window_answering();
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = EMBED_NULL,
                                             .menu = "view", .command = "word-wrap", .request = s_off, .count = 1u,
                                             .answer = &s_answer, .err_msg = &s_err_msg),
                                  s_error);
}

void test_a_window_is_stored(void)
{
    window_closed();
    TEST_ASSERT_EQUAL_UINT(1u, stored_windows());
}

void test_a_window_whose_ipc_is_closed_does_not_answer(void)
{
    window_closed();
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                         .menu = "file", .command = "save", .request = EMBED_NULL, .count = 0u,
                                         .answer = &s_answer, .err_msg = &s_err_msg));
}

void test_a_window_whose_ipc_is_closed_is_forgotten(void)
{
    window_closed();
    (void)EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree, .menu = "file",
                     .command = "save", .request = EMBED_NULL, .count = 0u, .answer = &s_answer, .err_msg = &s_err_msg);
    TEST_ASSERT_EQUAL_UINT(0u, stored_windows());
}

// the commands that woke the window, those that it ran, and those whose thread has its answer
static embed_atomic_u32 s_woken;
static unsigned int s_ran;
static embed_atomic_u32 s_answered;

static void window_woken(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_woken, 1u);
}

// 1 where the count at `word` gets to `count` within some seconds
static int count_reached(embed_atomic_u32 *word, unsigned int count)
{
    for (unsigned int waits = 0u; waits < 1000u; waits += 1u)
    {
        if (EMBED_CALL(embed_atomic_u32_table.load, EmbedAtomicU32LoadCfg, .word = word) >= count)
        {
            return 1;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 10u);
    }
    return 0;
}

// a command that the command line sends from a thread of its own, which waits for the answer
static void command_sent(void *context)
{
    ReachAnswer *const answer = context;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree, .menu = "", .command = "step",
                     .request = EMBED_NULL, .count = 0u, .answer = answer, .err_msg = &err_msg);
    (void)EMBED_ATOMIC_ADD_32(&s_answered, 1u);
}

static ReachAnswer s_answers_of[2];
static Thread s_senders[2] = {{.run = command_sent, .context = &s_answers_of[0]},
                              {.run = command_sent, .context = &s_answers_of[1]}};

// The first command runs until the second one is in the queue
static int command_run(const char *command, const char *const *words, unsigned int count)
{
    (void)command;
    (void)words;
    (void)count;
    s_ran += 1u;
    if (s_ran == 1u)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_senders[1]));
        TEST_ASSERT_TRUE(count_reached(&s_woken, 2u));
    }
    return 1;
}

// the request that the thread of the command line sends: its menu, its command and its words
static const char *s_sent_menu;
static ReachAnswer s_sent_answer;
static int s_sent_result;

static void request_sent(void *context)
{
    static const char *const s_words[2] = {"one", "two"};
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)context;
    s_sent_result = reach_request(&(ReachMenuCfg){.root = s_tree,
                                                  .menu = s_sent_menu,
                                                  .command = "step",
                                                  .request = s_words,
                                                  .count = 2u,
                                                  .answer = &s_sent_answer,
                                                  .err_msg = &err_msg});
    (void)EMBED_ATOMIC_ADD_32(&s_answered, 1u);
}

static Thread s_sender = {.run = request_sent};
static int s_run_answer;

static int command_answered_with(const char *command, const char *const *words, unsigned int count)
{
    s_ran += 1u;
    return ((count == 2u) && cellul.eq(&(CatenaFinitaCfg){.src = command, .other = "step", .cap = 8u}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = words[1], .other = "two", .cap = 8u}))
               ? s_run_answer
               : 0;
}

// one request of `menu` sent from a thread, and taken by the window, whose run answers `answer`
static void request_taken(const char *menu, int answer)
{
    s_sent_menu = menu;
    s_run_answer = answer;
    memor.set(&(MemoriaCfg){.dst = &s_sent_answer, .val = 0, .bytes = EMBED_SIZEOF(s_sent_answer)});
    EMBED_ATOMIC_STORE(&s_woken, 0u);
    EMBED_ATOMIC_STORE(&s_answered, 0u);
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_sender));
    TEST_ASSERT_TRUE(count_reached(&s_woken, 1u));
    TEST_ASSERT_EQUAL_INT(1, reach_take(&(ReachCfg){.run = command_answered_with}));
}

// the answers of an open window to the one who asked
static void answers_checked(void)
{
    // the command ran
    request_taken("", 1);
    TEST_ASSERT_TRUE(count_reached(&s_answered, 1u));
    TEST_ASSERT_EQUAL_INT(1, s_sent_result);
    TEST_ASSERT_TRUE(s_sent_answer.done);
    // the window refused it, and the answer says why
    request_taken("", 0);
    TEST_ASSERT_TRUE(count_reached(&s_answered, 1u));
    TEST_ASSERT_FALSE(s_sent_answer.done);
    CLI_TEST_ASSERT_CONTAINS("step", s_sent_answer.text);
    // the run does not see a command of a menu that this program does not have
    const unsigned int ran = s_ran;
    request_taken("no-such-menu", 1);
    TEST_ASSERT_TRUE(count_reached(&s_answered, 1u));
    TEST_ASSERT_EQUAL_UINT(ran, s_ran);
    TEST_ASSERT_TRUE(s_sent_answer.other);
    // the window holds the command until a person answers
    request_taken("", REACH_HOLD);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_answered));
    reach_held_answer(&(ReachCfg){.done = 1, .text = "a person said so"});
    TEST_ASSERT_TRUE(count_reached(&s_answered, 1u));
    TEST_ASSERT_TRUE(s_sent_answer.done);
    TEST_ASSERT_EQUAL_STRING("a person said so", s_sent_answer.text);
    // with no command on hold, the answer goes nowhere
    reach_held_answer(&(ReachCfg){.done = 1, .text = "no one asked"});
}

void test_the_request_goes_to_no_window_where_the_home_has_none(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_internal.environment_set, QueryNameCtx,
                                .name = PROGRAM_SHARED_SETTING "_HOME", .value = s_home));
    TEST_ASSERT_EQUAL_INT(
        -1, reach_request(&(ReachMenuCfg){
                .root = s_tree, .menu = "", .command = "step", .answer = &s_answer, .err_msg = &s_err_msg}));
}

// a file of the folder `windows` with each of the `count` bytes at `bytes`
static void bytes_stored(const char *windows, const char *name, const char *bytes, unsigned int count)
{
    char path[PATH_MAX_LEN];
    machine_full(&(JupyterRootCtx){.root = windows, .relative = name, .joined = path});
    TEST_ASSERT_TRUE(platform_file_written(path, bytes, count));
}

void test_files_that_are_no_window_are_passed_over(void)
{
    char windows[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    window_answering();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows", .joined = windows);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = windows, .relative = "5.window", .joined = folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    cli_unity_file(windows, "6.window", "no window");
    cli_unity_file(windows, "7.window", "");
    cli_unity_file(windows, ".8.window", "a write that did not end");
    cli_unity_file(windows, "notes.txt", "no window");
    // a file whose last text has no end, one with bytes after its last text, and windows with no address or no key
    bytes_stored(windows, "9.window", "9\0/t\0a\0k", 9u);
    bytes_stored(windows, "10.window", "10\0/t\0a\0k\0more", 15u);
    bytes_stored(windows, "11.window", "11\0/t\0\0k", 9u);
    bytes_stored(windows, "12.window", "12\0/t\0a\0", 9u);
    bytes_stored(windows, "13.window", "13\0\0a\0k", 8u);
    TEST_ASSERT_TRUE(reach_store_in(
        &(ReachCfg){.home = s_home, .process = 14u, .address = s_address, .key = "k", .err_msg = &s_err_msg}));
    // windows of other trees, more than the first cell of a read holds
    for (unsigned int at = 20u; at < 30u; at += 1u)
    {
        TEST_ASSERT_TRUE(reach_store_in(&(ReachCfg){.home = s_home,
                                                    .process = at,
                                                    .root = "/another/tree",
                                                    .address = s_address,
                                                    .key = s_persistent_key,
                                                    .err_msg = &s_err_msg}));
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(1,
                                  reach_request_in(&(ReachMenuCfg){.home = s_home,
                                                                   .root = s_tree,
                                                                   .menu = "view",
                                                                   .command = "word-wrap",
                                                                   .request = s_on,
                                                                   .count = 1u,
                                                                   .answer = &s_answer,
                                                                   .err_msg = &s_err_msg}),
                                  s_error);
    TEST_ASSERT_TRUE(s_answer.done);
}

void test_a_window_that_cannot_be_stored_says_why(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_home, "file", "text");
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "file", .joined = file);
    TEST_ASSERT_EQUAL_INT(
        0, reach_store_in(&(ReachCfg){
               .home = file, .process = 1u, .root = s_tree, .address = "a", .key = "k", .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    // a folder in the place of the file of the window takes no file
    char taken[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows/9.window/inside",
               .joined = taken);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = taken));
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_EQUAL_INT(
        0, reach_store_in(&(ReachCfg){
               .home = s_home, .process = 9u, .root = s_tree, .address = "a", .key = "k", .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    // a key past the room of the file
    static char s_long[PATH_MAX_LEN * 4u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'k', .bytes = sizeof(s_long) - 1u});
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_EQUAL_INT(
        0, reach_store_in(&(ReachCfg){
               .home = s_home, .process = 8u, .root = s_tree, .address = "a", .key = s_long, .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
}

void test_posix_the_stored_file_is_readable_only_by_its_owner(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("POSIX file modes");
#else
    char path[PATH_MAX_LEN];
    KernelFacts file;
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 3u, .root = EMBED_NULL,
                     .address = "a", .key = "k", .err_msg = &s_err_msg);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows/3.window", .joined = path);
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(path, &file));
    TEST_ASSERT_EQUAL_UINT(0600u, file.st_mode & 0777u);
#endif
}

void test_posix_the_stored_folder_is_readable_only_by_its_owner(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("POSIX file modes");
#else
    char path[PATH_MAX_LEN];
    KernelFacts folder;
    (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 3u, .root = EMBED_NULL,
                     .address = "a", .key = "k", .err_msg = &s_err_msg);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_home, .relative = "windows", .joined = path);
    TEST_ASSERT_EQUAL_INT(0, kernel_stat(path, &folder));
    TEST_ASSERT_EQUAL_UINT(0700u, folder.st_mode & 0777u);
#endif
}

void test_an_answer_of_no_bytes_is_not_done(void)
{
    window_answering();
    s_says_nothing = 1;
    TEST_ASSERT_EQUAL_INT(1, reach_request_in(&(ReachMenuCfg){.home = s_home,
                                                              .root = s_tree,
                                                              .menu = "view",
                                                              .command = "word-wrap",
                                                              .request = s_on,
                                                              .count = 1u,
                                                              .answer = &s_answer,
                                                              .err_msg = &s_err_msg}));
    TEST_ASSERT_FALSE(s_answer.done);
    TEST_ASSERT_FALSE(s_answer.other);
    TEST_ASSERT_EQUAL_STRING("", s_answer.text);
}

void test_a_request_for_the_others_passes_the_window_of_this_process(void)
{
    TEST_ASSERT_TRUE(reach_store_in(&(ReachCfg){.home = s_home,
                                                .process = process_own(),
                                                .root = s_tree,
                                                .address = s_address,
                                                .key = s_persistent_key,
                                                .err_msg = &s_err_msg}));
    TEST_ASSERT_EQUAL_INT(-1, reach_request_in(&(ReachMenuCfg){.home = s_home,
                                                               .root = s_tree,
                                                               .menu = "view",
                                                               .command = "word-wrap",
                                                               .answer = &s_answer,
                                                               .err_msg = &s_err_msg,
                                                               .others = 1}));
}

// a message on the channel of the commands that is no command, which the interface lets go at once
static void no_command_sent(const char *body, unsigned long long size)
{
    unsigned long long delivered = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(comms_send(&(CommsChannelErrMsgCfg){.key = s_persistent_key,
                                                                 .channel = "command",
                                                                 .body = body,
                                                                 .size = size,
                                                                 .delivered = &delivered,
                                                                 .err_msg = &s_err_msg}),
                             s_error);
    TEST_ASSERT_EQUAL_UINT64(1ULL, delivered);
}

// more commands than the ring of the window has places for
#define CROWD (REACH_RING_SLOTS + 4u)

static embed_atomic_u32 s_crowd_ended;

// one command of the crowd, whose thread waits until the window lets the command go
static void crowd_sent(void *context)
{
    unsigned long long delivered = 0ULL;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)context;
    (void)comms_send(&(CommsChannelErrMsgCfg){.key = s_persistent_key,
                                              .channel = "command",
                                              .body = "id\0\0step",
                                              .size = 9ULL,
                                              .delivered = &delivered,
                                              .err_msg = &err_msg});
    (void)EMBED_ATOMIC_ADD_32(&s_crowd_ended, 1u);
}

// A window that closes with its ring full of commands, and with more that wait for a place. Each thread comes back
static void crowd_let_go(void)
{
    static Thread s_crowd[CROWD];
    memor.set(&(MemoriaCfg){.dst = s_crowd, .val = 0, .bytes = sizeof(s_crowd)});
    EMBED_ATOMIC_STORE(&s_woken, 0u);
    EMBED_ATOMIC_STORE(&s_crowd_ended, 0u);
    const unsigned int ran = s_ran;
    for (unsigned int at = 0u; at < CROWD; at += 1u)
    {
        s_crowd[at] = (Thread){.run = crowd_sent};
        TEST_ASSERT_TRUE(system_calls_thread_start(&(ThreadCtx){.thread = &s_crowd[at]}));
    }
    TEST_ASSERT_TRUE(count_reached(&s_woken, REACH_RING_SLOTS));
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_crowd_ended));
    reach_close();
    TEST_ASSERT_TRUE(count_reached(&s_crowd_ended, CROWD));
    TEST_ASSERT_EQUAL_UINT(ran, s_ran);
}

// The last case, as an interface that closed does not open again in one process
void test_a_command_that_comes_during_a_take_waits_for_the_next(void)
{
    (void)EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = PROGRAM_SHARED_SETTING "_HOME",
                     .value = s_home);
    TEST_ASSERT_TRUE_MESSAGE(reach_open(&(ReachCfg){.root = s_tree, .woken = window_woken, .err_msg = &s_err_msg}),
                             s_error);
    static const char s_words[300] = "id\0\0step";
    no_command_sent("", 0ULL);
    no_command_sent("id\0menu", 8ULL);
    no_command_sent("id\0menu\0step", 12ULL);
    no_command_sent(s_words, sizeof(s_words));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_ATOMIC_LOAD(&s_woken));
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_senders[0]));
    TEST_ASSERT_TRUE(count_reached(&s_woken, 1u));
    TEST_ASSERT_EQUAL_INT(1, reach_take(&(ReachCfg){.run = command_run}));
    TEST_ASSERT_EQUAL_UINT(1u, s_ran);
    TEST_ASSERT_EQUAL_INT(1, reach_take(&(ReachCfg){.run = command_run}));
    TEST_ASSERT_EQUAL_UINT(2u, s_ran);
    TEST_ASSERT_EQUAL_INT(0, reach_take(&(ReachCfg){.run = command_run}));
    TEST_ASSERT_TRUE(count_reached(&s_answered, 2u));
    TEST_ASSERT_TRUE(s_answers_of[0].done && s_answers_of[1].done);
    answers_checked();
    reach_forget();
    TEST_ASSERT_EQUAL_UINT(0u, stored_windows());
    crowd_let_go();
    // The order of the threads is another one each time. The ring begins anew for each turn, as no thread is in it
    for (unsigned int turn = 0u; turn < 20u; turn += 1u)
    {
        s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
        TEST_ASSERT_TRUE_MESSAGE(reach_open(&(ReachCfg){.root = s_tree, .woken = window_woken, .err_msg = &s_err_msg}),
                                 s_error);
        crowd_let_go();
    }
    // a closed interface listens no more, and a command that comes then keeps no thread
    const unsigned int ended = EMBED_ATOMIC_LOAD(&s_crowd_ended);
    crowd_sent(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT32(ended + 1u, EMBED_ATOMIC_LOAD(&s_crowd_ended));
}

#if defined(__linux__)
// a command for the tree: the answer, with its reason in s_err_msg
static int command_asked(void)
{
    s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree, .menu = "file",
                      .command = "save", .request = EMBED_NULL, .count = 0u, .answer = &s_answer,
                      .err_msg = &s_err_msg);
}

// A child that cannot make a socket, where a window is open. The command does not go, and the answer says why. It does
// not say that no window is there
static int child_without_sockets(void)
{
    return ((command_asked() == 0) && (s_err_msg.at != 0ULL)) ? 0 : 1;
}
#endif

void test_a_window_that_this_process_cannot_join_keeps_its_file(void)
{
#if defined(__linux__)
    const CliUnityRefusal refused = {.call = LINUX_CALL_SOCKET, .error = KERNEL_EMFILE};
    window_answering();
    TEST_ASSERT_EQUAL_UINT(1u, stored_windows());
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(&refused, 1u, child_without_sockets));
    TEST_ASSERT_EQUAL_UINT(1u, stored_windows());
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

#if defined(__linux__)
static int child_without_a_home(void)
{
    (void)platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", "");
    (void)platform_environment_set(PROGRAM_SETTING "_HOME", "");
    (void)platform_environment_set("XDG_CONFIG_HOME", "");
    (void)platform_environment_set("HOME", "");
    reach_forget();
    return (!reach_store(&(ReachCfg){.root = s_tree, .address = "a", .key = "k", .err_msg = &s_err_msg}) &&
            (s_err_msg.at != 0ULL) &&
            (reach_request(&(ReachMenuCfg){
                 .root = s_tree, .menu = "file", .command = "save", .answer = &s_answer, .err_msg = &s_err_msg}) < 0))
               ? 0
               : 1;
}

// The windows of a home read, with none that answers. No window is there to join, and each file of one goes. A read
// that the system or the pool refuses can say why in place of that
static int swept_run(void)
{
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        (void)EMBED_CALL(machine_reach.store_in, ReachCfg, .home = s_home, .process = 2000000u + at, .root = s_tree,
                         .address = "gone", .key = "00", .err_msg = &s_err_msg);
    }
    const int answered = command_asked();
    return ((answered < 0) || ((answered == 0) && (s_err_msg.at != 0ULL))) ? 0 : 1;
}
#endif

void test_a_program_with_no_folder_stores_no_window(void)
{
#if defined(__linux__)
    TEST_ASSERT_EQUAL_INT(0, cli_unity_refused(EMBED_NULL, 0u, child_without_a_home));
#else
    TEST_IGNORE_MESSAGE("the suites start a child on Linux alone");
#endif
}

void test_each_refusal_of_a_read_of_the_windows(void)
{
#if defined(__linux__)
    cli_unity_takes_swept(g_machine_owner, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one take on Linux alone");
#endif
}

void test_each_call_of_a_read_of_the_windows_that_the_kernel_refuses(void)
{
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, swept_run);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}

void test_a_command_past_its_room_is_refused(void)
{
    static char s_word[40000];
    static const char *s_words[2] = {s_word, s_word};
    memor.set(&(MemoriaCfg){.dst = s_word, .val = 'w', .bytes = sizeof(s_word) - 1u});
    window_answering();
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(reach_menu.request_in, ReachMenuCfg, .home = s_home, .root = s_tree,
                                        .menu = "file", .command = "save", .request = s_words, .count = 2u,
                                        .answer = &s_answer, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0ULL);
}

// The frames that a window writes, one for each frame that comes: the join, the listen and the command. `held` is 1
// where a message after them says that the window keeps the command. The end of the window then closes
typedef struct
{
    const char *answer[3];
    int held;
} WindowFrames;

static IpcListener s_frames_listener;

static int frames_written(void *job)
{
    static char s_frame[IPC_FRAME];
    // the channel, its sender, and the body with the byte of its place before it
    static const char s_kept[] = {IPC_TYPE_MESSAGE, 'a', '\0', 'w', '\0', IPC_BODY_INLINE, REACH_HELD};
    const WindowFrames *const frames = job;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    IpcEnd end;
    int has_peer = 0;
    unsigned int peer = 0u;
    int whole = ipc_accept(&(IpcListenerCtx){
        .listener = &s_frames_listener, .end = &end, .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg});
    if (!whole)
    {
        return 1;
    }
    for (unsigned int at = 0u; whole && (at < 3u) && (frames->answer[at] != EMBED_NULL); at += 1u)
    {
        unsigned long long size = 0ULL;
        whole = (ipc_frame_read(&(IpcErrMsgEndCtx){.end = &end,
                                                   .frame = s_frame,
                                                   .capacity = EMBED_SIZEOF(s_frame),
                                                   .size_pointer = &size,
                                                   .err_msg = &err_msg}) == IPC_FRAME_READ) &&
                ipc_frame_write(&(IpcEndCtx){
                    .end = &end, .bytes = frames->answer[at], .size = CLI_UNITY_LENGTH(frames->answer[at])});
    }
    if (whole && frames->held)
    {
        (void)ipc_frame_write(&(IpcEndCtx){.end = &end, .bytes = s_kept, .size = EMBED_SIZEOF(s_kept)});
    }
    ipc_shut(&(IpcCtx){.end = &end});
    ipc_close(&(IpcCtx){.end = &end});
    return 1;
}

static EmbedTicketRingSlot s_frames_slots[2];
static JobWorkers s_frames_workers = JOB_WORKERS_INIT(frames_written, s_frames_slots, 1u);

void test_a_window_that_refuses_or_ends_before_its_answer_says_which(void)
{
    static char s_frames_address[PATH_MAX_LEN];
    TEST_ASSERT_TRUE_MESSAGE(ipc_listening(&(IpcListenerAddressCtx){
                                 .listener = &s_frames_listener, .address = s_frames_address, .err_msg = &s_err_msg}),
                             s_error);
    TEST_ASSERT_TRUE(job_workers_started(&s_frames_workers, 1u) != 0u);
    TEST_ASSERT_TRUE(reach_store_in(&(ReachCfg){.home = s_home,
                                                .process = 3u,
                                                .root = s_tree,
                                                .address = s_frames_address,
                                                .key = "a key",
                                                .err_msg = &s_err_msg}));
    char silent[256];
    VerbaLinea silent_line = {silent, EMBED_SIZEOF(silent), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "reach.window-did-not-answer",
                                           .out = &silent_line,
                                           .number_names = (const char *const[]){"delivered"},
                                           .numbers = (const unsigned long long[]){1ULL},
                                           .number_count = 1u});
    TEST_ASSERT_NOT_EQUAL(0, mmgr_line_finish(&silent_line));
    // the listen refused, the command refused, the command taken with no answer, and the command kept with none
    static const WindowFrames s_frames[4] = {{{"Awindow", "Rno listen", EMBED_NULL}, 0},
                                             {{"Awindow", "A", "Rno command"}, 0},
                                             {{"Awindow", "A", "A1"}, 0},
                                             {{"Awindow", "A", "A1"}, 1}};
    const char *const wanted[4] = {"no listen", "no command", silent,
                                   command_line_message("reach.window-accepted-command-did")};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
        WindowFrames frames = s_frames[at];
        const embed_u32 written = job_workers_push(&s_frames_workers, &frames);
        const int answered = reach_request_in(&(ReachMenuCfg){.home = s_home,
                                                              .root = s_tree,
                                                              .menu = "view",
                                                              .command = "word-wrap",
                                                              .request = s_on,
                                                              .count = 1u,
                                                              .answer = &s_answer,
                                                              .err_msg = &s_err_msg});
        job_workers_waited(&s_frames_workers, written);
        (void)mmgr_line_finish(&s_err_msg);
        TEST_ASSERT_EQUAL_INT(0, answered);
        TEST_ASSERT_EQUAL_STRING(wanted[at], s_error);
        TEST_ASSERT_FALSE(s_answer.done);
        // the window lives, and its file stays
        TEST_ASSERT_EQUAL_UINT(1u, stored_windows());
    }
}

void test_a_command_that_no_window_of_the_tree_has_is_other(void)
{
    window_answering();
    TEST_ASSERT_TRUE(reach_store_in(&(ReachCfg){.home = s_home,
                                                .process = 2u,
                                                .root = s_tree,
                                                .address = s_address,
                                                .key = s_persistent_key,
                                                .err_msg = &s_err_msg}));
    s_mark = REACH_OTHER;
    TEST_ASSERT_EQUAL_INT(1, reach_request_in(&(ReachMenuCfg){.home = s_home,
                                                              .root = s_tree,
                                                              .menu = "view",
                                                              .command = "word-wrap",
                                                              .request = s_on,
                                                              .count = 1u,
                                                              .answer = &s_answer,
                                                              .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(s_answer.other);
    TEST_ASSERT_FALSE(s_answer.done);
}

// more opens than the comms have places for parts
#define OPENS 300u

void test_a_window_that_closes_or_does_not_open_gives_its_parts_back(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_home, "file", "text");
    machine_full(&(JupyterRootCtx){.root = s_home, .relative = "file", .joined = file});
    TEST_ASSERT_TRUE(platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", file));
    for (unsigned int at = 0u; at < OPENS; at += 1u)
    {
        s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
        TEST_ASSERT_FALSE(reach_open(&(ReachCfg){.root = s_tree, .woken = window_woken, .err_msg = &s_err_msg}));
        TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) != 0u);
    }
    TEST_ASSERT_TRUE(platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", s_home));
    for (unsigned int at = 0u; at < OPENS; at += 1u)
    {
        s_err_msg = (VerbaLinea){s_error, EMBED_SIZEOF(s_error), 0ULL};
        TEST_ASSERT_TRUE_MESSAGE(reach_open(&(ReachCfg){.root = s_tree, .woken = window_woken, .err_msg = &s_err_msg}),
                                 s_error);
        reach_close();
    }
    reach_forget();
}

void test_a_command_that_waits_as_the_window_closes_hears_so(void)
{
    TEST_ASSERT_TRUE(platform_environment_set(PROGRAM_SHARED_SETTING "_HOME", s_home));
    TEST_ASSERT_TRUE_MESSAGE(reach_open(&(ReachCfg){.root = s_tree, .woken = window_woken, .err_msg = &s_err_msg}),
                             s_error);
    s_sent_menu = "";
    memor.set(&(MemoriaCfg){.dst = &s_sent_answer, .val = 0, .bytes = EMBED_SIZEOF(s_sent_answer)});
    EMBED_ATOMIC_STORE(&s_woken, 0u);
    EMBED_ATOMIC_STORE(&s_answered, 0u);
    TEST_ASSERT_TRUE(system_calls_thread_start(&(ThreadCtx){.thread = &s_sender}));
    TEST_ASSERT_TRUE(count_reached(&s_woken, 1u));
    reach_close();
    TEST_ASSERT_TRUE(count_reached(&s_answered, 1u));
    TEST_ASSERT_EQUAL_INT(1, s_sent_result);
    TEST_ASSERT_FALSE(s_sent_answer.done);
    TEST_ASSERT_EQUAL_STRING(command_line_message("reach.window-closed-before-answer"), s_sent_answer.text);
    reach_forget();
}
