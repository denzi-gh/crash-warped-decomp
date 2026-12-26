#include "common.h"

typedef struct {
    /* 0x000 */ u8 unk_000[0x60];
    /* 0x060 */ Vector position;
    /* 0x06C */ u8 unk_06C[0x6C];
    /* 0x0D8 */ s32 path;
    /* 0x0DC */ u8 unk_0DC[4];
    /* 0x0E0 */ s32 progress;
} Camera;

typedef struct {
    /* 0x0 */ s16 near;
    /* 0x2 */ s16 far;
    /* 0x4 */ s16 scale;
} ZoomRange;

typedef struct {
    /* 0x000 */ u8 unk_000[0x288];
    /* 0x288 */ s32 zoom; /* 0x100 is normal */
} Game;

extern Camera D_80065C90;
extern Game D_80068E98;

void *func_80032710(s32 path, s32 property, s32 progress, s32 row, s32 a4, s32 a5, void *a6, s32 a7, s32 a8);

/* Moves the camera closer to its target, by a share of the distance between them. */
void func_80024590(Vector *target) {
    ZoomRange *range;
    s32 scale;
    s32 near;
    s32 far;
    s32 distance;
    s32 unused[2];
    Vector *position;

    if (func_80032710(D_80065C90.path, 0x252, D_80065C90.progress, 0, 0, 0, NULL, 0, 0) != NULL) {
        range = func_80032710(D_80065C90.path, 0x254, D_80065C90.progress, 0, 0, 3, unused, 0, 0);
        if (range != NULL) {
            scale = range->scale;
            near = range->near << 8;
            far = range->far << 8;
            if (D_80068E98.zoom != 0x100) {
                scale = (scale * D_80068E98.zoom) >> 8;
            }
            position = &D_80065C90.position;
            distance = position->z - target->z;
            if (distance > far) {
                distance = far;
            }
            distance -= near;
            if (distance < 0) {
                distance = 0;
            }
            position->z -= (distance * scale) >> 8;
        }
    }
}
