// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_threads.c: the cases of an interface whose system gives no more threads (includes/network/comms/comms.c). A
// child of the suite opens the interface, and the kernel then refuses each new thread
#include "network/comms/comms.h"
#include "network/comms/interface.h"
#include "network/comms/interface_internal.h"
#include "network/comms/interface_serve.h"
#include "program/machine/reach.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"
#if defined(__linux__)
#include "platform/posix/linux/linux_kernel.h"
#include "platform/posix/posix_kernel.h"

// the answer of a child whose kernel takes no refusal for a thread that runs
#define NO_REFUSALS 99

static char s_address[PATH_MAX_LEN];
static char s_line[COMMS_KEY];
static char s_why[ERR_MSG_MAX_LEN];
static char s_frame[IPC_FRAME];
static char s_home[PATH_MAX_LEN];

static VerbaLinea why_begun(void)
{
    return mmgr_line_over(s_why, sizeof(s_why));
}

// 1 where the reason `err_msg` is the message `id`, and no other
static int why_is(VerbaLinea *err_msg, const char *id)
{
    return (mmgr_line_finish(err_msg) != 0ULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = s_why, .other = command_line_message(id), .cap = sizeof(s_why)});
}

// The type of the next frame that the interface sends to `end`, or 0 where the end broke
static char frame_type(IpcEnd *end)
{
    VerbaLinea err_msg = why_begun();
    unsigned long long size = 0ULL;
    const int read = ipc_frame_read(&(IpcErrMsgEndCtx){
        .end = end, .frame = s_frame, .capacity = sizeof(s_frame), .size_pointer = &size, .err_msg = &err_msg});
    return ((read == IPC_FRAME_READ) && (size != 0ULL)) ? s_frame[0] : '\0';
}

// an end that asks to join by the key of the command line: the type of the answer
static char end_asked(IpcEnd *end)
{
    char hello[COMMS_KEY + 2u];
    VerbaLinea out = mmgr_line_over(hello, sizeof(hello));
    VerbaLinea err_msg = why_begun();
    mmgr_line_ch(&out, IPC_TYPE_JOIN);
    mmgr_line_put(&out, s_line);
    mmgr_line_ch(&out, '\0');
    memor.set(&(MemoriaCfg){.dst = end, .val = 0, .bytes = sizeof(*end)});
    if (!ipc_connect(&(IpcCtx){.address_read = s_address, .end = end, .err_msg = &err_msg}))
    {
        return '\0';
    }
    // an interface with no thread answers before it reads, and this write can then fail
    (void)ipc_frame_write(&(IpcEndCtx){.end = end, .bytes = hello, .size = out.at});
    return frame_type(end);
}

static void end_closed(IpcEnd *end)
{
    ipc_shut(&(IpcCtx){.end = end});
    ipc_close(&(IpcCtx){.end = end});
}

// the interface open, with a key of the command line
static int interface_opened(void)
{
    static const char *const s_command[1] = {"command"};
    static const char *const s_answer[1] = {"answer/*"};
    static char s_window[COMMS_KEY];
    VerbaLinea err_msg = why_begun();
    return ipc_open(&(IpcAddressCfg){.address = s_address, .err_msg = &err_msg}) &&
           EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "window", .listen = s_command, .listens = 1u,
                      .send_grant = s_answer, .send_grants = 1u, .key_out = s_window, .err_msg = &err_msg) &&
           EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line", .listen = s_answer,
                      .listens = 1u, .send_grant = s_command, .send_grants = 1u, .key_out = s_line,
                      .err_msg = &err_msg);
}

// Clients that join from this process, which has no thread for the reader of one. 0 where each of them fails with why.
// The interface itself refuses a client too, where the place of its turn has no thread
static int clients_refused(void)
{
    for (unsigned int turn = 0u; turn < (2u * IPC_JOINED); turn += 1u)
    {
        VerbaLinea err_msg = why_begun();
        const IpcClient *const client =
            ipc_join(&(IpcErrMsgAddressCfg){.address_read = s_address, .key = s_line, .err_msg = &err_msg});
        if ((client != EMBED_NULL) || (err_msg.at == 0ULL))
        {
            return 5;
        }
        platform_paused(5ULL);
    }
    return 0;
}

