# Comparing C with the original

```mermaid
flowchart LR
    S[original file] --> P[splat] --> A[assembly]
    C[C file] --> K[Sony's compiler] --> O[object file]
    A --> D[objdiff]
    O --> D
    A --> B[both game files]
    O -- only matching functions --> B
    B --> H[compared with the disc]
```

| State | Meaning | Comes into the game from |
| --- | --- | --- |
| open | no C yet | assembly |
| partial | C exists, but is not finished | assembly |
| matching | listed in `config/us/matching.txt` | C |
| assembly | proven to be assembly, see [assembly.md](assembly.md) | assembly |

A C file belongs to the file of the split with the same name: `src/game/80011F68.c` to `asm/us/main/game/80011F68.s`.

## Addresses

Sony's assembler leaves the address of every variable, string and table open, and hides the names of strings and `static`
variables.

```mermaid
flowchart LR
    C[C file] --> A["CC1PSX -O2"] --> B[ASPSX] --> O[object file]
    C --> D["CC1PSX -O2 -g"] --> E[assembly with names] --> F[ASPSX] --> N[object file with names]
    O --> S{same bytes?}
    N --> S
    S -- no --> X[build stops]
    S -- yes --> P[place_c.py]
    E -- "named_object.py: sizes, which variable is meant" --> P
    C -- only WARPSCUS.BIN --> G["CC1PSX -O2 -G8"] -- sizes of variables of other files --> P
```

| In C | Address comes from |
| --- | --- |
| function, variable of a file | its name: `D_80060AA8` or an entry in `config/us/symbols.txt` |
| `static` variable of a function, called `D_80060AA8` | its name |
| string, jump table, other `static` variable of a function | the instructions of the game |

`place_c.py` fills the addresses in and compares:

| Rule | Finds |
| --- | --- |
| one in C is one in the game | one variable for two |
| one in the game is one in C | two variables for one, variables that overlap |
| a name with an address is used at this address | exchanged variables and members |
| an address of the game has a name in C | `*(int *)0x80061A84`, `int *list = (int *)0x8005C488;` |
| the content is the same | another string, table, number or pointer |
| it lies in the same section of the same program | `const` too much or missing, the wrong program |
| it is aligned like Sony's programs do it | a wrong index into a `static` array of small numbers, a variable that is too large |
| only functions that see a `static` variable use it | a variable of several functions or files that is `static` in one |

## What stops the build

| Mistake | Found by |
| --- | --- |
| a function in `matching.txt` has another instruction, address, string or table | `place_c.py` |
| a function in `matching.txt` has no C or is listed twice | `place_c.py`, `check_list.py` |
| a C file has a function that the file of the game does not have | `place_c.py` |
| functions or variables are in another order than in the game | `place_c.py` |
| a variable breaks a rule from above | `place_c.py` |
| all functions of a file match, but its constants or data are not one piece of the game, or nothing shows where they are | `place_c.py` |
| two files define the same variable, or their variables are not in the order of the files | `check_variables.py` |
| a file has another variable where a variable of another file lies. An `extern` of the main program may begin in a jump table of `WARPSCUS.BIN`, because it loads the file there | `check_variables.py` |
| a `static` variable is used by a function or file that cannot see it | `check_variables.py` |
| a variable is smaller than an instruction of the game needs, without the assembly functions that use `$gp` as their own pointer | `check_variables.py` |
| a single byte of the game files differs | `ninja` |

| Not noticed | Until |
| --- | --- |
| a string or `static` variable that no function uses | all functions of its file match |
| strings in another order, because an open function uses one first | all functions of its file match |
| a `static` variable of a function that is not finished | the function matches |
| another function uses a `static` variable, but only with an index or its address | the function has C |
| another index into a `static` array, if the functions use only one place of it | all functions of its file match and use another variable of the same section, otherwise never |
| a variable that begins in the middle of a table of the game | the table has C |
| up to three zeros too few or too many at the end of a variable, up to seven in front of a variable of eight bytes | one instruction uses bytes on both sides of the end, otherwise never |
| the size of a variable without a value, if no instruction shows it | never |
| one table or struct for several variables that lie side by side | never, the bytes are the same |
| `const` for a small variable of `SCUS_942.44` | never, the bytes are the same |
| `static` too much | another file uses the variable |
| `static` missing | its alignment shows it, otherwise never, the bytes are the same |
| a variable inside an `extern` table without a size, behind the next address that the game uses | the table gets its size |
| `extern` instead of the variable itself | never, the bytes are the same |
| another name for the same address, if the file does not define the variable | never, the bytes are the same |

