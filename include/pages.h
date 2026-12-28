#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define PAGE_SIZE 0x10000
#define PAGE_COUNT 21
#define REQUEST_COUNT 37
#define TEXTURE_PAGE_COUNT 16

#define NAME_NONE 0x6396347F /* "NONE!" */

#define NOT_FOUND ((void *)-10)
#define NOT_OPEN ((void *)-18)
#define SUCCESS ((void *)-255)
#define IS_ERROR(pointer) ((s32)(pointer) > (s32)SUCCESS)

#define OPEN_AND_WAIT 1
#define OPEN_PLACE 2
#define OPEN_TEMPORARILY 4

enum {
    PAGE_REQUEST,
    PAGE_MEMORY,
    PAGE_TEXTURE,
    PAGE_SOUND_3,
    PAGE_SOUND_4,
    PAGE_SOUND_5
};

enum {
    STATE_FREE = 1,
    STATE_LOADED = 20,
    STATE_LEFT_OVER = 21
};

#define IS_LOADED(page) ((page)->state == STATE_LOADED || (page)->state == STATE_LEFT_OVER)

#define BUCKET_COUNT 256
#define BUCKET(name) ((name) >> 15 & (BUCKET_COUNT - 1))

/* names from D_8005BC98 */
enum {
    KIND_NONE,
    KIND_SVTX,
    KIND_TGEO,
    KIND_WGEO,
    KIND_SLST,
    KIND_TPAG,
    KIND_LDAT,
    KIND_ZDAT,
    KIND_CPAT,
    KIND_BINF,
    KIND_OPAT,
    KIND_GOOL,
    KIND_ADIO,
    KIND_MIDI,
    KIND_INST,
    KIND_VCOL,
    KIND_LINK,
    KIND_RAWD,
    KIND_IPAL,
    KIND_PBAK,
    KIND_SDIO,
    KIND_VIDO
};

typedef struct {
    s32 unk00;
    u32 name;
    s32 kind;
} Entry;

typedef struct {
    Entry *entry; /* or page number or id */
    u32 name;
} EntryPlace;

#define IS_PAGE_NUMBER(entry) ((s32)(entry) & 1)
#define IS_ID(entry) ((s32)(entry) & 2)
#define IS_TEXTURE_ID(entry) (((s32)(entry) & 0xC0000002) == 0x80000002)

typedef union {
    u32 name; /* always odd */
    EntryPlace *place;
} EntryReference;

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
