# Pages

The game reads its levels in pages of 64 KB from the disc. `src/game/8001235C.c` loads them, `include/pages.h` holds
the shared types. This lists what the names in both files rest on.

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>, `ns.h` and `common.h`. Only facts
and names come from there.

## States of a page

```mermaid
stateDiagram-v2
    FREE --> WAITING: func_80013D04
    WAITING --> READING: last page of a read
    WAITING_PART --> READING_PART: other pages
    READING_PART --> READ: marker overwritten
    READING --> READ: CdReadSync done
    READ --> LOADED: func_800126D0
    READ --> SOUND_WAITING: sound page
    SOUND_WAITING --> SOUND_SENDING: SPU transfer started
    SOUND_SENDING --> LOADED: transfer done
    LOADED --> FREE: func_80012B00
    LEFT_OVER --> FREE: func_80012B00
    TO_FREE --> FREE: func_800132F8
```

| State | Value | Evidence |
| --- | --- | --- |
| `STATE_FREE` | 1 | pages in this state are taken by func_80013D04 |
| `STATE_WAITING` | 2 | func_800132F8 starts `CdRead` for it through func_80013050 |
| `STATE_READING` | 3 | func_800132F8 waits for `CdReadSync` through func_80013000 |
| `STATE_READ` | 4 | the next step hands the page to func_800126D0 |
| `STATE_SOUND_WAITING` | 10 | set for pages of kind 3 and 4, waits for `SpuIsTransferCompleted` |
| `STATE_SOUND_SENDING` | 11 | set on the page and its sound page when the transfer to the sound RAM starts |
| `STATE_WAITING_PART` | 12 | set by func_80013D04 for all but the last page of one read |
| `STATE_READING_PART` | 13 | func_800132F8 waits until `READ_MARKER` is overwritten |
| `STATE_LOADED` | 20 | set by func_800126D0 when the entries of a page are known |
| `STATE_LEFT_OVER` | 21 | texture page of the last level, see func_80014BC8 |
| `STATE_UNAVAILABLE` | 30 | first 8 texture pages, sound pages without room, a page while func_800126D0 works on it |
| `STATE_TO_FREE` | 31 | func_800132F8 frees it on the next call |

Crash 1 uses the same numbers for the same steps (`ns.c`).

## Numbers

| Name | Value | Evidence |
| --- | --- | --- |
| `PAGE_MAGIC` | 0x1234 | first half word of every page, checked by func_80012588; Crash 1 `MAGIC_PAGE` |
| `ENTRY_MAGIC` | 0x100 | upper half of 0x100FFFF at the start of an entry, func_8001235C; Crash 1 `MAGIC_ENTRY` |
| `READ_MARKER` | 0x8765 | written behind the sectors of a read, func_800132F8 waits until it is gone |
| `CHECKSUM_START` | 0x12345678 | first value of the checksum in func_80012634 |
| `PAGE_NUMBER` | `index << 1 \| 1` | always odd, see `IS_PAGE_NUMBER`; func_80012CBC goes from the index to the number and back before it reads the table of pages (`sll` at 0x80012DBC, `sra` at 0x80012DC0). For func_80013D04 the same way back is assumed |
| `NO_FREE_PAGE` | -12 | returned when no page fits; Crash 1 `ERROR_NO_FREE_PAGES` |
| `NO_MEMORY` | -15 | returned when `malloc` fails; Crash 1 `ERROR_MALLOC_FAILED` |
| `READ_FAILED` | -16 | returned when `CdReadSync` reports an error; Crash 1 `ERROR_READ_FAILED` |
| `BAD_MAGIC` | -18 | returned when `PAGE_MAGIC` is missing; Crash 1 `ERROR_INVALID_MAGIC` |
| `NOT_OPEN` | -18 | in the table of pages for a page that is not in memory; Crash 1 `NULL_PAGE`, the same number twice |
| `NOT_FOUND` | -10 | an entry that is not in the table of places; Crash 1 `ERROR_INVALID_REF` |
| `SUCCESS` | -255 | returned when nothing went wrong; Crash 1 `SUCCESS`, everything above it is an error |
| -14 | -14 | returned by func_8001235C for an unknown kind and by func_80013A30 on every path; Crash 1 calls it only `ERROR`, so it has no name |
| `SECTOR_SIZE` | 0x800 | sector of a CD-ROM |
| `SPU_SIZE` | 0x80000 | sound RAM of the PlayStation |
| `SPU_BLOCK` | 16 | sound data is moved in blocks of 16 bytes |
| `SOUND_PAGE_SIZE` | 0xFF90 | room of one sound page in func_80014BC8 and func_80015230 |

## Kinds

| Name | Value | Kind of | Evidence |
| --- | --- | --- | --- |
| `PAGE_REQUEST` | 0 | slot in `Level.requests`, without memory | set by func_80014BC8 |
| `PAGE_MEMORY` | 1 | slot in `Level.pages`, with 64 KB of memory | set by func_80014BC8 |
| `PAGE_TEXTURE` | 2 | slot in D_80060D70, a place in VRAM | set by func_80014BC8 |
| `PAGE_SOUND_3` to `PAGE_SOUND_5` | 3 to 5 | slot in D_80060BB8, a place in sound RAM | set by func_80015230 |
| `CONTENT_ENTRIES` | 0 | page on the disc with entries | func_800126D0 links its entries |
| `CONTENT_TEXTURE` | 1 | page on the disc with a texture | func_800126D0 copies it to VRAM |
| `CONTENT_SOUND_3` to `CONTENT_SOUND_5` | 3 to 5 | page on the disc with sounds | func_800132F8 sends it to the sound RAM, into a slot of the same number |

