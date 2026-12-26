# Compiler

The game code was compiled with **GCC 2.8.1** and **ASPSX 2.79** (PsyQ 4.4), with **`-O2 -G8`**.
This holds for the C code of `SCUS_942.44` (0x8001101C to 0x80038B40) and for `WARPSCUS.BIN`.
The settings are in `tools/compile_c.py`. They do not change to make a function match.
GCC is rebuilt from its source ([old-gcc](https://github.com/decompals/old-gcc)), ASPSX is replaced by [maspsx](https://github.com/mkst/maspsx).

## Evidence

```mermaid
%%{init: {"themeVariables": {"xyChart": {"plotColorPalette": "#2f81f7"}}}}%%
xychart-beta
    title "Matching files by GCC version, of 31"
    x-axis ["2.5.7", "2.6", "2.7", "2.7.2-cdk", "2.8.0", "2.8.1", "2.91", "2.95"]
    y-axis 0 --> 31
    bar [2, 0, 1, 3, 30, 31, 3, 5]
```

| Setting | Matches all 31 files | Matches fewer |
| --- | --- | --- |
| GCC | 2.8.1 | 2.8.0 (30), 13 others (0 to 5) |
| ASPSX | 2.56, 2.67, 2.77, 2.79 | 2.08 (7), 2.21 (7), 2.34 (8), 2.81 (30), 2.86 (30) |
| Optimization | `-O2` | none (0), `-O1` (0), `-O3` (30) |
| Small data | `-G8` | `-G0` (24), `-G4` (29), `-G16` (30) |

| Check | Result |
| --- | ---: |
| Functions that match word by word, addresses included | 32 of 32 |
| Of these, written after the settings were fixed | 10 of 10 |
| Functions in the game that free their stack frame the way GCC 2.8 does | 280 of 280 |
| Test files that match with Sony's own GCC 2.8.1 and ASPSX 2.79 | 31 of 31 |
| Test files that match with Sony's own GCC 2.8.0 and ASPSX 2.77 | 30 of 31 |
| Generated files for which Sony's compiler and ours write the same assembly, line by line | 1500 of 1500 |
| Generated files that Sony's assembler and ours turn into the same code and data | 1498 of 1500 |

## What is not certain

- **2.8.0 or 2.8.1.** Both write the same code almost everywhere. The only known difference is one instruction in
  `func_80015798`: 2.8.0 turns `x ? 255 : 0` for a `u8` into -1, 2.8.1 and the game have 255. With an extra `s32`
  variable 2.8.0 would match too.
- **ASPSX 2.56 to 2.79** cannot be told apart by the game code. 2.79 is the one that belongs to GCC 2.8.1.
- maspsx leaves out a `nop` when the upper half of an address comes from the stack. The game has no such place.
- `-g`, `-funsigned-char`, `-fno-builtin`, `-fomit-frame-pointer` and `-ffast-math` change nothing in the tests.

## Exceptions

One file may only get other settings when two of its functions prove it independently.

## Repeating the test

```
python tools/container.py python tools/probe_compiler.py
python tools/container.py python tools/probe_compiler.py --vary flags
python tools/container.py python tools/probe_compiler.py --diff func_80015798 --gcc 2.8.0-psx
python tools/container.py python -m unittest discover tests
```
