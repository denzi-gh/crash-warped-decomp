#ifndef SOUND_H
#define SOUND_H

#include "common.h"

typedef struct {
    u32 unk_0 : 1;
    u32 unk_1 : 1;
    u32 unk_2 : 1;
    u32 playing : 1;
    u32 unk_4 : 1;
    u32 unk_5 : 1;
    u32 unk_6 : 1;
    u32 unk_7 : 1;
    u32 unk_8 : 1;
    u32 range : 4;
    u32 unk_13 : 1;
    u32 debug : 1;
    u32 source : 3;
    u32 unk_18 : 1;
    u32 channel : 6;
    s32 unk_04;
    s32 unk_08;
    s32 unk_0C;
    s32 name;
    s32 page;
    u8 unk_18b;
    u8 unk_19;
    s16 volume;
    s16 unk_1C;
    s16 pitch;
    Vector position;
} Sound;

typedef struct {
    s32 id;
    Sound sound;
} Voice;

extern Sound D_8006CF78; /* next sound */

s32 func_80033000(void);
void func_80013E64(s32 page);
void func_80051714(s32 on, u32 channels);

#endif