## Kinds of entries

D_8005BC98 has one row for each of the 22 kinds. The third word of an entry is its index, `KIND_COUNT` the limit of each
loop, 0x1C bytes the distance of two rows. Nothing in the game reads the names, that they have 8 bytes is assumed.

| Field | Called by | Kinds |
| --- | --- | --- |
| `unk08` | func_80014BC8, before the memory for pages is taken | NONE, SLST, CPAT, BINF, OPAT, ADIO, MIDI, PBAK, VIDO |
| `unk0C` | func_80014BC8, as its last step | LDAT, OPAT |
| `loaded` | func_800126D0, for each entry of a page that is now in memory | TGEO, WGEO, ZDAT, GOOL |
| `unloaded` | func_80012B00, for each entry of a page that is given up | ZDAT |
| `unk18` | func_80015110, before the memory of the level is freed | NONE, SLST, BINF, OPAT, ADIO, MIDI, PBAK, VIDO |

SVTX, TPAG, INST, VCOL, LINK, RAWD, IPAL and SDIO have no function. VIDO has its two only in levels 2 and 60. That the
table belongs to this file is assumed: it lies between those of `80011F68.c` and `8001549C.c`, and
`8001549C.c` writes the row of VIDO.

## Textures in VRAM

func_80014BC8 gives each of the 16 texture slots its place. Slot `i` lies at x = `i % 4` × 256, y = `i / 4` × 128, the same
place func_800126D0 copies a texture page to.

| Part of `unk1C` | Value | Evidence |
| --- | --- | --- |
| `clut` | `column << 8 \| row << 17` | `GetClut(x, y) << 4` for this place; Crash 1 `clutx`, `cluty` |
| 0x80 | for odd rows | Crash 1 the same |
| `position` | `column << 2`, 0x10 from slot 8 | page bits of `GetTPage` for x and y = 0 or 256; Crash 1 `pagexy` |
| 0x80000002 | always | marks an id instead of a pointer, see `IS_TEXTURE_ID` |

## Compressed pages

`LevelFile.unk420` holds one word for each page, room for 64. Nothing in `src/game/8001235C.c` unpacks a page.
func_800131CC marks a page as compressed (`Page.unk0A`) only if `compressed` is not 0, and it is always 0; func_80013050
reads such a page from its own sector to the end of the buffer.

| Name | Value | Evidence |
| --- | --- | --- |
| `COMPRESSED_SECTORS` | low 6 bits | the number of sectors read instead of 32 |
| `COMPRESSED_START` | the rest | added to the sector of the level's pages |
| `savings` | 32 minus the sectors read | the shorter read is placed at the end of the buffer |

## Sound memory

func_80015230 divides the sound RAM from its end downwards.

| Part | Size | Pages |
| --- | --- | --- |
| instruments of the level | entries of kind `INST` × 0xFF90 − 0x1110 | kind 4, one each 0xFF90 |
| level specific sounds | `pageSize` each | kind 5, count from the table in func_80014BC8 |
| the rest | 64 KB each | kind 3, until 0x1010 bytes are left |

| Levels | Pages of kind 5 |
| --- | --- |
| 3, 4, 5, 7 | 2 of 32 KB |
| 40 | 3 of 64 KB |
| 41, 42, 58, 59 | 2 of 64 KB |
| 60 | 1 of 64 KB |
| all others | 1 of 64 KB, shared with the rest |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_80013050 | 8 unknown bytes on the stack |
| func_800137AC | the address of the pages is formed at 0x800137EC, before `count` is read |
| func_80014BC8 | copies the level number into a second register at 0x80014BFC and compares the texture slot with 8 as an unsigned number at 0x80014F6C |

## Leftovers

| Find | Where | Proven |
| --- | --- | --- |
| func_8001235C is never called | whole game | yes |
| string `de ls\n` that nothing uses, behind D_800608B8 and in front of the first text of func_800132F8 | 0x800608C0 | yes, a switched off `printf` in a function from func_800126D0 on is assumed |
| first values of `VIDO` in D_8005BC98 that nobody reads, func_80016234 sets both before each level | 0x8005BEEC, 0x8005BEFC | yes |
| errors of func_8002049C, func_8002A97C, func_8006F64C (no memory) and func_80020638 that nobody reads | 0x80014E04, 0x800150D0 | yes |
| functions of the table that do nothing: func_80019624 (GOOL), func_8002D93C (BINF), func_80030794 (PBAK) | D_8005BC98 | yes |
| sound is switched off twice: func_80015110 calls func_800351EC and func_80033238 itself and again through the table, where they do nothing | 0x80015110 | yes |
| 8 bytes of the stack that nothing uses | func_80013050 | the bytes are in the frame, the reason is open |
| texture `Cr30T` is never kept from the last level | func_80014BC8 | yes |
| debug texts `hrce`, `hde`, `de l`, `!mem`, `%d p l%c` | func_8001242C to func_80014BC8 | yes |
