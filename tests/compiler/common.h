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
#define RESULT_REMOVE (-25) /* visitor wants it destroyed */

#define OBJECT_FREE 0
#define OBJECT_LIST 2

typedef struct Object {
    s32 type;
    struct Object *first;
    u8 unk_08[0x40];
    struct Object *next;
    struct Object *children;
} Object;

typedef struct {
    s32 type;
    Object *first;
} ObjectList;

typedef s32 (*ObjectVisitor)(Object *object, s32 argument);

s32 func_8001970C(Object *object, ObjectVisitor visit, s32 argument);
s32 func_800197B0(Object *object, ObjectVisitor visit, s32 argument);
s32 func_80019844(Object *object, ObjectVisitor visit, s32 argument);
s32 func_80019AAC(Object *object, s32 argument);
s32 func_8001A844(Object *object, s32 argument);

extern ObjectList D_80068EA0[8];

typedef struct {
    s32 x;
    s32 y;
    s32 z;
} Vector;

/* 0x1000 is one full turn */
s32 func_8003C2F0(s32 angle); /* sine */
s32 func_8003C364(s32 angle); /* cosine */
s32 func_8004F794(s32 y, s32 x); /* arctangent */
s32 func_8003AE90(s32 x, s32 z); /* length */

#endif
