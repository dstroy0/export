// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_interface_client.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/export/includes/network/comms/interface_client.c
//
// Its cases come from the first suite test_interface.
//
// test_interface.c: a process joins by its key, and receives and sends on its channels. The interface refuses a key
// of another process, and a key of no part. It takes a persistent key from any process, and that key grants only its
// own channels. It takes the key of a process from every process under it.
//
// A body past the max of a frame goes through the transfer layer each way. The interface does not read a frame past
// the max. When a process ends, the cellblock gets back every place that the process joined
#include "base/callback_cfg/callback_cfg.h"
#include "base/job_ring/job_ring.h"
#include "base/job_ring/job_workers.h"
#include "network/comms/comms.h"
#include "network/comms/interface.h"
#include "network/comms/interface_internal.h"
#include "network/comms/interface_serve.h"
#include "text/messages/messages.h"
#include "utils/test/support/suite.h"

// what a part's listener received: the last channel, speaker and body, and the last body's size
typedef struct
{
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    char body[256];
    unsigned long long size;
    unsigned int count;
} InterfaceReceived;

static char s_address[PATH_MAX_LEN];

static InterfaceReceived s_received = {"", "", "", 0ULL, 0u};

static char s_next[IPC_MAX + (IPC_MAX / 5u) + 16u];

static int s_ipc_open;

static int s_channels_run_result;

static int s_tracker_joined;

static char s_tracker_name[NAME_MAX_LEN];

static int s_tracker_listened;

static unsigned long long s_channel_delivered;

static int s_next_read;

static char s_next_channel[NAME_MAX_LEN];

static char s_next_from[NAME_MAX_LEN];

static char s_next_body[64];

static unsigned long long s_next_size;

static int s_note_sent;

static unsigned long long s_note_delivered;

static char s_note_from[NAME_MAX_LEN];

static int s_note_read;

static char s_note_channel[NAME_MAX_LEN];

static int s_send_refused;

static char s_send_error[256];

static int s_listen_refused;

static char s_listen_error[256];

static int s_refused_run_result;

static int s_elsewhere_joined;

static char s_elsewhere_error[256];

static int s_forged_joined;

static char s_forged_error[256];

static int s_window_joined;

static char s_window_error[256];

static int s_persistent_run_result;

static int s_persistent_created;

static int s_persistent_joined;

static char s_persistent_name[NAME_MAX_LEN];

static int s_persistent_sent;

static unsigned long long s_persistent_delivered;

static char s_persistent_received[256];

static int s_persistent_answered;

static unsigned long long s_persistent_answer_size;

static char s_persistent_answer[64];

static int s_persistent_refused_send;

static int s_other_joined;

// a message a part received recorded
// the ring of the jobs that write the record of the messages received and read its count
static JobRing s_received_jobs = JOB_RING_INIT(s_received_jobs);

// One read of the count of messages received as a job of the ring: the count as the job ends
typedef struct
{
    unsigned int count;
} InterfaceJobCount;

// the job that reads the count of messages received
static void received_count_job(void *context)
{
    // Explicit cast reads the context as the read that the job does
    InterfaceJobCount *const call = (InterfaceJobCount *)context;
    call->count = s_received.count;
}

// the job that records a message received in the record that its context names
static void message_recorded_job(void *context)
{
    // Explicit cast reads the context as the message that the receiver gave
    const CommsRecvCfg *const args = (const CommsRecvCfg *)context;
    unsigned long long size = args->size;
    InterfaceReceived *const received = args->context;
    memor.cpy(
        &(MemoriaCfg){.dst = received->channel, .src = args->channel, .bytes = CLI_UNITY_LENGTH(args->channel) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = received->from, .src = args->from, .bytes = CLI_UNITY_LENGTH(args->from) + 1u});
    const unsigned long long copy_len =
        (size < EMBED_SIZEOF(received->body) - 1u) ? size : EMBED_SIZEOF(received->body) - 1u;
    memor.cpy(&(MemoriaCfg){.dst = received->body, .src = args->body, .bytes = copy_len});
    received->body[copy_len] = '\0';
    received->size = size;
    received->count += 1u;
}

static int message_recorded(const CommsRecvCfg *args)
{
    // Explicit cast passes the message as the job's context, which the job reads and does not change
    job_ring_run(&s_received_jobs, message_recorded_job, (void *)args);
    return 1;
}

