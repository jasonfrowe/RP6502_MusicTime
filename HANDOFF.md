# Handoff: 2026-12-26

## State
- The overhaul (branch `overhaul`) is merged into `main`. **v2.0 is a draft release** on GitHub, for the user to publish; until then the latest is v1.2. SDK 0.47, the newest. All tests pass in the emulator.
- The user has tried it and says it works well, but not whether that was on hardware.
- README.md is the manual, CLAUDE.md how it's put together.

## The overhaul
The user asked for the latest SDK, these two files, a review of the code with fixes, and a much better UI.
- **SDK**: from the old `tools/CMakeLists.txt` to `tools/rp6502.cmake`, with presets, the emulator and tests. The old code didn't compile with the installed llvm-mos.
- **UI**: all new. A big title, a progress bar with the loop's part marked, notes that rise from a piano, meters with the notes' names, a list with a scroll bar, and the
  keys always in sight.
- **Checked against 24 tracks from `Music/`**, the 8 densest among them: every register as in the file, and never more than 15 ms off.

### Fixed
- The tempo came from counting the screen's frames, and everything waited while the screen was drawn.
- Up to 500 register writes at once at the start of a track, into a queue of 256.
- Notes could hang between tracks, as their registers were zeroed while they sounded.
- The next track was counted from the cursor, so moving it changed what came next; in another folder, it went on there.
- Names over 64 characters were cut off and then didn't open. Going up from a folder in a drive's top (`MSC0:/x`) went to `MSC0:`.
- A track for another chip stopped everything. Now it's skipped, which matters: a quarter of the user's files are for the OPL3.
- Commands for other chips were read one byte at a time, so their data was taken for commands.
- Titles after a long tag weren't found; accents were question marks. The time began at 0 after a loop, and seeking then went wrong.
- An Enter still held from starting the program picked something.

### New
- YM3526 and Y8950 files play (without the Y8950's samples). A folder or a file as an argument. Home and End. On the gamepad: left and right, X, Y, L2 and R2.

### Different on purpose
- Left goes to the track before if it's within 2 seconds of the start; it had to be pressed twice fast.
- Shuffle plays each track once before any comes again. Next at the end of the list lets the track go on.
- Space after Stop plays the track again.

## To check by playing
- **On hardware**: the sound; reading a big folder from a USB stick; whether two layers at 640x480 are fine where the progress bar is; the gamepad.
- The meters and the roll fall slower than the sound (`fall[]` in `opl.c`): is it to the user's liking?

## The user has decided
- The license is GPL version 3.
- `Music/` is for personal use and must never get into Git or a release.

## Open questions
- **The FPGA sound card** (`-DUSE_NATIVE_OPL2=OFF`) still builds, but there's no way to test it here. RPTracker has dropped it. Keep it?
- **The compiler's bug** is written up in `docs/llvm-mos-bug/`, for the user to report on llvm-mos's Discord. Once it's fixed, `opl_watch()` can say `if (level)` again. `tools/check_flags.py` found nothing in RPTracker, RPMegaRacer, RP6502_Driver, RPSopwith and RPDemo.
- `tools/vgz_clean.sh` cuts names to 60 characters, which isn't needed any more.

## Ideas, not started
- Reading `.vgz` itself. Muting voices with 1-9.
