#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "common.h"
#include "objects.h"
#include "psyq.h"

#define ORDERING_COUNT 0x800
#define LAST_ORDERING(buffer) (&(buffer)->ordering[ORDERING_COUNT - 1])
#define DRAW_WIDTH 512
#define DRAW_HEIGHT 240

/* several small fields at once */
#define WORD(field) (*(u32 *)&(field))
#define HALF(field) (*(u16 *)&(field))

typedef struct Chunk {
    struct Chunk *next;
} Chunk;

typedef struct {
    CVECTOR color;
    Texture texture;
    s16 width;
    s16 height;
} Glyph;

typedef void DrawFunction(void);

/* starts everything that is drawn */
typedef struct {
    Chunk chunk;
    DrawFunction *unk04;
    DrawFunction *unk08;
    DrawFunction *unk0C;
    Object *object;
    ObjectBody *body;
    s32 unk18;
    u32 flags;
    u32 color;
} DrawRequest;

typedef struct {
    DrawRequest request;
    DrawFunction *unk24;
    DrawFunction *unk28;
    DrawFunction *unk2C;
    Frame *frames[2];
    u8 *unk38;
    u8 *unk3C;
    u8 *unk40;
    u8 *unk44;
    s32 unk48;
    s32 unk4C;
    s32 unk50;
    s32 unk54;
    s32 unk58;
    s32 unk5C;
    u8 *unk60;
    s32 unk64;
    s32 unk68;
    u8 *unk6C;
} ModelRequest;

typedef struct TextRequest {
    struct TextRequest *next;
    Object *object;
    u8 unk08[0x40];
} TextRequest;

typedef struct {
    s32 unk0000;
    u8 *memory;
    u8 *free;
    s32 unk000C;
    u32 unk0010;
    s32 unk0014;
    u32 unk0018;
    u32 unk001C;
    u32 ordering[ORDERING_COUNT];
    DISPENV display;
    DRAWENV drawing;
    Chunk *chunks;
    u8 *chunkMemory;
    u8 *freeChunk;
    TextRequest *unk209C;
} DrawBuffer;

typedef struct {
    s32 count;
    DrawBuffer *shown;
    DrawBuffer *drawn;
    DrawBuffer *current;
    DrawBuffer buffers[2];
} DrawBuffers;

typedef struct {
    s32 unk00;
    Texture texture;
} TextureGroupItem;

typedef struct {
    u16 unk00;
    u16 count;
    EntryReference pages[1];
    TextureGroupItem items[1];
} TextureGroup;

typedef struct {
    Vector *unk000;
    Vector *unk004;
    Vector *unk008;
    MATRIX *unk00C;
    MATRIX *unk010;
    DrawFunction *unk014;
    void (*transformTriangle)(void);
    void (*transformQuad)(void);
    void (*writeTriangle)(void);
    void (*writeQuad)(void);
    DrawFunction *unk028;
    DrawFunction *unk02C;
    s32 unk030;
    s32 unk034;
    s32 unk038;
    s32 unk03C;
    s32 unk040;
    s32 unk044;
    u8 unk048[8];
    u32 unk050;
    s32 unk054;
    u32 unk058;
    s32 unk05C;
    u8 unk060[4];
    s16 unk064;
    s16 unk066;
    s32 unk068;
    s16 unk06C;
    s16 unk06E;
    s32 unk070;
    s32 unk074;
    s32 unk078;
    s32 unk07C;
    s32 unk080;
    s32 unk084;
    s32 unk088;
    s32 unk08C;
    s32 unk090;
    s32 unk094;
    s32 unk098;
    s32 unk09C;
    u8 unk0A0[0xC];
    u8 *unk0AC;
    u8 *unk0B0;
    TextureGroupItem *unk0B4;
    u8 *unk0B8[28];
    u8 *unk128;
    u8 *unk12C;
    u8 *unk130;
    TextureGroupItem *unk134;
    s32 unk138;
    TextureGroupItem *unk13C;
    s32 unk140[64];
    u8 unk240[0x100];
    s16 unk340;
    s16 unk342;
    s32 unk344;
    struct Object *unk348;
    u8 unk34C[0x14];
    s32 unk360;
    u8 unk364[8];
    s32 unk36C;
    s32 unk370;
    s32 unk374;
    u32 unk378;
    s32 unk37C;
    s32 unk380;
    s32 unk384;
} Struct800676B0;

typedef struct {
    void (*unk00)(void);
    s32 shift;
} DrawSettings;

typedef struct {
    u16 count;
    u16 unk02;
    s16 items[0x5F0];
} Struct80060AA4;

typedef struct {
    s32 unk0;
    s32 unk4;
} Struct80060AB0;

extern DrawBuffers D_80061A78;

void D_8003D470(ObjectBody *body, Vector *rotation, Vector *scale, u8 *model);
void D_8003E754(ObjectBody *body, Vector *rotation, Vector *scale, u8 *model);
void D_8003F044(ObjectBody *body, Vector *rotation, Vector *scale, u8 *model);
void func_80040C20(ObjectBody *body, Vector *rotation, Vector *scale, u8 *model);
void func_8003CB24(void);
void func_8003CE70(void);
void D_8003CFA8(void);
void D_8003CFFC(void);
void D_8003D030(void);
void func_8003D054(void);
void func_8003D078(void);
void D_8003D09C(void);
void D_8003D0C0(void);
void D_8003D0E4(void);
void D_8003D32C(void);
void D_8003D36C(void);
void D_8003D3AC(void);
void D_8003D524(void);
void D_8003D748(void);
void D_8003D788(void);
void D_8003D80C(void);
void D_8003D8F8(void);
void D_8003D954(void);
void D_8003DA2C(void);
void D_8003DA9C(void);
void D_8003DEF4(void);
void D_8003E034(void);
void D_8003E040(void);
void D_8003E078(void);
void D_8003E370(void);
void D_8003E39C(void);
void D_8003E3AC(void);
void D_8003E67C(void);
void D_8003E6D0(void);
void D_8003E8C8(void);
void D_8003EA9C(void);
void D_8003EBE0(void);
void D_8003EC34(void);
void D_8003F2FC(void);
void D_8003F36C(void);
void D_8003F518(void);
void D_8003FA80(void);
void D_8003FA9C(void);
void D_8003FC18(void);
void D_8003FC40(void);
void D_8003FC50(void);
void D_80040A9C(void);
void D_80040AB8(void);
void D_80040BBC(void);

static inline void *allocate(s32 size) {
    void *memory = D_80061A78.current->free;

    D_80061A78.current->free += size;
    return memory;
}

#endif
