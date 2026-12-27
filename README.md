# Crash Bandicoot: Warped Decompilation (PS1)

A byte-exact matching decompilation of **Crash Bandicoot: Warped** for the
PlayStation, made for preservation. The goal is readable C that compiles to the
exact bytes of the retail game.

## Progress

![Progress of main](https://github.com/denzi-gh/crash-warped-decomp/raw/progress/progress.svg)

## Target

US retail release, SCUS-94244.

| File | Size (bytes) | SHA-1 |
| --- | ---: | --- |
| `SCUS_942.44` | 333,824 | `ffa9252384eb16ce5ae14061bb87c86701ab4893` |
| `S0/WARPSCUS.BIN` | 14,336 | `9b1e33ea420eeb1ecef29ceb01502fb17cb34708` |

## Building

You need Python 3.11 or newer, Docker and your own disc image.

```
python tools/setup.py "path/to/Crash Bandicoot - Warped (USA).cue"
python tools/container.py python configure.py
python tools/container.py ninja
```

| Step | What it does |
| --- | --- |
| `setup.py` | downloads the exact versions in `toolchain.lock.json`, checks them, extracts the two files from your disc |
| `configure.py` | splits both files with splat, repeat it after adding or removing a C file |
| `ninja` | rebuilds them and stops if a single byte differs from the original |

Everything without matching C is built from assembly. The compiler for the C code is proven, see
[docs/compiler.md](docs/compiler.md).

## Comparing

`setup.py` also downloads [objdiff](https://github.com/encounter/objdiff). It shows a C function next to the original and
builds again whenever you save.

```
toolchain/objdiff-windows-x86_64.exe -p .
python tools/container.py python tools/progress.py
```

The second command prints the progress. To try a version of a function without changing `src`:

```
python tools/container.py python tools/try_code.py a.c b.c
```

It prints the instructions that differ, the most similar file first. The files can lie anywhere in the project folder
except in `build`. [docs/comparison.md](docs/comparison.md) explains all three.

## Checking

`ninja` also searches the C code for tricks that only steer the compiler. [docs/source.md](docs/source.md) lists them.

```
python tools/container.py python tools/check_source.py
python tools/container.py python -m unittest discover -s tests
python -m unittest discover -s tests -p test_publish_progress.py
```

GitHub runs all three for every pull request, but without the game. Half of the tests are left out and nothing is built, so
only `ninja` on your computer finds a function that is wrong.

## Rules

- A function counts only when its bytes match and its source reads like code a
  person would write.
- No inline assembly and no tricks that exist only to steer the compiler.
- Functions that were written in assembly originally stay in assembly and are
  counted separately.

## Legal

This repository contains no game assets, no game code and no copyrighted
binaries. `setup.py` downloads Sony's development tools from a public archive.
You need your own copy of the game.
