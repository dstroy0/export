# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""The folder of mount_write_check beside a plain folder of the disk. Each call goes to both, and both give one answer.

    mount_write_check.py <mount_write_check> <work folder>
"""

import errno
import mmap
import os
import random
import shutil
import subprocess
import sys
import time

program, work = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
passed = failed = 0


def check(what, holds):
    global passed, failed
    passed += bool(holds)
    failed += not holds
    print("  %s  %s" % ("pass" if holds else "FAIL", what), flush=True)


def refused(call, *errors):
    try:
        call()
    except OSError as error:
        return error.errno in errors
    return False


def served(folder, *words):
    os.makedirs(folder, exist_ok=True)
    process = subprocess.Popen([program, folder, *words], stdout=subprocess.PIPE, text=True)
    for _ in range(200):
        if os.path.ismount(folder):
            return process
        if process.poll() is not None:
            break
        time.sleep(0.02)
    print("  the mount did not come: %s" % process.communicate()[0].strip())
    sys.exit(2)


def ended(process, folder):
    subprocess.run(["fusermount3", "-u", folder], check=True)
    out = process.communicate(timeout=20)[0]
    return process.returncode, out.strip()


def whole(path):
    with open(path, "rb") as file:
        return file.read()


START = bytes((at * 7 + (at >> 8)) & 255 for at in range(100000))
shutil.rmtree(work, ignore_errors=True)
folder, plain = os.path.join(work, "mount"), os.path.join(work, "plain")
os.makedirs(os.path.join(plain, "inner"))

# the read only folder
process = served(folder)
first = os.path.join(folder, "first.bin")
check("a read only folder gives its file", whole(first) == START)
check("it refuses a write, a resize and a new file",
      refused(lambda: open(first, "r+b"), errno.EROFS, errno.EACCES)
      and refused(lambda: os.truncate(first, 5), errno.EROFS, errno.EACCES)
      and refused(lambda: open(os.path.join(folder, "new"), "wb"), errno.EROFS, errno.EACCES)
      and os.stat(first).st_mode & 0o777 == 0o444)
check("it ends with the unmount", ended(process, folder) == (0, "synced 0"))

# the folder with writes, beside a plain one
process = served(folder, "write")
names = ["first.bin", "inner/second.bin"]
for name, content in zip(names, (START, b"")):
    with open(os.path.join(plain, name), "wb") as file:
        file.write(content)
sides = [folder, plain]


def same():
    return all(whole(os.path.join(folder, name)) == whole(os.path.join(plain, name))
               and os.stat(os.path.join(folder, name)).st_size == os.stat(os.path.join(plain, name)).st_size
               for name in names)


# the first file is not ready yet: its open waits, a resize by a path waits, and the rest of the tree answers
begun = time.monotonic()
slow = subprocess.Popen([sys.executable, "-I", "-c", "import os, sys; os.truncate(sys.argv[1], 99999)", os.path.join(folder, names[0])])
time.sleep(0.1)
listed = os.listdir(folder) == ["first.bin", "inner"] and os.stat(os.path.join(folder, names[0])).st_size == 100000
quick = time.monotonic() - begun
os.truncate(os.path.join(plain, names[0]), 99999)
check("a resize waits until its file is ready, and the tree answers meanwhile", listed and quick < 0.38 and slow.wait() == 0
      and time.monotonic() - begun >= 0.38)
begun = time.monotonic()
content = whole(os.path.join(folder, names[1]))
check("an open waits until its file is ready", content == b"" and time.monotonic() - begun >= 0.38)
check("the two folders start the same", same())
draw = random.Random(5)
opened = [[os.open(os.path.join(side, name), os.O_RDWR) for side in sides] for name in names]
holds = True
for step in range(3000):
    both = opened[draw.randrange(2)]
    kind = draw.randrange(10)
    if kind < 5:
        data = draw.randbytes(draw.choice([1, 7, 511, 4096, 4097, 65536, 131072, 200001]))
        at = draw.randrange(1 << 20)
        holds = holds and len({os.pwrite(file, data, at) for file in both}) == 1
    elif kind < 6:
        size = draw.randrange(1 << 20)
        for file in both:
            os.ftruncate(file, size)
    else:
        count, at = draw.randrange(1, 150000), draw.randrange(1 << 20)
        holds = holds and len({os.pread(file, count, at) for file in both}) == 1
    if step % 500 == 499:
        holds = holds and same()
check("3,000 drawn writes, resizes and reads give the same bytes and sizes", holds and same())
for file in opened[0] + opened[1]:
    os.fsync(file)
    os.close(file)

for side in sides:
    with open(os.path.join(side, names[1]), "wb") as file:
        file.write(b"short")
    with open(os.path.join(side, names[1]), "ab") as file:
        file.write(b" and longer")
check("an open that empties the file, then one that appends", same() and whole(os.path.join(folder, names[1])) == b"short and longer")
for side in sides:
    with open(os.path.join(side, names[1]), "r+b") as file:
        file.seek(50000)
        file.write(b"far")
check("the gap before a write past the end reads as 0", same() and whole(os.path.join(folder, names[1]))[16:50000] == bytes(49984))
for side in sides:
    with open(os.path.join(side, names[0]), "r+b") as file, mmap.mmap(file.fileno(), 0) as view:
        view[100:105] = b"MMAPS"
        view.flush()
check("a write through a map of the file", same() and whole(os.path.join(folder, names[0]))[100:105] == b"MMAPS")
for side in sides:
    shutil.copyfile(program, os.path.join(side, names[0]))
    os.utime(os.path.join(side, names[0]), (1, 1))
check("a copy of a whole file over it, and its times set after", same())

target = os.path.join(folder, names[0])
check("no new file, no move, no removal, no new folder and no other mode",
      refused(lambda: open(os.path.join(folder, "new"), "wb"), errno.EPERM)
      and refused(lambda: os.rename(target, os.path.join(folder, "moved")), errno.EPERM)
      and refused(lambda: os.remove(target), errno.EPERM)
      and refused(lambda: os.mkdir(os.path.join(folder, "more")), errno.EPERM)
      and refused(lambda: os.chmod(target, 0o600), errno.EPERM) and same())


def past():
    file = os.open(target, os.O_RDWR)
    try:
        os.pwrite(file, b"x" * 10, 1 << 23)
    finally:
        os.close(file)


check("a write that the program refuses is an error, and the file stays",
      refused(past, errno.EIO) and refused(lambda: os.truncate(target, (1 << 23) + 1), errno.EIO) and same())
code, said = ended(process, folder)
check("the program had each sync that the reader asked for", code == 0 and said in ("synced 2", "synced 3"))
print("  mount_write_check: %d checks, %d failed" % (passed + failed, failed))
sys.exit(1 if failed else 0)
