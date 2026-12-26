#include "common.h"

/* Turns a length and two angles into a vector. */
void func_80030A34(Vector *out, s32 length, s32 pitch, s32 yaw) {
    s32 horizontal;

    out->y = ((length >> 8) * func_8003C2F0(pitch)) >> 4;
    horizontal = (length >> 8) * func_8003C364(pitch);
    out->x = ((horizontal >> 12) * func_8003C2F0(yaw)) >> 4;
    out->z = ((horizontal >> 12) * func_8003C364(yaw)) >> 4;
}