// the count of messages received
static unsigned int received_count(void)
{
    InterfaceJobCount call = {0u};
    job_ring_run(&s_received_jobs, received_count_job, &call);
    return call.count;
}

// the count of messages received, waited on up to `wait` milliseconds until it passes `count`
static unsigned int received_end(unsigned int count, unsigned long long wait)
{
    const unsigned long long until = clock_milliseconds() + wait;
    for (;;)
    {
        const unsigned int now = received_count();
        if ((now > count) || (clock_milliseconds() > until))
        {
            return now;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
}

// a part that the call registers, with its key into `key`, which holds COMMS_KEY bytes
static void part_registered(const char *name, int has_process, unsigned int process, const char *const *listen,
                            unsigned int listens, const char *const *send_grant, unsigned int send_grants, char *key)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(comms_name.comms_register, CommsNameCfg, .name = name,
                                        .has_process = has_process, .process = process, .listen = listen,
                                        .listens = listens, .send_grant = send_grant, .send_grants = send_grants,
                                        .key_out = key, .err_msg = &err_msg),
                             name);
}

// the call joins the interface with `key`: the client, or EMBED_NULL with why into `why`, which holds 256 bytes
static IpcClient *ipc_joined(const char *key, char *why)
{
    VerbaLinea err_msg = {why, 256u, 0ULL};
    IpcClient *const client = EMBED_CALL(ipc_err_msg_address.join, IpcErrMsgAddressCfg, .address_read = s_address,
                                         .key = key, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return client;
}

// `text` copied into `out`, which holds `capacity` bytes
static void text_stored(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// A process joins, listens, receives and sends on its channels. The call records each answer, once for the process
static void channels_run_result(void)
{
    static const char *const s_runs[1] = {"runs/*"};
    static const char *const s_notes[1] = {"runs/notes"};
    char here[COMMS_KEY];
    char runner[COMMS_KEY];
    char why[256];
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (s_channels_run_result)
    {
        return;
    }
    s_channels_run_result = 1;
    part_registered("tracker", 1, process_own(), s_runs, 1u, s_notes, 1u, here);
    part_registered("runner", 0, 0u, s_notes, 1u, s_runs, 1u, runner);
    unsigned int listener = 0u;
    (void)EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = runner, .channel = "runs/notes", .queued = 0,
                     .recv = message_recorded, .context = &s_received, .listener = &listener, .err_msg = &err_msg);
    IpcClient *const client = ipc_joined(here, why);
    s_tracker_joined = client != EMBED_NULL;
    if (client == EMBED_NULL)
    {
        return;
    }
    text_stored(s_tracker_name, EMBED_SIZEOF(s_tracker_name),
                EMBED_CALL(ipc_table.name, IpcCfg, .client_read = client));
    s_tracker_listened =
        EMBED_CALL(ipc_err_msg.listen, IpcErrMsgCfg, .client = client, .channel = "runs/*", .err_msg = &err_msg);
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = runner, .channel = "runs/7",
                     .body = "{\"state\":\"live\"}", .size = 16ULL, .delivered = &s_channel_delivered,
                     .err_msg = &err_msg);
    VerbaLinea body = {s_next, EMBED_SIZEOF(s_next), 0ULL};
    s_next_read = EMBED_CALL(ipc_client.next, IpcClientCfg, .client = client, .wait = 5000ULL,
                             .channel_out = s_next_channel, .from = s_next_from, .body_verba_linea_pointer = &body);
    s_next_size = body.at;
    memor.cpy(&(MemoriaCfg){.dst = s_next_body,
                            .src = s_next,
                            .bytes = (body.at < EMBED_SIZEOF(s_next_body)) ? body.at : EMBED_SIZEOF(s_next_body)});
    // the tracker listens on every channel under runs/. Thus it receives its own note beside the note of the runner
    const unsigned int before = received_count();
    s_note_sent = EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .client = client, .channel = "runs/notes",
                             .body = "\"seen\"", .size = 6ULL, .delivered = &s_note_delivered, .err_msg = &err_msg);
    (void)received_end(before, 5000ULL);
    text_stored(s_note_from, EMBED_SIZEOF(s_note_from), s_received.from);
    body.at = 0ULL;
    s_note_read = EMBED_CALL(ipc_client.next, IpcClientCfg, .client = client, .wait = 5000ULL, .channel_out = channel,
                             .from = from, .body_verba_linea_pointer = &body);
    text_stored(s_note_channel, EMBED_SIZEOF(s_note_channel), channel);
    VerbaLinea send_error = {s_send_error, EMBED_SIZEOF(s_send_error), 0ULL};
    s_send_refused = !EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .client = client, .channel = "runs/7", .body = "null",
                                 .size = 4ULL, .delivered = &s_note_delivered, .err_msg = &send_error);
    (void)mmgr_line_finish(&send_error);
    VerbaLinea listen_error = {s_listen_error, EMBED_SIZEOF(s_listen_error), 0ULL};
    s_listen_refused = !EMBED_CALL(ipc_err_msg.listen, IpcErrMsgCfg, .client = client, .channel = "lsp/rust",
                                   .err_msg = &listen_error);
    (void)mmgr_line_finish(&listen_error);
    EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = client);
}

