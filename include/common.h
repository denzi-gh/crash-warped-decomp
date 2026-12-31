#ifndef COMMON_H
#define COMMON_H

typedef signed char s8;
typedef unsigned char u8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;

#define NULL 0

#define ABS(value) ((value) < 0 ? -(value) : (value))

typedef struct {
    s32 x;
    s32 y;
    s32 z;
} Vector;

typedef struct {
    Vector min;
    Vector max;
} Box;

typedef struct {
    Vector position;
    Vector rotation;
    Vector scale;
} Transform;

#endif
