// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_serve.c: the cases of the container's side of the interface (includes/network/comms/comms_serve.c). Each
// case joins as a process that writes its own frames, right and wrong. Thus the cases see what the interface does with
// a frame that no client of ours sends, and with a process that stops its reads
#include "base/job_ring/job_workers.h"
#include "network/comms/comms.h"
#include "network/comms/comms_serve.h"
#include "network/comms/interface.h"
#include "network/comms/interface_internal.h"
#include "network/comms/interface_serve.h"
#include "platform/posix/posix_kernel.h"
#include "utils/test/support/suite.h"

#define LONG_BODY (100u << 10u)
#define REGION_BODY 5000u
#define REQUESTS 2000u
#define WAIT_MS 5000ULL

static char s_address[PATH_MAX_LEN];
static char s_window[COMMS_KEY];
static char s_line[COMMS_KEY];
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err_msg;
static char s_frame[IPC_FRAME];
static char s_body[LONG_BODY];

// what the window received: how many messages, and the size and the sum of the last one
static embed_atomic_u32 s_received;
static unsigned long long s_received_size;
static unsigned int s_received_sum;

static unsigned int body_sum(const char *body, unsigned long long size)
{
    unsigned int sum = 0u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        // Explicit cast reads the byte without its sign
        sum = (sum * 31u) + (unsigned char)body[at];
    }
    return sum;
}

static int window_received(const CommsRecvCfg *args)
{
    s_received_size = args->size;
    s_received_sum = body_sum(args->body, args->size);
    (void)EMBED_ATOMIC_ADD_32(&s_received, 1u);
    return 1;
}

void setUp(void)
{
    static const char *const s_command[1] = {"command"};
    static const char *const s_answer[1] = {"answer/*"};
    static int s_open;
    cli_unity_begun();
    s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
    if (!s_open)
    {
        unsigned int listener = 0u;
        s_open = 1;
        for (unsigned int at = 0u; at < LONG_BODY; at += 1u)
        {
            // Explicit cast keeps the low seven bits as a character
            s_body[at] = (char)((at * 7u) & 127u);
        }
        TEST_ASSERT_TRUE(ipc_open(&(IpcAddressCfg){.address = s_address, .err_msg = &s_err_msg}));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "window", .listen = s_command,
                                    .listens = 1u, .send_grant = s_answer, .send_grants = 1u, .key_out = s_window,
                                    .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = s_window, .channel = "command",
                                    .recv = window_received, .listener = &listener, .err_msg = &s_err_msg));
        TEST_ASSERT_TRUE(EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line",
                                    .listen = s_answer, .listens = 1u, .send_grant = s_command, .send_grants = 1u,
                                    .key_out = s_line, .err_msg = &s_err_msg));
    }
}

void tearDown(void)
{
}

static void end_opened(IpcEnd *end)
{
    memor.set(&(MemoriaCfg){.dst = end, .val = 0, .bytes = sizeof(*end)});
    TEST_ASSERT_TRUE_MESSAGE(ipc_connect(&(IpcCtx){.address_read = s_address, .end = end, .err_msg = &s_err_msg}),
                             s_why);
}

static void end_closed(IpcEnd *end)
{
    ipc_shut(&(IpcCtx){.end = end});
    ipc_close(&(IpcCtx){.end = end});
}

static void frame_sent(IpcEnd *end, const char *bytes, unsigned long long size)
{
    TEST_ASSERT_TRUE(ipc_frame_write(&(IpcEndCtx){.end = end, .bytes = bytes, .size = size}));
}

// the next frame of `end` read into s_frame: what the read came to, and the size into `size`
static int frame_came(IpcEnd *end, unsigned long long *size)
{
    return ipc_frame_read(&(IpcErrMsgEndCtx){
        .end = end, .frame = s_frame, .capacity = sizeof(s_frame), .size_pointer = size, .err_msg = &s_err_msg});
}

// the next frame is a refusal with a reason
static void refusal_came(IpcEnd *end, const char *what)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT_MESSAGE(IPC_FRAME_READ, frame_came(end, &size), what);
    TEST_ASSERT_EQUAL_CHAR_MESSAGE(IPC_TYPE_REFUSED, s_frame[0], what);
    TEST_ASSERT_TRUE_MESSAGE(size > 1ULL, what);
}

// the next frame is the answer `text`
static void answer_came(IpcEnd *end, const char *text)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(end, &size));
    CLI_TEST_ASSERT_TEXT(text, s_frame, size);
}

