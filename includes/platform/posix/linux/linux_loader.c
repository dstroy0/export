// export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_loader.c: the libraries that the loader of the system put in this process, such as libcuda.so.1, and the names in
// each. A program that calls a driver names it in its link, and the loader maps it before the entry runs. This file reads
// the list that the loader keeps for a debugger, and the table of names of each library in the list. It calls nothing.
//
// A static program has no loader and no list. The platform opens no library there.
//
// RULE: only the first thread calls a driver, or a thread that the C library of the driver made. A driver loads the C
// library, which reads storage of its own in each thread. The loader lays that storage for the first thread alone. A
// thread of the platform comes from the clone of the kernel, and it has none
#if defined(__linux__)

#include "../posix_kernel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "linux_runtime.h"

// the kinds of the segments of a program that this file reads
#define LINUX_SEGMENT_DYNAMIC 2u
#define LINUX_SEGMENT_HEADERS 6u

// the kinds of the entries of a dynamic section that this file reads
#define LINUX_DYNAMIC_END 0LL
#define LINUX_DYNAMIC_STRINGS 5LL
#define LINUX_DYNAMIC_SYMBOLS 6LL
#define LINUX_DYNAMIC_NAME 14LL
#define LINUX_DYNAMIC_DEBUG 21LL
#define LINUX_DYNAMIC_HASH 0x6ffffef5LL
#define LINUX_DYNAMIC_VERSIONS 0x6ffffff0LL

// the bit of a version that hides an old form of a name, and the kind of a name whose address comes from a call
#define LINUX_VERSION_HIDDEN 0x8000u
#define LINUX_SYMBOL_INDIRECT 10u

// the longest name of a library or of a call that a search takes
#define LINUX_NAME_BYTES 256u

// one header of a segment, one entry of a dynamic section and one name, as ELF of 64 bits lays them
typedef struct
{
    embed_u32 type;
    embed_u32 flags;
    embed_u64 offset;
    embed_u64 address;
    embed_u64 physical;
    embed_u64 file_bytes;
    embed_u64 memory_bytes;
    embed_u64 align;
} LinuxHeader;

typedef struct
{
    embed_i64 kind;
    embed_u64 value;
} LinuxDynamic;

typedef struct
{
    embed_u32 name;
    embed_u8 info;
    embed_u8 other;
    embed_u16 section;
    embed_u64 value;
    embed_u64 bytes;
} LinuxSymbol;

// one library in the list of the loader, and the head of the list, as the interface of a debugger lays them
typedef struct LinuxMapped
{
    embed_u64 moved;                // The bytes from an address in the file to the one in the process.
    const char *path;               // The path of the file [BORROWS].
    const LinuxDynamic *dynamic;    // Its dynamic section [BORROWS].
    const struct LinuxMapped *next; // The next library, or EMBED_NULL [BORROWS].
    const struct LinuxMapped *before;
} LinuxMapped;

typedef struct
{
    int version;
    const LinuxMapped *first;
} LinuxMappedList;

// the value of the entry `kind` of a dynamic section, or 0 where it has none
static embed_u64 linux_dynamic_value(const LinuxDynamic *dynamic, embed_i64 kind)
{
    for (const LinuxDynamic *entry = dynamic; (entry != EMBED_NULL) && (entry->kind != LINUX_DYNAMIC_END); entry += 1)
    {
        if (entry->kind == kind)
        {
            return entry->value;
        }
    }
    return 0u;
}

// The table of the library that the entry `kind` gives, or EMBED_NULL. One loader writes the address in the process into
// the entry. Another leaves the address in the file, which lies below the place of the library
static const void *linux_table(const LinuxMapped *mapped, embed_i64 kind)
{
    const embed_u64 value = linux_dynamic_value(mapped->dynamic, kind);
    // Explicit cast takes the number as the address that it is
    return (value == 0u) ? EMBED_NULL
                         : (const void *)(embed_address)((value < mapped->moved) ? (value + mapped->moved) : value);
}

