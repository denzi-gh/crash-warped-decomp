#include "sound.h"

/* .rodata at 0x8001057C */

#define RANGE_NORMAL 5
#define RANGE_FAR 6

typedef struct {
    /* 0x0 */ u8 unk_0[8];
    /* 0x8 */ s32 number;
} LevelInfo;

typedef struct {
    /* 0x00 */ u8 unk_00[0x14];
    /* 0x14 */ LevelInfo *info;
} Level;

extern Level D_80061030;

/* How far sounds are heard, depending on the level. */
s32 func_80033000(void) {
    switch (D_80061030.info->number) {
    case 5:
    case 10:
    case 13:
    case 14:
    case 17:
    case 19:
    case 20:
    case 21:
    case 23:
    case 25:
    case 28:
    case 31:
    case 32:
    case 33:
    case 37:
    case 39:
        return RANGE_FAR;
    default:
        return RANGE_NORMAL;
    }
}

/* Resets the settings of the next sound. */
void func_80033050(void) {
    D_8006CF78.unk_08 = 1;
    D_8006CF78.unk_18b = 1;
    D_8006CF78.unk_19 = 0x80;
    D_8006CF78.volume = 0x3FFF;
    D_8006CF78.name = 0x6396347F;
    D_8006CF78.pitch = 0x1000;
    D_8006CF78.unk_1C = 0;
    D_8006CF78.page = 0;
    D_8006CF78.position.x = 0;
    D_8006CF78.position.y = 0;
    D_8006CF78.position.z = 0;
    D_8006CF78.unk_1 = 0;
    D_8006CF78.unk_0 = 0;
    D_8006CF78.unk_2 = 0;
    D_8006CF78.playing = 0;
    D_8006CF78.unk_4 = 0;
    D_8006CF78.unk_5 = 0;
    D_8006CF78.unk_6 = 0;
    D_8006CF78.unk_7 = 0;
    D_8006CF78.unk_8 = 0;
    D_8006CF78.range = func_80033000();
    D_8006CF78.unk_13 = 1;
    D_8006CF78.debug = 0;
    D_8006CF78.source = 0;
    D_8006CF78.unk_18 = 0;
}
