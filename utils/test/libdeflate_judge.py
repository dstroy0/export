# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""The streams that the suite test_deflate_libdeflate leaves, compared with those of the library libdeflate.

python utils/test/libdeflate_judge.py [FOLDER]

FOLDER has the input deflate_steady.bin and a zlib stream of it for each level from 10 to 12. The system has the
library. The exit is 1 where a stream differs from that of the library."""
import ctypes
import os
import sys


def library():
    """The library, with the types of the calls that the comparison makes."""
    found = ctypes.CDLL("libdeflate.so.0")
    found.libdeflate_alloc_compressor.restype = ctypes.c_void_p
    found.libdeflate_free_compressor.argtypes = [ctypes.c_void_p]
    found.libdeflate_zlib_compress.restype = ctypes.c_size_t
    found.libdeflate_zlib_compress.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
    return found


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join("build", "cli_unit")
    libdeflate = library()
    with open(os.path.join(folder, "deflate_steady.bin"), "rb") as source:
        data = source.read()
    room = ctypes.create_string_buffer(len(data))
    differ = 0
    for level in (10, 11, 12):
        with open(os.path.join(folder, "deflate_steady.%d" % level), "rb") as source:
            written = source.read()
        compressor = libdeflate.libdeflate_alloc_compressor(level)
        size = libdeflate.libdeflate_zlib_compress(compressor, data, len(data), room, len(data))
        libdeflate.libdeflate_free_compressor(compressor)
        same = room.raw[:size] == written
        differ += 0 if same else 1
        print("level %d: %d bytes, %d of libdeflate, %s" % (level, len(written), size, "the same" if same else "DIFFERENT"))
    return 1 if differ else 0


if __name__ == "__main__":
    sys.exit(main())
