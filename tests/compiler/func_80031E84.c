#include "common.h"

/* The angles that look along a direction. The pitch stays level when the direction is behind the heading. */
void func_80031E84(Vector *out, Vector *direction, s32 heading) {
    s32 x = -direction->x;
    s32 z = -direction->z;
    s32 yaw = func_8004F794(x, z) & 0xFFF;
    s32 difference = yaw - (heading & 0xFFF);
    s32 forward;
    s32 sideways;

    if (difference > 0x800) {
        difference -= 0x1000;
    } else if (difference < -0x800) {
        difference += 0x1000;
    }
    out->y = yaw;
    if (difference >= -0x400 && difference <= 0x400) {
        yaw = -yaw;
        forward = (((z >> 8) * func_8003C364(yaw)) >> 4) - (((x >> 8) * func_8003C2F0(yaw)) >> 4);
        sideways = (((z >> 8) * func_8003C2F0(yaw)) >> 4) + (((x >> 8) * func_8003C364(yaw)) >> 4);
        out->x = func_8004F794(direction->y, forward) & 0xFFF;
    } else {
        out->x = -0x400;
    }
    out->z = 0;
}
