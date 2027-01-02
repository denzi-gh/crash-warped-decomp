# Camera

`src/game/80020F04.c` moves the camera along the paths of the zones. This lists what the names in that file rest on. The
zones themselves are in [objects.md](objects.md).

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>. Only facts and names come from
there.

## Paths

```mermaid
flowchart LR
    Z[zone] -- "3 items each" --> P[path]
    Z -- "behind the paths" --> E[entities]
    P -- "item 1 or higher" --> S[settings of the path]
```

| Name | Evidence |
| --- | --- |
| `PathItem.zone`, `PathItem.next` | func_80021330 stores the zone in every item, and the first item of a path in the two behind it. func_80032710 goes on with `next` when a block lacks the property, 0x80032DD8 |
| `ZoneHeader.pathIndex`, `pathItemCount` | func_80021330 counts the items from there and divides the number by three |
| `ZoneHeader.entityCount` | number of items behind the paths; Crash 1 `entity_count` |
| `ZoneSettings` | func_800215E8 passes the zone's header plus 0x2C0 to func_80021E60 at 0x80021B04, which reads the flags and the music from there |
| `PathPlace.progress` | in 1/256 points: `LAST_PROGRESS` is the number of points less one, times 256 |
| `TO_START`, `TO_END` | func_80026880 tries 2 and 1. func_800260B4 adds the distance for 2, otherwise it subtracts it |
| `ZONE_NEAR` | func_80021330 sets the bit only if the zone is a neighbour of the current one, func_800215E8 clears it when it is no longer one |
| `PathNeighbor.side` | func_80028484 and func_800284E8 enter a neighbour at progress 0 for `AT_START`, otherwise at its last point |
| `PathPoint` | func_80026464 and its helpers add it to the origin in the second item of the zone |
| `PathGrid` | func_80022EB4 divides the place of an object by the cell size to get column and row; func_80023170 finds the neighbour with this column and row |
| `ALONG_VIEW` | turns a distance on the ground by the angle of the camera; mode 1 gives the part to the side, 4 the part in depth. Mode 2 uses the height instead, func_80026140 |
| `near`, `far` | the lowest and the highest allowed distance: func_8002616C returns -1 below the first and 1 above the second, the callers then look for a place at that distance. For a neighbour with another mode func_80026464 looks at the opposite one, 0x800267AC and 0x800267D0 |
| property 0x142 | func_800259A0 reads `near` and `far` from it, two numbers of 16 bits. A second pair behind them is the goal of the blend in `unk088` |
| `DEGREES` | the four limits in func_800256D4 are 0x71, 0x38E, 0x471 and 0x78E, which is 10, 80, 100 and 170 degrees |
| `isSudden` | func_80028A78 passes 1 right after func_80024E80, which puts the camera to a stored place |

| Property | Name | Evidence |
| --- | --- | --- |
| 0x29 | `PATH_MODE` | func_800215E8 keeps it as the mode of the current path, func_80023B68 looks for a neighbour with a certain one |
| 0x4B | `PROPERTY_POINTS` | read with the number of the point, three coordinates |
| 0x103 | `PATH_SCENERY` | func_800215E8 opens the page only if the zone has scenery, and passes one of its items for each point on the way |
| 0x109 | `PATH_NEIGHBORS` | read at the first and the last point only; path and zone in it lead to the next path |
| 0x309 | `PATH_GRID` | see `PathGrid` |
| 0x27F | `PATH_POINTS` | its length limits the progress |
| 0x173 | `PATH_INDEX` | func_8002437C counts the paths of the zone with it |
| 0x198 | `PATH_EVENTS` | func_80025070 reads length, event and arguments and sends them to the player |
| 0x16E | none | two angles, func_80025C54 mixes them |
| 0x208, 0x209 | none | lists for func_80022DA0, one for each direction, func_80022C9C |
| 0x176 | none | which neighbours may be used, one bit each, at both ends of the path, func_800215E8 |
| 0x1E2, 0x1E3, 0x1E4 | none | range to the side, in height and in depth, func_80027AB8 sends message 0 when the target is outside |
| 0x254 | none | nearest and farthest distance and a factor, func_80024590 |

## Commands of a path

func_800281F8 carries them out.

| Kind | Effect |
| --- | --- |
| 1 | mode 0x40 with a neighbour as the goal, and its events |
| 2 | sets which neighbours may be used, `unk100` for the start and `unk104` for the end |
| 3 | mode 0x20 with a neighbour as the goal, in 16 steps if `unk0` is set |
| 4 | chooses the settings of the path, like message 0x100 |
| 5 | mode 0x100 |
| 6 | sets `unk00B` |

## Drawing

func_80021E94 fills `unk1A20` of D_80065C90 (0x800676B0) for the drawing functions from the settings of the path. Bits of property 0x185 decide which
functions draw.

| Name | Evidence |
| --- | --- |
| `TextureGroup` | func_80021E94 passes every item with the list of pages to func_80019090 |