// the call tries the keys that the interface refuses, and records each answer, once for the process
static void refused_run_result(void)
{
    static const char *const s_all[1] = {"*"};
    char elsewhere[COMMS_KEY];
    char window[COMMS_KEY];
    if (s_refused_run_result)
    {
        return;
    }
    s_refused_run_result = 1;
    part_registered("someone else's", 1, process_own() + 1u, s_all, 1u, s_all, 1u, elsewhere);
    s_elsewhere_joined = ipc_joined(elsewhere, s_elsewhere_error) != EMBED_NULL;
    s_forged_joined = ipc_joined("not a key", s_forged_error) != EMBED_NULL;
    part_registered("the window", 0, 0u, s_all, 1u, EMBED_NULL, 0u, window);
    s_window_joined = ipc_joined(window, s_window_error) != EMBED_NULL;
}

// a persistent key joins and sends. The call records each answer, once for the process
static void persistent_run_result(void)
{
    static const char *const s_command[1] = {"command"};
    static const char *const s_answer[1] = {"answer/*"};
    char window[COMMS_KEY];
    char persistent_key[COMMS_KEY];
    char other[COMMS_KEY];
    char why[256];
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (s_persistent_run_result)
    {
        return;
    }
    s_persistent_run_result = 1;
    part_registered("window", 0, 0u, s_command, 1u, s_answer, 1u, window);
    unsigned int listener = 0u;
    (void)EMBED_CALL(comms_channel.listen, CommsChannelCfg, .key = window, .channel = "command", .queued = 0,
                     .recv = message_recorded, .context = &s_received, .listener = &listener, .err_msg = &err_msg);
    s_persistent_created = EMBED_CALL(comms_name.register_persistent, CommsNameCfg, .name = "command line",
                                      .listen = s_answer, .listens = 1u, .send_grant = s_command, .send_grants = 1u,
                                      .key_out = persistent_key, .err_msg = &err_msg);
    IpcClient *const client = ipc_joined(persistent_key, why);
    s_persistent_joined = client != EMBED_NULL;
    if (client == EMBED_NULL)
    {
        return;
    }
    text_stored(s_persistent_name, EMBED_SIZEOF(s_persistent_name),
                EMBED_CALL(ipc_table.name, IpcCfg, .client_read = client));
    (void)EMBED_CALL(ipc_err_msg.listen, IpcErrMsgCfg, .client = client, .channel = "answer/1", .err_msg = &err_msg);
    const unsigned int before = received_count();
    s_persistent_sent =
        EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .client = client, .channel = "command", .body = "{\"id\":\"1\"}",
                   .size = 10ULL, .delivered = &s_persistent_delivered, .err_msg = &err_msg);
    (void)received_end(before, 5000ULL);
    text_stored(s_persistent_received, EMBED_SIZEOF(s_persistent_received), s_received.body);
    unsigned long long delivered = 0ULL;
    (void)EMBED_CALL(comms_channel_err_msg.send, CommsChannelErrMsgCfg, .key = window, .channel = "answer/1",
                     .body = "{\"done\":true}", .size = 13ULL, .delivered = &delivered, .err_msg = &err_msg);
    VerbaLinea body = {s_next, EMBED_SIZEOF(s_next), 0ULL};
    s_persistent_answered = EMBED_CALL(ipc_client.next, IpcClientCfg, .client = client, .wait = 5000ULL,
                                       .channel_out = channel, .from = from, .body_verba_linea_pointer = &body);
    s_persistent_answer_size = body.at;
    memor.cpy(&(MemoriaCfg){
        .dst = s_persistent_answer,
        .src = s_next,
        .bytes = (body.at < EMBED_SIZEOF(s_persistent_answer)) ? body.at : EMBED_SIZEOF(s_persistent_answer)});
    s_persistent_refused_send = !EMBED_CALL(ipc_err_msg.send, IpcErrMsgCfg, .client = client, .channel = "runs/1",
                                            .body = "{}", .size = 2ULL, .delivered = &delivered, .err_msg = &err_msg);
    part_registered("other", 0, 0u, EMBED_NULL, 0u, s_command, 1u, other);
    s_other_joined = ipc_joined(other, why) != EMBED_NULL;
    EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = client);
}

