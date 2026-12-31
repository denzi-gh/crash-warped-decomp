# Functions written in assembly

`python tools/find_assembly.py` lists the functions that do not look like compiled C, with the reasons for each one.
A function counts as **proven** only with a reason from the first table.

| Proof | Why GCC 2.8.1 and ASPSX 2.79 cannot write it from C |
| --- | --- |
| jumps with a branch that is always taken | GCC writes `j`, except inside of 64-bit shifts, which the tool recognizes |
| runs on into the next function | a C function ends with a jump or a call |
| calculates with a stop on overflow (`add`, `addi`, `sub`, `neg`) | GCC writes `addu`, `addiu` and `subu` |
| reads or loads `$at` as an ordinary register | GCC only uses it to call a constant address, for a register variable ASPSX ends with an error |

| Only a hint | How C can do it |
| --- | --- |
| reads registers that nothing has set, overwrites `$s0` to `$s7` without saving, leaves or only sets results in other registers | `register int x asm("$22")` outside of functions keeps a register for the whole file |
| uses `$gp`, `$k0` or `$k1` | the same |
| jumps through a register other than `$v0` and `$ra` | `goto *p` with a parameter, but all 23 jumps of the C part use `$v0` |
| loads zero with `addiu` | one half of a 64-bit constant |
| keeps its data behind its code | a variable with a `section` attribute at the start of the next file |
| uses the geometry coprocessor | inline assembly macros of the SDK |

Inline assembly and a register variable for `$zero` could also write the proofs. Both are assumed not to be there.

| Part of `SCUS_942.44` | Functions | Proven | Only hints | Not listed |
| --- | ---: | ---: | ---: | ---: |
| 0x80011628 to 0x80038B40, C | 402 | 0 | 2 | 400 |
| 0x80038B40 to 0x80045750, assembly | 96 | 70 | 24 | 2 |
| 0x8005D370 to 0x8005DDC4, assembly between the data | 3 | 2 | 1 | 0 |

`tests/test_assembly.py` compiles C that comes close to the proofs and checks this table.
Sony's libraries were not searched. In `WARPSCUS.BIN` nothing is listed.

## Open

- The first five functions after the C part (0x80038B40 to 0x80038DB0) have only hints. The first proven one is
  `func_80038DD8`, so the border at 0x80038B40 is assumed.
- The other 19 with only hints and the 2 that are not listed (`func_8003AE90`, `func_8003AEEC`) lie between proven
  ones. They are probably assembly too, but there is no proof.
- `func_8001166C` calls `func_8005D370` and `func_8001E78C` calls `func_8005D968`, both lie in the data and are proven.
  `func_8005D898` lies between them, and only these two call it. It takes its values from `$t8` and `$t9` and returns
  one in `$s5`, so it is probably assembly too.
- `func_80019180` and `func_800192F8` lie in the C part and are only listed for the geometry coprocessor. They were
  probably C functions. They stay assembly for now and do not count as finished.