// An end that joined by the key of the command line: 1, or 0 where the interface refused it. Each place takes a moment
// to come free
static int end_joined(IpcEnd *end)
{
    char hello[COMMS_KEY + 2u];
    VerbaLinea out = mmgr_line_over(hello, sizeof(hello));
    mmgr_line_ch(&out, IPC_TYPE_JOIN);
    mmgr_line_put(&out, s_line);
    mmgr_line_ch(&out, '\0');
    const unsigned long long until = clock_milliseconds() + WAIT_MS;
    do
    {
        unsigned long long size = 0ULL;
        end_opened(end);
        // an interface with no place answers before it reads, and this write can then fail
        (void)ipc_frame_write(&(IpcEndCtx){.end = end, .bytes = hello, .size = out.at});
        if ((frame_came(end, &size) == IPC_FRAME_READ) && (s_frame[0] == IPC_TYPE_ANSWER))
        {
            return 1;
        }
        end_closed(end);
        s_err_msg = mmgr_line_over(s_why, sizeof(s_why));
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    } while (clock_milliseconds() < until);
    return 0;
}

// the window sends `size` bytes of the body on answer/1, and the call gives how many took it
static unsigned long long window_sent(unsigned long long size)
{
    unsigned long long delivered = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = s_window,
                                        .channel = "answer/1", .body = s_body, .size = size, .delivered = &delivered,
                                        .err_msg = &s_err_msg),
                             s_why);
    return delivered;
}

#define FRAME(text_) {(text_), sizeof(text_) - 1u}
typedef struct
{
    const char *bytes;
    unsigned int size;
} WrongFrame;

void test_the_interface_opens_once(void)
{
    char again[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(ipc_open(&(IpcAddressCfg){.address = again, .err_msg = &s_err_msg}));
    TEST_ASSERT_EQUAL_STRING(s_address, again);
}

void test_a_first_frame_with_no_key_is_refused(void)
{
    static const WrongFrame s_wrong[] = {FRAME(""), FRAME("L\0"), FRAME("Jno end"), FRAME("J\0"), FRAME("J")};
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        IpcEnd end;
        unsigned long long size = 0ULL;
        end_opened(&end);
        frame_sent(&end, s_wrong[at].bytes, s_wrong[at].size);
        refusal_came(&end, s_wrong[at].bytes);
        // the interface lets the process go after the refusal
        TEST_ASSERT_EQUAL_INT(IPC_FRAME_BROKEN, frame_came(&end, &size));
        end_closed(&end);
    }
}

void test_a_request_of_a_wrong_form_is_refused_and_the_next_one_goes_on(void)
{
    static const WrongFrame s_wrong[] = {
        FRAME(""),
        FRAME("X\0"),
        FRAME("Lanswer/1"),
        FRAME("Scommand"),
        FRAME("Scommand\0"),
        FRAME("Scommand\0Tabc"),
        FRAME("Scommand\0T\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"),
        FRAME("Sruns/1\0B{}"),
        FRAME("Lruns/1\0"),
    };
    IpcEnd end;
    TEST_ASSERT_TRUE(end_joined(&end));
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        frame_sent(&end, s_wrong[at].bytes, s_wrong[at].size);
        refusal_came(&end, s_wrong[at].bytes);
    }
    const unsigned int before = EMBED_ATOMIC_LOAD(&s_received);
    frame_sent(&end, "Scommand\0Bhello", 15u);
    answer_came(&end, "A1");
    TEST_ASSERT_EQUAL_UINT(before + 1u, EMBED_ATOMIC_LOAD(&s_received));
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_received_size);
    end_closed(&end);
}

void test_a_frame_past_the_room_is_read_past(void)
{
    static char s_large[IPC_FRAME + 10u];
    IpcEnd end;
    TEST_ASSERT_TRUE(end_joined(&end));
    frame_sent(&end, s_large, sizeof(s_large));
    refusal_came(&end, "past the room");
    frame_sent(&end, "Lanswer/1\0", 10u);
    answer_came(&end, "A");
    // an end that closes inside such a frame ends the join
    static const unsigned char s_head[4] = {0u, 0u, 8u, 0u};
    TEST_ASSERT_TRUE(ipc_write(&(IpcEndSizeCtx){.end = &end, .bytes_read = s_head, .size = sizeof(s_head)}));
    TEST_ASSERT_TRUE(ipc_write(&(IpcEndSizeCtx){.end = &end, .bytes_read = s_large, .size = 100ULL}));
    end_closed(&end);
    TEST_ASSERT_TRUE(end_joined(&end));
    end_closed(&end);
}