// ---- a server that the suite writes ----

// What the server of a case does next, as a job of its own thread. It takes a join and answers it, or it reads a
// request and answers that. An answer of no bytes at EMBED_NULL is the end of the connection
typedef struct
{
    IpcListener *listener;
    const char *answer;
    unsigned long long size;
} ServerStep;

static IpcEnd s_server;
static char s_server_frame[IPC_FRAME];
static char s_long[100u << 10u];

static int server_stepped(void *job)
{
    const ServerStep *const step = job;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int has_peer = 0;
    unsigned int peer = 0u;
    unsigned long long size = 0ULL;
    if (step->listener != EMBED_NULL)
    {
        (void)ipc_accept(&(IpcListenerCtx){
            .listener = step->listener, .end = &s_server, .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg});
    }
    (void)ipc_frame_read(&(IpcErrMsgEndCtx){.end = &s_server,
                                            .frame = s_server_frame,
                                            .capacity = EMBED_SIZEOF(s_server_frame),
                                            .size_pointer = &size,
                                            .err_msg = &err_msg});
    if (step->answer != EMBED_NULL)
    {
        (void)ipc_frame_write(&(IpcEndCtx){.end = &s_server, .bytes = step->answer, .size = step->size});
    }
    else
    {
        ipc_shut(&(IpcCtx){.end = &s_server});
        ipc_close(&(IpcCtx){.end = &s_server});
    }
    return 1;
}

static EmbedTicketRingSlot s_step_slots[2];
static JobWorkers s_steps = JOB_WORKERS_INIT(server_stepped, s_step_slots, 1u);

// a client that joins the server of the case, which answers the join with `answer`. The reason goes into `why`
static IpcClient *server_joined(const char *answer, unsigned long long size, char *why)
{
    static IpcListener s_listener;
    static char s_server_address[PATH_MAX_LEN];
    static int s_listens;
    VerbaLinea err_msg = {why, 256u, 0ULL};
    if (!s_listens)
    {
        s_listens = 1;
        TEST_ASSERT_TRUE(ipc_listening(
            &(IpcListenerAddressCtx){.listener = &s_listener, .address = s_server_address, .err_msg = &err_msg}));
        TEST_ASSERT_TRUE(job_workers_started(&s_steps, 1u) != 0u);
    }
    ServerStep step = {&s_listener, answer, size};
    const embed_u32 stepped = job_workers_push(&s_steps, &step);
    IpcClient *const client =
        ipc_join(&(IpcErrMsgAddressCfg){.address_read = s_server_address, .key = "a key", .err_msg = &err_msg});
    job_workers_waited(&s_steps, stepped);
    (void)mmgr_line_finish(&err_msg);
    return client;
}

static void server_ended(void)
{
    ipc_shut(&(IpcCtx){.end = &s_server});
    ipc_close(&(IpcCtx){.end = &s_server});
}

static void server_sent(const char *bytes, unsigned long long size)
{
    TEST_ASSERT_TRUE(ipc_frame_write(&(IpcEndCtx){.end = &s_server, .bytes = bytes, .size = size}));
}

// a send of `{}` by the client, where the server answers it with `answer`: what the send gives
static int sent_and_answered(IpcClient *client, const char *answer, unsigned long long size,
                             unsigned long long *delivered, char *why)
{
    VerbaLinea err_msg = {why, 256u, 0ULL};
    ServerStep step = {EMBED_NULL, answer, size};
    const embed_u32 stepped = job_workers_push(&s_steps, &step);
    const int sent = ipc_send(&(IpcErrMsgCfg){.client = client,
                                              .channel = "command",
                                              .body = "{}",
                                              .size = 2ULL,
                                              .delivered = delivered,
                                              .err_msg = &err_msg});
    job_workers_waited(&s_steps, stepped);
    (void)mmgr_line_finish(&err_msg);
    return sent;
}

