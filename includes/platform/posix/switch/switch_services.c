// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_services.c: the messages to the services of the Switch. A message lies in the buffer that the kernel gives
// each thread. Its head says how many parts of each kind follow, as https://switchbrew.org/wiki/HIPC lays them. The
// values of a command start at a multiple of 16 bytes, behind a head of their own.
//
// The service manager gives a session with each other service. Since version 12 of the system it takes a shorter
// message, with the number of the command in the head. The first request tries that form, and then the older one on a
// new session
#include "switch_services.h"

#if defined(KERNEL_SWITCH)
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define SWITCH_MESSAGE_WORDS 64u
#define SWITCH_VALUES_MAX 64u

// the kinds of a message, and the words that start its values and those of an answer, "SFCI" and "SFCO"
#define SWITCH_KIND_CLOSE 2u
#define SWITCH_KIND_COMMAND 4u
#define SWITCH_KIND_SHORT 16u
#define SWITCH_VALUES_IN 0x49434653u
#define SWITCH_VALUES_OUT 0x4F434653u

// the result of an answer that is none of the form, which no service gives
#define SWITCH_ANSWER_BROKEN 0xFFFFu

// the head of a message: the kind, the counts of its paths and its buffers, the words of its values, and the process
static embed_u32 switch_head(embed_u32 *message, embed_u32 kind, embed_u32 paths, embed_u32 read, embed_u32 written,
                             embed_u32 words, int process)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = message, .val = 0, .bytes = SWITCH_MESSAGE_WORDS * 4u);
    message[0] = kind | (paths << 16u) | (read << 20u) | (written << 24u);
    message[1] = words | ((process != 0) ? 0x80000000u : 0u);
    if (process == 0)
    {
        return 2u;
    }
    // the kernel puts the number of the process into the two words after the mark
    message[2] = 1u;
    return 5u;
}

// a path in the head: its bytes, its place among the paths and its address
static embed_u32 switch_path_put(embed_u32 *message, embed_u32 at, const char *path, embed_u32 index)
{
    const embed_u64 address = (embed_address)path;
    message[at] = index | (((embed_u32)(address >> 36u) & 7u) << 6u) | (((embed_u32)(address >> 32u) & 15u) << 12u) |
                  (SWITCH_PATH_BYTES << 16u);
    message[at + 1u] = (embed_u32)address;
    return at + 2u;
}

// a buffer in the head: its bytes, its address and its marks
static embed_u32 switch_buffer_put(embed_u32 *message, embed_u32 at, const void *buffer, embed_u64 bytes,
                                   embed_u32 marks)
{
    const embed_u64 address = (embed_address)buffer;
    message[at] = (embed_u32)bytes;
    message[at + 1u] = (embed_u32)address;
    message[at + 2u] = marks | (((embed_u32)(address >> 36u) & 7u) << 2u) | (((embed_u32)(bytes >> 32u) & 15u) << 24u) |
                       (((embed_u32)(address >> 32u) & 15u) << 28u);
    return at + 3u;
}

// The place of the values of the answer in `message`, in words, and the first handle that came with it into `*handle`.
// The head of an answer has the parts of that of a request
static embed_u32 switch_answer_found(const embed_u32 *message, SwitchHandle *handle)
{
    embed_u32 at = 2u;
    *handle = 0u;
    if ((message[1] & 0x80000000u) != 0u)
    {
        const embed_u32 marks = message[2];
        const embed_u32 handles = ((marks >> 1u) & 15u) + ((marks >> 5u) & 15u);
        at += 1u + (((marks & 1u) != 0u) ? 2u : 0u);
        *handle = ((handles != 0u) && (at < SWITCH_MESSAGE_WORDS)) ? message[at] : 0u;
        at += handles;
    }
    const embed_u32 head = message[0];
    at += ((head >> 16u) & 15u) * 2u;
    at += (((head >> 20u) & 15u) + ((head >> 24u) & 15u) + ((head >> 28u) & 15u)) * 3u;
    return at;
}