void test_a_process_listens_on_no_more_than_the_limit(void)
{
    IpcEnd end;
    TEST_ASSERT_TRUE(end_joined(&end));
    for (unsigned int at = 0u; at <= IPC_LISTENS; at += 1u)
    {
        char request[64];
        VerbaLinea out = mmgr_line_over(request, sizeof(request));
        mmgr_line_put(&out, "Lanswer/");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_ch(&out, '\0');
        frame_sent(&end, request, out.at);
        if (at < IPC_LISTENS)
        {
            answer_came(&end, "A");
        }
        else
        {
            refusal_came(&end, "past the limit");
        }
    }
    end_closed(&end);
}

// a frame sent with the body of LONG_BODY bytes in a region, on the channel of `head`
static void region_sent(IpcEnd *end, const char *head, unsigned int head_size)
{
    char request[128];
    Region region;
    VerbaLinea out = mmgr_line_over(request, sizeof(request));
    mmgr_line_put_n(&out, head, head_size);
    TEST_ASSERT_TRUE(platform_region_with(
        &(TransferRegionBytesCfg){.region = &region, .bytes = s_body, .size = LONG_BODY, .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(ipc_dispatch(&(IpcErrMsgRegionCtx){.region = &region, .out = &out, .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(
        ipc_frame_write(&(IpcEndCtx){.end = end, .bytes = request, .size = out.at, .region = &region}));
    // the interface answers once it has the region, and the region of the sender stays until then
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(end, &size));
    platform_region_close(&(TransferRegionBytesCfg){.region = &region});
}

void test_a_long_body_goes_over_as_a_region_each_way(void)
{
    // no region goes where the system reports no process, as on iOS
    CLI_UNITY_NEEDS_PEERS();
    IpcEnd end;
    TEST_ASSERT_TRUE(end_joined(&end));
    region_sent(&end, "Scommand\0T", 10u);
    TEST_ASSERT_EQUAL_MEMORY("A1", s_frame, 2u);
    TEST_ASSERT_EQUAL_UINT64(LONG_BODY, s_received_size);
    TEST_ASSERT_EQUAL_HEX32(body_sum(s_body, LONG_BODY), s_received_sum);
    // the region goes back where the key does not permit the send
    region_sent(&end, "Sruns/1\0T", 9u);
    TEST_ASSERT_EQUAL_CHAR(IPC_TYPE_REFUSED, s_frame[0]);
    frame_sent(&end, "Lanswer/1\0", 10u);
    answer_came(&end, "A");
    // a body past the most that a region has does not go, and the next one does
    TEST_ASSERT_EQUAL_UINT64(0ULL, window_sent(TRANSFER_MAX + 1ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, window_sent(LONG_BODY));
    unsigned long long size = 0ULL;
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(&end, &size));
    static const char s_head[] = "Manswer/1\0window\0T";
    const unsigned long long head = sizeof(s_head) - 1u;
    TEST_ASSERT_EQUAL_UINT64(head + sizeof(IpcTransfer), size);
    TEST_ASSERT_EQUAL_MEMORY(s_head, s_frame, head);
    unsigned long long length = 0ULL;
    unsigned long long handle = 0ULL;
    Region region;
    TEST_ASSERT_TRUE(ipc_transfer(&(IpcErrMsgSizeCtx){.transfer = s_frame + head,
                                                      .size = sizeof(IpcTransfer),
                                                      .length_pointer = &length,
                                                      .handle_pointer = &handle,
                                                      .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(ipc_transferred_over(&(IpcErrMsgCtx){
        .end = &end, .length = length, .handle = handle, .region_out = &region, .err_msg = &s_err_msg}));
    TEST_ASSERT_EQUAL_UINT64(LONG_BODY, region.length);
    TEST_ASSERT_EQUAL_MEMORY(s_body, region.view, LONG_BODY);
    platform_region_close(&(TransferRegionBytesCfg){.region = &region});
    // a body past the room of an entry goes in the frame
    TEST_ASSERT_EQUAL_UINT64(1ULL, window_sent(REGION_BODY));
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(&end, &size));
    TEST_ASSERT_EQUAL_UINT64(head + REGION_BODY, size);
    TEST_ASSERT_EQUAL_CHAR(IPC_BODY_INLINE, s_frame[head - 1u]);
    TEST_ASSERT_EQUAL_MEMORY(s_body, s_frame + head, REGION_BODY);
    end_closed(&end);
}

void test_a_process_that_does_not_read_stops_no_other_one(void)
{
    IpcEnd idle;
    IpcEnd other;
    TEST_ASSERT_TRUE(end_joined(&idle));
    frame_sent(&idle, "Lanswer/1\0", 10u);
    answer_came(&idle, "A");
    // the end and then the queue fill, and a send then counts no process
    unsigned int sent = 0u;
    while ((sent < 5000u) && (window_sent((sent & 1u) ? REGION_BODY : 100ULL) == 1ULL))
    {
        sent += 1u;
    }
    TEST_ASSERT_TRUE(sent >= IPC_ENTRIES);
    TEST_ASSERT_TRUE(sent < 5000u);
    TEST_ASSERT_TRUE(end_joined(&other));
    frame_sent(&other, "Scommand\0Bhello", 15u);
    answer_came(&other, "A1");
    // the messages that wait go as the process does, and its channel goes with it
    end_closed(&idle);
    frame_sent(&other, "Lanswer/1\0", 10u);
    answer_came(&other, "A");
    const unsigned long long until = clock_milliseconds() + WAIT_MS;
    unsigned long long size = 0ULL;
    while ((window_sent(100ULL) != 1ULL) && (clock_milliseconds() < until))
    {
        TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(&other, &size));
    }
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_READ, frame_came(&other, &size));
    TEST_ASSERT_EQUAL_UINT64(1ULL, window_sent(100ULL));
    end_closed(&other);
}

// REQUESTS requests that the interface refuses, written to the end `job` until the end takes no more
static int requests_written(void *job)
{
    IpcEnd *const end = job;
    unsigned int at = 0u;
    while ((at < REQUESTS) && ipc_frame_write(&(IpcEndCtx){.end = end, .bytes = "X", .size = 2ULL}))
    {
        at += 1u;
    }
    return 1;
}

static EmbedTicketRingSlot s_writer_slots[2];
static JobWorkers s_writer = JOB_WORKERS_INIT(requests_written, s_writer_slots, 1u);

void test_answers_that_wait_for_their_reader_all_come(void)
{
    IpcEnd end;
    TEST_ASSERT_TRUE(job_workers_started(&s_writer, 1u) != 0u);
    TEST_ASSERT_TRUE(end_joined(&end));
    const embed_u32 written = job_workers_push(&s_writer, &end);
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 200u);
    for (unsigned int at = 0u; at < REQUESTS; at += 1u)
    {
        refusal_came(&end, "an answer");
    }
    job_workers_waited(&s_writer, written);
    end_closed(&end);
}

void test_a_process_that_ends_with_answers_unread_gives_its_place_back(void)
{
    IpcEnd end;
    TEST_ASSERT_TRUE(job_workers_started(&s_writer, 1u) != 0u);
    TEST_ASSERT_TRUE(end_joined(&end));
    const embed_u32 written = job_workers_push(&s_writer, &end);
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 200u);
    ipc_shut(&(IpcCtx){.end = &end});
    job_workers_waited(&s_writer, written);
    ipc_close(&(IpcCtx){.end = &end});
    // more joins than places, one after the other
    for (unsigned int at = 0u; at < (IPC_JOINED * 2u); at += 1u)
    {
        TEST_ASSERT_TRUE(end_joined(&end));
        end_closed(&end);
    }
}

void test_a_process_past_the_last_place_is_refused(void)
{
    static IpcEnd s_ends[IPC_JOINED * 2u];
    for (unsigned int at = 0u; at < (IPC_JOINED * 2u); at += 1u)
    {
        end_opened(&s_ends[at]);
    }
    refusal_came(&s_ends[(IPC_JOINED * 2u) - 1u], "no place");
    for (unsigned int at = 0u; at < (IPC_JOINED * 2u); at += 1u)
    {
        end_closed(&s_ends[at]);
    }
    TEST_ASSERT_TRUE(end_joined(&s_ends[0]));
    end_closed(&s_ends[0]);
}

void test_a_key_of_a_process_needs_the_process_at_the_other_end(void)
{
    static IpcJoined s_joined;
    static char s_answer[IPC_SERVE_ANSWER];
    static const char *const s_runs[1] = {"runs/*"};
    char key[COMMS_KEY];
    s_joined.answer = s_answer;
    s_joined.queue_wake = (Wake)WAKE_INIT;
    EMBED_ATOMIC_STORE(&s_joined.sending, 1u);
    TEST_ASSERT_TRUE(EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = "tool", .has_process = 1,
                                .process = process_own(), .listen = s_runs, .listens = 1u, .key_out = key,
                                .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(comms_serve_may_join(&(InterfaceServeCtx){.joined = &s_joined, .key = key, .name = "tool"}));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_joined.answer_waits));
    TEST_ASSERT_EQUAL_CHAR(IPC_TYPE_REFUSED, s_answer[0]);
    s_joined.has_peer = 1;
    s_joined.peer = process_own();
    TEST_ASSERT_TRUE(comms_serve_may_join(&(InterfaceServeCtx){.joined = &s_joined, .key = key, .name = "tool"}));
    // an end that broke takes no answer and no message, and the comms let its channel go
    VerbaLinea named = mmgr_line_over(s_joined.key, sizeof(s_joined.key));
    mmgr_line_put(&named, s_line);
    TEST_ASSERT_TRUE(mmgr_line_finish(&named) != 0u);
    TEST_ASSERT_TRUE(comms_ipc_listen_request(
        &(IpcServeChannelCfg){.joined = &s_joined, .channel = "answer/1", .err_msg = &s_err_msg}));
    EMBED_ATOMIC_STORE(&s_joined.sending, 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, window_sent(10ULL));
    TEST_ASSERT_FALSE(comms_serve_answer(&(InterfaceServeCtx){.joined = &s_joined, .bytes = "A", .size = 1ULL}));
}

#if CLI_UNITY_CALLS_SWEPT
// One message of each form sent over a pair of ends and read again, where each call of the kernel can fail. A message
// that went whole comes whole
static int messages_exchanged(void)
{
    static IpcJoined s_joined;
    static char s_held[IPC_ENTRY_BODY];
    static const unsigned int s_sizes[3] = {100u, REGION_BODY, LONG_BODY};
    char address[PATH_MAX_LEN];
    IpcListener listener;
    IpcEnd client;
    int result = 0;
    memor.set(&(MemoriaCfg){.dst = &client, .val = 0, .bytes = sizeof(client)});
    memor.set(&(MemoriaCfg){.dst = &s_joined, .val = 0, .bytes = sizeof(s_joined)});
    if (!ipc_listening(&(IpcListenerAddressCtx){.listener = &listener, .address = address, .err_msg = &s_err_msg}))
    {
        return 0;
    }
    const int paired =
        ipc_connect(&(IpcCtx){.address_read = address, .end = &client, .err_msg = &s_err_msg}) &&
        ipc_accept(&(IpcListenerCtx){.listener = &listener,
                                     .end = &s_joined.end,
                                     .has_peer = &s_joined.has_peer,
                                     .peer = &s_joined.peer,
                                     .err_msg = &s_err_msg});
    for (unsigned int at = 0u; paired && (at < 3u); at += 1u)
    {
        IpcEntry entry = {.channel = "answer/1", .from = "window", .size = s_sizes[at], .body = s_held};
        entry.has_region = s_sizes[at] > IPC_ENTRY_BODY;
        memor.cpy(&(MemoriaCfg){.dst = s_held, .src = s_body, .bytes = 100u});
        if (entry.has_region && !platform_region_with(&(TransferRegionBytesCfg){
                                    .region = &entry.region, .bytes = s_body, .size = entry.size, .err_msg = &s_err_msg}))
        {
            continue;
        }
        const int went = comms_serve_send(&(InterfaceServeCtx){.joined = &s_joined, .entry = &entry});
        if (entry.has_region)
        {
            platform_region_close(&(TransferRegionBytesCfg){.region = &entry.region});
        }
        unsigned long long size = 0ULL;
        if (!went || (frame_came(&client, &size) != IPC_FRAME_READ))
        {
            // no frame starts after a part of one
            break;
        }
        const int transferred = (entry.size > TRANSFER_SMALL);
        result = result || (size != (18ULL + (transferred ? sizeof(IpcTransfer) : entry.size)));
        Region region;
        if (transferred && ipc_transferred_over(&(IpcErrMsgCtx){
                               .end = &client, .length = entry.size, .region_out = &region, .err_msg = &s_err_msg}))
        {
            result = result || (body_sum((const char *)region.view, region.length) != body_sum(s_body, LONG_BODY));
            platform_region_close(&(TransferRegionBytesCfg){.region = &region});
        }
    }
    ipc_close(&(IpcCtx){.end = &client});
    ipc_close(&(IpcCtx){.end = &s_joined.end});
    (void)kernel_close((int)listener.waiting);
    return result;
}
#endif

void test_each_call_of_a_message_that_the_kernel_refuses(void)
{
#if CLI_UNITY_CALLS_SWEPT
    cli_unity_calls_swept(KERNEL_EIO, messages_exchanged);
    // a call that a signal stopped goes again
    cli_unity_calls_swept(KERNEL_EINTR, messages_exchanged);
#else
    TEST_IGNORE_MESSAGE("the suites refuse one call on Linux on x86-64 alone");
#endif
}
