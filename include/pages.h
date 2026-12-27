#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define PAGE_COUNT 21
#define REQUEST_COUNT 37
#define TEXTURE_PAGE_COUNT 16

#define BUCKET_COUNT 256

typedef struct {
    s32 unk00;
    u32 name;
    s32 kind;
} Entry;

typedef struct {
    Entry *entry; /* or page number or id */
    u32 name;
} EntryPlace;

typedef struct Page {
    u8 *data;
    s16 state;
    s16 kind;
    s16 unk08;
    s16 unk0A;
    s16 index;
    s8 temporaryUsers;
    s8 users;
    u16 *unk10;
    s32 number;
    u32 name;
    s32 unk1C;
    EntryPlace *place;
    struct Page *unk24;
    s32 unk28;
} Page;

typedef struct {
    EntryPlace *buckets[BUCKET_COUNT];
    s32 pageCount;
    s32 entryCount;
    u8 unk408[0x118];
    EntryPlace places[1];
} LevelFile;

typedef struct {
    s32 unk000;
    s32 unk004;
    EntryPlace **buckets;
    EntryPlace *places;
    u8 unk010[8];
    LevelFile *file;
    u8 unk01C[12];
    s32 pageCount;
    Page pages[PAGE_COUNT];
    s32 requestCount;
    Page requests[REQUEST_COUNT];
    s32 waitingCount;
    Page *unkA2C;
    s32 unkA30;
    Page *unkA34;
    s32 unkA38;
    Page **pagesByNumber;
    s32 unkA40;
} Level;

extern Page D_80060D70[TEXTURE_PAGE_COUNT];
extern Level D_80061030;

#endif
