# Objects and draw buffers

`src/game/8001549C.c` starts the hardware, manages the memory for drawing and the tree of objects. The shared types are in
`include/objects.h` and `include/graphics.h`. This lists what their names rest on.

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
| func_80018820 | the buffer has 272 bytes, but func_8001832C describes palettes of up to 512: one that does not start at 16 bytes would write behind it | the sizes are proven, that it ever happens is not |
