"""The music doesn't care what the screen does."""

from music import PLAYING, Folder, MusicTime, busy, follow

with Folder() as f:
    song = busy(30, writes=6, seed=2)
    f.add("a.vgm", song)
    for i in range(60):
        f.add(f"b{i:02}.vgm", song)
    with MusicTime(f.path / "a.vgm") as m:
        m.until(lambda: m.state == PLAYING, step=1)

        def keys(frame):
            # The list scrolls all the time, up and down, and things are switched
            at = frame % 200
            if at in (5, 105): m.cmd("press " + ("pagedown" if at == 5 else "pageup"))
            if at in (95, 195): m.cmd("release pagedown pageup")
            if at in (97, 197): m.cmd("press l")
            if at in (99, 199): m.cmd("release l")
        late = follow(m, song.bytes(), 600, keys)
        assert late < 12, f"{late:.1f} ms"
