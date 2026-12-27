# Files

The C part of `SCUS_942.44` was compiled from **at least eight files**. The split in `config/us/scus_942.44.yaml` uses ten.
`python tools/check_files.py` checks the split against the proofs below and computes both the ranges and the minimum.

## Proofs

`tests/test_proofs.py` tries them out with Sony's own compiler, assembler and linker, and with `-G8`. They
say nothing about `WARPSCUS.BIN`: with `-G0` it has no small variables, and strings and tables keep the order of the code.

| Trace | What it proves |
| --- | --- |
| A function reaches a small variable through `$gp` | The variable is defined in its file |
| A function stores a small variable through `$at` | The variable is defined in another file |
| Order of the variables in `.sdata` and in `.sbss` | Files follow each other in the order of their code |
| A string follows a jump table in `.rodata` | A new file starts: each file has its strings first |
| Two jump tables differ in address modulo 8 | Different files: tables are aligned from the start of their file |

A load with the full address is only a hint. A file that declares `extern int x[];` first loads its own variable that way too.

## Starts

Each range holds if the other nine starts are right.

| Start | Range | Proof | Why at this function (assumed) |
| --- | --- | --- | --- |
| 0x80011628 | certain | Sony's `malloc` ends here | `main` |
| 0x80011F68 | none | none | loads 0x80060878 with its full address, the first variable of `.sdata` |
| 0x8001235C | 0x80012224 to 0x8001242C (*) | string 0x80010068 follows jump table 0x80010000 | 0x800123F4 is only called from the new file |
| 0x8001549C | 0x80015230 to 0x800154AC (*) | string 0x80010230 follows jump table 0x80010148 | only called by 0x800154AC, which loads 0x800608A4 with its full address |
| 0x8001B0BC | 0x80017F98 to 0x8001B7A0 | jump tables 0x80010318 and 0x8001036C are aligned differently | the first in the range to load 0x80060A90 with its full address |
| 0x8001D16C | 0x8001CD28 to 0x8001D16C, if one start explains both proofs | jump tables 0x800103C4 and 0x800103E0: 0x8001CD28 to 0x8001DDF4; 0x80060A98 stored through `$at`: 0x8001C3F8 to 0x8001D16C | data of 0x8001B7A0 and 0x8001CD80 alternates |
| 0x80020F04 | 0x8001E34C to 0x80027EC0 | string 0x800103F8 follows jump table 0x800103E0 | no calls across |
| 0x80028D8C | 0x80021E60 to 0x8002A97C | 0x80060AA4 stored through `$at` | one call across |
| 0x80032FC8 | 0x80032DF8 to 0x80033000 | jump tables 0x800104E0 and 0x8001057C are aligned differently | first sound function, after 20 empty ones |
| 0x80035410 | 0x80035410 to 0x80035D08 | string 0x80010660 follows jump table 0x8001064C | only called from the new file |

(*) Narrowed by variables that several functions reach through `$gp`. From the strings alone the ranges are
0x80012224 to 0x800132F8 and 0x80015110 to 0x8001742C.

"Across" counts calls between functions that are at most 40 functions apart.
The tool also lists the functions inside a range where no file can start.

## What is not certain

- 0x80011F68 has no proof. Its functions may belong to the file of `main`.
- 0x80020F04 and 0x80028D8C may be one start between 0x80021E60 and 0x80027EC0.
- There can be more files. A border without a trace stays invisible.
- A header can define a variable in two files, then both use `$gp`. The split assumes that there is none.
- Two files can share a named `const` array. The split assumes that every string belongs to the file that uses it.
- A file that writes before its own small array (`table[-1] = x`) does it through `$at` too. The split assumes that none does.
- `.bss` is no evidence: the functions that use its variables do not follow the order of the files.
- The original names of the files are unknown. Until the code is C, a file is named after its first function.
