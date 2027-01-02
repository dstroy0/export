#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# Holds the words of a link that exact_types_link_words writes (includes/base/exact_types/exact_types.sh). In a shell of
# MSYS, a word that starts with the path of a drive gets the drive as Windows names it. Each other word stays as it is, a
# word with such a path inside it too. On another system every word stays. The check gives the system its name.
#
#     utils/test/includes/base/exact_types/link_words_check.sh
set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TOP="$(cd "$HERE/../../../../.." && pwd)"
# The build of a program of base makes this check: its words and its formats come from base. Base is the repository that has
# export as a dep, or the folder that ORIOR_BASE_TOP names
BASE="$(cd "${ORIOR_BASE_TOP:-$TOP/../..}" && pwd)"
[ -f "$BASE/includes/build_sources.sh" ] || { echo "  no base at $BASE. ORIOR_BASE_TOP names its folder"; exit 2; }
OUT="$BASE/build/link_words_check"
mkdir -p "$OUT"
source "$BASE/utils/tools/toolchain_where.sh"
source "$BASE/includes/build_sources.sh"

checks=0
failed=0
SYSTEM=""
uname() {
    echo "$SYSTEM"
}

# the word $2 in the file for the system $1 must be $3
word_is() {
    SYSTEM="$1"
    exact_types_link_words "$OUT/words.txt" "$2"
    local got
    got="$(cat "$OUT/words.txt")"
    checks=$((checks + 1))
    if [ "$got" != "\"$3\"" ]; then
        failed=$((failed + 1))
        echo "  FAIL  $1: $2 gives $got and not \"$3\""
    fi
}

for system in MINGW64_NT-10.0-26200 MSYS_NT-10.0 CYGWIN_NT-10.0; do
    word_is "$system" /d/work/part.obj d:/work/part.obj
    word_is "$system" /D/a/base/part.obj D:/a/base/part.obj
    word_is "$system" /MANIFESTINPUT:D:/a/tessera/x.manifest /MANIFESTINPUT:D:/a/tessera/x.manifest
    word_is "$system" -L/c/lib -L/c/lib
    word_is "$system" D:/a/part.obj D:/a/part.obj
    word_is "$system" /MANIFEST:EMBED /MANIFEST:EMBED
    word_is "$system" /usr/lib/part.o /usr/lib/part.o
done
word_is Linux /d/work/part.o /d/work/part.o
word_is Linux /usr/lib/part.o /usr/lib/part.o

echo "  link_words_check: $checks checks, $failed failed"
[ "$failed" -eq 0 ]
