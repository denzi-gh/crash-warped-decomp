#include "common.h"

#define ABS(value) ((value) < 0 ? -(value) : (value))
#define ANGLE_MASK 0xFFF /* 0x1000 is one turn */
#define SIGNED_ANGLE(angle) ((angle) << 20 >> 20) /* -0x800 to 0x7FF */

long ratan2(long y, long x);
s32 func_8003D9DC(u32 value); /* square root */

s32 func_80031CF0(Vector *a, Vector *b) {
    Vector delta;

    delta.x = (a->x - b->x) >> 8;
    delta.z = (a->z - b->z) >> 8;
    return func_8003D9DC(delta.x * delta.x + delta.z * delta.z) << 8;
}

/* Less exact, for long distances */
s32 func_80031D4C(Vector *a, Vector *b) {
    Vector delta;

    delta.x = (a->x - b->x) >> 16;
    delta.z = (a->z - b->z) >> 16;
    return func_8003D9DC(delta.x * delta.x + delta.z * delta.z) << 16;
}

s32 func_80031DA8(Vector *from, Vector *to) {
    return ratan2(to->x - from->x, to->z - from->z) & ANGLE_MASK;
}

s32 func_80031DDC(Vector *from, Vector *to) {
    return ratan2(to->x - from->x, to->y - from->y) & ANGLE_MASK;
}

/* Factor 0x100 reaches the target */
s32 func_80031E10(s32 angle, s32 target, s32 factor) {
    s32 difference = SIGNED_ANGLE(target - angle);

    return (angle + ((factor * difference) >> 8)) & ANGLE_MASK;
}

s32 func_80031E34(s32 angle, s32 target, s32 factor, s32 limit) {
    s32 difference = SIGNED_ANGLE(target - angle);

    if (difference > 0 && difference > limit) {
        difference = limit;
    } else if (difference < 0 && difference < -limit) {
        difference = -limit;
    }
    return (angle + ((factor * difference) >> 8)) & ANGLE_MASK;
}

s32 func_80031F9C(s32 angle, s32 target) {
    s32 difference = SIGNED_ANGLE(target - angle);

    return (angle + (difference >> 1)) & ANGLE_MASK;
}

s32 func_80032250(s32 a, s32 b) {
    return ABS(a - b);
}
