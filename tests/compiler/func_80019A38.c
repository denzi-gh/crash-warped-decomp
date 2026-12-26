#include "common.h"

/* Calls a function on each of the eight object lists. */
void func_80019A38(void (*visit)(ObjectList *list, s32 arg1, s32 arg2), s32 arg1, s32 arg2) {
    s32 i;

    for (i = 0; i < 8; i++) {
        visit(&D_80068EA0[i], arg1, arg2);
    }
}
