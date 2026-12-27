# Compiler

The game code was compiled with **GCC 2.8.1** and **ASPSX 2.79** (PsyQ 4.4).

| Program | C code | Settings |
| --- | --- | --- |
| `SCUS_942.44` | 0x80011628 to 0x80038B40 | `-O2 -G8` |
| `WARPSCUS.BIN` | 0x8006EB2C to 0x800721E8 | `-O2 -G0` |

The settings are in `tools/compile_c.py`. They do not change to make a function match.

## How a file is built

Every step of the compiler is the original program, nothing is rebuilt. Only what follows is not Sony's, see
[comparison.md](comparison.md).

```mermaid
flowchart LR
    C[C file] --> P[CPPPSX] --> G[CC1PSX] --> A[ASPSX] --> O[object file] --> T[place_c.py] --> L[GNU as, GNU ld]
```

| Program | From | Why |
| --- | --- | --- |
| CPPPSX, CC1PSX, ASPSX | PsyQ 4.4 | the original preprocessor, compiler and assembler |
| wibo | [decompals](https://github.com/decompals/wibo) | runs Sony's Windows programs on Linux |
| `place_c.py` | this repository | puts compiled functions between the assembly of the others |
| GNU as, GNU ld | Debian | build the assembly, Sony's ASPSX and PSYLINK cannot read the split |

`toolchain.lock.json` has the version, address and SHA-256 of everything that is downloaded.

## Evidence

```mermaid
%%{init: {"themeVariables": {"xyChart": {"plotColorPalette": "#2f81f7"}}}}%%
xychart-beta
    title "Matching files by PsyQ release, of 38"
    x-axis ["4.0 (2.7.2)", "4.1 (2.7.2)", "4.3 (2.8.0)", "4.4 (2.8.1)", "4.5 (2.91)", "4.6 (2.95)"]
    y-axis 0 --> 38
    bar [2, 6, 37, 38, 3, 6]
```

| Setting | Matches all files | `SCUS_942.44`, of 30 | `WARPSCUS.BIN`, of 8 |
| --- | --- | --- | --- |
| GCC | 2.8.1 | 2.8.0 (29), 2.95.2 (5), 2.7.2 cygnus (3), 2.91.66 (3), 2.7.2 (1) | 2.8.0 (8), 2.7.2 cygnus (3), 2.7.2 (1), 2.95.2 (1), 2.91.66 (0) |
| ASPSX | 2.77, 2.79 | 2.67 (29), 2.81 (29), 2.86 (29), 2.56 (14, stops with an error in the other 16) | all but 2.56 (0, stops with an error) |
| Optimization | `-O2` | `-O3` (29), `-O1` (0), none (0) | `-O3` (7), `-O1` (1), none (0) |

| Check | Result |
| --- | ---: |
| Functions that match word by word, addresses included | 42 of 42 |
| Functions in the game that free their stack frame the way GCC 2.8 does | 334 of 334 |
| Test files with the same object as Sony's driver CCPSX | 38 of 38 |
| Test program of two files, linked by GNU ld and by Sony's PSYLINK | same bytes, same addresses |

### Small data

Up to the size in `-G`, a variable or string counts as small. The two programs differ:

| Matching files | `-G0`, `-G1` | `-G2`, `-G3` | `-G4` | `-G5` | `-G6` to `-G15` | `-G16` |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `SCUS_942.44`, of 30 | 23 | 23 | 28 | 29 | **30** | 29 |
| `WARPSCUS.BIN`, of 8 | **8** | 7 | 2 | 2 | 2 | 2 |

The rest of the game code agrees. `tests/test_proofs.py` shows with Sony's programs what each trace means.

| Trace in the game code | `SCUS_942.44` | `WARPSCUS.BIN` | Size |
| --- | ---: | ---: | --- |
| Reads or writes through `$gp` | 296 | 0 | small variables of the same file |
| Writes to a variable of another file through `$at` | 31 | 0 | 4 or more |
| Functions that keep the address of a variable between 0x80060878 and 0x80060B60 in an own register to read or write it | 0 | 30 | 3 or less |
| `"fwc %d\n"`, 8 bytes, at 0x800608F8 | small | | 8 or more |
| `"%d p l%c\n"`, 10 bytes, at 0x800100A8 | not small | | 9 or less |
| `"*"`, 2 bytes, at 0x8006EB04 | | not small | 1 or less |

## What is not certain

- **2.8.0 or 2.8.1.** They differ in one instruction of `func_80015798`: 2.8.0 turns `x ? 255 : 0` for a `u8` into -1,
  2.8.1 and the game have 255. With an extra `s32` variable 2.8.0 would match too.
- **ASPSX 2.77 or 2.79.** They write the same code. 2.79 is the one that belongs to GCC 2.8.1. 2.67 only fails in
  `func_8003328C` and matches too if the variable of that function is `static`.
- **The versions for `WARPSCUS.BIN`.** Its files match with GCC 2.8.0 and 2.8.1 and with ASPSX 2.67 to 2.86. The versions
  of `SCUS_942.44` are assumed.
- **`-G8` or `-G9`, `-G0` or `-G1`.** Both match. 8 is the default of the compiler and 0 turns small data off, so they are
  assumed. `-G1` would put the strings of a file before its jump tables, `WARPSCUS.BIN` begins with a jump table.
- **Other sizes for `SCUS_942.44`.** Only one string excludes `-G7` and only one `-G10`. `-G16` fails in `func_80011FD0`
  because `D_80060B70` is declared with 16 bytes. Its real size is not known, with 17 bytes it matches too.
- With `-G8` two things get an own register as well: a small variable of another file that is declared without its size
  (`extern int x[];`), and the start values of a local array (`func_8002F678`, `func_80030940`, `func_800322D0`).
- `WARPSCUS.BIN` is taken for one file. Its code begins at 0x8006EB2C, the 30 functions with an own register lie between
  0x8006F64C and 0x80072094.
- The test functions come from seven of the ten files in [files.md](files.md) and from `WARPSCUS.BIN`. For the files that
  start at 0x80011628, 0x8001B0BC and 0x8001D16C only the small variables and stack frames were compared.
- `-g`, `-funsigned-char`, `-fno-builtin`, `-fomit-frame-pointer` and `-ffast-math` change nothing in the tests.
- PsyQ 3.7, 4.2 and 4.7 were not tested. 3.6 and older are DOS programs and were not run.
- GCC 2.7.2 frees the stack before the jump in 31 of 34 test functions, the game never does. Older ones are assumed to do the same.

## Uninitialized variables

| Fact | Consequence |
| --- | --- |
| ASPSX leaves the place of `int a;` open, only PSYLINK decides it | `place_c.py` gives it the address that belongs to its name |
| PSYLINK orders them by a hash of their names | the order in the game says nothing about the order in the source |
| PSYLINK puts them at multiples of 1, 2, 4 or 8, the largest number that is not above their size | at another address the variable has another size or is `static` |
| ASPSX orders the `static` variables of a file | all functions of a file match: their distances have to be those of the game |

## Exceptions

One file may only get other settings when two of its functions prove it independently.

## Repeating the test

```
python tools/container.py python tools/probe_compiler.py
python tools/container.py python tools/probe_compiler.py --vary small-data
python tools/container.py python tools/probe_compiler.py --diff func_80015798 --gcc 4.3
python tools/container.py python -m unittest discover tests
```
