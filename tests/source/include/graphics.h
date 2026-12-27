#ifndef GRAPHICS_H
#define GRAPHICS_H

typedef struct {
    unsigned addr : 24;
    unsigned len : 8;
    u8 r0, g0, b0, code;
} P_TAG;
typedef struct {
    u32 tag;
    u8 r0, g0, b0, code;
    s16 x0, y0, x1, y1;
} LINE_F2;
typedef struct {
    u32 tag;
    u32 code[1];
} DrawPage;
#define setlen(p, _len) (((P_TAG *)(p))->len = (u8)(_len)) /* pointer */
#define setaddr(p, _addr) (((P_TAG *)(p))->addr = (u32)(_addr)) /* pointer */
#define setcode(p, _code) (((P_TAG *)(p))->code = (u8)(_code)) /* pointer */
#define getaddr(p) (u32)(((P_TAG *)(p))->addr) /* pointer */
#define addPrim(ot, p) setaddr(p, getaddr(ot)), setaddr(ot, p)
#define setLineF2(p) setlen(p, 3), setcode(p, 0x40)
#define setDrawTPage(p, tpage) setlen(p, 1), ((u32 *)(p))[1] = 0xE1000000 | (tpage) /* pointer */
#define setRGB0(p, _r0, _g0, _b0) (p)->r0 = _r0, (p)->g0 = _g0, (p)->b0 = _b0
#define setXY2(p, _x0, _y0, _x1, _y1) (p)->x0 = (_x0), (p)->y0 = (_y0), (p)->x1 = (_x1), (p)->y1 = (_y1)
#define FIRST_CODE(p) CODE_AT(p, 4)
#define RED_PLACE 8
#define RED_OF(p) (*(u32 *)((u8 *)(p) + RED_PLACE)) /* pointer */
#define CODE_AT(p, place) (*(u32 *)((u8 *)(p) + (place))) /* pointer */

#endif
