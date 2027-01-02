#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# suite_library.sh: builds the library that the Unity suites of a repository link, into
# build/suites/<machine>/libsuites.a. The library has the sources of export, MMgr and the message catalogs. It has the
# sources of base and of window where the repository has them. harness_unity.py links each suite with it.
#
#     utils/test/support/suite_library.sh <top of the repository>
#
# With ORIOR_COVERAGE=1 the library has the counters of gcov, and it goes into build/suites/<machine>-coverage.
#
# On Linux, three variables build the library for another processor, into build/suites/<target>. ORIOR_SUITES_TARGET is the
# target, such as powerpc64le-unknown-linux-gnu. ORIOR_SUITES_HEADERS is the folder of the headers of the kernel for it.
# ORIOR_SUITES_EMULATOR is the program that runs a program of the target, such as qemu-ppc64le-static. On macOS, the first
# and the last of them build the library for iOS and run it in the simulator (utils/test/ios/ios_suites.sh).
set -u
TOP="$(cd "${1:-.}" && pwd)"
SUPPORT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC="${CC:-clang}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)}"
source "$SUPPORT/../../../includes/program/build_parts/library.sh"
source "$SUPPORT/../../../includes/program/build_parts/lto_words.sh"
source "$SUPPORT/../../../includes/program/build_parts/compile_objects.sh"

# the folder of the part `name`: the repository itself, or its dep. Nothing where it has neither
part_of() {
    if [[ -e "$TOP/$2" ]]; then
        printf '%s\n' "$TOP"
    elif [[ -e "$TOP/deps/$1/$2" ]]; then
        printf '%s\n' "$TOP/deps/$1"
    fi
}

export_sources_found
SOURCES=("${EXPORT_SOURCES[@]}")
# A repository with sources of its own in the library lists them in utils/test/support/suite_sources.sh. That file adds to
# SOURCES and to MMGR_LIBRARY_WORDS. It puts each folder of messages in SUITE_MESSAGES
SUITE_MESSAGES=()
BASE="$(part_of base includes/program/build_parts/base_sources.sh)"
if [[ -n "$BASE" ]]; then
    source "$BASE/includes/program/build_parts/base_sources.sh"
    base_sources_found
    SOURCES+=("${BASE_SOURCES[@]}")
    MMGR_LIBRARY_WORDS+=(-I "$BASE/includes")
    # the suites of base run in a repository that has base as a dep, and they need the sources that base lists for them
    if [[ "$BASE" != "$TOP" && -f "$BASE/utils/test/support/suite_sources.sh" ]]; then
        source "$BASE/utils/test/support/suite_sources.sh"
    fi
fi
WINDOW="$(part_of window includes/window/window_sources.sh)"
if [[ -n "$WINDOW" ]]; then
    source "$WINDOW/includes/window/window_sources.sh"
    window_sources_found
    SOURCES+=("${WINDOW_SOURCES[@]}")
    MMGR_LIBRARY_WORDS+=(-I "$WINDOW/includes")
fi
if [[ -f "$TOP/utils/test/support/suite_sources.sh" ]]; then
    source "$TOP/utils/test/support/suite_sources.sh"
fi

LIBRARY_WORDS=()
case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*)
        HOST="x86_64-pc-windows-msvc"
        SUFFIX=".exe"
        LIBRARIES=(-lws2_32 -lsynchronization -lsecur32 -lcrypt32 -lshell32 -ladvapi32 -luser32 -lole32 -luuid) ;;
    Darwin)
        HOST="$(uname -m)-apple-darwin"
        SUFFIX=""
        LIBRARIES=(-lpthread -lm -framework CoreServices -framework Security)
        # iOS has no CoreServices of this kind, and a library for it needs none
        [[ -z "${ORIOR_SUITES_TARGET:-}" ]] || LIBRARIES=(-lpthread -lm) ;;
    # a program of Linux is static with no C library: linux_runtime.c gives its entry
    *)
        HOST="$(uname -m)-unknown-linux-gnu"
        SUFFIX=""
        LIBRARIES=(-nostdlib -static)
        LIBRARY_WORDS=(-fno-math-errno) ;;
