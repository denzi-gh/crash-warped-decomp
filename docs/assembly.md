# Functions written in assembly

`python tools/find_assembly.py` lists the functions that no C compiler of the time could have written, with the
reason for each one: they read registers that nothing has set, overwrite `$s0` to `$s7` without saving them, use
`$gp` or `$k0` as ordinary registers, run on into the next function, and so on.

| Part of `SCUS_942.44` | Functions | Listed |
| --- | ---: | ---: |
| 0x8001101C to 0x80038B40, C | 409 | 2 |
| 0x80038B40 to 0x80045750, assembly | 92 | 90 |

Sony's libraries follow at 0x80045750 and were not searched. In `WARPSCUS.BIN` nothing is listed.

## Open

- `func_8003AE90` and `func_8003AEEC` lie between assembly functions and do not look compiled, but there is no
  proof. They stay open.
- `func_80019180` and `func_800192F8` are in the C part and are only listed for the geometry coprocessor. In C that
  needs the inline assembly macros of the SDK, so they were probably C functions. They stay assembly for now
  and do not count as finished.