### One variable

0x800676B0 is the end of D_80065C90. The game computes one address from the other, a fixed distance of 0x1A20 apart:

| Function | Instructions |
| --- | --- |
| func_80021E94 | from the end to the front: 0x80021ED4 `addiu $a2, $s0, -0x1A20`, 0x80021F00 `lw $v1, -0x19C0($s0)` and more; from the front to the end: 0x80021FC8 `sw $v0, 0x1D98($s0)`, 0x80022338 `addiu $v1, $s0, 0x1A20` |
| func_8001CD80 | 0x8001D088 `lw $a0, -0x195C($s0)` with 0x800676B0 in `$s0` |

That it is one variable is proven.

0x80060AB0 and 0x80060AB4 are one variable, D_80060AB0. What its two numbers mean is unknown.

| Evidence | Weight |
| --- | --- |
| func_80021084 clears both in the middle of other work, 0x800210D8 and 0x800210DC. As two variables it reaches 96.01 % in each of seven orders, as one it is identical | proof |
| four unused bytes before it, at 0x80060AAC: the linker aligns variables from 8 bytes on to 8 | weak, the word at 0x80060AA0 is unused too |
| func_80030388 clears only the second number, 0x800306DC | no contradiction |

### Fields with their own address

The game puts the address of these fields into a register of its own and goes from there to the rest of the structure.

| Field | Function | Instructions |
| --- | --- | --- |
| `transform` | func_80016634 | 0x80016898 `addiu $s0, $s0, %lo(D_80065CF0)`, 0x800168B8 `lw $v0, 0x64($s0)`, which is `unk0C4` |
| `unk084` | func_800233DC | 0x800238FC `addiu $s0, $s0, %lo(D_80065D14)` |
| `unk1A20` | func_80021E94 | see above |
| `unk19C` | func_8001AB64 | 0x8001AB98 `addiu $v1, $v1, %lo(D_80069034)`, 0x8001ABA8 `addiu $v0, $v1, -0x13C` |
| | func_80030388 | 0x800306CC `addiu $v0, $v0, %lo(D_80069034)`, 0x800306D0 `addiu $a0, $v0, -0x19C` |
| `unk208` | func_80016634 only | 0x800166D8 `addiu $s1, $s0, %lo(D_800690A0)`, 0x80016790 `lw $v0, -0x184($s1)` |
| `unk20C` | func_8002FDC4 only | 0x8002FE9C `addiu $v0, $v0, %lo(D_800690A4)`, 0x8002FEA0 `addiu $a0, $v0, -0x20C` |
| `unk364` | func_80017204 | 0x80017308 `addiu $v0, $v0, %lo(D_800691FC)`, 0x8001730C `addiu $v0, $v0, -0x364` |
| | func_80016634 | 0x800169DC `addiu $s1, $v1, %lo(D_800691FC)`, 0x80016A1C `addiu $a0, $s1, -0x364` |

The first three belong to D_80065C90, the others to D_80068E98.

| Fields | In the C | Why |
| --- | --- | --- |
| `transform`, `unk084`, `unk1A20` | `CAMERA`, `UNK084`, `UNK1A20` in `level.h`, always with `->`, as an argument or for a copy of the whole structure (`*CAMERA = *UNK084` in func_800215E8), never next to the plain field | structures that functions take by pointer. In Crash 1 the camera is a variable of its own and passed by address |
| `unk19C`, `unk208`, `unk20C`, `unk364` | plain fields, their functions stay unfinished | single numbers: no function takes their address, there is no index and no second element. A pointer to them would only be there for the bytes |

| What | Proven |
| --- | --- |
| the own address | yes, by the instructions above |
| that it belongs to the field and not to the place that uses it | measured for `unk19C` and `unk364`. For `unk208` and `unk20C` it rests on one function each |
| that the original had a macro | no. A macro, a cast and an array of one give the same bytes |
| a constant pointer in a header | refuted, it would leave the address in the data |

The structures, measured when it was decided:

| Function | Plain field | By name |
| --- | --- | --- |
| func_800188EC | 83.46 % | identical |
| func_80011F68 | 99.30 % | identical |
| func_80025188 | 96.61 % | identical |
| func_8001166C | 97.85 % | 99.40 % |
| func_80021E94 | 97.49 % | 99.54 % |

The numbers, with the three names in both columns:

| Function | Plain fields | All four through their own address |
| --- | --- | --- |
| func_8001166C | 99.39 % | 99.95 % |
| func_800160D8 | 94.48 % | identical |
| func_80016634 | 97.36 % | identical |
| func_80017204 | 94.60 % | identical |
| func_8001AB64 | 95.08 % | 99.56 % |
| func_8002FDC4 | 94.50 % | identical |
| func_80030388 | 98.00 % | 99.24 % |

## Messages

Object programs send messages with instruction 0x48. func_80027D6C stores up to eight of them. func_80028A78, which moves
the camera, handles them with func_80027E68.

