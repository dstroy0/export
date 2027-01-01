# export - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""
console_host.py - what the host of each console has in the same way: memory, threads, the clock and the files.

The host runs the image of a program on an emulated processor. The clock is the host's own. It goes up with each slice of
work, and it goes to the next deadline where every thread waits. A slice ends at any instruction. Thus a run with one seed
gives the same answer each time, and runs with other seeds have other orders of the threads.
"""
import argparse
import random

from elftools.elf.elffile import ELFFile
from unicorn import UC_PROT_EXEC, UC_PROT_NONE, UC_PROT_READ, UC_PROT_WRITE, UcError

PAGE = 0x1000
# the threads at their end that no join and no later start gave back, at the end of a program at most
LEFT_MOST = 4


class Refused(Exception):
    """A call or a message that the documents do not allow."""


def need(condition, text):
    if not condition:
        raise Refused(text)


class Thread:
    def __init__(self, number, handle, processor, priority):
        self.number, self.handle, self.processor, self.priority = number, handle, processor, priority
        self.context, self.state, self.waits_word, self.waits_for, self.deadline = None, "made", None, None, None


class Files:
    """The memory card: each folder is None, and each file has its bytes."""

    def __init__(self):
        self.entries, self.open = {"/": None, "/switch": None}, []

    def above(self, path):
        return path.rsplit("/", 1)[0] or "/"

    def under(self, path):
        top = path.rstrip("/") + "/"
        return sorted(name for name in self.entries if name != "/" and name.startswith(top) and "/" not in name[len(top):])


class ConsoleHost:
    """A host with no calls: the host of each console gives it those, its registers and its start."""

    # the registers of the processor that the host of a console names
    PC, SP, RESULT = None, None, None
    # the first address of the image, and where a program that goes back to its loader goes
    IMAGE, RETURN = 0, 0
    # the ticks of the clock in a second
    SECOND = 1

    def __init__(self, options, machine):
        self.options, self.random, self.machine = options, random.Random(options.seed), machine
        self.ticks, self.threads, self.now, self.code = self.SECOND * 7, [], None, None
        self.files, self.wrong, self.text = Files(), None, b""
        # each span of memory: its first address, its end, its rights, and whether the kernel lets a service reach it
        self.spans = []

    # ---- memory ----

    def mapped(self, at, size, rights, reached=True):
        self.machine.mem_map(at, size, self.protection(rights))
        self.spans.append([at, at + size, rights, reached])
        self.spans.sort()

    @staticmethod
    def protection(rights):
        return (UC_PROT_READ if rights & 1 else UC_PROT_NONE) | (UC_PROT_WRITE if rights & 2 else UC_PROT_NONE) | (UC_PROT_EXEC if rights & 4 else UC_PROT_NONE)

    def span(self, at):
        return next((span for span in self.spans if span[0] <= at < span[1]), None)

    def rights_set(self, at, size, rights):
        """The rights of a part of one span, and each two spans of equal rights beside each other made one."""
        span = self.span(at)
        self.spans.remove(span)
        self.spans += [part for part in ([span[0], at, span[2], True], [at, at + size, rights, True], [at + size, span[1], span[2], True]) if part[0] < part[1]]
        self.spans.sort()
        joined = []
        for part in self.spans:
            if joined and joined[-1][1] == part[0] and joined[-1][2:] == part[2:]:
                joined[-1][1] = part[1]
            else:
                joined.append(part)
        self.spans = joined
        self.machine.mem_protect(at, size, self.protection(rights))

    def reached(self, at, size, writes):
        """Whether a service reaches the bytes: the kernel gives none of the code and the constants of the image."""
        end = at + size
        while at < end:
            span = self.span(at)
            if span is None or not span[3] or not span[2] & 1 or (writes and not span[2] & 2):
                return False
            at = span[1]
        return True

    def read(self, at, size):
        return bytes(self.machine.mem_read(at, size))

    def write(self, at, data):
        self.machine.mem_write(at, data)

    def image_mapped(self):
        """The parts of the image in memory. Memory with no bytes in the file holds what was there before, where a start
        has to clear it."""
        with open(self.options.image, "rb") as handle:
            image = ELFFile(handle)
            for part in image.iter_segments("PT_LOAD"):
                first = part["p_vaddr"] & ~(PAGE - 1)
                end = (part["p_vaddr"] + part["p_memsz"] + PAGE - 1) & ~(PAGE - 1)
                flags = part["p_flags"]
                rights = (1 if flags & 4 else 0) | (2 if flags & 2 else 0) | (4 if flags & 1 else 0)
                self.mapped(self.IMAGE + first, end - first, rights, rights == 3)
                self.write(self.IMAGE + part["p_vaddr"], part.data())
                if self.BARE and rights == 3 and part["p_memsz"] > part["p_filesz"]:
                    self.write(self.IMAGE + part["p_vaddr"] + part["p_filesz"], self.BARE * (part["p_memsz"] - part["p_filesz"]))

    # the byte that memory with no bytes in the file has at the start, or none where the system clears it
    BARE = b""

    # ---- threads ----

    def run(self):
        self.started()
        for _ in range(2000000):
            if self.code is not None:
                return self.code
            ready = [thread for thread in self.threads if thread.state == "ready"]
            if not ready:
                due = [thread.deadline for thread in self.threads if thread.state == "waits" and thread.deadline is not None]
                need(due, "every thread waits, and none has an end of its wait")
                self.ticks = max(self.ticks, min(due))
                self.timed()
                continue
            self.now = self.random.choice(ready)
            self.machine.context_restore(self.now.context)
            self.thread_taken(self.now)
            try:
                self.machine.emu_start(self.machine.reg_read(self.PC), self.RETURN, count=self.random.randrange(1, 4000))
            except UcError as error:
                at = self.machine.reg_read(self.PC)
                raise Refused("%s at image + 0x%x" % (error, at - self.IMAGE)) from error
            if self.wrong is not None:
                raise Refused(self.wrong)
            if self.machine.reg_read(self.PC) == self.RETURN:
                self.code = self.returned()
            self.now.context = self.machine.context_save()
            self.ticks += 20
            self.timed()
        raise Refused("the program did not end")

    def timed(self):
        """The end of each wait whose time came."""
        for thread in self.threads:
            if thread.state == "waits" and thread.deadline is not None and thread.deadline <= self.ticks:
                self.time_ended(thread)

    def after(self, nanoseconds):
        """The tick at which a span of nanoseconds from now ends."""
        return self.ticks + (nanoseconds * self.SECOND + 999999999) // 1000000000

    def sleeps(self, nanoseconds, word=None, other=None):
        self.now.state, self.now.waits_word, self.now.waits_for = "waits", word, other
        self.now.deadline = None if nanoseconds < 0 else self.after(nanoseconds)
        self.machine.emu_stop()

    def left(self):
        """The threads at their end that still have what a join gives back."""
        return 0


def ran(host, extra=None):
    """The words of a command line, the host run with them, its text, and its code. 125 where the host refused something."""
    words = argparse.ArgumentParser()
    words.add_argument("image")
    words.add_argument("--seed", type=int, default=1)
    for name, settings in extra or ():
        words.add_argument(name, **settings)
    made = host(words.parse_args())
    refusal = ""
    try:
        code = made.run()
        need(made.left() <= LEFT_MOST, "%d threads at their end that nothing gave back" % made.left())
    except Refused as error:
        code, refusal = 125, "the host refused: %s\n" % error
    print(made.text.decode(errors="replace") + refusal, end="")
    return code
