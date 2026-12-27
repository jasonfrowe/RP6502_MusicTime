"""What the tests share: VGM files to play, what a VGM should do to an OPL2, and a MusicTime to play it."""

import shutil
import struct
import tempfile
from pathlib import Path

import rp6502

STOPPED, PLAYING, PAUSED = range(3)  # state_t in src/player.h
RATE = 44100


class Vgm:
    """Builds a file. Times are in samples."""

    def __init__(self, title="", clock=0x50, version=0x151):
        self.title, self.clock, self.version = title, clock, version
        self.data, self.total, self.loop = bytearray(), 0, None

    def write(self, reg, value, command=0x5A):
        self.data += bytes([command, reg, value])
        return self

    def wait(self, n):
        self.total += n
        while n:
            step = min(n, 0xFFFF)
            self.data += struct.pack("<BH", 0x61, step)
            n -= step
        return self

    def raw(self, *data):
        self.data += bytes(data)
        return self

    def loop_here(self):
        self.loop = (len(self.data), self.total)
        return self

    def note(self, voice=0, fnum=580, block=4, length=RATE // 4, gap=RATE // 20):
        car = (3, 4, 5, 11, 12, 13, 19, 20, 21)[voice]
        for reg, value in ((0x20, 0x21), (0x40, 0), (0x60, 0xF0), (0x80, 0x0F)):
            self.write(reg + car, value)
        self.write(0xA0 + voice, fnum & 255).write(0xB0 + voice, 0x20 | block << 2 | fnum >> 8).wait(length)
        return self.write(0xB0 + voice, block << 2 | fnum >> 8).wait(gap)

    def bytes(self):
        head = bytearray(0x100)
        head[:4] = b"Vgm "
        body = bytes(self.data) + b"\x66"
        tag = b""
        if self.title:
            text = "\0".join([self.title, "", "A Game", "", "A System", "", "Somebody", "", "1990", "", "", ""]).encode("utf-16le")
            tag = b"Gd3 " + struct.pack("<II", 0x100, len(text)) + text
            struct.pack_into("<I", head, 0x14, 0x100 + len(body) - 0x14)
        struct.pack_into("<I", head, 8, self.version)
        struct.pack_into("<I", head, 0x18, self.total)
        if self.loop:
            struct.pack_into("<II", head, 0x1C, 0x100 + self.loop[0] - 0x1C, self.total - self.loop[1])
        struct.pack_into("<I", head, 0x34, 0x100 - 0x34)
        struct.pack_into("<I", head, self.clock, 3579545)
        return bytes(head) + body + tag


def reference(vgm, seconds):
    """The registers as a list of (sample, reg, value), for each write that changes one."""
    start = 0x34 + struct.unpack_from("<I", vgm, 0x34)[0]
    i, t, regs, out = start, 0, bytearray(256), []
    regs[1] = 0x20
    while t <= seconds * RATE:
        c = vgm[i]
        i += 1
        if c == 0x5A:
            reg, value = vgm[i], vgm[i + 1]
            i += 2
            if regs[reg] != value and (reg >= 0x20 or reg in (1, 8)) and reg <= 0xF5:
                regs[reg] = value
                out.append((t, reg, value))
        elif c == 0x61:
            t += struct.unpack_from("<H", vgm, i)[0]
            i += 2
        elif c in (0x62, 0x63):
            t += 735 if c == 0x62 else 882
        elif c >> 4 == 7:
            t += (c & 15) + 1
        elif c == 0x66:
            break
        else:
            raise AssertionError(f"command {c:02X}")
    return out


class Folder:
    """A folder with tracks in it, for as long as the test runs"""

    def __init__(self):
        self.path = Path(tempfile.mkdtemp(prefix="musictime_"))

    def __enter__(self):
        return self

    def __exit__(self, *_):
        shutil.rmtree(self.path)

    def add(self, name, vgm=None):
        path = self.path / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes((vgm or Vgm().note(length=20 * RATE)).bytes() if not isinstance(vgm, bytes) else vgm)
        return self


class MusicTime(rp6502.Emu):
    def __init__(self, *args):
        super().__init__("--mute", "--seed", "5", "--", *(str(a) for a in args))

    def run(self, frames=1):
        self.cmd(f"run {frames}")

    def peek(self, name, size=1):
        return int.from_bytes(self.bytes(name, size), "little")

    def bytes(self, name, size):
        return bytes.fromhex(self.cmd(f"dump {name} {size}"))

    def text(self, name, size=100):
        return self.bytes(name, size).split(b"\0")[0].decode("cp437")

    def tap(self, *keys, then=6):
        for k in keys:
            self.cmd(f"press {k}")
            self.run(3)
        for k in reversed(keys):
            self.cmd(f"release {k}")
        self.run(then)

    @property
    def state(self): return self.peek("player")

    @property
    def name(self): return self.text("(player+2+256)", 80)

    @property
    def seconds(self): return self.peek("(vgm+4)", 4) / RATE

    def regs(self):
        return self.bytes("xram:$FE00", 256)

    def row(self, n):
        """The text in a row of the screen"""
        cells = self.bytes(f"xram:{n * 160}", 160)
        return cells[::2].decode("cp437").replace("\0", " ")

    def until(self, test, frames=600, step=5):
        for _ in range(0, frames, step):
            if test():
                return
            self.run(step)
        raise AssertionError(f"not within {frames} frames: {self.name!r}, state {self.state}, {self.row(18).strip()!r}")


def follow(m, vgm, frames, meanwhile=lambda frame: None, window=0.1):
    """Plays on, and compares each frame's registers with what the file has them be at that time.
    Returns how far off the worst one is, in milliseconds. More than the window is an error."""
    events = reference(vgm, frames / 60 + 3) + [(1 << 40, 0, 0)]
    m.run()
    begun = m.peek("(vgm+4)", 4) + int.from_bytes(m.bytes("due", 4), "little", signed=True)
    regs, k, worst = bytearray(256), 0, 0
    regs[1] = 0x20
    for frame in range(1, frames):
        meanwhile(frame)
        m.run()
        now, t = m.regs(), begun + frame * RATE / 60
        while events[k][0] < t - window * RATE:
            regs[events[k][1]] = events[k][2]
            k += 1
        # From there on, the nearest time at which they were like that
        there, i, off = bytearray(regs), k, None
        since = events[k - 1][0] if k else 0
        while since < t + window * RATE:
            until = events[i][0]
            if there == now:
                away = max(0, since - t, t - until)
                off = away if off is None else min(off, away)
            there[events[i][1]] = events[i][2]
            since, i = until, i + 1
        assert off is not None, f"frame {frame}: the registers are like nothing in the file within {window} s"
        worst = max(worst, off)
    return worst / RATE * 1000


def busy(seconds=20, rate=140, writes=10, seed=1):
    """Something with a lot going on, at a rate that isn't the screen's"""
    import random
    r, v = random.Random(seed), Vgm("Busy")
    for i in range(seconds * rate):
        for _ in range(writes):
            reg = r.choice((0x20, 0x40, 0x60, 0x80)) + r.choice((0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13))
            v.write(reg, r.randrange(256))
        voice = i % 9
        v.write(0xA0 + voice, r.randrange(256)).write(0xB0 + voice, r.randrange(64)).wait(RATE // rate)
    return v
