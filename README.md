# MusicTime

An OPL2 (YM3812) music player for the [Picocomputer 6502](https://picocomputer.github.io/). It plays `.vgm` files from a USB drive, with a file browser, and shows the notes
on a piano as they sound.

![MusicTime playing a track](images/screenshot.png)

- **Notes** rise from the keys, in a colour for each of the OPL2's nine voices, with meters and the notes' names beside the list. In rhythm mode the last three are
  the drums: `BD` bass drum, `SD` snare and hi-hat, `TT` tom and cymbal.
- **The title**, game, year and author come from the file's GD3 tag.
- **The progress bar** has another colour from the track's loop point on.
- **Tracks follow each other** within a folder, also while you look around in others. What an OPL2 can't play is skipped.

## Controls

| Key | Gamepad | |
|---|---|---|
| Up, Down | D-pad | Move in the list. Hold to repeat |
| PgUp, PgDn, or Shift+Up, Shift+Down | L2, R2 | A page |
| Home, End | | First, last |
| Enter | A | Play the track, open the folder |
| Backspace | B | The folder above |
| Space | X | Pause, go on. After a stop: play again |
| Left | D-pad left | To the track's start; within its first 2 seconds, to the track before |
| Right | D-pad right | The next track |
| F, R | R1, L1 | Forward, back by 5 seconds. Hold to repeat |
| L | the menu | Loop: a track with a loop point repeats from there, for ever |
| H | Y | Shuffle: each track once before any comes again |
| S | the menu | Stop |
| Esc | Start | The menu: stop, loop, shuffle and quit. The music goes on |
| Q | | Quit at once |

`LOOP` at the top is dim while it's on for a track that has no loop point.

## Command line

    MusicTime [-p] [-s] [folder or file.vgm]

It starts in the current folder, or the one that's given; a file is played right away.

- `-p`: play the first track
- `-s`: shuffle
- `-ps`: play a random one, and go on shuffled. Made for NFC cards.

## Files

- `.vgm` for the YM3812 (OPL2), YM3526 (OPL) or Y8950, the last without its samples. Of two chips, the first is played. Not for the OPL3 or other chips.
- **`.vgz` must be unpacked first**: that's gzip. Many packs from [vgmrips.net](https://vgmrips.net) are full of it. `tools/vgz_clean.sh` does it for the current folder and all in it.
  It **deletes the `.vgz` files** and gives files and folders simpler names, so run it on a copy.
- The list shows up to 512 names of a folder.

## Build

With the [SDK](https://picocomputer.github.io/sdk.html)'s llvm-mos, CMake 3.28 or newer, and Python 3:

```sh
cmake --preset llvm-mos/Release
cmake --build --preset llvm-mos/Release
```

That makes `build/llvm-mos/release/MusicTime/MusicTime.rp6502`, and puts an emulator beside it:

```sh
cd build/llvm-mos/release/MusicTime
./rp6502-emu MusicTime.rp6502 -- -p /path/to/music
```

To run it on a Picocomputer, or to copy it there:

```sh
python3 tools/rp6502.py run build/llvm-mos/release/MusicTime/MusicTime.rp6502
python3 tools/rp6502.py upload build/llvm-mos/release/MusicTime/MusicTime.rp6502
```

`python3 tests/run.py` runs the tests. `-DUSE_NATIVE_OPL2=OFF` builds for the FPGA sound card.

CLAUDE.md describes how it works inside.

## License

MusicTime is free software under the [GNU General Public License, version 3](LICENSE).

These parts have licenses of their own:

- The titles' font is [Barlow](https://github.com/jpt/barlow), by the Barlow Project Authors: SIL Open Font License (`images/OFL.txt`).
- The small font and the SDK's files in `tools/` are the [Picocomputer](https://github.com/picocomputer/rp6502)'s, by Rumbledethumps: BSD-3-Clause (`images/BSD-3-Clause.txt`).
