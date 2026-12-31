#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# linux_library.sh: the platform linked as a shared library of Linux, and a program with the entry of the system that loads
# it. It exits with 1 where the library needs another library, where it leaves a name with no definition, or where the
# program fails.
#
#     utils/test/linux_library/linux_library.sh
set -u
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
HERE="$TOP/utils/test/linux_library"
CC="${CC:-clang}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
# the objects of a shared library are apart from those of a program, and each has code for any address
BUILD_SUFFIX=-shared
SANITIZE_WORDS=(-fPIC)
source "$TOP/includes/program/build_parts/library.sh"
source "$TOP/includes/program/build_parts/compile_objects.sh"
HOST="$(uname -m)-unknown-linux-gnu"
OUT="$TOP/build/linux_library/$HOST"
mkdir -p "$OUT"

# the calls of the platform into the system, and the job ring that the program shares its state through. The start of a
# program, its process stage and its boxes stay out
POSIX="$TOP/includes/platform/posix"
SOURCES=("$TOP"/includes/platform/platform_{carcer,pool,file,shared}.c "$POSIX/platform_posix.c"
    "$POSIX"/posix_{kernel_shared,zone,resolver}.c "$POSIX/linux/platform_linux.c"
    "$POSIX"/linux/linux_{calls,process_calls,socket_calls,terminal_calls,loader,library}.c
    "$TOP/includes/base/job_ring/job_ring.c" "$TOP/includes/base/system_calls/wake.c")
atomic_words_of "$HOST"
WORDS=("$CC" -std=c11 -O2 -g -c -fPIC -ftls-model=initial-exec -fno-math-errno -fno-stack-protector "${MMGR_LIBRARY_WORDS[@]}" ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"})
compile_objects "$OUT/objects" "${SOURCES[@]}" || exit 1
mmgr_built "$HOST"
# The cellblock of platform_carcer.c takes the place of the one of MMgr, whose objects thus go in as an archive
archived "$OUT/libmmgr.a" "${MMGR_OBJECTS[@]}" || exit 1
# MMgr's string shim defines memcpy and its like for the library alone, and the link hides them from the program
printf '{ local: mem*; str*; __ehdr_start; };\n' > "$OUT/names.map"
"$CC" -shared -nostdlib -o "$OUT/libplatform.so" "${OBJECTS[@]}" "$OUT/libmmgr.a" -Wl,-z,defs \
    -Wl,--version-script="$OUT/names.map" || { echo "  the library did not link"; exit 1; }
if readelf -d "$OUT/libplatform.so" | grep NEEDED || nm -D --undefined-only "$OUT/libplatform.so" | grep .; then
    echo "  the library needs what the lines above name"
    exit 1
fi
if nm -D --defined-only "$OUT/libplatform.so" | grep -wE 'mem(cpy|set|move|cmp)|str[a-z]+|_start'; then
    echo "  the library gives the program a name of the C library"
    exit 1
fi
"$CC" -std=c11 -O2 "${MMGR_LIBRARY_WORDS[@]}" -o "$OUT/host" "$HERE/linux_library_host.c" -L "$OUT" -lplatform \
    -Wl,-rpath,"$OUT" || { echo "  the program did not link"; exit 1; }
LINUX_LIBRARY_WORD=given timeout 60 "$OUT/host"
CODE=$?
echo "linux library: the program exits with $CODE"
[ "$CODE" -eq 0 ]
