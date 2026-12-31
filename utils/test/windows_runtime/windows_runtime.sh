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
HOST=x86_64-pc-windows-msvc
OUT="$TOP/build/windows_runtime"
mkdir -p "$OUT"

# the platform, the job ring that the program shares its state through, and the runtime
SOURCES=("$TOP"/includes/platform/platform_{carcer,pool,file,shared,process}.c "$TOP/includes/platform/windows/platform_windows.c"
    "$EXPORT_WINDOWS_RUNTIME" "$TOP/includes/base/job_ring/job_ring.c" "$TOP/includes/base/system_calls/wake.c"
    "$HERE/windows_runtime_program.c")
WORDS=("$CC" "--target=$HOST" -std=c11 -O2 -g -c "${MMGR_LIBRARY_WORDS[@]}")
compile_objects "$OUT/objects" "${SOURCES[@]}" || exit 1
mmgr_built "$HOST"
# The cellblock of platform_carcer.c takes the place of the one of MMgr, whose objects thus go in as an archive
archived "$OUT/libmmgr.a" "${MMGR_OBJECTS[@]}" "${MMGR_SHIM_OBJECTS[@]}" || exit 1
PROGRAM="$OUT/windows_runtime_program.exe"
"$CC" "--target=$HOST" -nostdlib -fuse-ld=lld -Xlinker -NODEFAULTLIB -Xlinker "-MAP:${PROGRAM%.exe}.map" -o "$PROGRAM" "${OBJECTS[@]}" "$OUT/libmmgr.a" \
    -lkernel32 -lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid ||
    { echo "  the program did not link"; exit 1; }
IMPORTS="$(llvm-readobj --coff-imports "$PROGRAM" | sed -n 's/^ *Name: //p' | sort -u)"
echo "windows runtime: the program imports $(echo $IMPORTS)"
# The imports name a runtime that is a library of the system. The map names each object of one that the link took in
if { printf '%s\n' "$IMPORTS"; cat "${PROGRAM%.exe}.map"; } | grep -iE 'vcruntime|msvcrt|msvcp|ucrt|libcmt|oldnames|api-ms-win-crt'; then
    echo "  the program takes a C runtime"
    exit 1
fi
# the calls that a compiler emits come from the shim
for name in memcpy memmove memset strlen; do
    grep -E " $name(_default)? .*mmgr_string_shim" "${PROGRAM%.exe}.map" > /dev/null || { echo "  the map has no $name of the shim"; exit 1; }
done
"$PROGRAM" one $'\u00e9 two'
CODE=$?
echo "windows runtime: the program exits with $CODE, and 17 is the answer of a whole run"
[ "$CODE" -eq 17 ] || exit 1

# A program that keeps the C runtime links the objects of MMgr, whose list defines no name of the runtime. Two definitions
# of one name meet by the order of a link, and thus the names are the check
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
