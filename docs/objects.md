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
| `ZoneHeader.neighbors` | names of entries, func_8001AAC8 opens each of them. Eight, because 0x80022250 reads another field right behind |
| `ZoneHeader.music` | func_80012EAC hands it to func_80035078, which plays the entry, see [sound.md](sound.md) |
| `ProgramHeader`, `ProgramState` | first and fifth item of an entry of `KIND_GOOL`, func_80019ACC reads them. `stateFlags` holds the status bits that keep an object out of a state, and func_8001D2D4 copies it into the object |
| `D_80065C90.unk0D0` | func_800215E8 stores a zone there, func_8001A9A8 compares it with -1 |
| D_80067A38 | up to 86 rows, func_8001ACAC adds them. `object` is the object created or found for the row, func_8001AE64 |

## Draw buffers

func_80016634 moves the three pointers in D_80061A78 at the end of a frame, as long as D_80061054 is 0.

| Name | Evidence |
| --- | --- |
| `current` | func_80017F98 and func_80016CE4 take memory from it for new primitives |
| `drawn` | its drawing area and its ordering table go to the graphics chip |
| `shown` | its display area goes to the screen |
| `memory`, `free` | start and next free byte of the memory for primitives |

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

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_800197B0, func_8001997C | when a child asks to be removed, its parent is removed instead | the code is proven, that it is a mistake is assumed |
| func_8001DDF4 | with condition 5 an event goes to every object that touches a box around the sender, but only to the first three and then to every fifth | proven |
| func_80018820 | the buffer has 272 bytes, but func_8001832C describes palettes of up to 512: one that does not start at 16 bytes would write behind it | the sizes are proven, that it ever happens is not |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_8002049C | the original keeps a second pointer in the loop over the lists and uses other registers |
