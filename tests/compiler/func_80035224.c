#include "common.h"

typedef struct {
    /* 0x00 */ s16 voice;
    /* 0x04 */ s32 unk_04;
    /* 0x08 */ s32 unk_08;
    /* 0x0C */ s32 unk_0C;
    /* 0x10 */ s16 left;
    /* 0x12 */ s16 right;
} VoiceVolume;

static s16 D_80060AFC;
static s16 D_80060B08;
static s16 D_80060B1E;

void func_80056DAC(s16 channel, s16 voice, s16 left, s16 right);

/* Sets the volume of a voice. The left volume is in the upper half of `volume`. */
void func_80035224(VoiceVolume *out, s32 volume, s32 voice) {
    if (D_80060AFC > 1 && voice == 1) {
        out->left = out->right = D_80060B08;
    } else {
        out->left = volume >> 16;
        out->right = volume;
    }
    out->unk_04 = -1;
    out->voice = voice;
    func_80056DAC(D_80060B1E, voice, out->left, out->right);
}