embed_u32 switch_requested(const SwitchRequest *request)
{
    embed_u32 *const message = switch_message();
    const embed_u32 paths =
        ((request->paths[0] != EMBED_NULL) ? 1u : 0u) + ((request->paths[1] != EMBED_NULL) ? 1u : 0u);
    const embed_u32 read = (request->read != EMBED_NULL) ? 1u : 0u;
    const embed_u32 written = (request->written != EMBED_NULL) ? 1u : 0u;
    // the head of the values and the values, with the 16 bytes that their start can move by
    const embed_u32 words = (16u + 16u + request->value_bytes + 3u) / 4u;
    if (request->value_bytes > SWITCH_VALUES_MAX)
    {
        return SWITCH_ANSWER_BROKEN;
    }
    embed_u32 at = switch_head(message, SWITCH_KIND_COMMAND, paths, read, written, words, request->process);
    for (embed_u32 path = 0u; path < paths; path += 1u)
    {
        at = switch_path_put(message, at, request->paths[path], path);
    }
    if ((read + written) != 0u)
    {
        at = switch_buffer_put(message, at, (read != 0u) ? request->read : request->written, request->buffer_bytes,
                               request->buffer_marks);
    }
    embed_u32 *const values = &message[(at + 3u) & ~3u];
    values[0] = SWITCH_VALUES_IN;
    values[2] = request->command;
    if (request->value_bytes != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &values[4], .src = request->values, .bytes = request->value_bytes);
    }
    const embed_u32 sent = switch_asked(request->session);
    if (sent != 0u)
    {
        return sent;
    }
    SwitchHandle handle = 0u;
    const embed_u32 answer = (switch_answer_found(message, &handle) + 3u) & ~3u;
    if (((answer + 4u + ((request->answer_bytes + 3u) / 4u)) > SWITCH_MESSAGE_WORDS) ||
        (message[answer] != SWITCH_VALUES_OUT))
    {
        return SWITCH_ANSWER_BROKEN;
    }
    if (message[answer + 2u] != 0u)
    {
        return message[answer + 2u];
    }
    if (request->answer_bytes != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->answer, .src = &message[answer + 4u],
                   .bytes = request->answer_bytes);
    }
    if (request->opened != EMBED_NULL)
    {
        *request->opened = handle;
        return (handle != 0u) ? 0u : SWITCH_ANSWER_BROKEN;
    }
    return 0u;
}

void switch_session_closed(SwitchHandle session)
{
    (void)switch_head(switch_message(), SWITCH_KIND_CLOSE, 0u, 0u, 0u, 0u, 0);
    (void)switch_asked(session);
    (void)switch_closed(session);
}

// ---- the service manager ----

// the session with the service manager, 1 where it takes the short form, and the state of its one opening
static SwitchHandle s_manager;
static int s_manager_short;
static embed_atomic_u32 s_manager_state;

// a request of the short form on the manager: the number of the command, and the name of a service in 8 bytes
static embed_u32 switch_manager_asked(SwitchHandle manager, embed_u32 command, const embed_u32 *name,
                                      SwitchHandle *opened)
{
    embed_u32 *const message = switch_message();
    const embed_u32 words = (name != EMBED_NULL) ? 2u : 0u;
    const embed_u32 at = switch_head(message, SWITCH_KIND_SHORT + command, 0u, 0u, 0u, words, name == EMBED_NULL);
    if (name != EMBED_NULL)
    {
        message[at] = name[0];
        message[at + 1u] = name[1];
    }
    const embed_u32 sent = switch_asked(manager);
    if (sent != 0u)
    {
        return sent;
    }
    SwitchHandle handle = 0u;
    const embed_u32 answer = switch_answer_found(message, &handle);
    if (((message[0] & 0xFFFFu) != (SWITCH_KIND_SHORT + command)) || (answer >= SWITCH_MESSAGE_WORDS))
    {
        return SWITCH_ANSWER_BROKEN;
    }
    if ((message[answer] == 0u) && (opened != EMBED_NULL))
    {
        *opened = handle;
        return (handle != 0u) ? 0u : SWITCH_ANSWER_BROKEN;
    }
    return message[answer];
}

