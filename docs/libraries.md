# Sony's libraries

The libraries fill 0x8001101C to 0x80011628 and 0x80045750 to 0x8005BBD8. They stay assembly and do not count as progress.

| Library | Named functions | PsyQ versions with the same bytes | Version stamp in the game |
| --- | ---: | --- | --- |
| `MALLOC` | 7 | 3.4 | |
| `LIBAPI` | 47 | all but one: 4.2 to 4.5 | `41 20` |
| `LIBC` | 17 | 4.0 | `40 00` |
| `LIBCARD` | 12 | 4.0 | `40 00` * |
| `LIBCD` | 49 | 4.0 | `40 00` * |
| `LIBETC` | 25 | 3.7, 4.0 | `40 00` * |
| `LIBGPU` | 11 | 4.4 to 4.7 | `40 11` * |
| `LIBGTE` | 8 | 4.0 | `40 00` |
| `LIBPAD` | 6 | 4.6, 4.7 | `41 10` * |
| `LIBSN` | 3 | 3.4, 3.6 to 4.6 | |
| `LIBSND` | 61 | all but one: 4.0 | `40 40` * |
| `LIBSPU` | 39 | 4.1, 4.2 | `40 31` * |

A stamp is `Ps`, the number of the library, a date and the version. With * the library is only inferred from its number.
The game used updates between PsyQ 4.0 and 4.2. The signatures only have the main releases, so a later one can match first.

## Where the names come from

- The object files of each PsyQ version are listed byte by byte in
  [psx_psyq_signatures](https://github.com/lab313ru/psx_psyq_signatures). Only addresses that the linker fills in are left open.
- A function has a name when a whole object file matches and leaves one name for one address.
- Zero bytes at the end of an object file are ignored.
- An object file under 40 bytes only counts when it is a call to the BIOS. Shorter code can match by chance.
- 285 of 409 functions have a name. The others keep `func_` and their address.