Right C can be refused too:

| Message | Reason | Solution |
| --- | --- | --- |
| "longer in the game" | nothing uses the next variable, or zeros fill the space in front of the next file or of a variable of eight bytes | name for the end in `config/us/symbols.txt` |
| "is two in C, but one in the game", "overlap" | an `extern` table without a size reaches up to the next address that the game uses | its size |
| "has a number for an address" | a number or half of a `double` looks like an address, such as 0x80030201, not seen yet | none |

## Why objdiff gets prepared files

`objdiff-cli report` ignores addresses, a call of the wrong function would count as 100%. `configure.py` turns on
`name_address`, and `place_c.py` gives everything the name that the split uses:

| Case | In objdiff without it |
| --- | --- |
| strings, tables and `static` variables have no name | differs although it is right |
| another string at the same place in the file | same although it is wrong, now the text is shown |
| `list[5]` is a name of its own in the split | differs although it is right |
| the split shows a number instead of an address | differs although it is right |

`progress.py` compares every function a second time without objdiff and stops if the two do not agree. Both use the
addresses of `place_c.py`.

## Progress in the README

| Question | Answer |
| --- | --- |
| Which state is shown? | `main`, its commit stands in the image |
| Where does the image lie? | on the branch `progress`, so that no pull request changes it |
| What do the numbers mean? | the bars and the last column count bytes, the other columns functions, or bytes for the data |
| What is left out? | original assembly and Sony's libraries, also in the percentages of `progress.py` |
| What counts as open? | everything without C that is not proven to be assembly |
| When is it drawn? | GitHub draws it after every merge, `python tools/publish_progress.py` does the same by hand |

It is never drawn for another state than `main`.

### Data

`measure_data.py` looks at every byte of the sections with values: `.rdata`, `.data` and `.sdata` of both files.

```mermaid
pie showData
    title Bytes
    "Sony's libraries" : 13008
    "Game code" : 6340
    "Code between the data" : 2644
    "Only used by assembly" : 2196
    "WARPSCUS.BIN" : 238
```

| State | Meaning |
| --- | --- |
| matching | a variable of a C file, or a string or table of a function in `matching.txt`, with the same bytes at the same address. The zeros behind it count too if there are at most three, or at most seven in front of a table with an alignment of eight in the same C file |
| open | everything else, also strings and tables of partial functions |
| partial | does not exist, the build stops at a variable with other content |

| Part | Counts | Measured by |
| --- | --- | --- |
| Game code | yes | the rest of `SCUS_942.44`. Only functions of `WARPSCUS.BIN` use 116 bytes of it |
| WARPSCUS.BIN | yes | lies in this file |
| Only used by assembly | yes | only functions from 0x80038B40 to 0x80045750 use the address. Whether it was C is not known |
| Sony's libraries: 0x80010880 to 0x8001101C, 0x8005BBD8 to 0x8005BC58, 0x8005DDC4 to 0x80060878 | no | Sony's functions use only these addresses, `_gp`, `_stacksize`, `_ramsize` and the borders of the program. The second one is code |
| Code between the data: 0x8005D370 to 0x8005DDC4 | no | func_8001166C and func_8001E78C call it, it ends with `jr $ra` and uses the geometry coprocessor. It is not in the numbers of the functions either |

| Not in any number | Reason |
| --- | --- |
| variables without a value | 0x80060A38 to 0x80061000, 1,480 bytes, are zeros in the file. The others are not in it |
| 0x8003AE8C, four bytes | the variable `D_8003AE8C` lies between two functions of the assembly |
| 776 bytes in 111 gaps | zeros between functions, 10 gaps in the assembly and 101 in Sony's libraries |
| 0x8006EB2A, two bytes | `E0 68` between the last string of `WARPSCUS.BIN` and its first function |
| 0x80072224, 84 bytes | zeros up to the end of `WARPSCUS.BIN`, the last word is its checksum: func_80016234 compares it with func_80012634 |

A part begins at an address that an instruction uses and ends at the next one. Names in `symbols.txt` change nothing, but
`ignore:true` does: the split then shows a number instead of the address. A fork that changes a part gets no numbers.

## Progress of a pull request

GitHub builds the base and the state after the merge, and a bot comments the difference.

```mermaid
flowchart LR
    P[pull request] --> C["check: tests without the game"]
    C -- passed --> M["measure: both builds with the game, no network"]
    M -- numbers --> B["comment: image and table"]
```