static int switch_manager_made(void)
{
    static const embed_u64 s_none = 0u;
    if (switch_port_opened(&s_manager, "sm:") != 0u)
    {
        return 0;
    }
    if (switch_manager_asked(s_manager, 0u, EMBED_NULL, EMBED_NULL) == 0u)
    {
        s_manager_short = 1;
        return 1;
    }
    // a message that the manager does not take ends the session
    (void)switch_closed(s_manager);
    return (switch_port_opened(&s_manager, "sm:") == 0u) &&
           (switch_requested(&(SwitchRequest){.session = s_manager,
                                              .command = 0u,
                                              .values = &s_none,
                                              .value_bytes = EMBED_SIZEOF(s_none),
                                              .process = 1}) == 0u);
}

embed_u32 switch_service_opened(const char *name, SwitchHandle *session)
{
    embed_u32 words[2] = {0u, 0u};
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = EMBED_SIZEOF(words) + 1u);
    if ((length > EMBED_SIZEOF(words)) || !switch_once(&s_manager_state, switch_manager_made))
    {
        return SWITCH_ANSWER_BROKEN;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = words, .src = name, .bytes = length);
    return s_manager_short ? switch_manager_asked(s_manager, 1u, words, session)
                           : switch_requested(&(SwitchRequest){.session = s_manager,
                                                               .command = 1u,
                                                               .values = words,
                                                               .value_bytes = EMBED_SIZEOF(words),
                                                               .opened = session});
}

// ---- the files of the memory card ----

static SwitchHandle s_card;
static embed_atomic_u32 s_card_state;

static int switch_card_made(void)
{
    static const embed_u64 s_none = 0u;
    SwitchHandle files = 0u;
    // the service reads the number of the process from the message itself, and the value in its place is 0
    return (switch_service_opened("fsp-srv", &files) == 0u) &&
           (switch_requested(&(SwitchRequest){.session = files,
                                              .command = 1u,
                                              .values = &s_none,
                                              .value_bytes = EMBED_SIZEOF(s_none),
                                              .process = 1}) == 0u) &&
           (switch_requested(&(SwitchRequest){.session = files, .command = 18u, .opened = &s_card}) == 0u);
}

int switch_card(SwitchHandle *session)
{
    const int there = switch_once(&s_card_state, switch_card_made);
    *session = s_card;
    return there;
}

// ---- random bytes ----

static SwitchHandle s_random;
static embed_atomic_u32 s_random_state;

static int switch_random_made(void)
{
    return switch_service_opened("csrng", &s_random) == 0u;
}

int switch_random(void *bytes, embed_word count)
{
    return switch_once(&s_random_state, switch_random_made) &&
           (switch_requested(
                &(SwitchRequest){.session = s_random, .command = 0u, .written = bytes, .buffer_bytes = count}) == 0u);
}

// ---- the time of the day ----

// the seconds since 1970 at a count of the ticks of the system, read once. The ticks carry the time on from there
static embed_u64 s_clock_seconds;
static embed_u64 s_clock_ticks;
static embed_atomic_u32 s_clock_state;

static int switch_clock_made(void)
{
    SwitchHandle service = 0u;
    SwitchHandle clock = 0u;
    if (switch_service_opened("time:u", &service) != 0u)
    {
        return 0;
    }
    // the clock of the user, and its time
    int made = switch_requested(&(SwitchRequest){.session = service, .command = 0u, .opened = &clock}) == 0u;
    if (made)
    {
        made = switch_requested(&(SwitchRequest){.session = clock,
                                                 .command = 0u,
                                                 .answer = &s_clock_seconds,
                                                 .answer_bytes = EMBED_SIZEOF(s_clock_seconds)}) == 0u;
        s_clock_ticks = switch_ticks();
        switch_session_closed(clock);
    }
    switch_session_closed(service);
    return made;
}

int switch_seconds(embed_u64 *seconds)
{
    const int there = switch_once(&s_clock_state, switch_clock_made);
    *seconds = there ? (s_clock_seconds + ((switch_ticks() - s_clock_ticks) / SWITCH_TICKS)) : 0u;
    return there;
}
#endif
