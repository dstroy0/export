#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Builds device_host_check and runs the host side of the device on a machine with no device (device_host_check.cpp). The
# .cu files compile here as C++ for the processor of the host, as ruleset_flat_check.sh compiles others.
#
#     utils/test/includes/platform/device_host_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$TOP/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
OUT="$BASE/build/device_host_check"
rm -rf "$OUT"
mkdir -p "$OUT/bare"
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"
source "$BASE/utils/test/support/fault_calls.sh"

# nvcc gives the two numbers of its toolkit, which name the libraries of the compiler and the linker of the device
WORDS=("${PLATFORM_LINUX_WORDS[@]+"${PLATFORM_LINUX_WORDS[@]}"}" -O2 -Wall -Wextra "${EXACT_TYPES_FLAGS[@]}" -fno-lto)
OBJECTS=()
for source in "$TOP"/includes/platform/platform_device.cu "$BASE"/includes/formats/stack/stack.cu \
    "$HERE"/device_host_check.cpp; do
    object="$OUT/$(basename "$source").o"
    cc -x c++ -std=c++20 -fno-exceptions -fno-rtti -fno-threadsafe-statics -Wno-missing-field-initializers \
        -Wno-missing-designated-field-initializers \
        -D__CUDACC_VER_MAJOR__=12 -D__CUDACC_VER_MINOR__=6 "${WORDS[@]}" -I "$BASE/utils/test/support" -I "$BASE" \
        -c -o "$object" "$source" || { echo "  build failed: $source did not compile"; exit 2; }
    OBJECTS+=("$object")
done
cc -std=c11 "${WORDS[@]}" -o "$OUT/device_host_check" "$TOP/includes/platform/platform_device_defaults.c" \
    "$BASE/includes/formats/stack/stack.c" "${EXACT_TYPES_PLATFORM_PROGRAM[@]}" "${FAULT_WORDS[@]}" \
    -Xlinker --wrap=platform_library_opened -Xlinker --wrap=platform_library_symbol -Xlinker --wrap=platform_at_close \
    -x none "${OBJECTS[@]}" || { echo "  build failed: device_host_check did not link"; exit 2; }

# the cubin that the platform loads beside the program. The driver of the check reads none of its bytes
printf 'cubin' > "$OUT/device_host_check.sm_86.cubin"
# a .stack is its bytes an element, 2, in the last word of its head, after its four extents. Each lane is 2 bytes
CHECK="$OUT/device_host_check"
# stacked FILE EXTENT EXTENT EXTENT EXTENT LANES: a .stack of the extents, with LANES lanes of 257 times their place
stacked()
{
    local file="$1" at word
    shift
    : > "$file"
    for word in "$1" "$2" "$3" "$4" 2; do
        printf "\\x$(printf %02x $((word & 255)))\\x$(printf %02x $(((word >> 8) & 255)))" >> "$file"
        printf "\\x$(printf %02x $(((word >> 16) & 255)))\\x$(printf %02x $(((word >> 24) & 255)))" >> "$file"
    done
    for ((at = 0; at < $5; at += 1)); do
        printf "\\x$(printf %02x "$at")\\x$(printf %02x "$at")" >> "$file"
    done
}
stacked "$OUT/whole.stack" 1 2 3 4 24
stacked "$OUT/short.stack" 1 2 3 4 23
stacked "$OUT/wraps.stack" 65536 65536 65536 65536 0
head -c 19 "$OUT/whole.stack" > "$OUT/cut.stack"

status=0
"$CHECK" walk "$OUT/whole.stack" 2> "$OUT/notes.txt" || status=1
"$CHECK" refuse "$OUT/none.stack" "$OUT/cut.stack" "$OUT/short.stack" "$OUT/wraps.stack" 2>> "$OUT/notes.txt" || status=1
for given in whole bare part refused none; do
    "$CHECK" toolkit "$given" 2>> "$OUT/notes.txt" || status=1
done
mkdir -p "$OUT/home"
CYCLE_CACHE="$OUT/named" "$CHECK" cache named "$OUT/named" 2>> "$OUT/notes.txt" || status=1
mkdir -p "$OUT/xdg"
CYCLE_CACHE="" XDG_CACHE_HOME="$OUT/xdg" "$CHECK" cache user "$OUT/xdg/cycle" 2>> "$OUT/notes.txt" || status=1
XDG_CACHE_HOME="" HOME="$OUT/home" "$CHECK" cache home "$OUT/home/.cache/cycle" 2>> "$OUT/notes.txt" || status=1
env -u CYCLE_CACHE -u XDG_CACHE_HOME -u HOME "$CHECK" cache none none 2>> "$OUT/notes.txt" || status=1
CYCLE_CACHE="$OUT/named" "$CHECK" changed "$(ls "$OUT"/named/*.image | head -n 1)" 2>> "$OUT/notes.txt" || status=1
# the same program with no cubin beside it
cp "$CHECK" "$OUT/bare/device_host_check"
"$OUT/bare/device_host_check" cubin 2>> "$OUT/notes.txt" || status=1
: > "$OUT/bare/device_host_check.sm_86.cubin"
"$OUT/bare/device_host_check" cubin 2>> "$OUT/notes.txt" || status=1
exit "$status"
