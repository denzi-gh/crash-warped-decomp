# Sound

`src/game/80032FC8.c` plays sounds on the 24 voices of the console and the music of a level. This lists what the names in
it rest on.

"Crash 1" means the decompilation of the first game at <https://github.com/wurlyfox/c1>, `audio.c`. Only facts and names
come from there.

## Voices

```mermaid
flowchart LR
    P[program] -- func_800378F8 --> N[D_8006CF78, next sound]
    P -- func_8003780C --> S[func_80033864]
    N --> S
    S -- func_8003359C chooses --> V[D_8006C7D8, 24 voices]
    P -- func_800378F8 --> V
```

| Field | Evidence |
| --- | --- |
| `Voice.id` | func_80033864 counts it up and returns it, func_80033C54 searches for it |
| `object` | func_800334D0 stops the voices of one object, 1 is replaced by the object that plays |
| `repeats`, `delay` | func_80034310 counts them down and starts the voice again or for the first time; Crash 1 `trig_counter`, `delay_counter` |
| `priority` | func_8003359C takes the voice with the lowest one |
| `volume`, `pitch` | go to `SpuVoiceAttr.volume` and `pitch` |
| `position`, `objectPosition` | seen from the camera after func_800202CC, and as the object has it |
| `targetVolume`, `volumeSteps`, `volumeStep` and the same for `pitch` | the difference divided by the number of steps |
| `page`, `reference` | page of the sound from func_80015414, entry that is opened |
| `follower` | compared with `NAME_NONE`, func_80034310 hands it to func_80033760 as the next sound |

| Flag | Bit | Evidence |
| --- | --- | --- |
| `isStopped`, `isStoppedAfterSteps`, `isInSteps` | 0 to 2 | upper three bits of a command; Crash 1 "force off", "force off when flag clear", "ramp" |
| `isUsed` | 3 | func_8003359C takes a voice without it |
| `isDelayed` | 4 | set together with `delay` |
| `changesVolume`, `changesPitch` | 6, 7 | set together with the steps |
| `range` | 9 to 12 | each step doubles the distance from which func_8003328C hears a sound, a sound with 0 starts without distance and direction |
| `hasReverb` | 13 | first argument of func_80051274, which switches the reverb of a voice |
| `isDebugged` | 14 | prints the texts below |
| `source` | 15 to 17 | 1 waits for the disc, 2 for a page, 3 (`SOURCE_SOUND_PAGE`) takes the address from `page`, func_80034310 |
| `isWaiting` | 18 | set by func_80033760 when the address is not known yet, cleared by func_80034310 when it is |
| `voice` | 19 to 24 | number of the voice, func_800342B8 makes a mask of it |

## Commands of func_80033C54

| Command | Value | Crash 1 |
| --- | --- | --- |
| `SET_VOLUME`, `SET_PITCH` | 0, 1 | same |
| `SET_POSITION`, `SET_VIEW_POSITION` | 2, 3 | same, the second is already seen from the camera |
| `SET_REPEATS`, `SET_OBJECT`, `SET_STEPS`, `SET_DELAY` | 4 to 7 | same |
| `SET_RANGE` | 8 | other meaning |
| none | 9 | other meaning, does nothing here |
| `SET_DEBUG`, `SET_REVERB`, `SET_PRIORITY` | 10 to 12 | same |
| `SET_FOLLOWER`, `GET_STATE` | 13, 14 | missing |

## Music

```mermaid
stateDiagram-v2
    OFF --> STARTING: func_8003505C
    STARTING --> LOADING: func_80034D14
    LOADING --> PLAYING: all entries are there
    PLAYING --> FADING: other music wanted
    FADING --> STARTING: after 30 calls
    LOADING --> OFF: no music wanted
```

| Name | Evidence |
| --- | --- |
| `MusicHeader` | `instruments` goes to `SsVabFakeHead`, `sequenceCount` to `SsSepOpen`. The seven entries behind are only opened and waited for, probably the samples of the instruments (assumed). `(unk08 + i)->name`: the game adds the index first, 0x80034E00 and 0x80034E98, a plain index adds it last |
| `SEQUENCE_PLAY`, `SEQUENCE_PAUSE`, `SEQUENCE_REPLAY` | func_800352FC calls `SsSepPlay`, `SsSepPause`, `SsSepReplay` |
| `SEQUENCE_STOP`, `SEQUENCE_VOLUME` | assumed: func_80056950 and func_80056DAC have no proven name, the second takes a volume for each side |

| Variable | Meaning | Evidence |
| --- | --- | --- |
| D_80060A00 | steps for the next change | `SET_STEPS` |
| D_80060A10 | music that comes next | stored by func_80035078 when the old one fades |
| D_80060AE8 | last id of a voice | func_80033864 |
| D_80060AEC | volume of both sides | result of func_8003328C |
| D_80060AF0, D_80060AF2 | volume of sounds, of music | func_80033280, func_80034B00 |
| D_80060AF8 | name of the music | func_80034D14 |
| D_80060AFC | number of sequences | func_80034D14 |
| D_80060B04 | first voice for sounds | the ones below are reserved with `SsSetReservedVoice` |
| D_80060B18 | state of the music | see above |
| D_80060B1C, D_80060B1E | instruments and sequences of Sony's library | results of `SsVabFakeBody` and `SsSepOpen` |

## Finds

| Where | What | Proven |
| --- | --- | --- |
| func_80032FC8 | takes a volume for each side, but uses the left one for both | the code is proven, that it is a mistake is assumed |
| func_8003328C | text `x:%d y:%d z:%d dist2:%d\ndir:%d cos:%d vol:%d svol:%d   %d/%d\n` for a sound with `isDebugged` | proven, programs can still switch it on with command 10 |
| func_80033864 | text `vol %d*%d = %d\n` for the same sounds | proven |
| func_8003328C | asks once whether the sound is missing, then reads it in any case | proven |
| func_80033864 | refuses voice 0 although func_8003359C returns it as free | proven, without effect as long as D_80060B04 is above 0 |
| func_80033C54 | second item of a sound: four bits for each tick since the object entered its state, two ticks ahead | proven, that a mouth moves with it is assumed |
| func_80034D14 | hands on a variable without a value, func_80035224 ignores it | proven |
| func_80033000 | levels 5, 10, 13, 14, 17, 19, 20, 21, 23, 25, 28, 31, 32, 33, 37 and 39 are heard from twice as far, unless a program sets another range | proven |
| func_80034310 | when the game is paused (D_80060888 is 1) the main volume falls to 0 in about 30 calls, when it goes on (-1) it rises in about 10 | proven |

## Unfinished

| Function | What is missing |
| --- | --- |
| func_80033C54 | 40 unknown bytes on the stack, as many as a `SpuCommonAttr` has |
| func_80034310 | 64 unknown bytes on the stack, as many as a `SpuVoiceAttr` has |
| func_80034B8C | other registers and another order of the stores; the original reads `D_80060B04` again after it stored 16 there |
