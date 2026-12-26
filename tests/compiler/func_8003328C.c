#include "common.h"

/* .rodata at 0x8001052C */

#define VOLUME_MAX 0x3FFF

typedef struct {
    /* 0x0 */ s16 left;
    /* 0x2 */ s16 right;
} StereoVolume;

typedef struct {
    /* 0x0 */ u32 unk_0 : 9;
    /* 0x1 */ u32 range : 4;
    u32 unk_1 : 1;
    u32 debug : 1;
} Sound;

typedef struct {
    /* 0x00 */ u8 unk_00[0xE4];
    /* 0xE4 */ s32 mono;
} Game;

static StereoVolume D_80060AEC;
extern Game D_80068E98;

int func_80048110(const char *format, ...);

/* The volume of a sound for both speakers, from its position relative to the camera. */
StereoVolume *func_8003328C(Sound *sound, Vector *position, s32 volume) {
    s32 range;
    s32 x;
    s32 z;
    s32 distance;
    s32 angle;
    s32 balance;
    s32 base;
    s32 left;
    s32 right;

    if (sound != NULL) {
        range = sound->range;
    } else {
        range = 5;
    }
    x = position->x >> (range + 6);
    z = (position->z - 0x4B000) >> (range + 6);
    distance = func_8003AE90(x, z);
    if (distance <= 0x7FFF) {
        D_80060AEC.left = volume;
        D_80060AEC.right = volume;
    } else {
        angle = func_8004F794(z, x);
        balance = func_8003C364(angle) + 0x1000;
        base = (volume << 15) / distance;
        if (D_80068E98.mono) {
            left = right = base;
        } else {
            left = (base + base * (0x2000 - balance)) >> 11;
            right = (base + base * balance) >> 11;
        }
        if (left < volume) {
            D_80060AEC.left = left < 0 ? 0 : left;
        } else {
            D_80060AEC.left = volume;
        }
        if (right < volume) {
            D_80060AEC.right = right < 0 ? 0 : right;
        } else {
            D_80060AEC.right = volume;
        }
    }
    if (sound->debug) {
        func_80048110("x:%d y:%d z:%d dist2:%d\ndir:%d cos:%d vol:%d svol:%d   %d/%d\n", x, z, 0, distance, angle, balance, volume, base, D_80060AEC.left, D_80060AEC.right);
    }
    D_80060AEC.left = D_80060AEC.left < 0x4000 ? D_80060AEC.left : VOLUME_MAX;
    D_80060AEC.right = D_80060AEC.right < 0x4000 ? D_80060AEC.right : VOLUME_MAX;
    return &D_80060AEC;
}
