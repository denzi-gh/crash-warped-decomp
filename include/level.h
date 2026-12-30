#ifndef LEVEL_H
#define LEVEL_H

#include "objects.h"

#define SPAWN_COUNT 768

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
    u8 unk000[0x20];
    MATRIX unk020;
    u8 unk040[0x20];
    Transform transform;
    u8 unk084[0x24];
    s32 unk0A8;
    u8 unk0AC[0x18];
    s32 unk0C4;
    u8 unk0C8[4];
    Entry *zone;
    Entry *unk0D0;
    void *path;
    void *unk0D8;
    void *unk0DC;
    s32 progress;
    u8 unk0E4[0xC];
    s32 unk0F0;
    u8 unk0F4[4];
    s32 unk0F8;
    s32 unk0FC;
    u8 unk100[0x14];
    s32 unk114;
    Vector unk118;
    u8 unk124[0x24];
    LevelState states[2];
} Struct80065C90;

extern Struct80065C90 D_80065C90;
extern u32 D_8006B688[784];

#endif
