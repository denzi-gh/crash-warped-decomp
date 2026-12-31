#ifndef LEVEL_H
#define LEVEL_H

#include "graphics.h"
#include "objects.h"

#define SPAWN_COUNT 768

typedef struct {
    s16 x;
    s16 y;
    s16 z;
} PathPoint;

typedef struct {
    Transform transform;
    u32 zoneName;
    s32 pathIndex;
    s32 progress;
    s32 levelNumber;
    s32 unk034;
    s32 unk038;
    s32 unk03C;
    u8 unk040[8];
    u32 spawns[SPAWN_COUNT];
    s32 boxCount;
    u32 unkC4C[8];
} LevelState;

typedef struct {
    MATRIX unk000;
    MATRIX unk020;
    MATRIX unk040;
    Transform transform;
    Transform unk084;
    s32 unk0A8;
    u8 unk0AC[0x18];
    s32 unk0C4;
    s32 unk0C8;
    Entry *zone;
    Entry *unk0D0;
    void *path;
    void *unk0D8;
    void *unk0DC;
    s32 progress;
    s32 unk0E4;
    s32 unk0E8;
    s32 unk0EC;
    s32 unk0F0;
    u8 unk0F4[4];
    s32 unk0F8;
    s32 unk0FC;
    s32 unk100;
    s32 unk104;
    u8 unk108[0xC];
    s32 unk114;
    Vector unk118;
    Vector unk124;
    Vector unk130;
    u8 unk13C[8];
    s32 unk144;
    LevelState states[2];
    Struct800676B0 unk1A20;
} Struct80065C90;

typedef struct {
    s32 ticks;
    u32 buttons;
} DemoFrame;

/* first item of KIND_PBAK */
typedef struct {
    s32 frameCount;
    s32 seed;
    u8 unk008[4];
    s32 unk00C;
    LevelState state;
    s32 unkC7C;
    Box playerBox;
    s32 unkC98;
    DemoFrame frames[1];
} DemoRecording;

extern Struct80065C90 D_80065C90;
extern u32 D_8006B688[784];

#endif
