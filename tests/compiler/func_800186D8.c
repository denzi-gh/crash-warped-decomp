#include "common.h"

#define TO_VRAM 1

typedef struct {
    /* 0x0 */ s16 x;
    /* 0x2 */ s16 y;
    /* 0x4 */ s16 w;
    /* 0x6 */ s16 h;
} Rect;

s32 func_8004C600(s32 mode);               /* DrawSync */
s32 func_8004C8AC(Rect *rect, u8 *pixels); /* LoadImage */
s32 func_8004C90C(Rect *rect, u8 *pixels); /* StoreImage */

/* Copies pixels to or from video memory. Data that is not aligned goes through a buffer. */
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
