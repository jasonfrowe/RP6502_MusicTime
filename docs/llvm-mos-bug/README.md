# llvm-mos: `mos-late-opt` reuses the flags of an overwritten imaginary register

Found on 2026-12-26 in MusicTime's `opl_watch()`. Not reported yet.

## To post

> **Miscompile: `if (x)` on a `uint16_t` tests the low byte twice (mos-late-opt, `lowerCmpZeros`)**
>
> With clang 24.0.0git, `5421e272` (SDK v23.5.0) and also `6f3145d9`, target `rp6502` (mosw65c02), I get this for `if (level)`:
>
> ```
> ldx __rc3      ; low byte, sets NZ
> stx __rc2
> sty __rc3      ; high byte
> bne ...        ; meant to test __rc3, but Z is still the low byte's
> lda __rc2
> bne ...
> ```
>
> So 0x3800 counts as zero. Before mos-late-opt the block is right:
>
> ```
> $x = LDImag8 $rc3
> $rc2 = STImag8 killed $x
> $rc3 = STImag8 $y
> CmpZero renamable $rc3, implicit-def $c, implicit-def $z
> BR %bb.344, killed $z, 0
> ```
>
> and after it the `CmpZero` is gone, and the `LDImag8` has `implicit-def $nz`.
>
> I think the cause is the backwards scan in `MOSLateOptimization::lowerCmpZeros()`. It steps over `$rc3 = STImag8 $y`, since a store doesn't clobber NZ, but doesn't notice
> that this redefines `Val`. Then `definesNZ()` accepts the older `LDImag8 $rc3`. `lowerCmpZero()` has a check for this ("If Val was changed, then earlier GPRs
> couldn't have its new value"). The same one here, after the `definesNZ()` test, should do:
>
> ```cpp
> if (J.modifiesRegister(Val, TRI))
>   break;
> ```
>
> I haven't built LLVM to try that. The attached `repro.c` returns 0x00 from `main()` with `-Oz -fno-lto`, and 0x37 with `-O0`, `-O2` or `-Os`.

Attach `repro.c`.

## What was checked

- `repro.c` was run in the Picocomputer's emulator with both compilers. It fails with `-Oz -fno-lto` on both, and is right with `-O0`, `-O2` and `-Os`. It depends on how the registers fall,
  so small changes make it disappear.
- It isn't only `-Oz` without LTO: MusicTime itself is linked with LTO, and there it came from a file compiled with `-O2`.
- The dumps are from `-Wl,-mllvm,-print-after-all` on MusicTime. The source is that of llvm-mos's `main` on the same day.
- Not checked: the fix, and other targets.

## In this repository

- `opl_watch()` in `src/opl.c` says `level < 256` instead. `level >= 1` doesn't help: it's the same to the compiler.
- `tools/check_flags.py` looks for the pattern in a built program, and runs with the tests. It found nothing in RPTracker, RPMegaRacer, RP6502_Driver, RPSopwith and RPDemo.
