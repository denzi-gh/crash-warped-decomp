# Memory card and videos

`src/warpscus.c` is `WARPSCUS.BIN`, the part of the game that is only in memory in the levels 2 and 60: it reads and writes
the memory card and plays the small videos of the warp room. The types are in `include/memory_card.h` and
`include/video.h`. This lists what their names rest on.

## States of the memory card

func_8006F9B8 calls one function for each state.

| State | Name | Function | What it does |
| --- | --- | --- | --- |
| 0 | `CARD_STATE_IDLE` | func_8006FAE0 | asks with `_card_info` whether a card is there |
| 1 | `CARD_STATE_LOAD` | func_8006FCAC | loads the card with `_card_load` and reads the directory |
| 3 | `CARD_STATE_FORMAT` | func_80070E80 | formats the card with `format("bu00:")` |
| 4 | `CARD_STATE_CHECK` | func_8006FC20 | reads frame 0 and looks for `MC` |
| 5 | `CARD_STATE_READ` | func_8006FFF0 | reads the next file of the directory |
| 6, 7, 8 | `CARD_STATE_DELETE`, `_CREATE`, `_WRITE` | func_800708C0 | deletes, creates and writes the file of the game |

## Events

The numbers returned by func_80070F50 and func_80071074. func_80017AE8 opens the events with these conditions of Sony's
`kernel.h`.

| Name | Value | Condition |
| --- | --- | --- |
| `EVENT_DONE` | 0 | `EvSpIOE` 0x0004 |
| `EVENT_ERROR` | 1 | `EvSpERROR` 0x8000 |
| `EVENT_TIMEOUT` | 2 | `EvSpTIMOUT` 0x0100 |
| `EVENT_NEW_CARD` | 3 | `EvSpNEW` 0x2000 |

## Flags

| Name | Value | Evidence |
| --- | --- | --- |
| `CARD_BUSY` | 0x01 | func_800715B4 sets it for every state except 0 and clears it for 0 |
| `CARD_FAILED` | 0x02 | set when an access fails until the time limit, by `EVENT_ERROR` and `EVENT_NEW_CARD`, and when a request is refused |
| `CARD_MISSING` | 0x04 | set after `EVENT_TIMEOUT` of `_card_info`, when `_card_clear` fails, at the start and after formatting |
| `CARD_UNFORMATTED` | 0x08 | set after `_card_clear` and when frame 0 does not begin with `MC` until the time limit, cleared when it does |
| `CARD_CHANGED` | 0x10 | set by `EVENT_NEW_CARD` and after `_card_clear`, cleared after writing |
| `CARD_FULL` | 0x40 | set when all 15 blocks are used and none belongs to the game |
| `CARD_DAMAGED` | 0x80 | set when our file cannot be read, or its header, checksum or version is wrong |

## Fields

| Name | Evidence |
| --- | --- |
| `Record.time` | func_80071E14 joins the three bytes to a number and keeps the three smallest |
| `Record.name` | compared letter by letter, the rest of a record |
| `SaveGame.checksum` | sum of all words of the four saves, func_80071C5C |
| `SaveGame.version` | has to be 6, func_80071BD0 |
| `SaveGame.isEmpty` | 1 in new saves with the name `EMPTY`, 0 after saving |
| `CardBlock.isOurs` | the file is the last one of the directory and its name begins with `BASCUS-94244` |
| `CardBlock.title` | title of the file, turned from Shift-JIS into ASCII |
| `CardHeader` | layout of a memory card file: `SC`, kind of icon, number of blocks, title, palette |
| `MemoryCard.isWaiting` | 1 until the request of a state is started, func_800715B4 sets it |
| `SaveGame.key` | random number, handed to func_80071C54 |
| `MemoryCard.retries` | counts up to 10 when the directory stays empty |

## Videos

Entries of the kind `VIDO` hold a video. D_800721F0 is the memory for up to four of them.

| Two highest bits of an item | Name | Layout |
| --- | --- | --- |
| 0 | `ITEM_HEADER` | size and depth of the image |
| 1 | `ITEM_PALETTE` | packed palette from byte 4 |
| 2 | `ITEM_FRAME` | packed image, or a mask and the pixels that changed |

| Lowest three bits | Name | Function |
| --- | --- | --- |
| 1 | `PACKING_NONE` | copied, func_8006F038 |
| 2 | `PACKING_RUNS` | run lengths, func_8006F7E0 |
| 3 | `PACKING_WINDOW` | copies from the last 4096 bytes, func_8006F8A8 |

## Unfinished functions

| Function | Known gap in the C code |
| --- | --- |
| func_800708C0 | order of the first loads, what the loop around the frames counts is open, it runs once |
| func_8006F64C | two error returns are assumed, the original has one (0x8006F768); start of one pointer |
| func_8006FFF0 | place of one address, few registers |
| func_8007060C | the length of the title is compared from a register |
| func_80071E14 | order of one addition |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| 0x8006EAAC | `BESCES-00000DONGLE`: a file with this name and icon kind 3 sets D_80069074 to 42 | yes, the purpose is assumed: a card for developers |
| 0x8006EB10 | `cdrom:\DRAGON\SPYRO.EXE;1`, started by func_80072194: the Spyro demo on the disc | yes |
| func_80070E80 | reads the timer before and after `format`, but nothing uses the two numbers | yes, the purpose is assumed: measuring the time for tests |
| func_80071C54 | empty, called with a key before writing and after reading | yes, the purpose is assumed: encryption that was taken out |
