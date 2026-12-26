# Compiler

The game code was compiled with **GCC 2.8.1** and **ASPSX 2.79** (PsyQ 4.4), with **`-O2 -G8`**.
This holds for the C code of `SCUS_942.44` (0x8001101C to 0x80038B40) and for `WARPSCUS.BIN`.
The settings are in `tools/compile_c.py`. They do not change to make a function match.

## Evidence

`tests/compiler` has 32 functions (2,044 instructions) from all parts of the game. They were compiled with
15 versions of GCC, linked at their address in the game and compared word by word. Nothing is masked: a wrong
symbol, offset or jump target counts as a difference.

| GCC | Matching files, of 31 |
| --- | ---: |
| 2.5.7 | 2 |
| 2.6.0, 2.6.3 | 0 |
| 2.7.0 to 2.7.2.3 | 1 |
| 2.7.2 snapshot of April 1997 (PsyQ 4.1) | 3 |
| 2.8.0 (PsyQ 4.3) | 30 |
| **2.8.1 (PsyQ 4.4)** | **31** |
| 2.91.66 (PsyQ 4.5) | 3 |
| 2.95.2 (PsyQ 4.6) | 5 |

- **Blind test.** The settings were fixed before ten of the functions were written. These ten are from other files
  and from `WARPSCUS.BIN`, and all of them match.
- **How functions end.** All 280 functions with a stack frame between 0x8001101C and 0x80038B40 free it in the
  delay slot of the return. GCC 2.6.0 to 2.7.2 do that in at most 2 of the 29 test functions with a frame.
- **Flags.** `-O1` matches no file. `-O3` puts `func_80033000` into the function that calls it, which the game does not.
- **Small data.** `-G0` and `-G4` address small variables differently, `-G16` too many of them.
- **Assembler.** 2.34 and older load small constants with another instruction. 2.81 and newer reach the address
  of a small variable through `$gp`. 2.56 to 2.79 all fit.

## What is not certain

- **2.8.0 or 2.8.1.** Both write the same code almost everywhere. The only known difference is one instruction in
  `func_80015798`: 2.8.0 turns `x ? 255 : 0` for a `u8` into -1, 2.8.1 and the game have 255. With an extra `s32`
  variable 2.8.0 would match too.
- **ASPSX 2.56 to 2.79** cannot be told apart by the game code. 2.79 is the one that belongs to GCC 2.8.1.
- `-g`, `-funsigned-char`, `-fno-builtin`, `-fomit-frame-pointer` and `-ffast-math` change nothing in the tests.
- The compilers are rebuilt from their sources ([old-gcc](https://github.com/decompals/old-gcc)), and ASPSX is
  replaced by [maspsx](https://github.com/mkst/maspsx). They were not compared with the original programs.

## Exceptions

One file may only get other settings when two of its functions prove it independently.

## Repeating the test

```
python tools/container.py python tools/probe_compiler.py
python tools/container.py python tools/probe_compiler.py --vary flags
python tools/container.py python tools/probe_compiler.py --diff func_80015798 --gcc 2.8.0-psx
python tools/container.py python -m unittest discover tests
```