// the first library in the list of the loader, or EMBED_NULL where the program has no loader
static const LinuxMapped *linux_mapped_first(void)
{
    const LinuxStart *const start = linux_start();
    // Explicit cast reads the headers of the program that the kernel gave
    const LinuxHeader *const headers = (const LinuxHeader *)start->segments;
    embed_u64 moved = 0u;
    const LinuxDynamic *dynamic = EMBED_NULL;
    for (unsigned long at = 0UL; (headers != EMBED_NULL) && (at < start->segment_count); at += 1UL)
    {
        // The headers name their own place first, and the difference is the move of the program
        if (headers[at].type == LINUX_SEGMENT_HEADERS)
        {
            moved = (embed_u64)(embed_address)headers - headers[at].address;
        }
        else if (headers[at].type == LINUX_SEGMENT_DYNAMIC)
        {
            // Explicit cast takes the number as the address of the section in the process
            dynamic = (const LinuxDynamic *)(embed_address)(headers[at].address + moved);
        }
        else
        {
            // the search reads no other segment
        }
    }
    // Explicit cast takes the number as the address of the list, which the loader wrote
    const LinuxMappedList *const list =
        (const LinuxMappedList *)(embed_address)linux_dynamic_value(dynamic, LINUX_DYNAMIC_DEBUG);
    return (list != EMBED_NULL) ? list->first : EMBED_NULL;
}

int linux_loader_there(void)
{
    return linux_mapped_first() != EMBED_NULL;
}

static int linux_text_same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = LINUX_NAME_BYTES) != 0;
}

void *kernel_library_opened(const char *name)
{
    for (const LinuxMapped *mapped = linux_mapped_first(); mapped != EMBED_NULL; mapped = mapped->next)
    {
        const char *const strings = (const char *)linux_table(mapped, LINUX_DYNAMIC_STRINGS);
        const embed_u64 own = linux_dynamic_value(mapped->dynamic, LINUX_DYNAMIC_NAME);
        if ((strings != EMBED_NULL) && (own != 0u) && linux_text_same(strings + own, name))
        {
            // Explicit casts give the record as the handle of the library, which no caller writes through
            return (void *)(embed_address)mapped;
        }
    }
    return EMBED_NULL;
}

// The number of `name` in the table of names of a library: each byte of the name is one step of it
static embed_u32 linux_name_number(const char *name)
{
    embed_u32 number = 5381u;
    for (const unsigned char *byte = (const unsigned char *)name; *byte != 0u; byte += 1)
    {
        number = (number * 33u) + *byte;
    }
    return number;
}

void *kernel_library_symbol(void *library, const char *name)
{
    const LinuxMapped *const mapped = (const LinuxMapped *)library;
    if (mapped == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    const char *const strings = (const char *)linux_table(mapped, LINUX_DYNAMIC_STRINGS);
    const LinuxSymbol *const symbols = (const LinuxSymbol *)linux_table(mapped, LINUX_DYNAMIC_SYMBOLS);
    const embed_u16 *const versions = (const embed_u16 *)linux_table(mapped, LINUX_DYNAMIC_VERSIONS);
    const embed_u32 *const table = (const embed_u32 *)linux_table(mapped, LINUX_DYNAMIC_HASH);
    if ((strings == EMBED_NULL) || (symbols == EMBED_NULL) || (table == EMBED_NULL) || (table[0] == 0u))
    {
        return EMBED_NULL;
    }
    // The table: the count of the lists, the first name in it, the words of 64 bits of its filter, and a shift. The filter
    // follows, then the start of each list, then the number of each name. The low bit of a number ends its list
    const embed_u32 *const starts = table + 4u + (2u * (embed_word)table[2]);
    const embed_u32 *const numbers = starts + table[0];
    const embed_u32 number = linux_name_number(name);
    embed_u32 at = starts[number % table[0]];
    if (at < table[1])
    {
        return EMBED_NULL;
    }
    for (;; at += 1u)
    {
        const embed_u32 found = numbers[at - table[1]];
        const LinuxSymbol *const symbol = &symbols[at];
        // A name with no section is one that the library asks for, and a hidden version is not the one of the name alone
        if (((found | 1u) == (number | 1u)) && (symbol->section != 0u) &&
            ((versions == EMBED_NULL) || ((versions[at] & LINUX_VERSION_HIDDEN) == 0u)) &&
            ((symbol->info & 15u) != LINUX_SYMBOL_INDIRECT) && linux_text_same(strings + symbol->name, name))
        {
            // Explicit cast takes the number as the address of the name in the process
            return (void *)(embed_address)(symbol->value + mapped->moved);
        }
        if ((found & 1u) != 0u)
        {
            return EMBED_NULL;
        }
    }
}

// the loader of the system keeps each library of the link until the process ends
void kernel_library_closed(void *library)
{
    (void)library;
}

#endif
