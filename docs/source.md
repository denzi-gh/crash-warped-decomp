# Checking the C code

A fake match is C that has the right bytes only because it tricks the compiler. `check_source.py` searches for it in every
file of `src`. `ninja` runs it too and stops if something is found.

```
python tools/container.py python tools/check_source.py
```

```mermaid
flowchart LR
    C[C file] --> R[rules] --> F[findings]
    C --> L[every part changed once] --> M[modern compiler]
    M -- same code --> S[Sony's compiler] --> F
    F -- forbidden --> X[build stops]
    F -- questionable --> E{reason in explained.txt?}
    E -- no --> X
    E -- yes --> O[build goes on]
```

Nothing here proves that code is natural. That stays the job of a reviewer, see [Left to the reviewer](#left-to-the-reviewer).

## Leaving out

A part without a meaning changes nothing for a modern compiler. Whether it changes something for Sony's compiler shows what
it is there for.

| Modern compiler | Sony's compiler | Result |
| --- | --- | --- |
| other code | not asked | the part has a meaning |
| same code | other code | `trick`, or `constant` and `copy` for a variable |
| same code | same code | `superfluous`, except the parts below |

| Not reported if Sony's compiler agrees | Why |
| --- | --- |
| variables, arrays and empty cases | they can make code easier to read |
| casts to another type | they can show what is meant |
| shifts by 0, calculations with macros and enums | the number has a meaning |

| Part | Tried instead |
| --- | --- |
| statement, first value, empty case | nothing |
| two changes of one variable, up to four statements apart | nothing, or one operand of the first value |
| condition, comparison | always true, always false, the first eight cases of a `switch` |
| loop | one round |
| calculation | one of its operands, 0, a shorter calculation of up to eight parts with the same result; conditions with `&&` or `\|\|` are not compared with each other, such as `(a < b) == (c < d)` |
| `i[array]`, `(&x)[0]`, `(array + 1)[i - 1]` | the usual way to write it |
| cast | its value |
| variable that is a constant or a copy, also for a while | its value |
| array that is only used with fixed numbers | one variable for each |

A shorter calculation is found by trying one hundred sets of numbers. The modern compiler is clang 22 from the package in
`toolchain.lock.json`. It only takes part in this check, the game never gets its code.

## Forbidden

| Rule | Example |
| --- | --- |
| `assembly` | `asm("")`, `register s32 x asm("$4")`, `__attribute__((section(".data")))` |
| `once` | `do { ... } while (0)`, `while (1) { ...; return x; }`, `for (i = 0; i < 1; i++)` |
| `condition` | `if (0)`, `if (1)`, `x \|\| 1` |
| `effect` | `x = x`, `x;`, `if (x) {}` |
| `unused` | variables that nobody needs, such as arrays that fill the stack, except `dead` and `unread` |
| `offset` | `*(s32 *)((u8 *)object + 0x14)`, `((s32 *)object)[5]`, `*(s32 *)(data + 4)`, also through a `void *`: a struct describes it |
| `address` | `*(s32 *)0x80060A90`, also when it is calculated |
| `name` | `iVar1`, `local_18`, `temp_v0`, `var_s1`, `arg0`, `new_var`, types such as `uint` and `undefined4` |
| `branch` | `#if`, except around a whole header |
| `comment` | more than one line or six words |
| `conflict` | variable, function, type, macro or enum with another meaning in another file, two names for one address |
| `syntax` | anything that cannot be read, control characters, lines with `#` that the preprocessor leaves for the compiler, arrays with a variable size |

Only the macros of `include/gte.h` for the geometry coprocessor may contain `asm`, two of Sony and 13 of this project with
one instruction each, see [assembly.md](assembly.md#macros-for-the-geometry-coprocessor):

| Condition | Otherwise |
| --- | --- |
| it stands in `func_80019180` or `func_800192F8` | `assembly` |
| it comes from a macro that `include/gte.h` defines | `assembly` |
| name and text of the macro are in the lists `SONY` and `OWN` of `tools/c_rules.py`, its only parameter stands in the brackets | `assembly` |
| the text between the operands is the text of the macro, no other macro changes it | `assembly` |
| no operand has an effect of its own, such as `count++` or a call | `assembly` at the operand |

Outside of functions they are `syntax`.

## Questionable

| Kind | Rules |
| --- | --- |
| left out | `trick`, `superfluous`, `constant`, `copy` |
| memory | `pointer`, `index`, `size`, `hardware`, `union`, `unknown`, `rest`, `casts` |
| control | `goto`, `switch`, `option`, `block`, `comma`, `assignment`, `truth` |
| doubled | `double` |
| variables | `register`, `volatile`, `const`, `unread`, `dead`, `number`, `void` |
| compiler | `extension`, `prototype`, `warning` (`-Wall -W` of Sony's compiler) |

| Not reported | Why |
| --- | --- |
| warnings about unused variables, statements without effect | the rules above find them |
| warnings about signed and unsigned numbers, missing enum values | matter of style |
| `const` for a variable in `.rdata` | the game says so |
| `archive->offsets[5]` with `s32 offsets[1]` behind the other fields | the game has such tables |

They can be natural. Each place needs its finding and a reason in `config/us/explained.txt`:

```
src/game/80011F68.c: func_80012000: goto: goto out
    shared with the error exit
```

| Reasons | |
| --- | --- |
| changed code of the finding | needs a new reason, a checksum stands for the end of long lines |
| the same line twice | needs two |
| reason without its place | error |
| reason with words such as compiler, match, same bytes, needed, permuter, register allocation | error |

| Local variable that nobody reads | Rule |
| --- | --- |
| struct or array, every number is copied exactly once from memory, at most shifted once by a constant | `dead` |
| single number from a `volatile` variable | `unread` |
| any result of a call, any `static` variable | `unread` |
| anything else, also a copy that Sony's compiler keeps in a register or never stores, or whose type has no name or stands inside the function | `unused`, forbidden |

A reason for `dead` names the instructions of the game that make the copy.

## Macros

Every rule applies after macros are replaced.

| Macro | Reported |
| --- | --- |
| in a file of `src` | at every use, `NAME(x) -> its text` |
| in a folder `include`, such as Sony's headers | once, at its definition, but at every use if it is there without a meaning; `offset` is only `pointer` there, unless the number comes from the game |
| `#define TRACE(text) ((void)0)`, switched off | not at all |
| `do { ... } while (0)` around several statements | only if the bytes change without it |
| `(on) ? a : b`, used with a constant | not at all |

## Left to the reviewer

| Not found | Why |
| --- | --- |
| order of statements, declarations and operands | every order is natural |
| types that are wider or narrower than needed | nobody knows the original type |
| one struct or array instead of several variables | looks like real data |
| a variable that only a macro of `include/gte.h` writes, such as `s32 kept; get_flags(kept);` | its instruction has to be in the game |
| parameters that nobody uses | some originals have them |
| functions that do nothing, if they are called | could be left from debugging |
| three or more statements or numbers that cancel each other | too many combinations |
| two statements with different variables, such as `far = near + 5; return (far - 5) * count;` | too many combinations |
| two statements of which the second does more, such as `range = near + 5; range -= count + 5;` | too many combinations |
| other fields that are read through a last field such as `s32 offsets[1]` | the game has such tables |
| the end of an array that is read through several variables or in a loop | the end itself is natural |
| an index that is no constant and points behind an array, such as `end[count]` or `table[count + 4]` | `end[-count]` is natural |
| address of a variable or function in a local variable | shortens long names |
| arrays that are larger than needed or only used through a pointer | nobody knows the original size |
| one same statement before two ways out of the same place, or any number at the end of both branches of one `if` that go on behind it | often written like this |
| same statements before two different ends, such as `return 1` and `return 2`, or `break` and the `return` behind it | the difference can be the reason |
| doubled code with one changed statement in it | too many combinations |
| more local variables than needed, one variable for two purposes, inner variables with the name of an outer one | matter of style |
| a pointer that starts behind its table, `next = list + 1; next[i - 1]` | useful in some loops |
| a `case` with the same statement as `default`, unused `...`, loops written out | could be natural |
| names and comments without a meaning, such as `pad` or `dummy` | only a reader notices |

## Does it work?

| Test | Result |
| --- | --- |
| about 600 planted findings on 550 lines in `tests/source` | each is found in its line, nothing else is reported |
| 10 tests with the macros of the coprocessor | the macros are allowed, each planted way around a condition is found, and a test fails without the condition |
| about 80 natural functions in `natural.c` | nothing forbidden |
| 42 functions of the compiler proof | nothing forbidden, 8 of 38 files need reasons |