| Question | Answer |
| --- | --- |
| Which code runs? | the tools of the base for a fork, those of the branch for a branch of this repository |
| What is taken from a fork? | `.c` and `.h` in `src` and `include`, and the lists `explained.txt`, `matching.txt` and `symbols.txt` |
| A fork changes the build, the tools or other files in `src`, `include` and `config`? | the comment says that they are not measured, and `build` is red |
| Why not the macros in `include`? | they could write the game into the result |
| Where does the game come from? | from a private repository, its key is only in `measure` and in the job that draws `main` |
| Who can write? | only `comment`, which gets numbers, names and states, and the job that draws `main` |
| When is it measured? | after every push to the pull request if `check` passes, the image names both commits |
| Why is the comment old? | `check` fails, or the pull request has conflicts, then GitHub does not start it |
| Where do the images lie? | under `refs/progress/`, one for each pull request |
| The build stops? | the comment says so and `build` is red, the log stays empty because it could show the game |
| The measurement itself stops? | the same, the details of `build` lead to the log |

## Trying a version

`try_code.py` compiles C files, compares them like the build does and changes nothing. It treats every identical function
as if it were listed in `matching.txt`.

| Output | Meaning |
| --- | --- |
| `func_80011FD0: identical` | same bytes, and what it uses lies where the game has it |
| lines behind the functions | what still stops the build: variables, order, constants, tricks |
| nothing behind them, exit code 0 | the functions can go into the file in `src`, which keeps those of `matching.txt` |

As soon as all functions are identical, it searches for tricks, see [source.md](source.md), as if the file were already in
`src`: with its reasons in `explained.txt` and next to the other C files as `ninja` has built them last. Reasons without
a finding are only named for the tried functions, not for variables and types.

| Difference | Usual reason |
| --- | --- |
| register | other order of variables or calculations |
| stack | other number or size of local variables |
| type | other size or sign of a variable |
| name | another function or variable |
| number, jump, instruction | another value, condition or calculation |
| only in C, only in the game | something is missing or too much |

Two more tools help to choose and to understand a function:

| Tool | Shows |
| --- | --- |
| `next_functions.py` | functions without C that are not proven to be assembly, short ones with few unknown names first |
| `show_function.py func_80011FD0` | its assembly, who uses it, what it calls, other names with their text |

`python tools/container.py python tools/service.py` keeps the container open for programs that try many versions. It reads
one request per line and answers with one line, as soon as a tool has ended.

```
{"id": 1, "command": ["try_code.py", "a.c"], "files": {"a.c": "int a;"}, "seconds": 10}
{"id": 1, "code": 1, "output": "no function\n"}
```

| Request | Meaning |
| --- | --- |
| `id` | comes back with the answer, the order can be another one |
| `command` | a file of `tools/` and its arguments |
| `files` | content of files that only exist for this request |
| `seconds` | the tool is ended after this time, 60 without it, at most 3600 |

| After a change of | The service |
| --- | --- |
| tools, names, split | loads them again |
| `toolchain.lock.json`, `Containerfile` | answers that it has to be started again |

| Measured on Windows with 38 files | Seconds |
| --- | ---: |
| container without service | 2.2 |
| first request to the service | 3.1 to 3.8 |
| version that differs | 0.1 to 0.5 |
| identical, with the search for tricks | 0.4 to 1.0 |
| `func_80015798`, identical, 394 lines | 4.8 to 5.4 |

## After a change of types or headers

The build only notices a changed function if it is in `matching.txt`. `changed_functions.py` compiles the C files of two
versions and also names the partial ones.

```
python tools/changed_functions.py
```

| Compared with the files as they are now | Command |
| --- | --- |
| `origin/main`, where the branch left it | `changed_functions.py` |
| last commit | `changed_functions.py HEAD` |
| any other commit, where the branch left it | `changed_functions.py 640614f` |

| Output | Meaning |
| --- | --- |
| `src/game/80028D8C.c: func_80031CF0: changed` | other instructions, address, string or table, for a variable another value, size, alignment or section |
| `new`, `removed` | only one version has it, also a `static` variable of a function with a new name |
| `0 of 17 functions and variables differ`, exit code 0 instead of 1 | the change has no effect on the code |

| Not reported | Reason |
| --- | --- |
| a new name for an address in `symbols.txt`, an `extern` struct for variables side by side | same code |
| another order of functions in a file | the build stops |
| another version of the compiler or of `tools/` | both versions are compiled with the present one |
| whether a changed function is closer to the game | `try_code.py` and `progress.py` show it |