// the next message of the client within `wait` milliseconds: its size, with the body in s_next, or -1 where none came
static long long next_size(IpcClient *client, unsigned long long wait)
{
    char channel[NAME_MAX_LEN];
    char from[NAME_MAX_LEN];
    VerbaLinea body = {s_next, EMBED_SIZEOF(s_next), 0ULL};
    if (!ipc_next(&(IpcClientCfg){
            .client = client, .wait = wait, .channel_out = channel, .from = from, .body_verba_linea_pointer = &body}))
    {
        return -1LL;
    }
    // Explicit cast takes the size of a body, at most the bytes of s_next
    return (long long)body.at;
}

static void long_filled(void)
{
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_long); at += 1u)
    {
        // Explicit cast keeps the low seven bits as a character
        s_long[at] = (char)((at * 5u) & 127u);
    }
}

// the message of `size` bytes of s_long sent by the server, with its body in a region where `in_region`
static void server_sent_long(unsigned int size, int in_region)
{
    static char s_out[sizeof(s_long) + 64u];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    Region region;
    mmgr_line_put_n(&out, in_region ? "Mch\0from\0T" : "Mch\0from\0B", 10u);
    if (!in_region)
    {
        mmgr_line_put_n(&out, s_long, size);
        server_sent(s_out, out.at);
        return;
    }
    TEST_ASSERT_TRUE(platform_region_with(
        &(TransferRegionBytesCfg){.region = &region, .bytes = s_long, .size = size, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(ipc_dispatch(
        &(IpcErrMsgRegionCtx){.region = &region, .has_to = 1, .to = process_own(), .out = &out, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(
        ipc_frame_write(&(IpcEndCtx){.end = &s_server, .bytes = s_out, .size = out.at, .region = &region}));
    platform_region_close(&(TransferRegionBytesCfg){.region = &region});
}

void setUp(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    if (!s_ipc_open)
    {
        s_ipc_open = 1;
        TEST_ASSERT_TRUE(EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = s_address, .err_msg = &err_msg));
    }
}

void tearDown(void)
{
}

void test_a_process_joins_by_its_key(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_tracker_joined);
    TEST_ASSERT_EQUAL_STRING("tracker", s_tracker_name);
}

void test_a_process_listens_on_its_channels(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_tracker_listened);
}

void test_a_message_on_its_channel_reaches_it(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_channel_delivered);
}

void test_a_message_is_received_with_its_speaker(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_next_read);
    TEST_ASSERT_EQUAL_STRING("runs/7", s_next_channel);
    TEST_ASSERT_EQUAL_STRING("runner", s_next_from);
    TEST_ASSERT_EQUAL_UINT64(16ULL, s_next_size);
    TEST_ASSERT_EQUAL_MEMORY("{\"state\":\"live\"}", s_next_body, 16u);
}

void test_a_note_is_received_by_both_its_listeners(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_note_sent);
    TEST_ASSERT_TRUE(s_note_read);
    TEST_ASSERT_EQUAL_STRING("tracker", s_note_from);
    TEST_ASSERT_EQUAL_STRING("runs/notes", s_note_channel);
}

void test_a_part_may_not_send_where_its_key_does_not_permit(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_send_refused);
    CLI_TEST_ASSERT_CONTAINS("cannot send on runs/7", s_send_error);
}

void test_a_part_may_not_listen_where_its_key_does_not_permit(void)
{
    CLI_UNITY_NEEDS_PEERS();
    channels_run_result();
    TEST_ASSERT_TRUE(s_listen_refused);
    CLI_TEST_ASSERT_CONTAINS("cannot listen on lsp/rust", s_listen_error);
}

void test_a_key_of_another_process_is_refused(void)
{
    refused_run_result();
    TEST_ASSERT_FALSE(s_elsewhere_joined);
    CLI_TEST_ASSERT_CONTAINS("given to another process", s_elsewhere_error);
}

void test_a_key_of_no_part_is_refused(void)
{
    refused_run_result();
    TEST_ASSERT_FALSE(s_forged_joined);
    CLI_TEST_ASSERT_CONTAINS("No part has that key", s_forged_error);
}

