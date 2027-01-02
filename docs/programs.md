# Object programs

Every object runs a program from an entry of `KIND_GOOL`. The loop that reads the instructions, func_80038E28, is
original assembly. It handles simple instructions itself and calls `src/game/80035410.c` for the others. This lists what
the names in that file rest on.

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>, `gool.c`, `gool.h` and `pad.h`.
Only facts and names come from there.

## Instructions

The upper eight bits are the number of an instruction. func_80038E28 jumps through the table D_8005D120, and each place
there names the C function.

| Number | Function | Task |
| --- | --- | --- |
| 0x1A | func_800356B8 | tests buttons |
| 0x1C | func_80035D08 | many small tasks, see below |
| 0x28, 0x29 | func_80035AC4, func_80035BE0 | reads a value of a property, the first value |
| 0x30 | func_80035ABC | nothing |
| 0x35 to 0x37 | func_80037BEC | changes the state, the last two only under a condition |
| 0x38, 0x39 | func_80037CD8, func_80037DAC | sets the animation, only its frame |
| 0x3A | func_80036B88 | calculates with vectors, see below |
| 0x3C, 0x44, 0x45 | func_80037EDC, func_80038248, func_8003808C | sends an event |
| 0x3D, 0x3E | func_800383DC | answers an event, 0x3D without accepting it |
| 0x3F, 0x46 | func_800376F8 | creates objects |
| 0x40 | func_80037AE4 | opens and closes entries, asks for free memory |
| 0x41, 0x42 | func_8003780C, func_800378F8 | plays a sound, changes it |
| 0x43 | func_80037300 | modes 0 and 1 collide with the zone, 2 to 6 change `ObjectUnk020.unk02` |
| 0x48 | func_80037A00 | func_80027D6C |
| 0x4A to 0x4D | func_800385C0, func_8003864C, func_800386BC, func_800387A8 | opens, closes, reads and shows a video |
| 0x4F | func_800388C8 | func_800450D4 |
| 0x50 | func_800389C8 | direction to rotation |

D_8005D120, 82 addresses of the instructions, is not in C: it lies between the tables of the assembly. That it belongs to
them is assumed. Instruction 0x10 is a random number between two values. 0x2F leads back to the start of the loop and does
nothing.

### Instruction 0x1C

`ACTION` chooses the task, `MODE` a part of it.

| Action | Task |
| --- | --- |
| 1, 6 | distance to another object, from the object itself or from three numbers |
| 2 | direction to another object |
| 3, 4 | reads and writes a field of a linked object |
| 5 | gives a vector another length |
| 7, 8, 10, 11 | finds an object by its id, changes and reads its bits in D_8006B688 |
| 9 | looks for the zone of a point |
| 12 | 23 modes, from saving the player to the timer and the type of the controller |
| 13 | nearest object of some kinds |
| 14 | whether a point is in the collider of an object |
| 15 | func_80017CA8 |

### Instruction 0x3A

| Mode | Task |
| --- | --- |
| 0 | place on the path of the object |
| 1, 7 | func_800203A4, func_800202CC |
| 2 | velocity from an angle and a speed |
| 3, 6 | point of the model of a linked object, 6 with its rotation |
| 4, 5 | turns a point, 4 around a linked object |

## Operands

| Bits | Operand |
| --- | --- |
| `0nnnnnnnnnnn` | upper bit of n: constant in the third item of `unk014`, else of `unk010` |
| `100nnnnnnnnn` | the number n * 256, n with sign |
| `1010nnnnnnnn` | the number n * 16, n with sign |
| `10110nnnnnnn` | n places from `frame`, n with sign |
| `101111100000` | `OPERAND_NONE`: the number 0, no place to write |
| `101111110000` | `OPERAND_ONE`: the number 1. func_80039494, func_8003952C and func_800395E0 take two numbers from the stack instead |
| `110lllnnnnnn` | field n of link l |
| `111nnnnnnnnn` | field n of the object |

Fields are counted from 0x40. Field 0x1F is `stack` itself: who reads it takes a number from the stack, who writes it
puts one there. Numbers lie in the scratchpad at 0x1F800040, one place for each operand in turn.

