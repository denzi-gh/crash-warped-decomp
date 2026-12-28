#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "common.h"
#include "psyq.h"

#define ORDERING_COUNT 0x800

typedef struct Chunk {
    struct Chunk *next;
} Chunk;

typedef struct {
    s32 unk0000;
    u8 *memory;
    u8 *free;
    s32 unk000C;
    s32 unk0010;
    s32 unk0014;
    s32 unk0018;
    s32 unk001C;
    u32 ordering[ORDERING_COUNT];
    DISPENV display;
    DRAWENV drawing;
    Chunk *chunks;
    u8 *chunkMemory;
    u8 *freeChunk;
    s32 unk209C;
} DrawBuffer;

typedef struct {
    s32 count;
    DrawBuffer *shown;
    DrawBuffer *drawn;
    DrawBuffer *current;
    DrawBuffer buffers[2];
} DrawBuffers;

extern DrawBuffers D_80061A78;

#endif
