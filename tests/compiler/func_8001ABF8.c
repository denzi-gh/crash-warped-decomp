#include "common.h"

/* Searches the object lists 3 and 4. */
s32 func_8001ABF8(s32 argument) {
    s32 result;
    s32 i = 3;

    do {
        result = func_80019844((Object *)&D_80068EA0[i++], func_80019AAC, argument);
    } while (result == 0 && i < 5);
    return result;
}
