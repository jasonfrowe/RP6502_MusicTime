# MusicTime: an OPL2 music player (VGM files) for the Picocomputer 6502 (llvm-mos, C)

HANDOFF.md has the current state: keep it up to date. README.md is the manual; `src/help.txt` and the panel in `src/ui.c` list the keys too.

## Build / test
- `cmake --preset llvm-mos/Release`, then `cmake --build --preset llvm-mos/Release -j8` → `build/llvm-mos/release/MusicTime/`
  (`.rp6502`, `.elf`, `.sym`, `rp6502-emu`). llvm-mos is in `~/.rp6502/llvm-mos/bin`. New sources go in CMakeLists.txt.
- Update the SDK with `cmake -P tools/rp6502.cmake`.
- `python3 tests/run.py [names]`: a few seconds. All must pass before a commit. `tests/music.py` builds VGM files and has `follow()`, which compares the
  chip's registers with the file at every frame. **It reads `player` and `vgm` by offset**: change those structs, change it.
- In the emulator: `rp6502-emu MusicTime.rp6502 -- -ps FOLDER`. Real music is in `Music/`, which isn't in Git.
- Commit and push only when the user says so.
- Hardware and OS docs: https://picocomputer.github.io/

## A bug of the compiler
**llvm-mos can get `if (x)` wrong for a `uint16_t`**: it drops a load, and then tests one of the two bytes twice. It hit `opl_watch()`. The newest compiler
(5421e27, December 2026) has it too. `tools/check_flags.py` looks for it in the built program, as the test `compiler`. If that fails, write the condition
another way until it passes: `x < 256` worked, `x >= 1` is the same to the compiler. `docs/llvm-mos-bug/` has the cause and an example.

## The music comes first
- **The clock is the RIA's milliseconds** (`clock.c`), not vsync. `player_poll()` plays what's due since the last call, so whatever takes long must call it on
  the way: reading a folder does. A stall of over half a second is skipped.
- **Nothing draws at once.** `ui_...()` notes what's changed, and `ui_draw()` draws one piece per turn of the main loop: a row, a letter of the title, a meter.
  Only when it has nothing to do does `player_update()` try the next track.
- `opl_write()` uses `addr1` and `step1`: don't call `player_poll()` between setting them and using them.
- `opl.c` has the registers twice: `wanted` is what the music says, `chip` is what's been sent. Only differences are sent, as **the OPL2's queue has 256 places
  and drops the rest**. Muting (pause, seeking) stops the sending; ending it sends the difference.
- Before a new track the notes get the fastest release and 5 ms. Without it they'd go on under the zeroed registers.
- Seeking back plays from the start without sound, in slices, so the keys work meanwhile.

## The screen: 640x480, a mode for each band
- `xram.h` has the map and the bands' positions. Text is mode 1 with 16 colours (`text.c`), 19 rows in three pieces. The rest is mode 3 (`stage.c`).
- **The title** is 2 bits a pixel, with a palette every 4 lines: that's the gradient.
- **The roll** is a ring of 96 lines. A frame writes one line and moves `y_pos_px`. It has 8 palettes, which is how it fades.
- **The piano** is five pictures of one line, each repeated down by `y_wrap`. Every key has a palette entry of its own: lighting one is a 2-byte write.
- **The progress bar** is one line too, on plane 1 over the text.
- `voices[]` is what's shown: worked out from the registers once a frame in `opl_watch()`, falling four times slower than the chip's envelope.
- Fonts and piano: `tools/gen_art.py` makes `images/*.bin` and `src/art.h`; its header says from what. Own glyphs start at 0x80.

## Files and folders
- `folder.c`: the list is 512 names at most, in a pool of 15000 bytes. The cursor (`ui.c`) and what plays (`player`) are separate.
- The next track is found by comparing names, not by position: so it works when the screen shows another folder. Shuffled, the order is by a hash of the name
  and a seed: each track once, and Left goes back.
- Loops use the file's loop point, only with L on. A loop without a wait in it ends the track, or it would hang.

## Memory
- RAM: about 5 KB free, of which the stack uses under 200 bytes. No `malloc()` and no `printf()`. `-Oz`, but `-O2` for `vgm.c` and `opl.c`; `-O2` for all is 12 KB too big.
- XRAM: about 4 KB free under the OPL2's registers at $FE00.

## Style
- Comments say why, briefly. Follow the code around them.
