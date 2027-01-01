#!/usr/bin/env python3
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""
playstation_host.py - a host for a program of PlayStation 4 or 5, on any machine.

The host is the libkernel of the program. Each name of libkernel in the image is a trap with the name after it, and
harness_consoles.py makes them. The host answers each with the records and the errors of FreeBSD 9 and 11. It refuses a call that has another form (console_host.py has the memory, the threads and the clock).

    utils/test/consoles/playstation_host.py IMAGE [--seed N]

The answer is the code that the program ends with, and 125 where the host refused something.
"""
import struct
import sys

from console_host import ConsoleHost, Refused, Thread, need, ran
from elftools.elf.elffile import ELFFile
from unicorn import UC_ARCH_X86, UC_HOOK_INSN, UC_MODE_64, Uc, UcError
from unicorn.x86_const import (UC_X86_INS_SYSCALL, UC_X86_REG_FS_BASE, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_R10, UC_X86_REG_RAX,
                               UC_X86_REG_RDI, UC_X86_REG_RDX, UC_X86_REG_RIP, UC_X86_REG_RSI, UC_X86_REG_RSP)

IMAGE, STACKS, LOCALS, TRAPS, HEAP = 0x400000, 0x20000000, 0x30000000, 0x38000000, 0x40000000
STACK_BYTES, LOCAL_BYTES, THREADS_MOST = 0x40000, 0x4000, 400
RETURN, THREAD_RETURN = TRAPS + 0x800, TRAPS + 0x100
PAGE_BYTES, HEAP_PAGES = 0x4000, 0x1000
DAY = 1798675200
ARGUMENTS = (UC_X86_REG_RDI, UC_X86_REG_RSI, UC_X86_REG_RDX, UC_X86_REG_R10, UC_X86_REG_R8, UC_X86_REG_R9)
NOT_THERE, ACCESS, THERE, NOT_FOLDER, FOLDER, WRONG, NOT_EMPTY, BAD, NO_MEMORY, TIMED_OUT, LONG = 2, 13, 17, 20, 21, 22, 66, 9, 12, 60, 63
READS, WRITES, APPENDS, MAKES, CUTS, ALONE, FOLDERS, CLOSES = 0, 1, 8, 0x200, 0x400, 0x800, 0x20000, 0x100000


def signed(value, bits=64):
    value &= (1 << bits) - 1
    return value - (1 << bits) if value >> (bits - 1) else value


class Failed(Exception):
    """A call that answers -1 with an error."""


class Open:
    def __init__(self, path, flags):
        self.path, self.flags, self.at = path, flags, 0


class PlaystationHost(ConsoleHost):
    PC, SP, RESULT = UC_X86_REG_RIP, UC_X86_REG_RSP, UC_X86_REG_RAX
    IMAGE, RETURN, SECOND = 0, RETURN, 1000000000

    def __init__(self, options):
        super().__init__(options, Uc(UC_ARCH_X86, UC_MODE_64))
        self.image_mapped()
        with open(options.image, "rb") as handle:
            image = ELFFile(handle)
            self.main = image.get_section_by_name(".symtab").get_symbol_by_name("main")[0]["st_value"]
            part = next(image.iter_segments("PT_TLS"), None)
            self.storage = (part.data(), part["p_memsz"], part["p_align"]) if part else (b"", 0, 1)
        self.mapped(STACKS, STACK_BYTES * THREADS_MOST, 3)
        self.mapped(LOCALS, LOCAL_BYTES * THREADS_MOST, 3)
        self.mapped(TRAPS, 0x1000, 5)
        # a thread whose work returns comes to this trap
        self.write(THREAD_RETURN, b"\x0F\x05\xC3thread_returned\0")
        self.mapped(HEAP, PAGE_BYTES * HEAP_PAGES, 0)
        self.pages, self.attributes, self.descriptors = [False] * HEAP_PAGES, {}, {}
        self.machine.hook_add(UC_HOOK_INSN, self.called, None, 1, 0, UC_X86_INS_SYSCALL)

    # ---- threads ----

    def thread(self, entry, argument, detached):
        number = len(self.threads)
        need(number < THREADS_MOST, "too many threads")
        made = Thread(number, LOCALS + LOCAL_BYTES * number + 0x3000, 0, 0)
        made.detached, made.joined, made.error, made.stack = detached, False, LOCALS + LOCAL_BYTES * number, STACKS + STACK_BYTES * number
        # the storage of the thread lies below its block, which points at itself
        data, size, align = self.storage
        self.write(made.handle - ((size + align - 1) & ~(align - 1)), data)
        self.write(made.handle, struct.pack("<Q", made.handle))
        keeps = self.machine.context_save()
        top = made.stack + STACK_BYTES - 0x108
        self.write(top, struct.pack("<Q", THREAD_RETURN if number else RETURN))
        for register in ARGUMENTS:
            self.machine.reg_write(register, 0)
        self.machine.reg_write(UC_X86_REG_RDI, argument)
        self.machine.reg_write(self.PC, entry)
        self.machine.reg_write(self.SP, top)
        self.machine.reg_write(UC_X86_REG_FS_BASE, made.handle)
        made.context, made.state = self.machine.context_save(), "ready"
        self.machine.context_restore(keeps)
        self.threads.append(made)
        return made

    def started(self):
        # the words of the program: its file, and no other
        self.write(TRAPS + 0x900, b"/app0/eboot.bin\0")
        self.write(TRAPS + 0xA00, struct.pack("<QQ", TRAPS + 0x900, 0))
        first = self.thread(self.main, 1, False)
        self.machine.context_restore(first.context)
        self.machine.reg_write(UC_X86_REG_RSI, TRAPS + 0xA00)
        self.machine.reg_write(UC_X86_REG_RDX, TRAPS + 0xA08)
        first.context = self.machine.context_save()

    def thread_taken(self, thread):
        """The context of a thread has each of its registers."""

    def returned(self):
        return self.machine.reg_read(UC_X86_REG_RAX) & 0xFF

    def woken(self, thread, result):
        now = self.machine.context_save()
        self.machine.context_restore(thread.context)
        self.machine.reg_write(UC_X86_REG_RAX, result & 0xFFFFFFFFFFFFFFFF)
        thread.context = self.machine.context_save()
        self.machine.context_restore(now)
        thread.state, thread.waits_word, thread.waits_for, thread.deadline = "ready", None, None, None

    def time_ended(self, thread):
        timed = thread.waits_word is not None
        if timed:
            self.write(thread.error, struct.pack("<i", TIMED_OUT))
        self.woken(thread, -1 if timed else 0)

    def left(self):
        return sum(1 for thread in self.threads if thread.state == "ended" and not thread.detached and not thread.joined) + len(self.attributes)

    # ---- the names of libkernel ----

    def called(self, machine, _):
        try:
            # the name of the call stands behind the trap and its return
            name = self.read(machine.reg_read(self.PC) + 3, 40).split(b"\0")[0].decode(errors="replace")
            call = getattr(self, "do_" + name.strip("_"), None)
            need(call is not None, "the name %s, which the host does not have" % name)
            need(name == "thread_returned" or machine.reg_read(self.SP) % 16 == 8, "%s called on a stack that is not aligned" % name)
            asked = [machine.reg_read(register) for register in ARGUMENTS]
            for register in ARGUMENTS:
                machine.reg_write(register, 0xBAD0BAD0BAD0BAD0)
            try:
                answer = call(*asked)
            except Failed as error:
                self.write(self.now.error, struct.pack("<i", error.args[0]))
                answer = -1
            machine.reg_write(UC_X86_REG_RAX, (answer or 0) & 0xFFFFFFFFFFFFFFFF)
        except (Refused, UcError) as error:
            self.wrong = str(error)
            machine.emu_stop()

    def name_read(self, at):
        text = self.read(at, 1024).split(b"\0")[0].decode()
        if len(text) >= 1023:
            raise Failed(LONG)
        parts = []
        for part in text.split("/"):
            if part == "..":
                del parts[-1:]
            elif part not in ("", "."):
                if len(part) > 255:
                    raise Failed(LONG)
                parts.append(part)
        return "/" + "/".join(parts)

    def entry(self, path):
        """The bytes of a file, or None for a folder. A path with nothing at it fails."""
        if path not in self.files.entries:
            raise Failed(NOT_THERE)
        return self.files.entries[path]

    def made_at(self, path, thing):
        if path in self.files.entries:
            raise Failed(THERE)
        if self.entry(self.files.above(path)) is not None:
            raise Failed(NOT_FOLDER)
        self.files.entries[path] = thing

    def opened(self, descriptor):
        found = self.descriptors.get(signed(descriptor, 32))
        if found is None:
            raise Failed(BAD)
        return found

    def given(self, thing):
        number = next(number for number in range(3, 1000) if number not in self.descriptors)
        self.descriptors[number] = thing
        return number

    def do_error(self, *_):
        return self.now.error

    def do_open(self, path, flags, mode, *_):
        path, flags = self.name_read(path), flags & 0xFFFFFFFF
        need(flags & ~(3 | APPENDS | MAKES | CUTS | ALONE | FOLDERS | CLOSES | 0x100) == 0, "the flags 0x%x of an open" % flags)
        need(flags & CLOSES, "an open with no mark that closes it")
        if flags & MAKES and path not in self.files.entries:
            self.made_at(path, bytearray())
        elif flags & MAKES and flags & ALONE:
            raise Failed(THERE)
        held = self.entry(path)
        if held is None and flags & 3:
            raise Failed(FOLDER)
        if held is not None and flags & FOLDERS:
            raise Failed(NOT_FOLDER)
        if flags & CUTS and flags & 3:
            del held[:]
        return self.given(Open(path, flags))

    def do_close(self, descriptor, *_):
        self.opened(descriptor)
        del self.descriptors[signed(descriptor, 32)]

    def do_dup(self, descriptor, *_):
        return self.given(self.opened(descriptor))

    def do_fcntl(self, descriptor, command, *_):
        need(command & 0xFFFFFFFF == 2, "the command %d of fcntl" % command)
        self.opened(descriptor)

    def bytes_of(self, descriptor, writes):
        found = self.opened(descriptor)
        if (found.flags & 3) == (READS if writes else WRITES):
            raise Failed(BAD)
        held = self.files.entries[found.path]
        if held is None:
            raise Failed(FOLDER)
        return found, held

    def do_pread(self, descriptor, to, count, at, *_):
        _, held = self.bytes_of(descriptor, False)
        data = bytes(held[signed(at):signed(at) + count])
        self.write(to, data)
        return len(data)

    def do_read(self, descriptor, to, count, *_):
        found = self.opened(descriptor)
        got = self.do_pread(descriptor, to, count, found.at)
        found.at += got
        return got

    def do_pwrite(self, descriptor, source, count, at, *_):
        _, held = self.bytes_of(descriptor, True)
        held.extend(b"\0" * max(0, at - len(held)))
        held[at:at + count] = self.read(source, count)
        return count

    def do_write(self, descriptor, source, count, *_):
        if signed(descriptor, 32) in (1, 2):
            self.text += self.read(source, count)
            return count
        found, held = self.bytes_of(descriptor, True)
        found.at = len(held) if found.flags & APPENDS else found.at
        self.do_pwrite(descriptor, source, count, found.at)
        found.at += count
        return count

    def do_lseek(self, descriptor, offset, whence, *_):
        found = self.opened(descriptor)
        held = self.files.entries[found.path]
        at = signed(offset) + (0, found.at, len(held or b""))[whence & 3]
        if at < 0:
            raise Failed(WRONG)
        found.at = at
        return at

    def do_ftruncate(self, descriptor, length, *_):
        if signed(length) < 0:
            raise Failed(WRONG)
        _, held = self.bytes_of(descriptor, True)
        held[length:] = b"\0" * max(0, length - len(held))

    def do_fsync(self, descriptor, *_):
        self.opened(descriptor)

    def facts(self, path, out):
        held = self.entry(path)
        number = 2 + sorted(self.files.entries).index(path)
        self.write(out, struct.pack("<IIHHIIIqqqqqqqqiIIiqq", 77, number, 0o40755 if held is None else 0o100644, 1, 0, 0, 0,
                                    DAY + 2, 0, DAY + 1, 0, DAY + 1, 0, len(held or b""), 0, 0x4000, 0, 0, 0, DAY, 0))

    def do_stat(self, path, out, *_):
        self.facts(self.name_read(path), out)

    def do_lstat(self, path, out, *_):
        self.facts(self.name_read(path), out)

    def do_fstat(self, descriptor, out, *_):
        self.facts(self.opened(descriptor).path, out)

    def do_mkdir(self, path, *_):
        self.made_at(self.name_read(path), None)

    def do_unlink(self, path, *_):
        path = self.name_read(path)
        if self.entry(path) is None:
            raise Failed(1)
        del self.files.entries[path]

    def do_rmdir(self, path, *_):
        path = self.name_read(path)
        if self.entry(path) is not None:
            raise Failed(NOT_FOLDER)
        if self.files.under(path):
            raise Failed(NOT_EMPTY)
        del self.files.entries[path]

    def do_rename(self, old, new, *_):
        old, new = self.name_read(old), self.name_read(new)
        need(self.entry(old) is not None, "a folder that takes another name")
        self.files.entries[new] = self.files.entries.pop(old)

    def do_getdents(self, descriptor, out, room, *_):
        found = self.opened(descriptor)
        data = b""
        names = [".", ".."] + [name.rsplit("/", 1)[1] for name in self.files.under(found.path)]
        for name in names[found.at:]:
            held = None if name in (".", "..") else self.files.entries[found.path.rstrip("/") + "/" + name]
            size = (8 + len(name) + 1 + 3) & ~3
            if len(data) + size > room & 0xFFFFFFFF:
                break
            data += struct.pack("<IHBB", 9, size, 4 if held is None else 8, len(name)) + name.encode().ljust(size - 8, b"\0")
            found.at += 1
        self.write(out, data)
        return len(data)

    # ---- memory ----

    def do_getpagesize(self, *_):
        return PAGE_BYTES

    def pages_of(self, at, size):
        first, count = (at - HEAP) // PAGE_BYTES, (size + PAGE_BYTES - 1) // PAGE_BYTES
        if at < HEAP or at % PAGE_BYTES or not count or first + count > HEAP_PAGES:
            raise Failed(WRONG)
        return first, count

    def do_mmap(self, at, size, rights, flags, descriptor, offset):
        rights, flags, descriptor = rights & 0xFFFFFFFF, flags & 0xFFFFFFFF, signed(descriptor, 32)
        need(flags & ~0x1013 == 0 and flags & 3 in (1, 2), "the flags 0x%x of a map" % flags)
        need((flags & 0x1000 != 0) == (descriptor == -1), "a map of a file with no file")
        if flags & 0x10:
            first, count = self.pages_of(at, size)
        else:
            count = (size + PAGE_BYTES - 1) // PAGE_BYTES
            first = next((first for first in range(HEAP_PAGES - count + 1) if not any(self.pages[first:first + count])), None) if count <= HEAP_PAGES else None
            if first is None:
                raise Failed(NO_MEMORY)
        at, whole = HEAP + first * PAGE_BYTES, count * PAGE_BYTES
        self.pages[first:first + count] = [True] * count
        self.rights_changed(at, whole, 3)
        self.write(at, b"\0" * whole)
        if descriptor != -1:
            held = self.files.entries[self.opened(descriptor).path]
            self.write(at, bytes(held[offset:offset + size]))
        self.rights_changed(at, whole, rights)
        return at

    def rights_changed(self, at, size, rights):
        end = at + size
        while at < end:
            span = self.span(at)
            stop = min(end, span[1])
            self.rights_set(at, stop - at, rights)
            at = stop

    def do_munmap(self, at, size, *_):
        first, count = self.pages_of(at, size)
        self.pages[first:first + count] = [False] * count
        self.rights_changed(at, count * PAGE_BYTES, 0)

    def do_mprotect(self, at, size, rights, *_):
        first, count = self.pages_of(at, size)
        if not all(self.pages[first:first + count]):
            raise Failed(NO_MEMORY)
        self.rights_changed(at, count * PAGE_BYTES, rights & 0xFFFFFFFF)

    # ---- time and the process ----

    def do_clock_gettime(self, clock, out, *_):
        need(clock & 0xFFFFFFFF in (0, 4), "the clock %d" % clock)
        self.ticks += 50
        seconds, left = divmod(self.ticks, self.SECOND)
        self.write(out, struct.pack("<qq", seconds + (DAY if clock & 0xFFFFFFFF == 0 else 0), left))

    def span_read(self, at):
        seconds, left = struct.unpack("<qq", self.read(at, 16))
        if left < 0 or left >= self.SECOND:
            raise Failed(WRONG)
        return seconds * self.SECOND + left

    def do_nanosleep(self, span, *_):
        self.sleeps(self.span_read(span))

    def do_sysconf(self, name, *_):
        need(name & 0xFFFFFFFF == 58, "the name %d of sysconf" % name)
        return 3

    def do_getpid(self, *_):
        return 31

    def do_exit(self, code, *_):
        self.code = code & 0xFF
        self.machine.emu_stop()

    # ---- threads ----

    def do_sched_yield(self, *_):
        self.machine.emu_stop()

    def do_umtx_op(self, word, operation, value, one, two, *_):
        operation = operation & 0xFFFFFFFF
        need(operation in (2, 3, 15, 16), "the operation %d of umtx" % operation)
        size = 8 if operation in (2, 3) else 4
        need(word % size == 0, "a word at 0x%x" % word)
        if operation in (3, 16):
            for thread in [thread for thread in self.threads if thread.state == "waits" and thread.waits_word == word][:value]:
                self.woken(thread, 0)
            return 0
        need(one == 0, "a time of another form")
        # a word with another value ends the wait at once, with no error
        if int.from_bytes(self.read(word, size), "little") == value & ((1 << (8 * size)) - 1):
            self.sleeps(self.span_read(two) if two else -1, word)
        return 0

    def do_pthread_attr_init(self, out, *_):
        place = TRAPS + 0x10000 + len(self.attributes) + self.random.randrange(1, 1 << 20) * 16
        self.attributes[place] = {"stack": 0x10000, "detached": False}
        self.write(out, struct.pack("<Q", place))

    def attribute(self, at):
        found = self.attributes.get(struct.unpack("<Q", self.read(at, 8))[0])
        need(found is not None, "attributes that no init made")
        return found

    def do_pthread_attr_destroy(self, at, *_):
        self.attribute(at)
        del self.attributes[struct.unpack("<Q", self.read(at, 8))[0]]

    def do_pthread_attr_setstacksize(self, at, size, *_):
        need(size % PAGE_BYTES == 0, "a stack of 0x%x bytes" % size)
        self.attribute(at)["stack"] = size
        return WRONG if size < 0x4000 else 0

    def do_pthread_attr_setdetachstate(self, at, state, *_):
        need(state & 0xFFFFFFFF in (0, 1), "the state %d of a thread" % state)
        self.attribute(at)["detached"] = bool(state & 1)

    def do_pthread_create(self, out, attributes, entry, argument, *_):
        made = self.thread(entry, argument, self.attribute(attributes)["detached"])
        self.write(out, struct.pack("<Q", made.handle))

    def do_pthread_self(self, *_):
        return self.now.handle

    def do_thread_returned(self, *_):
        self.now.state = "ended"
        for thread in self.threads:
            if thread.state == "waits" and thread.waits_for is self.now:
                self.woken(thread, 0)
        self.machine.emu_stop()

    def do_pthread_join(self, handle, answer, *_):
        thread = next((thread for thread in self.threads if thread.handle == handle), None)
        need(thread is not None and not thread.detached and not thread.joined, "a join of a thread that no join can have")
        need(answer == 0, "a join that asks for an answer")
        thread.joined = True
        if thread.state != "ended":
            self.sleeps(-1, None, thread)

    def do_pthread_attr_get_np(self, handle, at, *_):
        thread = next(thread for thread in self.threads if thread.handle == handle)
        self.attribute(at)["place"] = thread.stack

    def do_pthread_attr_getstack(self, at, least, size, *_):
        self.write(least, struct.pack("<Q", self.attribute(at)["place"]))
        self.write(size, struct.pack("<Q", STACK_BYTES))


if __name__ == "__main__":
    sys.exit(ran(PlaystationHost))
