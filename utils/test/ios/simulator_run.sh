#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# simulator_run.sh: one program of iOS run in the simulator, in the folder of the caller. Its output, its errors and its
# code are those of the program. ios_suites.sh gives the device in ORIOR_IOS_DEVICE. It gives
# the program that starts the other one in ORIOR_IOS_START.
#
#     utils/test/ios/simulator_run.sh PROGRAM [WORD...]
set -u
program="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
shift
# simctl gives the program each variable that has this start, and no other one
while IFS= read -r name; do
    export "SIMCTL_CHILD_$name=${!name}"
done < <(compgen -e | grep -E '^(ORIOR_|GIT_CONFIG_)')
export SIMCTL_CHILD_PATH="$PATH"
exec xcrun simctl spawn "$ORIOR_IOS_DEVICE" "$ORIOR_IOS_START" "$PWD" "$program" "$@"
