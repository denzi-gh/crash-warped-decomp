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
| uses the geometry coprocessor | inline assembly macros of the SDK or of the project |

Inline assembly and a register variable for `$zero` could also write the proofs. Both are assumed not to be there,
except for the [macros](#macros-for-the-geometry-coprocessor) in `func_80019180` and `func_800192F8`.

| Part of `SCUS_942.44` | Functions | Proven | Only hints | Not listed |
| --- | ---: | ---: | ---: | ---: |
| 0x80011628 to 0x80038B40, C | 402 | 0 | 2 | 400 |
| 0x80038B40 to 0x80045750, assembly | 96 | 70 | 24 | 2 |
| 0x8005D370 to 0x8005DDC4, assembly between the data | 3 | 2 | 1 | 0 |

The two in the C part are `func_80019180` and `func_800192F8`, only listed for the geometry coprocessor. They do not stay
assembly: written in C with the macros of `include/gte.h`, both are identical.

`tests/test_assembly.py` compiles C that comes close to the proofs and checks this table.
Sony's libraries were not searched. In `WARPSCUS.BIN` nothing is listed.

## Macros for the geometry coprocessor

Sony's macros are in `INLINE_C.H` of the SDK. Seven public copies were read, none is part of this repository:

| Version | Copy |
| --- | --- |
| 3.5, 3.6, 3.7 | `INLINE_C.H` in https://github.com/sozud/psy-q |
| 4.0 | `include/psy-q-4.0/INLINE_C.H` in https://github.com/sozud/mmx4 |
| 4.3, 4.4, 4.5 | `psyq_4.3/include/inline_c.h`, also in `psyq_4.4` and `psyq_4.5`, in https://github.com/FoxdieTeam/psyq_sdk |

The older `INLINE.H` of 3.3 (first copy) and `INLINE_O.H` move each pointer to `$12` first and fit even less.

| Fact | Source |
| --- | --- |
| no macro gives a value back to C, results only go to memory | all seven copies |
| memory is reached as `0( %0 )` or with fixed numbers behind a pointer | all seven copies |
| `gte_rtps` and `gte_rtpt` are two `nop` and a placeholder, `.word 0x0000007f` and `.word 0x000000bf` | all seven copies |
| `DMPSX` writes the commands into the object file after compiling | Sony's `3.3/PSX/DOC/JP/DMPSX/ABSTRACT.TXT` in the first copy |
| they become 0x4A180001 and 0x4A280030 | the same `nop`, `nop`, command in the game |
| ASPSX 2.79 knows no `rtps`, `rtpt` and `avsz3`, but takes `cop2 0x0180001`, `c2`, `.word`, `lwc2`, `swc2`, `mtc2`, `mfc2` and `cfc2` with register numbers | tried |

`DMPSX` is not used here, so `gte_rtps` and `gte_rtpt` in `include/gte.h` contain its numbers in place of the
placeholders. The two `nop` and the operands are those of Sony, the layout of the text is not.

What `func_80019180` and `func_800192F8` contain:

| Instructions | Where | Macro of Sony |
| --- | --- | --- |
| `nop`, `nop`, `rtpt` | 0x800191D8, 0x8001935C | `gte_rtpt` |
| `nop`, `nop`, `rtps` | 0x800192BC, 0x800195E8 | `gte_rtps` |
| `mtc2` to `$0` to `$5` from ordinary registers | both | none, only `gte_ldlv0` has a `mtc2` to one of them, from `$12` to `$0` |
| `cfc2` from `$31` into such a register | both | none, `gte_stflg` goes through `$12` into memory |
| `mfc2` from `$17` to `$19` into such a register | both | none, `gte_stszotz` only stores a quarter of `$19` |
| single `swc2` of `$12`, `$13` or `$14` with the distance in the instruction | both | none, `gte_stsxy` and its relatives store at the pointer itself |

| Statement | Certainty |
| --- | --- |
| no macro fixes the registers: the same `mtc2` to `$0` takes `$a2` at 0x80019198 and `$a3` at 0x8001931C | proven |
| no macro fixes the distances: `swc2 $14` stores at 0x18, 0x20 and 0x2C behind the start of the primitive | proven |
| Sony's macros cannot write these moves | proven for the copies above |
| the compiler chose registers and distances | assumed, C with the macros below gives the same bytes |
| the original had macros of its own for these moves, one instruction each | assumed, because of the lines above |
| these macros were `volatile`, which keeps their order | assumed: all macros of Sony are, and without it at `get_...` and `store_...` 83.71% and 94.48% of the two functions fit |

`include/gte.h` therefore has 13 macros that are not from Sony, with names of this project: `set_...` for `mtc2`, `get_...`
for `cfc2` and `mfc2`, `store_...` for `swc2`. They are allowed as an exception by a decision of the project,
for these two functions only, see [source.md](source.md#forbidden).

## Open

- The first five functions after the C part (0x80038B40 to 0x80038DB0) have only hints. The first proven one is
  `func_80038DD8`, so the border at 0x80038B40 is assumed.
- The other 19 with only hints and the 2 that are not listed (`func_8003AE90`, `func_8003AEEC`) lie between proven
  ones. They are probably assembly too, but there is no proof.
- `func_8001166C` calls `func_8005D370` and `func_8001E78C` calls `func_8005D968`, both lie in the data and are proven.
  `func_8005D898` lies between them, and only these two call it. It takes its values from `$t8` and `$t9` and returns
  one in `$s5`, so it is probably assembly too.
