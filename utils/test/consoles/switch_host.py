#!/usr/bin/env python3
# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""
switch_host.py - a host for a program of the Switch, on any machine.

The host answers each call of the kernel and each message to a service, as https://switchbrew.org/wiki gives them. It
refuses a call or a message that has another form (console_host.py has the memory, the threads and the clock).

    utils/test/consoles/switch_host.py IMAGE [--start loader|system] [--manager short|long] [--seed N] [--words TEXT]

The answer is the code that the program ends with, and 125 where the host refused something.
"""
import struct
import sys

from console_host import PAGE, ConsoleHost, Refused, Thread, need, ran
from unicorn import UC_ARCH_ARM64, UC_HOOK_INSN, UC_HOOK_INTR, UC_MODE_ARM, Uc, UcError
from unicorn.arm64_const import (UC_ARM64_INS_MRS, UC_ARM64_REG_CPACR_EL1, UC_ARM64_REG_PC, UC_ARM64_REG_SP, UC_ARM64_REG_TPIDR_EL0,
                                 UC_ARM64_REG_TPIDRRO_EL0, UC_ARM64_REG_X0, UC_ARM64_REG_X29, UC_ARM64_REG_X30)

IMAGE, STACK, LOCALS, TABLE, HEAP = 0x7100000000, 0x7200000000, 0x7300000000, 0x7400000000, 0x7500000000
RETURN = TABLE + 0x800
STACK_BYTES, MEMORY_BYTES, GIVEN_BYTES = 0x100000, 0x4000000, 0x1810000
TICKS, DAY = 19200000, 1798675200
TIME_ENDED, WORD_OTHER, MEMORY_KEPT, HANDLE_NONE, ARGUMENT_BAD = 0xEA01, 0xFA01, 0xD401, 0xE401, 0xCC01
REGISTERS = [UC_ARM64_REG_X0 + number for number in range(29)] + [UC_ARM64_REG_X29, UC_ARM64_REG_X30]


def fs_result(number):
    return 2 | (number << 9)


class SwitchHost(ConsoleHost):
    PC, SP, RESULT = UC_ARM64_REG_PC, UC_ARM64_REG_SP, UC_ARM64_REG_X0
    IMAGE, RETURN, SECOND, BARE = IMAGE, RETURN, TICKS, b"\xA5"

    def __init__(self, options):
        super().__init__(options, Uc(UC_ARCH_ARM64, UC_MODE_ARM))
        self.handles, self.handle_next, self.heap_bytes = {}, 0x8001, 0
        self.loaded()
        self.machine.hook_add(UC_HOOK_INTR, self.called)
        self.machine.hook_add(UC_HOOK_INSN, self.read_register, None, 1, 0, UC_ARM64_INS_MRS)

    # ---- memory ----

    def loaded(self):
        self.image_mapped()
        # the head of the image names the record of its parts
        place, = struct.unpack("<I", self.read(IMAGE + 4, 4))
        need(self.read(IMAGE + place, 4) == b"MOD0", "the image has no record of its parts")
        self.mapped(STACK, STACK_BYTES, 3)
        self.mapped(LOCALS, 0x20000, 3)
        self.mapped(TABLE, PAGE, 1)

    def changed(self, at, size, rights):
        span = self.span(at)
        if at % PAGE or size % PAGE or not size or rights not in (0, 1, 3):
            return ARGUMENT_BAD
        # one change takes one span of equal rights
        if span is None or at + size > span[1] or not span[3] or span[2] & 4:
            return MEMORY_KEPT
        self.rights_set(at, size, rights)
        return 0

    # ---- threads ----

    def thread_taken(self, thread):
        self.machine.reg_write(UC_ARM64_REG_TPIDRRO_EL0, thread.local)

    def returned(self):
        need(self.machine.reg_read(UC_ARM64_REG_SP) == STACK + STACK_BYTES, "the stack of the loader moved")
        return self.register(0) & 0xFF

    def time_ended(self, thread):
        self.woken(thread, 0 if thread.waits_word is None and thread.waits_for is None else TIME_ENDED)

    def left(self):
        return sum(1 for thing in self.handles.values() if isinstance(thing, Thread) and thing.state == "ended")

    def handle(self, thing):
        number, self.handle_next = self.handle_next, self.handle_next + 0x8001
        self.handles[number] = thing
        return number

    def thread(self, processor, priority):
        made = Thread(len(self.threads), 0, processor, priority)
        made.handle, made.local = self.handle(made), LOCALS + made.number * 0x200
        self.threads.append(made)
        return made

    def found(self, handle, kind):
        thing = self.now if handle == 0xFFFF8000 and kind is Thread else self.handles.get(handle)
        return thing if isinstance(thing, kind) else None

    def register(self, number, value=None):
        if value is None:
            return self.machine.reg_read(REGISTERS[number])
        self.machine.reg_write(REGISTERS[number], value & 0xFFFFFFFFFFFFFFFF)
        return value

    def started(self):
        first = self.thread(0, 0x2C)
        first.state = "ready"
        machine = self.machine
        machine.reg_write(UC_ARM64_REG_CPACR_EL1, 3 << 20)
        machine.reg_write(UC_ARM64_REG_SP, STACK + STACK_BYTES)
        machine.reg_write(UC_ARM64_REG_PC, IMAGE)
        machine.reg_write(UC_ARM64_REG_TPIDRRO_EL0, first.local)
        self.register(1, first.handle)
        if self.options.start == "loader":
            self.mapped(HEAP, GIVEN_BYTES, 3)
            self.write(HEAP, b"\x5A" * GIVEN_BYTES)
            table = struct.pack("<IIQQ", 1, 0, first.handle, 0) + struct.pack("<IIQQ", 3, 0, HEAP, GIVEN_BYTES)
            table += struct.pack("<IIQQ", 5, 0, 0, TABLE + 0x400) + struct.pack("<IIQQ", 0, 0, 0, 0)
            self.write(TABLE, table)
            self.write(TABLE + 0x400, self.options.words.encode() + b"\0")
            self.register(0, TABLE)
            self.register(1, 0xFFFFFFFFFFFFFFFF)
            self.register(30, RETURN)
        first.context = machine.context_save()

    def woken(self, thread, result):
        # the sleeper runs on behind its call, with the result in its first register
        now = self.machine.context_save()
        self.machine.context_restore(thread.context)
        self.register(0, result)
        thread.context = self.machine.context_save()
        self.machine.context_restore(now)
        thread.state, thread.waits_word, thread.waits_for, thread.deadline = "ready", None, None, None

    # ---- the calls of the kernel ----

    def read_register(self, machine, register, place, _):
        if (place.op0, place.op1, place.crn, place.crm, place.op2) == (3, 3, 14, 0, 1):
            self.ticks += 1
            machine.reg_write(register, self.ticks)
            return True
        return False

    def called(self, machine, number, _):
        try:
            # the processor stands behind the instruction, which holds the number of the call
            word, = struct.unpack("<I", self.read(machine.reg_read(UC_ARM64_REG_PC) - 4, 4))
            need(number == 2 and word & 0xFFE0001F == 0xD4000001, "an interrupt %d that is no call" % number)
            call = getattr(self, "call_%02x" % ((word >> 5) & 0xFFFF), None)
            need(call is not None, "the call 0x%02x, which the host does not have" % ((word >> 5) & 0xFFFF))
            asked = [self.register(at) for at in range(6)]
            # a register that a call does not give back has no value after it
            for at in list(range(1, 18)):
                self.register(at, 0xBAD0BAD0BAD0BAD0)
            answer = call(*asked)
            self.register(0, answer if answer is not None else 0)
        except (Refused, UcError) as error:
            self.wrong = str(error)
            machine.emu_stop()

    def call_01(self, _, size, *rest):
        need(self.options.start == "system", "a loader keeps the heap, and the program set it")
        if size % 0x200000 or size > MEMORY_BYTES:
            return 0xCA01
        need(self.heap_bytes == 0, "the heap set twice")
        self.heap_bytes = size
        self.mapped(HEAP, size, 3)
        self.register(1, HEAP)
        return 0

    def call_02(self, at, size, rights, *rest):
        return self.changed(at, size, rights & 0xFFFFFFFF)

    def call_06(self, out, _, at, *rest):
        span = self.span(at)
        if span is None:
            first = max([span[1] for span in self.spans if span[1] <= at], default=0)
            last = min([span[0] for span in self.spans if span[0] > at], default=1 << 39)
            span = [first, last, 0, False]
        self.write(out, struct.pack("<QQIIIIII", span[0], span[1] - span[0], 5 if span[3] else 0, 0, span[2], 0, 0, 0))
        return 0

    def call_07(self, *rest):
        need(self.options.start == "system", "a loader has the program, and it ended the process")
        self.code = 0
        self.machine.emu_stop()

    def call_08(self, _, entry, context, top, priority, processor):
        need(top % 16 == 0, "a stack at 0x%x, which is no multiple of 16" % top)
        processor = processor & 0xFFFFFFFF
        if processor not in (0, 1, 2, 0xFFFFFFFE) or priority & 0xFFFFFFFF > 0x3F:
            return 0xE201
        made = self.thread(processor, priority & 0xFFFFFFFF)
        keeps = self.machine.context_save()
        for at in range(31):
            self.register(at, 0)
        self.register(0, context)
        self.machine.reg_write(UC_ARM64_REG_PC, entry)
        self.machine.reg_write(UC_ARM64_REG_SP, top)
        self.machine.reg_write(UC_ARM64_REG_TPIDR_EL0, 0)
        made.context = self.machine.context_save()
        self.machine.context_restore(keeps)
        self.register(1, made.handle)
        return 0

    def call_09(self, handle, *rest):
        thread = self.found(handle & 0xFFFFFFFF, Thread)
        if thread is None or thread.state != "made":
            return HANDLE_NONE if thread is None else 0xFA01
        thread.state = "ready"
        return 0

    def call_0a(self, *rest):
        self.now.state = "ended"
        for thread in self.threads:
            if thread.state == "waits" and thread.waits_for is self.now:
                self.woken(thread, 0)
        self.machine.emu_stop()

    def call_0b(self, span, *rest):
        span = span - (1 << 64) if span >> 63 else span
        if span > 0:
            self.sleeps(span)
        else:
            self.machine.emu_stop()

    def call_0c(self, _, handle, *rest):
        thread = self.found(handle & 0xFFFFFFFF, Thread)
        if thread is None:
            return HANDLE_NONE
        self.register(1, thread.priority)
        return 0

    def call_0d(self, handle, priority, *rest):
        thread = self.found(handle & 0xFFFFFFFF, Thread)
        if thread is None or priority & 0xFFFFFFFF > 0x3F:
            return HANDLE_NONE if thread is None else 0xE001
        thread.priority = priority & 0xFFFFFFFF
        return 0

    def call_16(self, handle, *rest):
        return 0 if self.handles.pop(handle & 0xFFFFFFFF, None) is not None else HANDLE_NONE

    def call_18(self, _, handles, count, limit, *rest):
        need(count & 0xFFFFFFFF == 1, "a wait for %d handles" % count)
        thread = self.found(struct.unpack("<I", self.read(handles, 4))[0], Thread)
        if thread is None:
            return HANDLE_NONE
        self.register(1, 0)
        if thread.state != "ended":
            self.sleeps(limit - (1 << 64) if limit >> 63 else limit, None, thread)
        return 0

    def call_1f(self, _, name, *rest):
        if self.read(name, 12).split(b"\0")[0] != b"sm:":
            return 0xF201
        self.register(1, self.handle(Session(self, "manager")))
        return 0

    def call_21(self, handle, *rest):
        session = self.found(handle & 0xFFFFFFFF, Session)
        return HANDLE_NONE if session is None else session.asked(self.now.local)

    def call_25(self, _, handle, *rest):
        thread = self.found(handle & 0xFFFFFFFF, Thread)
        if thread is None:
            return HANDLE_NONE
        self.register(1, 0x50 + thread.number)
        return 0

    def call_27(self, text, size, *rest):
        self.text += self.read(text, size)
        return 0

    def call_29(self, _, kind, handle, part, *rest):
        facts = {0: 7, 6: MEMORY_BYTES + 0x1234000, 7: 0x1034000}
        if kind not in facts or handle & 0xFFFFFFFF != 0xFFFF8001 or part != 0:
            return 0xF001 if kind not in facts else HANDLE_NONE
        self.register(1, facts[kind])
        return 0

    def call_34(self, word, kind, value, limit, *rest):
        need(kind & 0xFFFFFFFF == 2 and word % 4 == 0, "a wait of the kind %d at 0x%x" % (kind, word))
        if struct.unpack("<I", self.read(word, 4))[0] != value & 0xFFFFFFFF:
            return WORD_OTHER
        limit = limit - (1 << 64) if limit >> 63 else limit
        if limit == 0:
            return TIME_ENDED
        self.sleeps(limit, word)
        return 0

    def call_35(self, word, kind, _, count, *rest):
        need(kind & 0xFFFFFFFF == 0, "a wake of the kind %d" % kind)
        count = count & 0xFFFFFFFF
        sleepers = [thread for thread in self.threads if thread.state == "waits" and thread.waits_word == word]
        for thread in sleepers if count == 0 or count >> 31 else sleepers[:count]:
            self.woken(thread, 0)
        return 0


class Session:
    """A session with a service, or with one of the things that a service opens."""

    def __init__(self, host, kind, path=None, mode=0):
        self.host, self.kind, self.path, self.mode, self.at, self.known = host, kind, path, mode, 0, False

    def asked(self, place):
        """One message read by the rules of its form, done, and its answer in the same buffer."""
        words = struct.unpack("<64I", self.host.read(place, 256))
        kind, paths, read, written = words[0] & 0xFFFF, (words[0] >> 16) & 15, (words[0] >> 20) & 15, (words[0] >> 24) & 15
        need(words[0] >> 28 == 0 and (words[1] >> 10) & 0x1FFFFF == 0, "parts of a message that this host does not have")
        at, process = 2, False
        if words[1] >> 31:
            need(words[2] == 1, "a message with handles")
            process, at = True, 5
        sent = []
        for number in range(paths):
            low, high = words[at], words[at + 1]
            need(low & 15 == number, "a path with the place of another")
            address = high | ((low >> 12) & 15) << 32 | ((low >> 6) & 7) << 36
            need(low >> 16 == 0x301, "a path of 0x%x bytes" % (low >> 16))
            sent.append(self.path_read(address))
            at += 2
        buffers = []
        for number in range(read + written):
            size, low, marks = words[at:at + 3]
            address = low | (marks >> 28) << 32 | ((marks >> 2) & 7) << 36
            size |= ((marks >> 24) & 15) << 32
            if not self.host.reached(address, size, number >= read):
                return MEMORY_KEPT
            buffers.append((address, size, marks & 3))
            at += 3
        raw = words[1] & 0x3FF
        need(at + raw <= 64, "a message past its buffer")
        if kind == 2:
            self.closed()
            return 0xF601
        if self.kind == "manager" and kind >= 16:
            if self.host.options.manager != "short":
                return 0xF601
            return self.answered(place, 0, *self.manager(kind - 16, struct.pack("<%dI" % raw, *words[at:at + raw]), process), short=kind)
        need(kind == 4, "a message of the kind %d" % kind)
        if self.kind == "manager" and self.host.options.manager == "short":
            return 0xF601
        start = (at + 3) & ~3
        need(words[start] == 0x49434653 and words[start + 1] == 0, "values with another head")
        # the words that the head counts have 16 bytes for the start to move by
        values = struct.pack("<%dI" % (at + raw - start - 4), *words[start + 4:at + raw])
        if self.kind == "manager":
            answer = self.manager(words[start + 2], values, process)
        else:
            answer = getattr(self, "%s_%d" % (self.kind, words[start + 2]), self.none)(values, sent, buffers, process)
        return self.answered(place, 4, *answer)

    def path_read(self, address):
        need(self.host.span(address) is not None, "a path at 0x%x" % address)
        whole = self.host.read(address, 0x301)
        text = whole.split(b"\0")[0]
        need(len(text) < 0x301 and whole[len(text):].strip(b"\0") == b"", "a path with bytes after its end")
        return text.decode()

    def answered(self, place, kind, result, values=b"", opened=None, short=None):
        values += b"\0" * (-len(values) % 4)
        special = struct.pack("<II", 1 << 5, self.host.handle(opened)) if opened is not None else b""
        if short is not None:
            body = struct.pack("<I", result) + values
            head = struct.pack("<II", short, (len(body) // 4) | (0x80000000 if special else 0)) + special + body
        else:
            inner = struct.pack("<IIII", 0x4F434653, 0, result, 0) + (values if result == 0 else b"")
            head = struct.pack("<II", 0, (len(inner) + 16) // 4 | (0x80000000 if special else 0)) + special
            head += b"\0" * (-len(head) % 16) + inner
        # what the answer does not write keeps no old values
        self.host.write(place, head + b"\xEE" * (256 - len(head)))
        return 0

    def none(self, *rest):
        raise Refused("a command that %s does not have here" % self.kind)

    def closed(self):
        if self in self.host.files.open:
            self.host.files.open.remove(self)

    def manager(self, command, values, process):
        if command == 0:
            need(process, "a client with no process")
            self.known = True
            return 0,
        need(command == 1 and self.known, "the command %d of a client that the manager does not know" % command)
        name = values[:8].rstrip(b"\0").decode()
        services = {"fsp-srv": "service", "time:u": "clocks", "csrng": "random"}
        return (0, b"", Session(self.host, services[name])) if name in services else (0xC15, )

    def service_1(self, values, _, __, process):
        need(process and values[:8] == b"\0" * 8, "a client of the files with no process")
        self.known = True
        return 0,

    def service_18(self, *rest):
        need(self.known, "the card asked for before the process said its number")
        return 0, b"", Session(self.host, "card")

    def clocks_0(self, *rest):
        return 0, b"", Session(self.host, "clock")

    def clock_0(self, *rest):
        return 0, struct.pack("<Q", DAY + self.host.ticks // TICKS)

    def random_0(self, _, __, buffers, ___):
        self.host.write(buffers[0][0], self.host.random.randbytes(buffers[0][1]))
        return 0,

    # ---- the card ----

    def placed(self, path, there):
        """The result where the card has nothing at a path that a command needs, or something at one that it makes."""
        entries = self.host.files.entries
        need(path.startswith("/") and "//" not in path and "/./" not in path and "/../" not in path, "the path " + path)
        if there:
            return 0 if path in entries else fs_result(1)
        if path in entries:
            return fs_result(2)
        return 0 if entries.get(self.host.files.above(path), b"") is None else fs_result(1)

    def busy(self, path, writes=True):
        return any(file.path == path and (writes or file.mode & 2) for file in self.host.files.open)

    def card_0(self, values, paths, *rest):
        option, size = struct.unpack("<I4xQ", values[:16])
        result = self.placed(paths[0], False)
        if result == 0:
            need(option == 0, "an option of a file that the program does not use")
            self.host.files.entries[paths[0]] = bytearray(size)
        return result,

    def card_1(self, _, paths, *rest):
        entries = self.host.files.entries
        result = self.placed(paths[0], True) or (fs_result(1) if entries[paths[0]] is None else 0) or (fs_result(7) if self.busy(paths[0]) else 0)
        if result == 0:
            del entries[paths[0]]
        return result,

    def card_2(self, _, paths, *rest):
        result = self.placed(paths[0], False)
        if result == 0:
            self.host.files.entries[paths[0]] = None
        return result,

    def card_3(self, _, paths, *rest):
        entries = self.host.files.entries
        result = self.placed(paths[0], True) or (fs_result(1) if entries[paths[0]] is not None else 0) or (fs_result(8) if self.host.files.under(paths[0]) else 0)
        if result == 0:
            del entries[paths[0]]
        return result,

    def renamed(self, paths, folder):
        entries = self.host.files.entries
        result = self.placed(paths[0], True) or (fs_result(1) if (entries[paths[0]] is None) != folder else 0) or self.placed(paths[1], False)
        result = result or (fs_result(7) if self.busy(paths[0]) else 0)
        if result == 0:
            top = paths[0] + "/"
            for name in [name for name in entries if name == paths[0] or name.startswith(top)]:
                entries[paths[1] + name[len(paths[0]):]] = entries.pop(name)
        return result,

    def card_5(self, _, paths, *rest):
        return self.renamed(paths, False)

    def card_6(self, _, paths, *rest):
        return self.renamed(paths, True)

    def card_7(self, _, paths, *rest):
        result = self.placed(paths[0], True)
        return result, struct.pack("<I", 0 if self.host.files.entries.get(paths[0], b"") is None else 1)

    def card_8(self, values, paths, *rest):
        mode, = struct.unpack("<I", values[:4])
        need(0 < mode < 8, "the mode %d of an open" % mode)
        result = self.placed(paths[0], True) or (fs_result(1) if self.host.files.entries[paths[0]] is None else 0)
        result = result or (fs_result(7) if self.busy(paths[0], bool(mode & 2)) else 0)
        if result:
            return result,
        made = Session(self.host, "file", paths[0], mode)
        self.host.files.open.append(made)
        return 0, b"", made

    def card_9(self, values, paths, *rest):
        need(struct.unpack("<I", values[:4])[0] == 3, "a folder opened for some of its entries")
        result = self.placed(paths[0], True) or (fs_result(1) if self.host.files.entries[paths[0]] is not None else 0)
        return (result, ) if result else (0, b"", Session(self.host, "folder", paths[0]))

    def card_14(self, _, paths, *rest):
        return self.placed(paths[0], True), struct.pack("<QQQB7x", DAY, DAY + 1, DAY + 2, 1)

    # ---- an open file and an open folder ----

    def bytes_held(self):
        return self.host.files.entries[self.path]

    def file_0(self, values, _, buffers, __):
        option, at, count = struct.unpack("<I4xqQ", values[:24])
        need(option == 0 and self.mode & 1 and at >= 0 and count <= buffers[0][1] and buffers[0][2] == 1, "a read of another form")
        data = bytes(self.bytes_held()[at:at + count])
        self.host.write(buffers[0][0], data)
        return 0, struct.pack("<Q", len(data))

    def file_1(self, values, _, buffers, __):
        option, at, count = struct.unpack("<I4xqQ", values[:24])
        need(option == 0 and self.mode & 2 and at >= 0 and count <= buffers[0][1] and buffers[0][2] == 1, "a write of another form")
        held = self.bytes_held()
        if at > len(held) or (at + count > len(held) and not self.mode & 4):
            return 0x307202,
        held[at:at + count] = self.host.read(buffers[0][0], count)
        return 0,

    def file_2(self, *rest):
        return 0,

    def file_3(self, values, *rest):
        size, = struct.unpack("<Q", values[:8])
        held = self.bytes_held()
        held[size:] = b"\0" * max(0, size - len(held))
        return 0,

    def file_4(self, *rest):
        return 0, struct.pack("<Q", len(self.bytes_held()))

    def folder_0(self, _, __, buffers, ___):
        names = self.host.files.under(self.path)[self.at:][:buffers[0][1] // 0x310]
        self.at += len(names)
        data = b""
        for name in names:
            held = self.host.files.entries[name]
            data += name.rsplit("/", 1)[1].encode().ljust(0x301, b"\0") + struct.pack("<B2xB3xq", 0, 0 if held is None else 1, 0 if held is None else len(held))
        self.host.write(buffers[0][0], data)
        return 0, struct.pack("<Q", len(names))


if __name__ == "__main__":
    sys.exit(ran(SwitchHost, (("--start", {"choices": ("loader", "system"), "default": "loader"}),
                              ("--manager", {"choices": ("short", "long"), "default": "short"}),
                              ("--words", {"default": 'sdmc:/switch/try.nro "two words"'}))))
