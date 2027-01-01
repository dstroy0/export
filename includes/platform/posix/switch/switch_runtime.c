// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// switch_runtime.c: the start of a program of the Switch, with no library before it. The system enters with 0 and the
// handle of the first thread. A loader of a program from the memory card enters with the address of its table and with
// all ones.
//
// The start puts the addresses of the image right, and it clears the memory that has no bytes in the file. It lays the
// thread storage of the first thread. Then it makes the heap and runs the program. switch.ld gives the bounds of each
// part
#include "switch_kernel.h"

#if defined(KERNEL_SWITCH)
#include "memoria_operor/memoria_operor.h"

// The kinds of the entries of a table of a loader that the start reads. They are its end, a heap that the loader keeps
// for the program, and the words of the program
#define SWITCH_TABLE_END 0u
#define SWITCH_TABLE_HEAP 3u
#define SWITCH_TABLE_WORDS 5u

typedef struct
{
    embed_u32 kind;
    embed_u32 marks;
    embed_u64 values[2];
} SwitchTable;

// one entry of the dynamic section and one address to put right, as ELF of 64 bits lays them
typedef struct
{
    embed_i64 kind;
    embed_u64 value;
} SwitchDynamic;

typedef struct
{
    embed_u64 at;
    embed_u64 kind;
    embed_i64 value;
} SwitchMoved;
#define SWITCH_MOVED_BY_IMAGE 1027u

// the bounds that the script of the link gives
extern unsigned char switch_image_start[] __attribute__((visibility("hidden")));
extern unsigned char switch_clear_start[] __attribute__((visibility("hidden")));
extern unsigned char switch_clear_end[] __attribute__((visibility("hidden")));
extern const unsigned char switch_storage_start[] __attribute__((visibility("hidden")));
extern const unsigned char switch_storage_file_end[] __attribute__((visibility("hidden")));
extern const unsigned char switch_storage_end[] __attribute__((visibility("hidden")));
extern const SwitchDynamic _DYNAMIC[] __attribute__((visibility("hidden")));

// the alignment of the thread storage, which switch.ld keeps, and the block of 16 bytes before it
#define SWITCH_STORAGE_ALIGN 64u

// the words of the program at most, and the bytes of them that the start keeps
#define SWITCH_WORDS 32u
#define SWITCH_WORD_BYTES 2048u

// where the program goes as it ends, and the stack that it goes back with. 0 where the system started it
static embed_u64 s_return_to;
static embed_u64 s_return_stack;
static embed_u64 s_first_thread;
static char s_word_bytes[SWITCH_WORD_BYTES];
static char *s_words[SWITCH_WORDS + 1u];
static char *s_environment[1];
static unsigned char s_first_storage[4096] __attribute__((aligned(SWITCH_STORAGE_ALIGN)));

// the entry of the program that each system calls (platform_process.c)
int main(int argc, char **argv, char **environment);

embed_word switch_storage_bytes(void)
{
    const embed_word bytes = (embed_word)(switch_storage_end - switch_storage_start);
    return (2u * SWITCH_STORAGE_ALIGN) +
           ((bytes + SWITCH_STORAGE_ALIGN - 1u) & ~(embed_word)(SWITCH_STORAGE_ALIGN - 1u));
}

void *switch_storage_laid(void *area)
{
    const embed_address first =
        ((embed_address)area + SWITCH_STORAGE_ALIGN - 1u) & ~(embed_address)(SWITCH_STORAGE_ALIGN - 1u);
    // the processor points at a block of 16 bytes, and the storage starts at the next multiple of its alignment
    unsigned char *const data = (unsigned char *)first + SWITCH_STORAGE_ALIGN;
    const embed_word in_file = (embed_word)(switch_storage_file_end - switch_storage_start);
    const embed_word whole = (embed_word)(switch_storage_end - switch_storage_start);
    if (in_file != 0u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = data, .src = switch_storage_start, .bytes = in_file);
    }
    if (whole != in_file)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = data + in_file, .val = 0, .bytes = whole - in_file);
    }
    return (void *)first;
}

// The addresses in the image put right for the place that the system loaded it at. No code before this reads one of
// them, and the compiler gives this call none
__attribute__((noinline)) static void switch_image_moved(embed_u64 image)
{
    embed_u64 table = 0u;
    embed_u64 bytes = 0u;
    for (const SwitchDynamic *entry = _DYNAMIC; entry->kind != 0; entry += 1)
    {
        table = (entry->kind == 7) ? entry->value : table;
        bytes = (entry->kind == 8) ? entry->value : bytes;
    }
    const SwitchMoved *const moved = (const SwitchMoved *)(embed_address)(image + table);
    for (embed_u64 at = 0u; at < (bytes / EMBED_SIZEOF(SwitchMoved)); at += 1u)
    {
        if ((moved[at].kind & 0xFFFFFFFFu) == SWITCH_MOVED_BY_IMAGE)
        {
            *(embed_u64 *)(embed_address)(image + moved[at].at) = image + (embed_u64)moved[at].value;
        }
    }
}