esac
# A library for another processor has no link-time optimization. A program of the target, the bundler among them, runs
# under the emulator
if [[ -n "${ORIOR_SUITES_TARGET:-}" ]]; then
    HOST="$ORIOR_SUITES_TARGET"
    target_words_of "$HOST"
    LTO_WORDS=(${TARGET_WORDS[@]+"${TARGET_WORDS[@]}"})
    LINK_WORDS=(${TARGET_WORDS[@]+"${TARGET_WORDS[@]}"} $(printf '%s\n' "${LINK_WORDS[@]}" | grep '^-fuse-ld=' || true))
    [[ -z "${ORIOR_SUITES_HEADERS:-}" ]] || LIBRARY_WORDS+=(-isystem "$ORIOR_SUITES_HEADERS")
    BUNDLER_EMULATOR="${ORIOR_SUITES_EMULATOR:-}"
    BUILD_SUFFIX=-suites
fi
vector_words_of "$HOST"
atomic_words_of "$HOST"
WORDS=("$CC" "--target=$HOST" -std=c11 -O2 -g -c "${MMGR_LIBRARY_WORDS[@]}" ${VECTOR_WORDS[@]+"${VECTOR_WORDS[@]}"}
       ${LTO_WORDS[@]+"${LTO_WORDS[@]}"} ${ATOMIC_WORDS[@]+"${ATOMIC_WORDS[@]}"} ${LIBRARY_WORDS[@]+"${LIBRARY_WORDS[@]}"})
ENTRY_WORDS=()
OUT="$TOP/build/suites/$HOST"
COVERAGE_OBJECTS=()
if [[ -n "${ORIOR_COVERAGE:-}" ]]; then
    OUT="$OUT-coverage"
    # the objects of MMgr are no bitcode either, since the linker of a suite with counters can lack LTO
    LTO_WORDS=()
    BUILD_SUFFIX=-coverage
    # with no C library, the counts of a program of Linux go to their files through linux_gcov.c, which counts nothing
    if [[ "$HOST" == *-linux-* ]]; then
        WORDS+=(-O1 -fno-lto)
        compile_objects "$OUT/counters_objects" "$SUPPORT/linux_gcov.c" || exit 1
        COVERAGE_OBJECTS=("${OBJECTS[@]}")
    fi
    # Clang takes the later of two words that do not agree. At -O0 a call that no program makes stays, and its function
    # is in no library. The counters go in before the optimizer runs. With the marks of the life of a local,
    # each early return gets a switch of the compiler. One side of it never runs (coverage_words of harness_unity.py)
    WORDS+=(-O1 -fno-lto --coverage -fprofile-update=atomic -Xclang -disable-lifetime-markers)
fi

mkdir -p "$OUT/bundle"
# Unity's output and its jump are in the library, and each suite takes them from there
compile_objects "$OUT/objects" "${SOURCES[@]}" "$EXPORT_TOP/includes/platform/platform_carcer.c" "$SUPPORT/suite_jump.c" || exit 1
mmgr_built "$HOST"
LIBRARY_OBJECTS=("${OBJECTS[@]}" "${MMGR_OBJECTS[@]}" ${COVERAGE_OBJECTS[@]+"${COVERAGE_OBJECTS[@]}"})
archived "$OUT/bundle/library.a" "${LIBRARY_OBJECTS[@]}" || { echo "  build failed: the library was not archived"; exit 1; }
bundler_linked "$OUT/bundle/library_bundle$SUFFIX" "$OUT/bundle/library.a" \
    "$EXPORT_TOP/includes/program/bundle/library_bundle.c" || { echo "  build failed: the bundler did not link"; exit 1; }
library_bundled "$OUT/bundle/library_bundle$SUFFIX" "$OUT/library_bundled.c" "$SUPPORT/commands.json" "$SUPPORT/release_notes.md" \
    ${SUITE_MESSAGES[@]+"${SUITE_MESSAGES[@]}"} ||
    { echo "  build failed: the bundler did not write library_bundled.c"; exit 1; }
compile_objects "$OUT/bundled_objects" "$OUT/library_bundled.c" || exit 1
archived "$OUT/libsuites.a" "${OBJECTS[@]}" "${LIBRARY_OBJECTS[@]}" || { echo "  build failed: the library was not archived"; exit 1; }
echo "  built ${OUT#"$TOP/"}/libsuites.a"