// Processes that join once the system gives no thread. 0, or the number of the step that is wrong
static int child_with_no_more_threads(void)
{
    static const char s_listen[] = {IPC_TYPE_LISTEN, 'a', 'n', 's', 'w', 'e', 'r', '/', '1', '\0'};
    static const CliUnityRefusal s_threads = {.call = LINUX_CALL_CLONE, .error = KERNEL_EAGAIN};
    IpcEnd first;
    IpcEnd next;
    if (!interface_opened() || (end_asked(&first) != IPC_TYPE_ANSWER))
    {
        return 1;
    }
    if (!cli_unity_refused_now(&s_threads, 1u))
    {
        return NO_REFUSALS;
    }
    // each process that needs new threads hears why, and the interface goes on to the one after it
    for (unsigned int turn = 0u; turn < 2u; turn += 1u)
    {
        if ((end_asked(&next) != IPC_TYPE_REFUSED) || (s_frame[1] == '\0'))
        {
            return 2;
        }
        end_closed(&next);
    }
    // the process that joined before still gets its answers
    if (!ipc_frame_write(&(IpcEndCtx){.end = &first, .bytes = s_listen, .size = sizeof(s_listen)}) ||
        (frame_type(&first) != IPC_TYPE_ANSWER))
    {
        return 3;
    }
    end_closed(&first);
    // its place has its threads, and a later process gets that place in its turn
    for (unsigned int turn = 0u; turn < (4u * IPC_JOINED); turn += 1u)
    {
        const char answer = end_asked(&next);
        end_closed(&next);
        if (answer == IPC_TYPE_ANSWER)
        {
            return clients_refused();
        }
        platform_paused(5ULL);
    }
    return 4;
}

// A join whose first frame the system refuses. It ends with why, and it waits for no answer
static int child_with_no_writes(void)
{
    static const CliUnityRefusal s_writes = {.call = LINUX_CALL_SENDTO, .error = KERNEL_EPIPE};
    VerbaLinea err_msg = why_begun();
    int absent = 1;
    if (!interface_opened())
    {
        return 1;
    }
    if (!cli_unity_refused_now(&s_writes, 1u))
    {
        return NO_REFUSALS;
    }
    const IpcClient *const client = ipc_join(
        &(IpcErrMsgAddressCfg){.address_read = s_address, .key = s_line, .absent = &absent, .err_msg = &err_msg});
    return ((client == EMBED_NULL) && !absent && why_is(&err_msg, "interface.interface-s-end-closed")) ? 0 : 2;
}

// the bytes of the secret of one command, and of the secret of one key
#define COMMAND_SECRET 8u
#define KEY_SECRET 32u

// A window asked, and an interface opened, where the system gives no random bytes. Each fails with why. The kernel
// refuses the reads of those two sizes alone, and the file of the window still reads
static int child_with_no_secrets(void)
{
    static const CliUnityRefusal s_secrets[2] = {
        {.call = LINUX_CALL_READ, .error = KERNEL_EIO, .argument = 3u, .value = COMMAND_SECRET},
        {.call = LINUX_CALL_READ, .error = KERNEL_EIO, .argument = 3u, .value = KEY_SECRET}};
    static ReachAnswer s_answer;
    VerbaLinea err_msg = why_begun();
    if (!interface_opened() ||
        !reach_store_in(&(ReachCfg){
            .home = s_home, .process = 1u, .root = s_home, .address = s_address, .key = s_line, .err_msg = &err_msg}))
    {
        return 1;
    }
    if (!cli_unity_refused_now(s_secrets, 2u))
    {
        return NO_REFUSALS;
    }
    err_msg = why_begun();
    if ((reach_request_in(&(ReachMenuCfg){.home = s_home,
                                          .root = s_home,
                                          .menu = "",
                                          .command = "step",
                                          .answer = &s_answer,
                                          .err_msg = &err_msg}) != 0) ||
        !why_is(&err_msg, "comms.system-did-not-give"))
    {
        return 2;
    }
    err_msg = why_begun();
    return (!reach_open(&(ReachCfg){.root = s_home, .err_msg = &err_msg}) &&
            why_is(&err_msg, "comms.system-did-not-give"))
               ? 0
               : 3;
}

// `run` in a child: each step of it is right
static void child_right(int (*run)(void))
{
    const int answer = cli_unity_refused(EMBED_NULL, 0u, run);
    if (answer == NO_REFUSALS)
    {
        TEST_IGNORE_MESSAGE("the kernel takes no refusal for a thread that runs");
    }
    TEST_ASSERT_EQUAL_INT(0, answer);
}
#endif

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_process_that_joins_with_no_thread_left_is_refused_and_the_next_one_is_heard(void)
{
#if defined(__linux__)
    child_right(child_with_no_more_threads);
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_join_whose_first_frame_does_not_go_ends_with_why(void)
{
#if defined(__linux__)
    child_right(child_with_no_writes);
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}

void test_a_window_asked_or_opened_with_no_random_bytes_says_why(void)
{
#if defined(__linux__)
    cli_unity_folder("comms_threads", s_home);
    child_right(child_with_no_secrets);
#else
    TEST_IGNORE_MESSAGE("the kernel of Linux alone takes a list of calls to refuse");
#endif
}
