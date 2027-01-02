# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""The id of the first iPhone of the newest iOS in the list of devices that `simctl list devices available -j` gives on the
standard input."""
import json
import re
import sys

found = []
for runtime, devices in json.load(sys.stdin)["devices"].items():
    version = re.search(r"\.iOS-([0-9-]+)$", runtime)
    found += [([int(part) for part in version.group(1).split("-")], device["udid"]) for device in devices if version and device["name"].startswith("iPhone")]
if not found:
    sys.exit("no iPhone in the simulator of this machine")
newest = max(version for version, _ in found)
print(next(udid for version, udid in found if version == newest))
