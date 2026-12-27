"""Seeking and loops."""

from music import PAUSED, PLAYING, RATE, STOPPED, Folder, MusicTime, Vgm, busy, reference


def state_at(song, seconds):
    regs = bytearray(256)
    regs[1] = 0x20
    for _, reg, value in reference(song.bytes(), seconds):
        regs[reg] = value
    return bytes(regs)


with Folder() as f:
    # A voice's frequency says which half second it is
    song = Vgm()
    for i in range(60):
        song.write(0xA0, i).write(0xB0, 0x2E).wait(RATE // 2)
    f.add("a.vgm", song)
    with MusicTime(f.path / "a.vgm") as m:
        def place(): return m.regs()[0xA0] / 2

        m.run(120)
        before = place()
        m.tap("f", then=20)
        assert 5 <= place() - before <= 6 and m.regs()[0xB0] & 0x20
        m.tap("f", then=20)
        after = place()
        m.tap("r", then=20)
        assert 4 <= after - place() <= 5
        for _ in range(3):
            m.tap("r", then=20)
        assert place() <= 1 and m.state == PLAYING

        # In a pause it stays silent
        m.tap("space")
        m.tap("f", then=20)
        assert m.state == PAUSED and not m.regs()[0xB0] & 0x20
        m.tap("space", then=10)
        assert 5 <= place() <= 8 and m.regs()[0xB0] & 0x20

        # Past the end: that was the only track
        m.cmd("press f")
        m.until(lambda: m.state == STOPPED)

    # All of the registers are right after going back
    song = busy(12, writes=4)
    f.add("b.vgm", song)
    with MusicTime(f.path / "b.vgm") as m:
        m.run(480)
        m.tap("r", then=120)
        m.tap("space")
        now, wanted = m.seconds, m.bytes("wanted", 256)
        assert wanted in (state_at(song, now), state_at(song, now - 1 / RATE), state_at(song, now - 1 / 140))

    # A loop starts where the file says, also in the time that's shown
    song = Vgm().note().wait(RATE).loop_here().note(fnum=700, length=RATE).note()
    f.add("c.vgm", song)
    with MusicTime(f.path / "c.vgm") as m:
        m.run(30)
        m.tap("l")
        assert m.peek("vgm_loop") == 1
        seen = []
        for _ in range(100):
            m.run(5)
            seen.append(m.seconds)
        assert m.state == PLAYING
        back = [b for a, b in zip(seen, seen[1:]) if b < a]
        assert len(back) >= 2 and all(1.2 <= b < 2.5 for b in back), back
        m.tap("l")
        m.until(lambda: m.state == STOPPED)

    # A loop without any time in it must not hang
    song = Vgm().note().loop_here().write(0xA0, 1)
    f.add("d.vgm", song)
    with MusicTime(f.path / "d.vgm") as m:
        m.until(lambda: m.state == PLAYING, step=1)
        m.run(5)
        m.tap("l")
        m.until(lambda: m.state == STOPPED)
