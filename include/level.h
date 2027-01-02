#ifndef LEVEL_H
#define LEVEL_H

#include "graphics.h"
#include "objects.h"

#define SPAWN_COUNT 768
#define WALL_OFFSET_COUNT 152

typedef struct {
    s16 x;
    s16 y;
    s16 z;
} PathPoint;

typedef PropertyBlock PathItem;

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
    PathItem *path;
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

typedef struct {
    s8 x;
    s8 z;
} WallOffset;

extern WallOffset D_8005C074[WALL_OFFSET_COUNT];
extern Struct80065C90 D_80065C90;

#define CAMERA (&D_80065C90.transform)
#define UNK084 (&D_80065C90.unk084)
#define UNK1A20 (&D_80065C90.unk1A20)

extern u32 D_8006B688[784];

/* 32 flags for each object */
#define SPAWN_USED(id) ((id) * 32)
#define SPAWN_GONE(id) ((id) * 32 + 1)
#define SPAWN_UNK2(id) ((id) * 32 + 2)
#define SPAWN_UNK3(id) ((id) * 32 + 3)
#define TEST_FLAG(flags, number) ((flags)[(number) / 32] & 1 << (number) % 32)
#define SET_FLAG(flags, number) ((flags)[(number) / 32] |= 1 << (number) % 32)
#define CLEAR_FLAG(flags, number) ((flags)[(number) / 32] &= ~(1 << (number) % 32))

#endif
