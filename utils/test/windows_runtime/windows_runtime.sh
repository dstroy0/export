#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# windows_runtime.sh: a program of Windows linked with no C runtime, and run. It exits with 1 where the program does not
# link, where it imports a library of a C runtime, or where it fails. A second program keeps the C runtime, and it has to
# link the objects of MMgr too.
#
#     utils/test/windows_runtime/windows_runtime.sh
set -u
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
HERE="$TOP/utils/test/windows_runtime"
CC="${CC:-clang}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
# the target, which a build for another processor names, such as aarch64-pc-windows-msvc
HOST="${ORIOR_WINDOWS_TARGET:-x86_64-pc-windows-msvc}"
OUT="$TOP/build/windows_runtime/$HOST"
mkdir -p "$OUT"

# the platform, and the job ring that the program shares its state through
SOURCES=("$TOP"/includes/platform/platform_{carcer,pool,file,shared,process}.c "$TOP/includes/platform/windows/platform_windows.c"
    "$TOP/includes/base/job_ring/job_ring.c" "$TOP/includes/base/system_calls/wake.c"
    "$HERE/windows_runtime_program.c")

# The program built with the words after `name` in each compile and each link, then run. The map says where a name comes from,
# and the names of a C runtime that it lists are those that the link kept
program_checked() {
    local name="$1" out="$OUT/$1" program imports code
    shift
    mkdir -p "$out"
    program="$out/windows_runtime_program.exe"
    LTO_WORDS=("$@")
    BUILD_SUFFIX="-windows-$name"
    WORDS=("$CC" "--target=$HOST" -std=c11 -O2 -g -c "${MMGR_LIBRARY_WORDS[@]}" "$@")
    compile_objects "$out/objects" "${SOURCES[@]}" || exit 1
    mmgr_built "$HOST"
    windows_runtime_built "$out" || exit 1
    # The cellblock of platform_carcer.c takes the place of the one of MMgr, whose objects thus go in as an archive
    archived "$out/libmmgr.a" "${MMGR_OBJECTS[@]}" || exit 1
    "$CC" "--target=$HOST" "$@" -nostdlib -fuse-ld=lld -Xlinker -NODEFAULTLIB -Xlinker "-MAP:${program%.exe}.map" -o "$program" \
        "${OBJECTS[@]}" "${WINDOWS_RUNTIME_OBJECTS[@]}" "$out/libmmgr.a" \
        -lkernel32 -lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid ||
        { echo "  the program $name did not link"; exit 1; }
    imports="$(llvm-readobj --coff-imports "$program" | sed -n 's/^ *Name: //p' | sort -u)"
    echo "windows runtime: $name imports $(echo $imports)"
    # The imports name a runtime that is a library of the system. The map names each object of one that the link took in
    if { printf '%s\n' "$imports"; cat "${program%.exe}.map"; } | grep -iE 'vcruntime|msvcrt|msvcp|ucrt|libcmt|oldnames|api-ms-win-crt'; then
        echo "  the program $name takes a C runtime"
        exit 1
    fi
    "$program" one $'\u00e9 two'
    code=$?
    echo "windows runtime: $name exits with $code, and 17 is the answer of a whole run"
    [ "$code" -eq 17 ] || exit 1
}
program_checked plain
# the link optimizes the whole program, and its calls of memcpy and __chkstk come after that
program_checked lto -flto=thin -DMMGR_CALL_CHECKS=0
program_checked whole_lto -flto -DMMGR_CALL_CHECKS=0

# A program that keeps the C runtime links the objects of MMgr, whose list defines no name of the runtime. Two definitions
# of one name meet by the order of a link, and thus the names are the check
WORDS=("$CC" "--target=$HOST" -std=c11 -O2 -g -c "${MMGR_LIBRARY_WORDS[@]}")
LTO_WORDS=()
BUILD_SUFFIX="-windows-plain"
mmgr_built "$HOST"
archived "$OUT/libmmgr_alone.a" "${MMGR_OBJECTS[@]}" || exit 1
if llvm-nm --defined-only "$OUT/libmmgr_alone.a" 2> /dev/null | grep -wE '(mem(cpy|move|set|cmp|chr)|str[a-z]+)$'; then
    echo "  the objects of MMgr define the names above, which the C runtime defines too"
    exit 1
fi
"${WORDS[@]}" -o "$OUT/windows_c_runtime_program.o" "$HERE/windows_c_runtime_program.c" || exit 1
"$CC" "--target=$HOST" -fuse-ld=lld -o "$OUT/windows_c_runtime_program.exe" "$OUT/windows_c_runtime_program.o" \
    "$OUT/libmmgr_alone.a" || { echo "  the program with the C runtime did not link"; exit 1; }
"$OUT/windows_c_runtime_program.exe"
CODE=$?
echo "windows runtime: the program that keeps the C runtime exits with $CODE"
[ "$CODE" -eq 0 ]
