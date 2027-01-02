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
| `NODE_EFFECT` | 4 to 9 | switch of func_8002B1CC, func_80029BBC changes `ObjectUnk020.unk02`, 0x30 to 0x3F to a value above 0 |

## Names

| Name | Evidence |
| --- | --- |
| `ZoneSpace.area` | func_80031868 tests whether a position lies between `position` and `position + size` |
| `ZoneQuery` | passed on with every move, Crash 1 `zone_query` |
| `nodesBox`, `once` | func_8002A7A8 reads the tree again only outside of this box, `once` is set after the first time |
| `floor`, `ceiling`, `floorNodesY`, `ceilingNodesY` | heights that func_8002C230 and func_8002CAE4 found, Crash 1 `floor`, `ceil`, `floor_nodes_y` |
| `landingTime`, `landingSpeed` | time and fall speed when the ground was reached, Crash 1 `floor_impact_stamp`, `floor_impact_velocity` |
| `ObjectBody.floor` | object that func_8002B4E8 chose as the ground |
| `Collider`, `TurnedCollider` | list at D_80068E98.colliders, the lowest three bits of `kind` say where the box lies |
| `LevelState` | func_8002FF3C saves it, func_80030388 restores it. Two of them, the second ends where `unk1A20` of D_80065C90 begins |
| `boxCount` | saved with the state, Crash 1 `_box_count` |
| `spawns` | one number for each `id` of an object, func_8001A844 clears bit 0 when it removes the object |
| `ZoneSpace.depthX`, `depthY`, `depthZ` | func_80028ED8 halves the area along an axis only while the level is below this number |
| `IS_LEAF` | func_80028ED8 ends at such a node, all others lead to a list of child nodes |
| `TurnedCollider.ownBox`, `position` | func_8002D0E8 copies the box of the frame and the position of the object, func_8003148C turns it into `box` |
| `downhill` | func_8002B9A4 returns the way from the centre of a face to its lowest edge |
| `NO_CELLS`, `EXTEND_ROW` | func_8002DA74 keeps the first and the last cell for each row of walls in two bytes and clears two rows at once |
| `NodeContent`, `NodeChildren` | func_80028ED8 keeps the value of a leaf or the address of the child nodes, at most two along each of the three axes |
| `EdgeFlags` | func_80030AD8 notes which of the 12 edges of a box are used and clears four at once |
| `LevelFileEnd.programs` | func_8002FA1C opens the entries 0, 3, 4, 5, 9, 29 and 34 of it at the start of a level and starts objects with program 4 before |
| `Property.size`, `itemCount` | func_80032710 multiplies both to find the data of an item |
| `PROPERTY_TIMES`, `PROPERTY_COUNTS` | func_80032710 skips a list of times or of counts when the bit is set |
| `FIND_BEFORE`, `FIND_EXACT`, `FIND_ITEM` | func_80032710 looks for the last time before, for the same time, or takes the number of the item. All other modes calculate values between two times |
| `DemoFrame` | func_80015798 goes on by eight bytes for each frame, func_80016634 stores the first number in the timer D_8003AE8C |
| `DemoRecording` | template `pb??B`, `PBAK` is an entry kind of the game |
| `VolumeDescriptor`, `PathRecord`, `FileRecord` | layout of ISO 9660, func_800322D0 checks its mark `CD001` |
| `_SsSetNrpnVabAttr0` to `19` | see below |

## Tables

| Table | Rows | Evidence |
| --- | --- | --- |
| D_8005C7D4 | 16 | func_80029E40 takes the row from the bits 10 to 13 of a node, func_80029B10 adds 0x20 and stores it in `Object.unk118` |
| D_8005C814 | 16 | one for each effect from 0x30 to 0x3F, func_80029B5C |
| D_8005C824 | 6 faces | four corners each. By the numbers that func_8002DA74 gives the corners: largest z, largest x, smallest z, smallest x, top, bottom |
| D_8005C884 | 32 | one bit for each cell. func_8003BBFC shifts this round area to a wall and adds it to the blocked cells at 0x1F800100. It reads the copy that func_8002D8E0 makes at 0x1F800380 |
| D_8005C904 | 6 faces | four edges each. The edge i lies between the corners i and i + 1 of the same face, checked for all 24 |

`D_80060A2C` and `D_80060A30` stay in the original data. func_8003079C stores them through `$at`, so another file defines them.
Only the instruction 0x10 of the object programs reads them, both from one address. Whether that file was
`80035410.c` or the assembly, and whether it is one variable or two, is open.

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
| func_8002A7A8, func_8002C230, func_8002EC2C | the game reserves 24, 24 and 48 bytes that nobody uses |
| func_8002FDC4 | the game reaches `unk20C` through its own address at 0x8002FE9C |
| func_80030388 | the game reads `statusA` of the player at 0x80030688 and does not use it, and reaches `unk19C` through its own address at 0x800306C4 |
| func_80032710 | start time and passed time share one register at 0x800329B8 and 0x800329C4, why is open |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| 0x80032F28 to 0x80032FC0 | 20 empty functions of Sony's sound library, replaced by the game to save memory | the table is proven, the reason is assumed |
| 0x800609C4 `vcm?X`, 0x800609CC `pb??B` | names of the wall maps and demo recordings. The last question mark becomes the level, the first one of `pb??B` a random number | yes |
| func_800322D0 | debug text `rfs\n`, then the folders `S0` to `S3` and the file `WARP` are searched | yes |
| D_8006C2D8 | four bits for each spawn point are counted up to 15 when the level starts there | the counting is proven, that it means attempts is assumed |
| D_80060A2C | with D_80060A30 a third random generator next to D_800609D4 and D_800609D8, only for object programs. func_8003079C sets both back to their first values, 12345 and 0xBAEC2, when a demo starts | yes |
| func_8002FBD0 | clears the records of 20 levels, the table has 40 | the sizes are proven, that it is a mistake is assumed |
| func_8002B4E8 | a flag of 0x400000 is compared with 1, which is never true | yes |
| func_8002EDF0 | the height of a node is calculated with the level of the node before, that of the first node with an unset value | the code is proven, that it is a mistake is assumed |
| func_8002F4DC | mirrors the direction in x and divides by 0x10000 where 0x10 would fit, the result stays close to the start. No code of the two files refers to it | the code is proven, that it is a mistake is assumed |
| func_80030AD8 | when a face has one crossing and no corner at that height, a missing corner is read | the code is proven, that it ever happens is not |
| func_8002E4F0 | the right end of the search box is calculated from the far side in z, 0x8002E728 to 0x8002E750 | the code is proven, that it is a mistake is assumed |
| func_80032710 | the binary search for a time goes on by one item instead of leaving out the tested half | yes |
| func_80028ED8 | returns nothing defined when no child holds the position | the code is proven, that it ever happens is not |
| func_80029E40, func_8002A22C | fill an area with the space of the zone, times 256, and never read it, 0x80029F64 to 0x80029FC4 and 0x8002A390 to 0x8002A3F0 | yes |
| func_80031E84 | calculates one sine and one cosine that nobody reads, 0x80031F48 and 0x80031F50 | yes |
| func_80029B5C | tests the range of the effect twice, 0x80029B60 and then 0x80029B68 with 0x80029B7C | yes |
| func_8002FF3C | compares the mode with 2 at 0x800301CC and again at 0x80030258, though it does not change in between | yes |
| func_8002FF3C | tests at 0x80030070 whether the spawn number is below zero and at 0x80030078 whether it is zero, for the same step | yes |
| func_8002DA74 | tests at 0x8002DFB8 whether the last step hit the end of a line, which cannot happen | yes |
