# Compiler

The game code was compiled with **GCC 2.8.1** and **ASPSX 2.79** (PsyQ 4.4), with **`-O2 -G8`**.
This holds for the C code of `SCUS_942.44` (0x8001101C to 0x80038B40) and for `WARPSCUS.BIN`.
The settings are in `tools/compile_c.py`. They do not change to make a function match.

## Evidence

| GCC | Matching files, of 31 |
| --- | ---: |
| 2.8.1 | 31 |
| 2.8.0 | 30 |
| 13 others | 0 to 5 |

- The 32 functions in `tests/compiler` are compared with the game word by word, addresses included.
- Ten of the functions were written after the settings were fixed, and all ten match.
- Other `-O` and `-G` values match fewer files.
- ASPSX 2.56 to 2.79 match all files, older and newer versions do not.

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
