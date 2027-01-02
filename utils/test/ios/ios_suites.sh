#!/usr/bin/env bash
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# ios_suites.sh: the Unity suites built for the simulator of iOS and run in it, on a machine with Xcode.
#
#     utils/test/ios/ios_suites.sh [SUITE...]      each suite, or every one
set -u
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$here/../../.." || exit 1
# the oldest iOS that the platform runs on, whose system has a public wait on an address
VERSION=17.4
ORIOR_SUITES_TARGET="$(uname -m)-apple-ios$VERSION-simulator"
SDKROOT="$(xcrun --sdk iphonesimulator --show-sdk-path)" || exit 1
# the first iPhone of the newest iOS that the machine has
ORIOR_IOS_DEVICE="$(xcrun simctl list devices available -j | python3 "$here/simulator_device.py")" || exit 1
ORIOR_IOS_START="$PWD/build/ios_start/simulator_start"
ORIOR_SUITES_EMULATOR="$here/simulator_run.sh"
export ORIOR_SUITES_TARGET SDKROOT ORIOR_IOS_DEVICE ORIOR_IOS_START ORIOR_SUITES_EMULATOR
echo "iOS: $ORIOR_SUITES_TARGET on the device $ORIOR_IOS_DEVICE"
mkdir -p "$(dirname "$ORIOR_IOS_START")"
clang "--target=$ORIOR_SUITES_TARGET" -std=c11 -O2 -o "$ORIOR_IOS_START" "$here/simulator_start.c" || exit 1
xcrun simctl bootstatus "$ORIOR_IOS_DEVICE" -b || exit 1
python3 utils/test/harness.py cli test "$@"