const char *switch_program_word(void)
{
    return (s_words[0] != EMBED_NULL) ? s_words[0] : "";
}

// The words of the program from the one text that a loader gives, each between blanks: their count. A quote keeps the
// blanks up to the next quote in the word
static int switch_words_split(const char *text)
{
    embed_word at = 0u;
    int count = 0;
    int in_word = 0;
    int quoted = 0;
    // each byte is a step here: it goes on with its word, or it ends one
    for (embed_word byte = 0u; (text[byte] != '\0') && (at < (SWITCH_WORD_BYTES - 1u)); byte += 1u)
    {
        if (text[byte] == '"')
        {
            quoted = !quoted;
            continue;
        }
        const int blank = (text[byte] == ' ') && !quoted;
        if (!blank && !in_word)
        {
            if (count == (int)SWITCH_WORDS)
            {
                break;
            }
            s_words[count] = &s_word_bytes[at];
            count += 1;
        }
        if (!blank || in_word)
        {
            s_word_bytes[at] = blank ? '\0' : text[byte];
            at += 1u;
        }
        in_word = !blank;
    }
    s_word_bytes[at] = '\0';
    return count;
}

__attribute__((noreturn)) void switch_ended(int code)
{
    embed_u64 own = 0u;
    (void)switch_thread_number(&own);
    if ((s_return_to != 0u) && (own == s_first_thread))
    {
        // the loader goes on where it called the program, on the stack that it had
        register embed_u64 answer __asm__("x0") = (embed_u32)code;
        __asm__ volatile("mov sp, %1\n\tbr %2" : : "r"(answer), "r"(s_return_stack), "r"(s_return_to));
    }
    switch_process_ended();
    for (;;)
    {
        // the call ends the process and never returns, and this loop tells the compiler so
    }
}

__attribute__((noreturn, used)) void switch_started(const SwitchTable *table, embed_u64 thread, embed_u64 return_to,
                                                    embed_u64 stack)
{
    switch_image_moved((embed_address)switch_image_start);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = switch_clear_start, .val = 0,
               .bytes = (embed_word)(switch_clear_end - switch_clear_start));
    (void)thread;
    // the system gives no table, and a program that it started has nowhere to go back to
    s_return_to = (table != EMBED_NULL) ? return_to : 0u;
    s_return_stack = stack;
    (void)switch_thread_number(&s_first_thread);
    embed_u64 heap = 0u;
    embed_u64 heap_bytes = 0u;
    int count = 0;
    for (const SwitchTable *entry = table; (entry != EMBED_NULL) && (entry->kind != SWITCH_TABLE_END); entry += 1)
    {
        if (entry->kind == SWITCH_TABLE_HEAP)
        {
            heap = entry->values[0];
            heap_bytes = entry->values[1];
        }
        else if ((entry->kind == SWITCH_TABLE_WORDS) && (entry->values[1] != 0u))
        {
            count = switch_words_split((const char *)(embed_address)entry->values[1]);
        }
    }
    if ((switch_storage_bytes() > EMBED_SIZEOF(s_first_storage)) || !switch_heap_begun(heap, heap_bytes))
    {
        switch_ended(127);
    }
    void *const storage = switch_storage_laid(s_first_storage);
    __asm__ volatile("msr tpidr_el0, %0" : : "r"(storage) : "memory");
    switch_ended(main(count, s_words, s_environment));
}

// The entry. It stands at the first byte of the image. A file of a program has a head there, which the tool that
// makes the file writes, and the entry jumps over it. The stack stays that of the caller
__asm__(".section .switch.entry, \"ax\"\n"
        ".global _start\n"
        ".type _start, %function\n"
        "_start:\n"
        "    b 1f\n"
        "    .word switch_module - _start\n"
        "    .zero 0x78\n"
        "1:  mov x2, x30\n"
        "    mov x3, sp\n"
        "    mov x29, #0\n"
        "    mov x30, #0\n"
        "    bl switch_started\n"
        "    brk #0\n"
        ".size _start, . - _start\n"
        // the record of the image that the system looks for: its mark, and the places of its parts from it
        ".global switch_module\n"
        ".balign 4\n"
        "switch_module:\n"
        "    .ascii \"MOD0\"\n"
        "    .word _DYNAMIC - switch_module\n"
        "    .word switch_clear_start - switch_module\n"
        "    .word switch_clear_end - switch_module\n"
        "    .word 0\n"
        "    .word 0\n"
        "    .word 0\n");
#endif
