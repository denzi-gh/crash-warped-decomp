# Collisions and the start of a level

`src/game/80028D8C.c` moves objects against the scenery and against each other, saves the state of a level and reads the
file table of the disc. The shared types are in `include/collision.h`, `include/level.h` and `include/objects.h`. This lists
what their names rest on.

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>. Its files `solid.c` and `level.c`
do the same work. Only facts and names come from there.

## A move

```mermaid
flowchart TD
    M[func_8002AF70: a long move in several steps] --> S[func_8002CEA8: one step]
    S --> Y[func_8002C230: ground below]
    S --> W[func_8002EC2C, func_8002F0F8: free cell among the walls]
    S --> C[func_8002CAE4: ceiling above]
    Y --> E[func_8002B1CC: kind of ground becomes an event]
```

## Nodes

The space of a zone is a tree. A node has 16 bits, a leaf has the lowest bit set.

| Name | Bits | Evidence |
| --- | --- | --- |
| `NODE_KIND` | 1 to 3 | func_8002EDF0 frees the cells of 2 and 6 and sets those of all others except 5, func_8002B1CC raises events for 4 and 6 |
| `NODE_EFFECT` | 4 to 9 | switch of func_8002B1CC, 0x30 to 0x3F darken an object in func_80029BBC |

## Names

| Name | Evidence |
| --- | --- |
| `ZoneSpace.area` | func_80031868 tests whether a position lies between `position` and `position + size` |
| `ZoneQuery` | passed on with every move, Crash 1 `zone_query` |
| `nodesBox`, `once` | func_8002A7A8 reads the tree again only outside of this box, `once` is set after the first time |
| `floor`, `ceiling`, `floorNodesY`, `ceilingNodesY` | heights that func_8002C230 and func_8002CAE4 found, Crash 1 `floor`, `ceil`, `floor_nodes_y` |
| `landingTime`, `landingSpeed` | time and fall speed when the ground was reached, Crash 1 `floor_impact_stamp`, `floor_impact_velocity` |
| `ObjectBody.floor` | object that func_8002B4E8 chose as the ground |
| `ObjectColors.brightness` | func_80029BBC stores 0x1000 less a part of the table D_8005C814 |
| `Collider`, `TurnedCollider` | list at D_80068E98.colliders, the lowest three bits of `kind` say where the box lies |
| `LevelState` | func_8002FF3C saves it, func_80030388 restores it. Two of them, the second ends where D_800676B0 begins |
| `boxCount` | saved with the state, Crash 1 `_box_count` |
| `spawns` | one number for each `id` of an object, func_8001A844 clears bit 0 when it removes the object |
| `DemoFrame` | func_80015798 goes on by eight bytes for each frame, func_80016634 stores the first number in the timer D_8003AE8C |
| `DemoRecording` | template `pb??B`, `PBAK` is an entry kind of the game |
| `VolumeDescriptor`, `PathRecord`, `FileRecord` | layout of ISO 9660, func_800322D0 checks its mark `CD001` |
| `_SsSetNrpnVabAttr0` to `19` | see below |

## Sound attributes

Sony's `SsSepOpen` fills the table `_SsFCALL` of `LIBSND.H`. The last 20 pointers are `ccentry`, one for each sound attribute.

| Address | Content |
| --- | --- |
| D_8006D794 to D_8006D7E0 | 0x80032F28, 0x80032F30 and so on up to 0x80032FC0, in this order |

`LIBSND.H` declares `_SsSetNrpnVabAttr0` to `_SsSetNrpnVabAttr19` for it. The game has its own empty ones, so
Sony's code for changing sound attributes from music is not in the game.

## Known gaps

| Function | What is missing |
| --- | --- |
| func_80029E40, func_8002A22C | the game fills an area that nobody reads |
| func_8002A7A8, func_8002C230, func_8002EC2C | the game reserves 24, 24 and 48 bytes that nobody uses |
| func_80029B5C | the game tests the range of the effect twice |
| func_80029E40 | the game tests for colliders once more before the loop |
| func_80030388 | the game reads `statusA` of the player and does not use it |
| func_80031E84 | the game calculates one sine and one cosine that nobody reads |
| func_8002D8E0, func_8002FA1C | not started, they use fixed addresses of the fast memory |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| 0x80032F28 to 0x80032FC0 | 20 empty functions of Sony's sound library, replaced by the game to save memory | the table is proven, the reason is assumed |
| 0x800609C4 `vcm?X`, 0x800609CC `pb??B` | names of the wall maps and demo recordings. The last question mark becomes the level, the first one of `pb??B` a random number | yes |
| func_800322D0 | debug text `rfs\n`, then the folders `S0` to `S3` and the file `WARP` are searched | yes |
| D_8006C2D8 | four bits for each spawn point are counted up to 15 when the level starts there | the counting is proven, that it means attempts is assumed |
| func_8002FBD0 | clears the records of 20 levels, the table has 40 | the sizes are proven, that it is a mistake is assumed |
| func_8002B4E8 | a flag of 0x400000 is compared with 1, which is never true | yes |
| func_8002EDF0 | the height of a node is calculated with the level of the node before, that of the first node with an unset value | the code is proven, that it is a mistake is assumed |
| func_8002F4DC | mirrors the direction in x and divides by 0x10000 where 0x10 would fit, the result stays close to the start. No code of the two files refers to it | the code is proven, that it is a mistake is assumed |
| func_80030AD8 | when a face has one crossing and no corner at that height, a missing corner is read | the code is proven, that it ever happens is not |
