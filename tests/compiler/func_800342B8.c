#include "sound.h"

/* Stops a voice and gives its sample back. */
void func_800342B8(Voice *voice) {
    func_80051714(0, 1 << voice->sound.channel);
    voice->sound.playing = 0;
    if (voice->sound.page != 0) {
        func_80013E64(voice->sound.page);
    }
}
