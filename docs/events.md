# Events, states and movement

`src/game/8001D16C.c` runs every object once in a frame, changes its state, sends events and moves it. This lists what
the names in that part rest on. The tree of objects is in [objects.md](objects.md), the instructions are in
[programs.md](programs.md).

## A frame

func_8001D16C counts the frame, then func_8001D674 runs for every object:

1. The code of `frameCode` runs, if the state has one.
2. The program goes on when its wait is over.
3. func_8001E78C turns and moves the object.
4. The object is drawn.

| Name | Evidence |
| --- | --- |
| `TICKS_OF_FRAME` | func_8001D16C divides `DrawBuffer.unk0010` by 34 and stores it as `frameCount` |
| `TICKS_OF_SPEED` | 1020 ticks are 30 frames of 34. A speed is the way in this time |
| `MAX_TICKS` | a frame never counts more than 102 ticks, three frames |
| `WAIT_START`, `WAIT_FRAMES` | the number on top of the stack: lower 24 bits the frame in which the wait began, upper 8 bits its length |

## States

A state is a row of the fifth item of a program. func_8001D2D4 enters one.

| Name | Evidence |
| --- | --- |
| `ProgramState.stateFlags`, `statusC` | copied into the object |
| `ProgramState.code` | place in the second item of the program, where the object goes on |
| `ProgramState.eventCode` | runs in func_8001DB38 when an event arrives |
| `ProgramState.frameCode` | runs in func_8001D674 before the program itself, every frame |
| `Object.onceCode` | runs once in func_8001D2D4 when the next state begins, then it is gone |
| `OWN_CODE` | the place is in `unk014`, not in `program` |
| `NO_CODE` | func_8001D2D4 stores NULL for it |
| `ProgramHeader.stackPlace` | first place of the stack behind the variables |
| `ProgramHeader.eventCount` | func_8001DB38 ignores events with a higher number |
| `NO_STATE` | 0xFF, func_8001D2D4 answers with an error |

## Events

func_8001DB38 sends an event to one object. The upper bits of the event are its number.

1. `eventCode` of the receiver runs, if there is any, and fills an `EventAnswer`.
2. Without an answer the fourth item of the program tells what to do: a state, or with `CODE_OF_EVENT` a place in the
   code.
3. The receiver enters the state, unless `statusC` forbids it.

| Name | Evidence |
| --- | --- |
| `EventAnswer.state`, `count`, `arguments` | func_800383DC writes them, func_8001DB38 reads the state |
| `EventAnswer.isAccepted` | 0 only for instruction 0x3D, becomes `result` of the sender |
| `NO_ANSWER` | -26, func_8001DB38 looks into the table only after this or another error |

`EventToSend.condition` limits who gets an event that is sent to many objects:

| Value | Receivers |
| --- | --- |
| 1 | objects whose collider touches the one of the sender |
| 2 | objects whose position is in the collider of the sender |
| 3, 4 | the same as 2 and 1, only programs of the kinds 0x300 and 0x400 |
| 5 | the same kinds, colliders that touch a box around the sender |
| 6 | kind 0x300, colliders ahead of the sender. 16 points are tested, each a sixteenth of `velocity` further, so nearly the way of 30 frames |

## Movement

func_8001E78C moves the object. D_8005C380 has 25 rows of `Movement` for the player. The state, `unk108` and the kind of
`stateFlags` choose one.

| Name | Offset | Evidence |
| --- | --- | --- |
| `speedUp` | 0x00 | added to `unk104` while the stick is used |
| `highestSpeed` | 0x04 | limit of `unk104` |
| `slowDown` | 0x08 | func_8001E4BC multiplies the velocity by it and divides by 256. For func_8001E78C only 0 or not 0 counts |
| `slowDownTurning` | 0x0C | subtracted while the stick points to another side |
| `slowDownFree` | 0x10 | subtracted while the stick is free |
| `turnSpeed` | 0x14 | third argument of func_8001FAC8 |

A row is chosen only with bit 0x80 of `statusB` and `D_80068E98.unk0A4` at 0x100, and for the player not in kinds 1, 8, 9 and 10.
The table begins where func_8001E78C loads its address (0x8001E9D8), and the same function loads the last row at 0x8001EBF0.
For each flag the first condition that holds counts, and 0x10 goes before 0x8, 0x8 before 0x4:

| `stateFlags` | Further condition | Row |
| --- | --- | --- |
| none of these | | 0 |
| 0x4 | kind 2 | 10, with `unk108` 5: 4 |
| | kind 4 | 15 |
| | `stateFlags` 0x200000 | 9 |
| | `stateFlags` 0x80000 | 7, in kind 3 or with `unk108` 5: 14 |
| | `statusA` 0x2000 | 5 |
| | kind 3 | 17, with `unk108` 5: 23 |
| | kind 11, kind 12 | 19, 21 |
| | all others | 1, with `unk108` 5: 4 |
| 0x8 | `stateFlags` 0x80000 | 8, in kind 3 or with `unk108` 5: 14 |
| | `statusA` 0x2000 | 6 |
| | kind 2, kind 3 | 2, 18 |
| | kind 11, kind 12 | 20, 22 |
| | all others | 2, with `unk108` 5: 24 |
| 0x10 | | 3 |

