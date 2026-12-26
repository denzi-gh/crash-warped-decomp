#ifndef SOUND_H
#define SOUND_H

#include "common.h"

/* What a sound is played with. */
typedef struct {
    /* 0x00 */ u32 unk_0 : 1;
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
    /* 0x04 */ s32 unk_04;
    /* 0x08 */ s32 unk_08;
    /* 0x0C */ s32 unk_0C;
    /* 0x10 */ s32 name;
    /* 0x14 */ s32 page;
    /* 0x18 */ u8 unk_18b;
    /* 0x19 */ u8 unk_19;
    /* 0x1A */ s16 volume;
    /* 0x1C */ s16 unk_1C;
    /* 0x1E */ s16 pitch;
    /* 0x20 */ Vector position;
} Sound;

typedef struct {
    /* 0x00 */ s32 id;
    /* 0x04 */ Sound sound;
} Voice;

extern Sound D_8006CF78; /* the settings of the next sound */

s32 func_80033000(void);
void func_80013E64(s32 page);
void func_80051714(s32 on, u32 channels);

#endif
