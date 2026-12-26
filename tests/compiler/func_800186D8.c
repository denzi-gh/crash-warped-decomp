#include "common.h"

#define TO_VRAM 1

typedef struct {
    s16 x;
    s16 y;
    s16 w;
    s16 h;
} Rect;

s32 func_8004C600(s32 mode);               /* DrawSync */
s32 func_8004C8AC(Rect *rect, u8 *pixels); /* LoadImage */
s32 func_8004C90C(Rect *rect, u8 *pixels); /* StoreImage */

/* Unaligned pixels need a buffer */
void func_800186D8(s32 direction, Rect *rect, u8 *buffer, u8 *pixels, s32 no_wait) {
    u8 *from;
    u8 *to;
    s32 size;

    if (direction == TO_VRAM) {
        if ((u32)pixels & 0xF) {
            from = pixels;
            to = buffer;
            size = rect->w * rect->h * 2;
            while (size--) {
                *to++ = *from++;
            }
            func_8004C8AC(rect, buffer);
            func_8004C600(0);
        } else {
            func_8004C8AC(rect, pixels);
            if (!no_wait) {
                func_8004C600(0);
            }
        }
    } else {
        if ((u32)pixels & 0xF) {
            func_8004C90C(rect, buffer);
            func_8004C600(0);
            from = buffer;
            to = pixels;
            size = rect->w * rect->h * 2;
            while (size--) {
                *to++ = *from++;
            }
        } else {
            func_8004C90C(rect, pixels);
            if (!no_wait) {
                func_8004C600(0);
            }
        }
    }
}
