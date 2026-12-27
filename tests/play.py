"""Every write in a file reaches the OPL2, in order and on time; and what happens at a track's end."""

from music import PAUSED, PLAYING, STOPPED, Folder, MusicTime, Vgm, busy, follow

with Folder() as f:
    song = busy()
    f.add("a.vgm", song)
    with MusicTime(f.path / "a.vgm") as m:
        m.until(lambda: m.state == PLAYING, step=1)
        late = follow(m, song.bytes(), 400)
        assert late < 4, f"{late:.1f} ms"

    short = Vgm("Short one").note(length=20000)
    other = Vgm(clock=0x54).note(length=20000)  # For a YM3526, without a title
    f.add("b/1_first.vgm", short).add("b/2_second.vgm", other).add("b/3_opl3.vgm", Vgm(clock=0x5C).note()).add("b/4_last.vgm", short)
    with MusicTime("-p", f.path / "b") as m:
        m.until(lambda: m.name == "1_first.vgm" and m.state == PLAYING)
        m.run(20)
        assert "A Game \xb7 1990 \xb7 Somebody" in m.row(1), m.row(1)
        m.until(lambda: m.name == "2_second.vgm" and m.state == PLAYING)
        assert m.regs()[1] == 0
        # Over the one for an OPL3
        m.until(lambda: m.name == "4_last.vgm" and m.state == PLAYING)
        m.run(10)
        assert "Skipped" in m.row(18), m.row(18)
        m.until(lambda: m.state == STOPPED)
        assert not any(r & 0x20 for r in m.regs()[0xB0:0xB9])

    # A pause keeps the place and is silent, and the note goes on after it
    f.add("c/long.vgm", Vgm().note(length=44100 * 20))
    with MusicTime("-p", f.path / "c") as m:
        m.run(120)
        assert m.regs()[0xB0] & 0x20
        m.tap("space")
        assert m.state == PAUSED and not m.regs()[0xB0] & 0x20
        due = m.peek("due", 4)
        m.run(60)
        assert m.peek("due", 4) == due
        m.tap("space")
        assert m.state == PLAYING and m.regs()[0xB0] & 0x20 and m.regs()[0x83] == 0x0F
        m.tap("s")
        assert m.state == STOPPED
        m.tap("space")
        assert m.state == PLAYING
        m.cmd("press q")
        m.cmd("wait exit 60")
