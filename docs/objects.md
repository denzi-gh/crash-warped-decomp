# Objects and draw buffers

`src/game/8001549C.c` starts the hardware, manages the memory for drawing and the tree of objects. `src/game/8001D16C.c`
sends events, turns points and reserves the objects. The shared types are in `include/objects.h` and
`include/graphics.h`. This lists what their names rest on.

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>. Only facts and names come from
there.

## Objects

```mermaid
flowchart TD
    G[D_80068E98.lists 0 to 7] -- child --> A[object]
    A -- sibling --> B[object]
    A -- child --> C[object]
    F[D_80068E98.freeObjects] -- child --> D[free object]
```

| Name | Offset | Evidence |
| --- | --- | --- |
| `type` | 0x00 | 0 stops func_8001970C and is set when an object is removed, 2 stands for a list |
| `zone` | 0x18 | func_80019CE4 stores the entry of the zone, func_8001AA98 removes the objects of one zone |
| `parent` | 0x44 | func_8001962C stores the new parent |
| `sibling` | 0x48 | next object of the same parent |
| `child` | 0x4C, in a list 0x04 | first object below, chosen by `type` in func_8001962C |
| `id` | 0xB8 | func_80019AAC searches for it, func_8001A844 uses it as index |

The fields that object programs use are in [programs.md](programs.md).

Crash 1 has the same tree with `parent`, `sibling` and `children`, and the same lists of eight.

| Name | Value | Evidence |
| --- | --- | --- |
| `NOT_A_CHILD` | -24 | returned by func_8001962C when the parent does not know the object |
| `REMOVE_OBJECT` | -25 | a callback returns it, then func_8001970C removes the object |
| `EVENT_REMOVING` | 0x1A00 | sent to an object before func_8001A844 removes it |

## Memory for objects

func_8002049C reserves everything. It is the first function of `KIND_OPAT` in the table D_8005BC98.

| Name | Evidence |
| --- | --- |
| `OBJECT_COUNT` | 96 objects of 0x23C bytes, all in the list `freeObjects` |
| `PLAYER_MEMORY` | the player, `unk000`, gets 0x100 bytes more |
| `Object.memory` | the size 0x23C leaves 64 numbers behind the last known field, for the stack of the program |
| `ObjectPose` | 0x30 bytes for each object. Only the player has a whole `ObjectBody` |

func_80019CE4 creates the object that a zone lists, func_8001A5C8 sets up every new object. If all 96 are in use, an
object that func_80019CC0 finds is removed first.

| Name | Value | Evidence |
| --- | --- | --- |
| `OBJECT_USED` | 1 | func_8001A5C8 stores it as `type` of every new object |
| `NO_FREE_OBJECT` | -22 | returned when no object is free and none can be removed |
| `PROPERTY_ID` | 0x9F | stored as `id`, shifted by 8 |
| `PROPERTY_ARGUMENTS` | 0xA4 | list and its length go to the program as arguments |
| `PROPERTY_PROGRAM`, `PROPERTY_KIND` | 0xA9, 0xAA | the first is the index into the table of programs of the level, both become `unk0B4` |
| `PROPERTY_POINTS` | 0x4B | func_80019CE4 compares the first three numbers of two boxes to see if one stands on the other |
| `PROGRAM_BOX` | 0x22 | assumed: only objects of this program are stacked, each 0x19000 above the last |
| `SPAWN_USED`, `SPAWN_GONE` | flags 0 and 1 | with one of them in D_8006B688 the object is not created. The first is set after creating it, func_8001A844 clears it |
| `SPAWN_UNK2`, `SPAWN_UNK3` | flags 2 and 3 | meaning unknown. func_80035D08 sets and clears both, func_80020F04 and func_80030388 set the second |
| `TEST_FLAG`, `SET_FLAG`, `CLEAR_FLAG` | macros in `level.h` | D_8006B688 as a row of bits, 32 for each object. Assumed: the game reads the number of the object once more for each flag and drops it, at 0x80019F18, 0x80019F78, 0x8001A068 and 0x8001A2BC. The bit in the word is the number modulo 32, so the object falls out. Only func_80019CE4 shows it, the other places give the same bytes with plain words. Mode 18 in func_80035D08 keeps the address of the word over a call, 0x80036950 to 0x800369C4, and works on the word itself |

`D_80068E98` is one variable. The game gets from the address of one field to the others with fixed distances: from
`unk19C` to `unk060` in func_8001AB64 and to the start in func_80030388, from `unk208` to `unk084` and from `unk364` to
the start in func_80016634. A compiler cannot do that with separate variables.

## Events

| Name | Evidence |
| --- | --- |
| `EventToSend.answerCount` | func_8001E34C and func_8001E3BC store it as `result` of the sender, func_8001DDF4 raises it |
| `EventToSend.receiverCount`, `condition` | func_8001DDF4 counts the first and tests the second |

## Angles