| Name | Evidence |
| --- | --- |
| `CamProcessMessage` | original name, in its text `ERROR CamProcessMessage():  Unknown opcode (%d)` at 0x800103F8 |
| `CameraMessage`, `opcode` | the same text |

| Opcode | Arguments | Effect |
| --- | --- | --- |
| 0x000 | 1 | func_800280A4 |
| 0x100 | 1 | chooses the settings of the path, func_8002437C |
| 0x200, 0x300 | 1 | sets bits of `unk058`, clears them |
| 0x400 | 1 | sets `unk00B` |
| 0x500 | 3 | writes the first two numbers of `BlendInput` |
| 0x600 | 3 | starts a blend in one of the two directions |
| 0x900 | 1 | nothing |
| 0xA00 | 1 | writes `unk00C` |
| 0xB00 | 0 | moves the camera at once if D_80068E98 `unk0A4` is at most 0x100 and a place for messages is free. It is never stored |

## Blends

| Name | Evidence |
| --- | --- |
| `Blend` | func_800255BC moves `value` by `speed` to 0 or `FULL`, the sign of `direction` decides which |
| `BlendLimits` | `speed` changes by `acceleration` and is at most `maxSpeed`. Up to `slowDistance` the distance is shifted by `slowShift` |

## Tables

| Variable | What the code proves | Assumed |
| --- | --- | --- |
| D_8005C5E8 | pairs of signed numbers: func_80021084 reads both at 0x80021168 and 0x80021170 before it tests the first one for the end. In level 2 the second one chooses the start in `unk2DC` of the level file, unless bit 0 of `unk1C8` is set: then it is start 2 | that the first one is the level the player comes from: the numbers 0, 3 to 7 and 10 to 39 stand there once each |
| D_8005C634 | func_80026038 writes the same numbers as at the start, mode 0x10 and 0x1001 in `unk020`. A negative `unk8` of `BlendInput`, as at the start, leaves the distance alone in func_800233DC | that it ends with `unk138`, the last field that is used |
| D_8005C794, D_8005C7A4 | the limits of the blends in `blends` and `unk010`, each with its own address | |
| D_8005C7B4 | one for each of the two blends in `unk088`: step 0x10 at 0x80025974, two rounds at 0x8002596C | |

## Marked objects

| Name | Evidence |
| --- | --- |
| D_8006AEE8 | list that ends with 0: level in the upper seven bits, number in the lower nine. func_80020F68 adds one, func_80021008 takes it out, func_80020F04 sets bit 0x8 in D_8006B688 for all of a level |
| `SPAWN_FREE` | func_80021008 leaves 1 in the middle of the list, func_80020F68 uses such a place again |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| 0x800103F8 | original function name `CamProcessMessage` | proven |
| func_80028A78 | in the levels 0 to 7, bit 0x10 of D_80065BF4 together with bit 0x400 of D_80067A28 sends message 0 to the camera and event 0x4300 to the objects | the code is proven, that it is left over from testing is assumed |
| func_80021E94 | pages `Wat1R` to `Wat9R` and `WatAR` to `WatER`: 1 and 2 in every level with bit 0x1000000, then three for each of the levels 25 (6, 7, 8), 13 (3, 4, 5), 33 (9, A, B) and 39 (C, D, E) | proven, that they are water is assumed |
| func_80021E94 | pages `Ter1R` to `Ter4R` for the levels 19, 23, 31 and 5 | proven, the meaning is unknown |
| func_80021E94 | looks up the properties 0x1B7 and 0x2ED and never uses the results | proven |
| func_80021084 | stops in an endless loop if the level file has another number than the level | proven |
| func_80026464 | for a neighbour with another mode it replaces side and angle, and the neighbours after it are measured with them | the code is proven, that it is a mistake is assumed |
| func_80027298 | going forwards an equally near point counts as nearer, going backwards it does not | proven |
| func_800233DC | computes the difference to `unk01C` at 0x800235FC and never uses it | proven |
| func_800246A0, func_800247DC | the same function twice | proven |
| D_8005C5E8 | in level 2 the starts 3 to 7 belong to five levels and one of the levels 3 to 7 each, start 5 also to 38 and 39, start 8 to 31, 33 and 37. Level 0 leads to start 0, a level that is not in the table to start 1 | the numbers are proven, that they are the five rooms with their bosses is assumed |
| 0x8005C77C | six numbers, 0, 0, 1, 0, 0, 0, between D_8005C634 and D_8005C794: no instruction has their address and no field of D_8005C634 in use reaches them | that the C part does not use them is proven, whether they belong to the structure is unknown |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_800215E8 | room for 8 bytes on the stack that no instruction uses |
| func_800233DC | other registers. The unused difference to `unk01C` at 0x800235FC is proven, that it was brought into the range of half a turn is assumed |
| func_80024AD4 | direction of one jump at the end, room for a third place on the stack that no instruction uses |
| func_80026464 | room for a seventh place on the stack that no instruction uses |