void test_a_key_of_the_containers_own_is_refused(void)
{
    refused_run_result();
    TEST_ASSERT_FALSE(s_window_joined);
    CLI_TEST_ASSERT_CONTAINS("given to no process", s_window_error);
}

void test_a_persistent_key_is_accepted_from_any_process(void)
{
    persistent_run_result();
    TEST_ASSERT_TRUE(s_persistent_created);
    TEST_ASSERT_TRUE(s_persistent_joined);
    TEST_ASSERT_EQUAL_STRING("command line", s_persistent_name);
}

void test_a_persistent_key_sends_on_its_own_channel(void)
{
    persistent_run_result();
    TEST_ASSERT_TRUE(s_persistent_sent);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_persistent_delivered);
    TEST_ASSERT_EQUAL_STRING("{\"id\":\"1\"}", s_persistent_received);
}

void test_a_persistent_key_receives_its_answer(void)
{
    persistent_run_result();
    TEST_ASSERT_TRUE(s_persistent_answered);
    TEST_ASSERT_EQUAL_UINT64(13ULL, s_persistent_answer_size);
    TEST_ASSERT_EQUAL_MEMORY("{\"done\":true}", s_persistent_answer, 13u);
}

void test_a_persistent_key_is_refused_a_channel_it_does_not_name(void)
{
    persistent_run_result();
    TEST_ASSERT_TRUE(s_persistent_refused_send);
}

void test_a_key_not_persistent_is_accepted_from_its_own_process_alone(void)
{
    persistent_run_result();
    TEST_ASSERT_FALSE(s_other_joined);
}

void test_a_key_of_a_process_is_accepted_from_every_process_under_it(void)
{
    CLI_UNITY_NEEDS_PEERS();
    static const char *const s_runs[1] = {"runs/*"};
    static Process s_processes[4096];
    char shell[COMMS_KEY];
    char why[256];
    const unsigned int count = EMBED_CALL(capacity_processes_internal.processes_list, CapacityProcessesCtx,
                                          .processes = s_processes, .capacity_u32 = 4096u);
    const unsigned int own = process_own();
    unsigned int parent = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        parent = (s_processes[at].id == own) ? s_processes[at].parent : parent;
    }
    TEST_ASSERT_NOT_EQUAL(0u, parent);
    part_registered("terminal", 0, 0u, s_runs, 1u, s_runs, 1u, shell);
    EMBED_CALL(comms_process.bind, CommsProcessCfg, .key = shell, .process = parent);
    IpcClient *const client = ipc_joined(shell, why);
    TEST_ASSERT_NOT_NULL_MESSAGE(client, why);
    TEST_ASSERT_EQUAL_STRING("terminal", EMBED_CALL(ipc_table.name, IpcCfg, .client_read = client));
    EMBED_CALL(ipc_client.leave, IpcClientCfg, .client = client);
}

void test_a_join_with_no_name_in_its_answer_fails(void)
{
    char why[256];
    // each failure says why, and the reason of one is not there for the next
    why[0] = '\0';
    TEST_ASSERT_NULL(server_joined(EMBED_NULL, 0ULL, why));
    TEST_ASSERT_TRUE(why[0] != '\0');
    why[0] = '\0';
    TEST_ASSERT_NULL(server_joined("", 0ULL, why));
    server_ended();
    TEST_ASSERT_EQUAL_STRING(command_line_message("interface-client.container-did-not-answer"), why);
    TEST_ASSERT_NULL(server_joined("Rno", 3ULL, why));
    server_ended();
    TEST_ASSERT_EQUAL_STRING("no", why);
}

void test_a_join_where_nothing_listens_says_so(void)
{
    char why[256];
    int absent = 0;
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_NULL(ipc_join(&(IpcErrMsgAddressCfg){
        .address_read = "no such address", .key = "a key", .absent = &absent, .err_msg = &err_msg}));
    TEST_ASSERT_EQUAL_INT(1, absent);
    TEST_ASSERT_TRUE(err_msg.at != 0ULL);
}

