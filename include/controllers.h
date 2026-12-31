#ifndef CONTROLLERS_H
#define CONTROLLERS_H

#include "common.h"

#define DIRECTION_COUNT 16

/* as the library writes it */
typedef struct {
    s8 status;
    s8 type;
    u16 buttons;
    u8 unk04[2];
    u8 stickX;
    u8 stickY;
    u8 unk08[28];
} ControllerData;

typedef struct {
    ControllerData data;
    u32 pressed;
    u32 held;
    u32 heldBefore;
    u32 pressedBefore;
    u32 unk34;
    s32 stickAngle;
    s32 stickDistance;
    s32 stickDirection;
    s32 unk44;
    s32 unk48;
    u8 unk4C;
    u8 unk4D;
} Controller;

typedef struct {
    s32 count;
    Controller controllers[2];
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
