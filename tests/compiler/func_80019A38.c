#include "common.h"

/* Visits all object lists */
void func_80019A38(void (*visit)(ObjectList *list, s32 first, s32 second), s32 first, s32 second) {
    s32 i;

    for (i = 0; i < 8; i++) {
        visit(&D_80068EA0[i], first, second);
    }
}
