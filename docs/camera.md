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
| `PathItem.zone`, `PathItem.path` | func_80021330 stores the zone in every item, and the first item of a path in the two behind it |
| `ZoneHeader.pathIndex`, `pathItemCount` | func_80021330 counts the items from there and divides the number by three |
| `ZoneHeader.entityCount` | number of items behind the paths; Crash 1 `entity_count` |
| `PathPlace.progress` | in 1/256 points: `LAST_PROGRESS` is the number of points less one, times 256 |
| `TO_START`, `TO_END` | func_80026880 tries 2 and 1. func_800260B4 adds the distance for 2, otherwise it subtracts it |
| `ZONE_NEAR` | func_80021330 sets the bit only if the zone is a neighbour of the current one, func_800215E8 clears it when it is no longer one |
| `isSudden` | func_80028A78 passes 1 right after func_80024E80, which puts the camera to a stored place |

| Property | Name | Evidence |
| --- | --- | --- |
| 0x27F | `PATH_POINTS` | its length limits the progress |
| 0x173 | `PATH_INDEX` | func_8002437C counts the paths of the zone with it |
| 0x198 | `PATH_EVENTS` | func_80025070 reads length, event and arguments and sends them to the player |
| 0x16E | none | two angles, func_80025C54 mixes them |
| 0x208, 0x209 | none | lists for func_80022DA0, one for each direction, func_80022C9C |
| 0x254 | none | nearest and farthest distance and a factor, func_80024590 |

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
| func_800246A0, func_800247DC | the same function twice | proven |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_80027D6C | other registers for the number of arguments |
