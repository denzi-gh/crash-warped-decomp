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
    u32 unk0018;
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

typedef struct {
    u8 unk000[0x18];
    void (*transformTriangle)(void);
    void (*transformQuad)(void);
    void (*writeTriangle)(void);
    void (*writeQuad)(void);
    u8 unk028[0x110];
    s32 unk138;
    u8 unk13C[4];
    s32 unk140[64];
    u8 unk240[0x138];
    u32 unk378;
} Struct800676B0;

extern DrawBuffers D_80061A78;
extern Struct800676B0 D_800676B0;

#endif
