/* export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
   SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
   switch.ld: the parts of a program of the Switch for the link (switch_runtime.c). The system loads the code, the constants
   and the data apart. Each of them starts at a page of 4096 bytes, and the entry is the first byte */
OUTPUT_ARCH(aarch64)
ENTRY(_start)
PHDRS
{
    code PT_LOAD FLAGS(5);
    constants PT_LOAD FLAGS(4);
    data PT_LOAD FLAGS(6);
    storage PT_TLS;
    dynamic PT_DYNAMIC;
}
SECTIONS
{
    . = 0;
    switch_image_start = .;
    .text : { KEEP(*(.switch.entry)) *(.text .text.*) } :code
    . = ALIGN(4096);
    .rodata : { *(.rodata .rodata.*) } :constants
    .hash : { *(.hash) } :constants
    .gnu.hash : { *(.gnu.hash) } :constants
    .dynsym : { *(.dynsym) } :constants
    .dynstr : { *(.dynstr) } :constants
    .rela.dyn : { *(.rela.*) } :constants
    . = ALIGN(4096);
    .data : { *(.data .data.*) } :data
    .got : { *(.got) *(.got.plt) } :data
    .init_array : { KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array)) } :data
    .dynamic : { *(.dynamic) } :data :dynamic
    /* The linker places the thread storage by its alignment, and switch_runtime.c lays it at a multiple of 64 */
    . = ALIGN(64);
    switch_storage_start = .;
    .tdata : ALIGN(64) { *(.tdata .tdata.*) } :data :storage
    switch_storage_file_end = switch_storage_start + SIZEOF(.tdata);
    .tbss : ALIGN(64) { *(.tbss .tbss.*) } :data :storage
    switch_storage_end = switch_storage_file_end + (ADDR(.tbss) - (ADDR(.tdata) + SIZEOF(.tdata))) + SIZEOF(.tbss);
    . = ALIGN(16);
    .bss : { switch_clear_start = .; *(.bss .bss.*) *(COMMON) . = ALIGN(16); switch_clear_end = .; } :data
    ASSERT(ALIGNOF(.tdata) <= 64 && ALIGNOF(.tbss) <= 64, "switch_runtime.c lays the thread storage at a multiple of 64")
    /DISCARD/ : { *(.comment) *(.note .note.*) *(.eh_frame*) *(.interp) }
}