With bit 0x2000000 of `statusA`, or shortly after `PROGRAM_FRAME` (see below), it is row 11, through D_80060924. If
`stateFlags` has a bit of 0x282000 then, only the highest speed of row 13 is used, as a limit for all three axes.

| Name | Evidence |
| --- | --- |
| `velocity` | added to the position after a division by `TICKS_OF_SPEED` |
| `landingTime`, `landingSpeed` | stored when the object reaches the floor |
| `ON_FLOOR` | set at the same place |
| `stickAngle` | func_80015798 stores ratan2 of both axes of the stick |
| `stickDistance` | square root of the sum of their squares |
| `stickDirection` | the angle in eighths, `NO_DIRECTION` for a free stick |
| `LOWEST_DISTANCE` | func_8001E4BC takes a shorter distance for a free stick |
| `LOWEST_FLOOR` | number 0 in the memory of the player. In the kind 10 the floor is never lower than it, then func_8001E78C sets it to the lowest number |
| `STICK_ANGLE` | number 12. func_8001E78C stores the angle of the stick there, turned by the view. No C and no assembly reads it, so only programs can |
| `PROGRAM_FRAME` | number 13. Up to 10 frames after it the player moves as with bit 0x2000000 of `statusA`, unless `stateFlags` has a bit of 0x282000. No C and no assembly writes it, so only programs can. What it marks is unknown |
| `SPRING_DEPTH`, `SPRING_SPEED` | in the kind 10 the player sinks below the floor and comes up again. The names are own ones |
| `SlopePlace` | only in the kind 10 `unk134` is an address. func_8001E78C writes the height of the floor and the rotation there |

## Paths

func_80020670 finds the place on the path of an object.

| Name | Evidence |
| --- | --- |
| `PROPERTY_POINTS` | property 0x4B, three numbers for each point |
| `POINT_SHIFT` | property 0x30E, the points are shifted by it. Without it the shift is 2 |
| `PROGRESS`, `POINT_NUMBER`, `FRACTION` | upper bits the point, lower eight bits the way to the next one |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_80020670 | clears four bytes at 0x80020940, stores 0x80 in the first at 0x80020954 and never reads them | that they are unused is proven, that they are a color, left from drawing the path for tests, is assumed |
| func_80020670 | shifts the number of the point up at 0x80020798 and down again at 0x8002079C | proven, that a macro for a progress did it is assumed, `POINT` in `src/game/80020F04.c` is one |
| func_80020670 | has a value for the start and the shift of the points only if the path belongs to a zone, set at 0x800206F0 and 0x8002070C | proven, that every path belongs to one is not |
| func_80020670 | asks at 0x80020C58 for a fraction below 0, where it never is | proven |
| func_8001DB38 | asks a second time for `NO_STATE`, at 0x8001DD70 and 0x8001DDB8, before it tells the sender that nobody accepted. The first test at 0x8001DCEC has already sent it away | proven |
| func_8001E78C | an object that carries another one gives it the change of its x and y rotation, but the whole z rotation | the code is proven, that it is a mistake is assumed |
| func_8001E78C | gives the number 1 to func_8002D0E8, which never reads this argument | proven |
| func_8001D16C | writes the address of the table D_8005D120 into the scratchpad at 0x1F80005C, func_8001E78C does it again before func_8002AA94 | proven |
| D_8005C380 | nobody reads rows 12 and 16, at 0x8005C4A0 and 0x8005C500. Row 16 is the same as row 9 | proven for the code of both programs, that they are left over is assumed |
| D_8005C380 | of row 13 only `highestSpeed` is read, at 0x8001E8F8, 0x8001E92C and 0x8001E960 | proven |
| D_8005C380 | rows 8 and 20 have a 30 in `slowDown` that nobody reads, in rows 7, 14 and 19 it only counts as not 0 | proven |
| func_8001E78C | the slow down to 230 / 256 can never run: it needs bit 0x2000000 of `statusA` off, but the code around it is only reached with the bit on | proven |
| D_8005C380 | `slowDownFree` of rows 7 and 14 is never read: func_8001E78C leaves out these two rows | proven |
| D_8005C380 | `speedUp` of rows 5 and 6 is two thirds of rows 1 and 2, rounded down | proven, that the original calculated it is assumed |
| D_8005C380 | row 0 has 2048 in `slowDownFree` and 0 in `turnSpeed`, ten other rows have 0x800, the same number, in `turnSpeed` | proven, that the number is one place too early is assumed |
| D_80060924 | only ever points to row 11 | proven |
| 0x8005C5D8 | four numbers 2, 0, 3, 1 behind the table. Nobody reads them, so their type and their file are unknown | proven for the code of both programs |
| func_8001E4BC, func_8001E78C | have a result, but no value for it on most ways. No caller reads it | proven |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_8001E78C | the original stores the height of the slope at 0x8001F27C before it loads the player, and has nothing behind the jump at 0x8001EF54 |
| func_80020670 | the original has 32 bytes more on the stack that nobody uses, behind `direction`, and two other registers at 0x80020924 |