| Name | Offset | Evidence |
| --- | --- | --- |
| `self` | 0x40 | func_8001A5C8 stores the address of the object itself, link 0 |
| `creator` | 0x50 | func_800376F8 stores the creating object in the new one |
| `stack`, `code`, `frame` | 0xBC, 0xC0, 0xC4 | func_80038E28 keeps them in registers; Crash 1 `sp`, `pc`, `fp` |
| `result` | 0xD4 | written after calls; Crash 1 `misc_flag` |
| `animation`, `animationFrame` | 0xE8, 0xEC | func_80037CD8; Crash 1 `anim_seq`, `anim_frame` |
| `sound` | 0x12C | id from func_80033864 |

| Name | Evidence |
| --- | --- |
| `STOPS_AT_NEW_STATE`, `STOPS_AT_ANIMATION` | with these bits of the third argument a function does not answer 0 after such a change, and func_80038E28 leaves its loop |
| `STATUS_NEW_STATE` | func_8001D2D4 sets it in an object that enters a state. If it appears in the sender during an event, its stack is new and the arguments are gone |
| `OPEN_ENTRY`, `LOAD_ENTRY`, `CLOSE_ENTRY` | func_80037AE4 calls func_800142B4 without or with `OPEN_AND_WAIT`, or func_8001440C |
| `CHECK_ENTRY` | func_8001440C with 0 users answers 0 for an entry whose page is not in memory, and closes nothing |
| `COUNT_UNUSED_PAGES`, `COUNT_NEEDED_PAGES` | func_800145A0 counts pages without users and subtracts requests that have some, func_800148F8 the pages that a list of entries would take from them |
| `TEST_PRESSED`, `TEST_HELD` | fields of the controller that func_800356B8 reads |
| `TEST_LATELY`, `TEST_HELD_LATELY` | the same in this call of func_80015798 or the one before. For the direction both look at `held` |
| `ANY_UP` to `ANY_LEFT` | one button of the direction, whatever the others do |
| `NOT_MIRRORED`, `MIRRORED`, `OTHER_SIDE` | sign of `scale.x` |
| `MAX_ARGUMENTS` | 0x40 bytes on the stack |
| `find_variable`, `find_operand`, `mirror`, `end_event` | own names, the same instructions stand in several functions, those of `find_operand` 28 times |

## Controllers

func_80015798 moves the values on every call.

| Name | Offset | Evidence |
| --- | --- | --- |
| `held` | 0x28 | read from the controller |
| `heldBefore` | 0x2C | `held` of the call before |
| `pressed` | 0x24 | in `held`, but not in `heldBefore` |
| `pressedBefore` | 0x30 | `pressed` of the call before |

Crash 1 has the same fields as `tapped`, `held`, `held_prev` and `tapped_prev`. D_8005BF00 has a row for each combination
of the four direction buttons:

| `number` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Buttons | up | up, right | right | right, down | down | down, left | left | left, up | none or impossible |
| `angle` | 0x800 | 0x600 | 0x400 | 0x200 | 0 | 0xE00 | 0xC00 | 0xA00 | 0 |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_800356B8 | has code for a fourth way to test the buttons, held now or in the call before, but the two bits of the instruction only reach 3 | proven |
| func_80037300 | copies three numbers without a value from the stack of the console when a program asks for a result of modes 1 to 5 | proven |
| func_80037300 | looks for the operand twice: if it is the stack, one number is taken and then written | proven |
| func_80036B88, func_80037300 | an instruction can name eight vectors of an object, but there are six, from 0x60 to 0xA7. The numbers 6 and 7 reach `statusA` to `stack` | proven, that a program uses them is not |
| func_80035538 | second version of func_80035410, which leaves variables and the stack to its callers. Each finds the scratchpad in its own way | proven |
| func_80035D08 | action 5 has a branch for lengths from 0x1000 that can never run, because longer ones than 16 are handled before | proven |
| func_800383DC | an instruction with the condition 3 tests a value that was never set | that the code does is proven, that a program uses it is not |
| func_80035ABC | instruction 0x30 does nothing any more | that it does nothing is proven, that it once did is assumed |
| instruction 0x46 | if no free object is left, another one is removed for the new object | proven, func_8001A42C; it fails if none may go |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_80035410, func_80035538 | the original reserves 16 bytes at 0x80035410 and 0x80035540 that nobody uses, though neither calls a function, and so has one exit for all ways. Nothing else is missing. Assumed: space for the arguments of a call that is gone, or a vector that nobody uses |
| func_80036B88 | the original has 16 bytes more on the stack that nobody uses, behind `rotation`, so they are not the space for arguments. Nothing else is missing |
