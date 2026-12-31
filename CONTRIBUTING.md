# Contributing

Set the project up as described in the [README](README.md#building). The compiler and the tools run in a container, so
nothing else has to be installed.

## Decompiling a function

1. Choose one: `python tools/container.py python tools/next_functions.py`
2. Look at it: `python tools/container.py python tools/show_function.py func_80011FD0`
3. Try your C without changing `src`: `python tools/container.py python tools/try_code.py a.c`
4. Put it into the file of `src` it belongs to. If it is identical, add its name to `config/us/matching.txt`.
5. After adding a C file or changing `symbols.txt`: `python tools/container.py python configure.py`
6. Build: `python tools/container.py ninja`

`setup.py` also downloads [objdiff](https://github.com/encounter/objdiff) into `toolchain`. Started with `-p .` it shows
your C next to the original and builds again whenever you save. [docs/comparison.md](docs/comparison.md) explains the
tools.

## Rules

| Topic | Rule |
| --- | --- |
| Matching | only identical bytes, 99% is `partial` |
| Partial | welcome, it is checked too, but the game is built without it |
| Tricks | no inline assembly except the macros of `include/gte.h` in two functions, no `register ... asm`, no code that is only there for the compiler, see [docs/source.md](docs/source.md) |
| Decompiler output | write the code yourself, output of Ghidra, m2c or the permuter is only a hint |
| Names | local variables always say what they are, functions and globals get a name only with evidence, otherwise `func_80013FA8` |
| Compiler | never change its flags to make a function match, see [docs/compiler.md](docs/compiler.md) |
| Game data | never commit files of the game or of Sony |

## Before a pull request

```sh
python tools/container.py ninja
python tools/container.py python -m unittest discover -s tests
```

One pull request is one topic. A bot comments how much progress it makes. Your code is published under the [GPL-3.0](LICENSE).
