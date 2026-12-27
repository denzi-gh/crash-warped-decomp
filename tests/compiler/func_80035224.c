#include "common.h"

typedef struct {
    s16 voice;
    s32 unk_04;
    s32 unk_08;
    s32 unk_0C;
    s16 left;
    s16 right;
} VoiceVolume;

s16 D_80060AFC;
s32 D_80060B08;
s16 D_80060B1E;

void func_80056DAC(s16 channel, s16 voice, s16 left, s16 right);

/* Left volume: upper half */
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
