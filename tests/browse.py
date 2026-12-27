"""The list: folders, long names, the cursor, and tracks that aren't in the folder on the screen."""

from music import PLAYING, Folder, MusicTime, Vgm

LONG = "A_name_that_is_much_longer_than_the_sixty-four_characters_that_used_to_fit_in_here_and_so_did_not_open.vgm"


def cursor(m): return m.peek("cursor", 2)


with Folder() as f:
    for i in range(40):
        f.add(f"many/track_{i:02}.vgm")
    f.add("many/._track_00.vgm").add("many/notes.txt", b"x").add("many/Zoo/x.vgm").add("many/apes/x.vgm")
    f.add(f"many/apes/{LONG}").add("many/apes/x2.vgm", Vgm("Second").note(length=44100 * 20))
    with MusicTime(f.path / "many") as m:
        m.run(60)
        assert m.peek("folder_count", 2) == 43  # Up, two folders and the tracks
        assert [m.row(4 + i)[4:20].strip() for i in range(4)] == ["Folder above", "apes", "Zoo", "track 00"]

        # Held keys repeat
        m.cmd("press down")
        m.run(60)
        m.cmd("release down")
        m.run(5)
        assert 8 <= cursor(m) <= 12, cursor(m)
        m.tap("end", then=20)
        assert cursor(m) == 42 and "track 39" in m.row(17)
        m.tap("down")
        assert cursor(m) == 42
        m.tap("lshift", "up")
        assert cursor(m) == 28
        m.tap("home")
        assert cursor(m) == 0

        # Into a folder, a long name, and back up to where it was
        m.tap("down")
        m.tap("enter", then=20)
        assert m.text("folder_path").endswith("/many/apes"), m.text("folder_path")
        m.tap("down")
        m.tap("enter", then=20)
        assert m.state == PLAYING and m.name == LONG[:80], m.name
        m.tap("backspace", then=20)
        assert m.text("folder_path").endswith("/many") and cursor(m) == 1

        # The next track is from the folder that plays, and the cursor stays where it is
        m.tap("right", then=30)
        assert m.name == "x.vgm" and m.state == PLAYING and cursor(m) == 1
        m.tap("right", then=30)
        assert m.name == "x2.vgm" and cursor(m) == 1
        m.tap("right", then=30)
        assert m.name == "x2.vgm" and m.state == PLAYING and "last track" in m.row(18)

        # Back: soon after the start it's the one before, later it's the start
        m.run(120)
        m.tap("left", then=20)
        assert m.name == "x2.vgm" and m.state == PLAYING
        m.tap("left", then=30)
        assert m.name == "x.vgm", m.name

        # In the same folder the cursor goes along
        m.tap("enter", then=20)
        m.tap("end", then=20)
        m.tap("enter", then=20)
        assert m.name == "x2.vgm"
        m.tap("left", then=30)
        assert m.name == "x.vgm" and cursor(m) == 2, (m.name, cursor(m))

    # Shuffled, each is played once before any comes again
    for i in range(9):
        f.add(f"few/{i}.vgm")
    for args in (("-ps", f.path / "few"),):
        with MusicTime(*args) as m:
            m.until(lambda: m.state == PLAYING)
            seen = [m.name]
            for _ in range(17):
                m.tap("right", then=20)
                seen.append(m.name)
            assert len(set(seen[:9])) == 9 and seen[:9] == seen[9:] and seen[:9] != sorted(seen[:9]), seen
            m.tap("left", then=20)
            assert m.name == seen[-2]

    # From the top folder there's no way up
    with MusicTime("/") as m:
        m.run(60)
        m.tap("backspace")
        assert m.text("folder_path") in ("/", "MSC0:/")