| Name | Evidence |
| --- | --- |
| `ANGLE_MASK` | one turn has 0x1000 steps |
| `STATUS_TURNED` | func_8001FAC8 and func_8001FC40 set it when the angle reaches its target |
| `STATUS_TURNS_BACK` | func_8001FAC8 sets it while the angle goes down |
| `STATUS_TURNS_SMOOTHLY` | with it func_8001FAC8 makes the steps smaller near the target |
| `STEP_OF_FRAME` | the speed times the ticks of the last frame, at most `MAX_TICKS`, divided by `TICKS_OF_SPEED`. func_80016634 stores the ticks in the buffer: the difference of two values of the timer D_8003AE8C, with 33 and 35 rounded to 34. So `MAX_TICKS` is 3 frames of 34 ticks and `TICKS_OF_SPEED` 30 |

## Zones

| Name | Evidence |
| --- | --- |
| `ZoneHeader.neighbors` | names of entries, func_8001AAC8 opens each of them. Up to 16: func_8001AE64 takes only numbers below 16 (0x8001AF38 `sltiu $v0, $a0, 0x10`), and `neighborFlags` begins 16 words later at 0x1D4 (0x80021B40) |
| `ZoneHeader.neighborFlags` | one word for each neighbour, func_800215E8 reads both with the same number. 16 of them are assumed from that, no instruction limits them on their own |
| `ZoneHeader.music` | func_80012EAC hands it to func_80035078, which plays the entry, see [sound.md](sound.md) |
| `ProgramHeader`, `ProgramState` | first and fifth item of an entry of `KIND_GOOL`, func_80019ACC reads them. `stateFlags` holds the status bits that keep an object out of a state, and func_8001D2D4 copies it into the object |
| `STATUS_C` | `statusC` with 0x402 added while `unk108` is 2 to 4. func_80019ACC (0x80019C10), func_80037BEC (0x80037C70) and func_8002EC2C work it out alike, that it was a macro is assumed |
| `D_80065C90.unk0D0` | func_800215E8 stores a zone there, func_8001A9A8 compares it with -1 |
| D_80067A38 | up to 86 rows, func_8001ACAC adds them. `object` is the object created or found for the row, func_8001AE64 |

## Controllers

func_80015798 reads both controllers once in every frame.

| Name | Evidence |
| --- | --- |
| `ControllerData.status`, `type`, `buttons` | layout that Sony's library writes. The game takes 0 as "answered", tests the types 0x12, 0x53 and 0x73 (see below) and turns the bits of the buttons around, because the library reports a pressed button as 0 |
| `ControllerData.stickX`, `stickY` | bytes 6 and 7, the left stick in Sony's layout. func_80015798 makes the angle and the distance from them, func_80035D08 hands them to programs. Nobody reads bytes 4 and 5 |
| `TYPE_MOUSE` | 0x12. In Sony's numbering the upper four bits are the kind of the device and 1 is the mouse, 4 the digital controller, 5 and 7 the two with sticks. The number is known from outside, no header of Sony lies here to compare |
| `held`, `heldBefore`, `pressed` | `pressed` is what is in `held` and was not in the frame before |
| `NO_DIRECTION` | 8, stored when the stick is nearer to the middle than `DEAD_ZONE`. 0 to 7 press the matching buttons |
| `DemoRecording`, `DemoFrame` | see [collisions.md](collisions.md). While `unk204` is 2, `buttons` replaces the held buttons and `ticks` the timer |

## Tables

The functions of this file read the first two. The others lie behind them and in front of the first table of
`src/game/8001B0BC.c`. Variables follow the order of the files, so `80028D8C.c` and `80035410.c`, which read the last
two, cannot define them, and `warpscus.c`, which reads D_8005C014 and D_8005C028, is another program. That they belong to
this file and not to the next one is assumed. The same holds for D_8006090C, which only `warpscus.c` uses, and the 16 bytes
behind it.

| Table | Content | Evidence |
| --- | --- | --- |
| D_8005BF00 | direction, angle, distance and place of the stick for each combination of the four buttons | the index is four bits. The angles give the same directions as func_80015798 works out for the stick |
| D_8005C000 | brightness for every 16th step of `FADE_FULL` | func_800176A0 reads the row of the level and the next one, 16 and 17 at the end. A fade starts at 0x120, which is step 18, which fits 19 numbers |
| D_8005C014 | name of the player, "CRASH B." until a save is loaded | compared with and copied to `SaveGame.name`, 20 bytes up to the next table |
| D_8005C028 | letters and the second byte of their Shift-JIS code, the first is 0x81 | func_8007060C and func_80070760 stop at 0xFF |
| D_8005C074 | distances to the cells around a cell, nearest first | func_8002F0F8 reads 0x98 rows. They are all pairs up to 16, except 0 and 0, with `x` not below `z`, sorted by their distance. Signs and exchanged numbers give the other cells |
| D_8005C1A4 | the origin | func_80035D08 measures from it in place of an object |

