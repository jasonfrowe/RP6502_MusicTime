"""Files that aren't as they should be, or have other chips in them."""

from music import PLAYING, STOPPED, Folder, MusicTime, Vgm

with Folder() as f:
    good = Vgm("Good").note(length=44100 * 9).bytes()
    f.add("0/x.vgm", Vgm(clock=0x5C).note())
    f.add("1/x.vgm", b"")
    f.add("2/x.vgm", b"\x1f\x8b\x08" + bytes(200))
    f.add("3/x.vgm", b"RIFF" + bytes(400))
    for folder, message in enumerate(("OPL3", "Not a VGM", "Compressed", "Not a VGM")):
        with MusicTime(f.path / str(folder) / "x.vgm") as m:
            m.run(40)
            assert message in m.row(18) and m.state == STOPPED, m.row(18)

    # Commands of other chips are stepped over, whatever their length
    song = Vgm()
    song.raw(0x67, 0x66, 0x00, 5, 0, 0, 0, 0x5A, 0xB0, 0x20, 0x66, 0x66)
    song.raw(0x4F, 0x66, 0x50, 0x66, 0x31, 0x66, 0x41, 0x66, 0x66, 0x5E, 0x66, 0x66, 0xAA, 0xB0, 0x20)
    song.raw(0xC0, 0x66, 0x66, 0x66, 0xE0, 0x66, 0x66, 0x66, 0x66, 0x90, 1, 2, 3, 0x66, 0x93, *([0x66] * 10), 0x95, 1, 2, 3, 0x66)
    song.raw(0x68, *([0x66] * 11), 0x84, 0x70)
    song.write(0xA0, 0x44, command=0x5B).write(0xB0, 0x32, command=0x5C).wait(44100 * 9)
    f.add("4/x.vgm", song)
    with MusicTime(f.path / "4/x.vgm") as m:
        m.run(60)
        assert m.state == PLAYING and m.regs()[0xA0] == 0x44 and m.regs()[0xB0] == 0x32

    # Cut off in the middle of a command: it ends, and quietly
    cut = Vgm().note(length=44100).bytes()
    f.add("5/x.vgm", cut[:-6])
    with MusicTime(f.path / "5/x.vgm") as m:
        m.run(30)
        assert m.state == PLAYING
        m.until(lambda: m.state == STOPPED)
        assert not m.regs()[0xB0] & 0x20

    # Titles: letters that the font has no glyph for, and long ones
    f.add("6/x.vgm", Vgm("Déjà Vu – “Ÿ” 音 " + "W" * 130).note(length=44100 * 9))
    with MusicTime(f.path / "6/x.vgm") as m:
        m.run(90)
        assert m.text("(vgm+16)", 102).startswith('Deja Vu - "?" ? WWW'), m.text("(vgm+16)", 102)
        assert m.text("title.0" if "title.0" in m.sym else "stage_title", 1) is not None
        assert m.state == PLAYING

    # A folder with more in it than there's room for
    for i in range(530):
        f.add(f"7/{i}.vgm", good)
    with MusicTime(f.path / "7") as m:
        m.run(300)
        assert m.peek("folder_count", 2) == 512 and "Too many" in m.row(18), (m.peek("folder_count", 2), m.row(18))
        m.tap("end", then=30)
        m.tap("enter", then=30)
        assert m.state == PLAYING