void test_a_message_that_is_not_whole_stops_none_after_it(void)
{
    static char s_past[IPC_FRAME + 10u];
    static const struct
    {
        const char *bytes;
        unsigned int size;
    } s_wrong[] = {{"M", 1u},
                   {"Mch", 3u},
                   {"Mch\0from", 8u},
                   {"Mch\0from\0", 9u},
                   {"Mch\0from\0Tabc", 13u},
                   {"Mch\0from\0T\5\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 26u}};
    char why[256];
    IpcClient *const client = server_joined("Aname", 5ULL, why);
    TEST_ASSERT_NOT_NULL_MESSAGE(client, why);
    TEST_ASSERT_EQUAL_STRING("name", ipc_name(&(IpcCfg){.client_read = client}));
    for (unsigned int at = 0u; at < (sizeof(s_wrong) / sizeof(s_wrong[0])); at += 1u)
    {
        server_sent(s_wrong[at].bytes, s_wrong[at].size);
    }
    // the client reads past a frame that is past its room
    s_past[0] = 'M';
    server_sent(s_past, EMBED_SIZEOF(s_past));
    server_sent("Mch\0from\0Bhello", 15ULL);
    TEST_ASSERT_EQUAL_INT64(5, next_size(client, 5000ULL));
    TEST_ASSERT_EQUAL_MEMORY("hello", s_next, 5u);
    TEST_ASSERT_EQUAL_INT64(-1, next_size(client, 0ULL));
    ipc_leave(&(IpcClientCfg){.client = client});
    server_ended();
}

void test_a_long_message_comes_whole(void)
{
    char why[256];
    long_filled();
    IpcClient *const client = server_joined("Aname", 5ULL, why);
    TEST_ASSERT_NOT_NULL_MESSAGE(client, why);
    server_sent_long(IPC_ENTRY_BODY, 0);
    TEST_ASSERT_EQUAL_INT64(IPC_ENTRY_BODY, next_size(client, 5000ULL));
    TEST_ASSERT_EQUAL_MEMORY(s_long, s_next, IPC_ENTRY_BODY);
    if (cli_unity_peers())
    {
        server_sent_long(EMBED_SIZEOF(s_long), 1);
        TEST_ASSERT_EQUAL_INT64(EMBED_SIZEOF(s_long), next_size(client, 5000ULL));
        TEST_ASSERT_EQUAL_MEMORY(s_long, s_next, EMBED_SIZEOF(s_long));
    }
    // a client that leaves gives back what it did not take
    unsigned long long delivered = 0ULL;
    server_sent_long(IPC_ENTRY_BODY, 0);
    server_sent("Mch\0from\0B{}", 12ULL);
    TEST_ASSERT_TRUE_MESSAGE(sent_and_answered(client, "A1", 2ULL, &delivered, why), why);
    ipc_leave(&(IpcClientCfg){.client = client});
    server_ended();
}

void test_a_message_past_the_queue_is_passed_over(void)
{
    char why[256];
    unsigned long long delivered = 0ULL;
    IpcClient *const client = server_joined("Aname", 5ULL, why);
    TEST_ASSERT_NOT_NULL_MESSAGE(client, why);
    for (unsigned int at = 0u; at < (IPC_RECV_QUEUE + 2u); at += 1u)
    {
        server_sent("Mch\0from\0B{}", 12ULL);
    }
    server_sent_long(IPC_ENTRY_BODY, 0);
    // the answer comes after each message, and the client has them all by then
    TEST_ASSERT_TRUE_MESSAGE(sent_and_answered(client, "A1", 2ULL, &delivered, why), why);
    for (unsigned int at = 0u; at < IPC_RECV_QUEUE; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT64(2, next_size(client, 0ULL));
    }
    TEST_ASSERT_EQUAL_INT64(-1, next_size(client, 0ULL));
    server_sent("Mch\0from\0Bagain", 15ULL);
    TEST_ASSERT_EQUAL_INT64(5, next_size(client, 5000ULL));
    ipc_leave(&(IpcClientCfg){.client = client});
    server_ended();
}

void test_each_answer_of_a_send(void)
{
    static char s_huge[(64u << 10u) + 1u];
    char why[256];
    unsigned long long delivered = 0ULL;
    IpcClient *const client = server_joined("Aname", 5ULL, why);
    TEST_ASSERT_NOT_NULL_MESSAGE(client, why);
    TEST_ASSERT_TRUE(sent_and_answered(client, "A7", 2ULL, &delivered, why));
    TEST_ASSERT_EQUAL_UINT64(7ULL, delivered);
    // an answer with no count leaves it at 0
    TEST_ASSERT_TRUE(sent_and_answered(client, "A", 1ULL, &delivered, why));
    TEST_ASSERT_EQUAL_UINT64(0ULL, delivered);
    TEST_ASSERT_TRUE(sent_and_answered(client, "", 0ULL, &delivered, why));
    TEST_ASSERT_TRUE(sent_and_answered(client, s_huge, EMBED_SIZEOF(s_huge), &delivered, why));
    TEST_ASSERT_EQUAL_UINT64(0ULL, delivered);
    TEST_ASSERT_FALSE(sent_and_answered(client, "Rno", 3ULL, &delivered, why));
    TEST_ASSERT_EQUAL_STRING("no", why);
    // a server that ends and gives no answer, and then one that takes no request
    TEST_ASSERT_FALSE(sent_and_answered(client, EMBED_NULL, 0ULL, &delivered, why));
    TEST_ASSERT_TRUE(why[0] != '\0');
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_FALSE(ipc_listen(&(IpcErrMsgCfg){.client = client, .channel = "answer/1", .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(err_msg.at != 0ULL);
    TEST_ASSERT_EQUAL_INT64(-1, next_size(client, 5000ULL));
#if defined(__linux__)
    // A send with no cell for its request. A build with link-time optimization refuses no cell, and the closed end
    // then refuses the send
    cli_unity_take_refused(1u);
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(ipc_send(&(IpcErrMsgCfg){.client = client,
                                               .channel = "command",
                                               .body = "{}",
                                               .size = 2ULL,
                                               .delivered = &delivered,
                                               .err_msg = &err_msg}));
    (void)cli_unity_take_ended();
    TEST_ASSERT_TRUE(err_msg.at != 0ULL);
#endif
    ipc_leave(&(IpcClientCfg){.client = client});
}

void test_a_join_past_the_last_client_is_refused(void)
{
    IpcClient *clients[IPC_CLIENTS];
    char why[256];
    persistent_run_result();
    static const char *const s_answer[1] = {"answer/*"};
    static const char *const s_command[1] = {"command"};
    char key[COMMS_KEY];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(comms_register_persistent(&(CommsNameCfg){.name = "command line",
                                                               .listen = s_answer,
                                                               .listens = 1u,
                                                               .send_grant = s_command,
                                                               .send_grants = 1u,
                                                               .key_out = key,
                                                               .err_msg = &err_msg}));
    for (unsigned int at = 0u; at < IPC_CLIENTS; at += 1u)
    {
        clients[at] = ipc_joined(key, why);
        TEST_ASSERT_NOT_NULL_MESSAGE(clients[at], why);
    }
    TEST_ASSERT_NULL(ipc_joined(key, why));
    TEST_ASSERT_TRUE(why[0] != '\0');
    // a long body goes to the window, which reads it whole
    if (cli_unity_peers())
    {
        unsigned long long delivered = 0ULL;
        long_filled();
        TEST_ASSERT_TRUE_MESSAGE(ipc_send(&(IpcErrMsgCfg){.client = clients[0],
                                                          .channel = "command",
                                                          .body = s_long,
                                                          .size = EMBED_SIZEOF(s_long),
                                                          .delivered = &delivered,
                                                          .err_msg = &err_msg}),
                                 why);
        TEST_ASSERT_EQUAL_UINT64(1ULL, delivered);
        TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(s_long), s_received.size);
        TEST_ASSERT_EQUAL_MEMORY(s_long, s_received.body, 255u);
    }
    // a body past the most that a region has does not go
    unsigned long long none = 0ULL;
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(ipc_send(&(IpcErrMsgCfg){.client = clients[0],
                                               .channel = "command",
                                               .body = s_long,
                                               .size = TRANSFER_MAX + 1ULL,
                                               .delivered = &none,
                                               .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(err_msg.at != 0ULL);
    for (unsigned int at = 0u; at < IPC_CLIENTS; at += 1u)
    {
        ipc_leave(&(IpcClientCfg){.client = clients[at]});
    }
}

void test_every_position_is_released_once_its_process_is_removed(void)
{
    channels_run_result();
    // a place's threads end after its process does; its cell is therefore waited for up to five seconds
    for (unsigned int waited = 0u; (mmgr_owner_in_use(g_ipc_owner) != 0ULL) && (waited < 250u); waited += 1u)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_ipc_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_ipc_owner));
}
