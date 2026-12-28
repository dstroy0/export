#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# compile_alone.sh: every source of export compiled for this machine with nothing beside it but its deps. It exits with 1
# where a source does not compile.
#
#     utils/test/compile_alone.sh
set -u
TOP="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CC="${CC:-clang}"
source "$TOP/includes/program/build_parts/library.sh"
export_sources_found
case "$(uname -s)" in
    MINGW* | MSYS* | CYGWIN*) TARGET="--target=x86_64-pc-windows-msvc" ;;
    *) TARGET="" ;;
esac
OUT="$TOP/build/compile_alone"
mkdir -p "$OUT"
rm -f "$OUT"/log.*
# each compiler writes a log of its own, and two of them do not mix their lines
LANES="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)"
cd "$TOP" || exit 1
printf '%s\0' "${EXPORT_SOURCES[@]#"$TOP/"}" |
    xargs -0 -P "$LANES" -n 4 bash -c '"$@" > "$0/log.$$" 2>&1' "$OUT" "$CC" ${TARGET:+"$TARGET"} -std=c11 -fsyntax-only -Wall -Wextra "${MMGR_LIBRARY_WORDS[@]}"
CODE=$?
cat "$OUT"/log.[0-9]* > "$OUT/log.txt"
grep -E 'error:' "$OUT/log.txt" | sort | uniq | head -40
echo "compile alone: ${#EXPORT_SOURCES[@]} sources, $(grep -c 'error:' "$OUT/log.txt") errors, $(grep -c 'warning:' "$OUT/log.txt") warnings"
[ "$CODE" -eq 0 ]