## Draw buffers

func_80016634 moves the three pointers in D_80061A78 at the end of a frame, as long as D_80061054 is 0.

| Name | Evidence |
| --- | --- |
| `current` | func_80017F98 and func_80016CE4 take memory from it for new primitives |
| `drawn` | its drawing area and its ordering table go to the graphics chip |
| `shown` | its display area goes to the screen |
| `memory`, `free` | start and next free byte of the memory for primitives |

| Name | Evidence |
| --- | --- |
| `LAST_ORDERING` | last entry of the ordering table, whole screen quads are added there |
| `FADE_FULL` | func_800176A0 darkens the picture, 256 is the end of the table D_8005C000. `unk208` counts down to 0 or up from -256, and -1 and -2 keep the picture dark |
| `SKY_NONE`, `SKY_PLAIN`, `SKY_SPLIT` | func_80016634 leaves the visible part alone, fills it with one colour, or with two that meet at `horizon` |
| `PROPERTY_SKY`, `PROPERTY_HORIZON` | 0x1FA holds the kind and the colours, 0x1F9 the height |
| `PICTURE_HALF`, `PICTURE_X`, `PICTURE_Y` | func_80016D8C takes the picture in the drawing area of `drawn` as texture and draws it turned and half transparent, in four parts around the centre (256, 108). With 134 in place of 128 it becomes slightly larger |

| Memory for primitives | Levels |
| --- | --- |
| 0x1E400 | 3, 5, 6, 19, 23, 31, 42 |
| 0x18000 | 2 |
| 0x16400 | all others |

## Textures

| Name | Evidence |
| --- | --- |
| `Texture` | layout of a textured primitive: order as in Sony's `POLY_FT4`, but without the corners: coordinates, palette and page |
| `TEXTURE_LOADED` | set by func_80019090 when the place in VRAM is known, cleared when the page goes |
| `TEXTURE_PAGE` | upper six bits of the page, index into the names of the model. func_80018088 uses only the lower three |
| `ModelHeader.scale` | first item of an entry of `KIND_TGEO`. func_80018048 reads the pages (0x80018060), the number of textures and the number of pages from it. func_80036B88 takes the same item of the model at 0x80036F14, and from 0x8003704C on multiplies its first three words with the scale of the object |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_800197B0, func_8001997C | when a child asks to be removed, its parent is removed instead | the code is proven, that it is a mistake is assumed |
| func_8001DDF4 | with condition 5 an event goes to every object that touches a box around the sender, but only to the first three and then to every fifth | proven |
| func_80017204 | the block for frames 7 to 29 also waits for frame 63, which can never be true: compare at 0x800172E8, stores from 0x80017304 to 0x80017320 | proven |
| func_80016234 | when D_800608A4 is 0, the checksum of the overlay is read with a number of sectors that was never set | proven, whether D_800608A4 can be 0 here is not |
| func_80015798 | a mouse (type 0x12) that answers is marked as not answered at 0x800158C8, so its buttons are never read. Any other unknown type counts as a controller without a stick | the test is proven, that 0x12 is the mouse comes from Sony's numbering |
| D_8005BF00 | the rows for opposite buttons, 5, 7, 10, 11, 13, 14 and 15, are never read: func_80015798 drops down next to up and right next to left. The distance 256 in the row without a button is not read either | proven |
| D_8005C028 | `<`, `>` and `\` become the codes of angle brackets and of the yen sign, 0x8171, 0x8172 and 0x818F. The second rows of `,` and `-` only serve to read titles, the code in the row of `\0` has no effect | proven |
| 0x80060910 | 16 bytes that no instruction of both programs addresses: two zeros, 0x808080 and 0x8000. The third looks like a grey | the first is proven, the colour assumed |
| func_80016234 | a wrong checksum prints "fwc" with a counter and loads the overlay again, without end | proven |
| func_80018820 | the buffer has 272 bytes, but func_8001832C describes palettes of up to 512: one that does not start at 16 bytes would write behind it | the sizes are proven, that it ever happens is not |
| func_800181E0 | works out the address of a place as a pointer: at 0x80018234 the index comes first, as in func_80034D14 at 0x80034E00 and 0x80034E98. A plain index puts the base first | the pointer is proven, how it was written is not |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_800160D8 | the original stores `unk19C` through its own address |
| func_80016634 | the original reaches `unk208` and `unk364` through their own addresses |
| func_80017204 | the original stores `unk364` through its own address |
| func_80017834 | another register for the distance |
| func_80018EBC | the original counts the scenery from the start of the header, 0x80018F2C, and forms the address of its position in both branches, 0x80018F6C and 0x80018FF0 |
| func_8001A844 | order of two stores |
| func_8001A5C8 | one register at the last check of an error |
| func_8001AB64 | the original reaches the structure from `unk19C` |
