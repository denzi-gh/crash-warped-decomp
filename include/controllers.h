#ifndef CONTROLLERS_H
#define CONTROLLERS_H

#include "common.h"

#define DIRECTION_COUNT 16

typedef struct {
    s32 count;
    struct {
        u8 data[36];
        s32 pressed;
        s32 held;
        s32 heldBefore;
        s32 pressedBefore;
        s32 unk34;
        u8 unk38[0x10];
        s32 unk48;
        u8 unk4C;
        u8 unk4D;
    } controllers[2];
} Struct80065BC8;

typedef struct {
    s32 number;
    s32 angle;
    s32 unk08;
    s8 x;
    s8 y;
} Direction;

extern Direction D_8005BF00[DIRECTION_COUNT];
extern Struct80065BC8 D_80065BC8;

#endif
