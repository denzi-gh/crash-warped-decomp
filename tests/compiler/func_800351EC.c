#include "common.h"

static s32 D_80060A08; /* a song is open */
static s16 D_80060B1E; /* its number */

void func_8003529C(s32 song, s32 time);
void func_8005321C(void);

/* Stops the music. */
void func_800351EC(void) {
    if (D_80060A08) {
        func_8003529C(D_80060B1E, 1);
        func_8005321C();
        D_80060A08 = 0;
    }
}
