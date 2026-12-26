#ifndef COMMON_H
#define COMMON_H

typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;

#define NULL 0

#define RESULT_OK (-255)
#define RESULT_REMOVE (-25) /* a visitor asks for the object to be destroyed */

#define OBJECT_FREE 0
#define OBJECT_LIST 2

/* A node of the game object tree. A list head only has the first two members. */
typedef struct Object {
    /* 0x00 */ s32 type;
    /* 0x04 */ struct Object *first;
    /* 0x08 */ u8 unk_08[0x40];
    /* 0x48 */ struct Object *next;
    /* 0x4C */ struct Object *children;
} Object;

typedef struct {
    /* 0x00 */ s32 type;
    /* 0x04 */ Object *first;
} ObjectList;

typedef s32 (*ObjectVisitor)(Object *object, s32 argument);

s32 func_8001970C(Object *object, ObjectVisitor visit, s32 argument);
s32 func_800197B0(Object *object, ObjectVisitor visit, s32 argument);
s32 func_80019844(Object *object, ObjectVisitor visit, s32 argument);
s32 func_80019AAC(Object *object, s32 argument);
s32 func_8001A844(Object *object, s32 argument);

extern ObjectList D_80068EA0[8];

typedef struct {
    /* 0x0 */ s32 x;
    /* 0x4 */ s32 y;
    /* 0x8 */ s32 z;
} Vector;

/* Angles use 0x1000 for a full turn, sine and cosine use 0x1000 for 1. */
s32 func_8003C2F0(s32 angle); /* sine */
s32 func_8003C364(s32 angle); /* cosine */
s32 func_8004F794(s32 y, s32 x); /* angle of a direction */
s32 func_8003AE90(s32 x, s32 z); /* length */

#endif
