#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define PAGE_SIZE 0x10000
#define PAGE_COUNT 21
#define REQUEST_COUNT 37
#define TEXTURE_PAGE_COUNT 16
#define SOUND_PAGE_COUNT 10

#define SECTOR_SIZE 0x800
#define PAGE_SECTORS (PAGE_SIZE / SECTOR_SIZE)

#define PAGE_MAGIC 0x1234
#define ENTRY_MAGIC 0x100 /* upper half of 0x100FFFF */
#define READ_MARKER 0x8765

#define NAME_NONE 0x6396347F /* "NONE!" */

#define NOT_FOUND ((void *)-10)
#define NOT_OPEN ((void *)-18)
#define SUCCESS ((void *)-255)
#define IS_ERROR(pointer) ((s32)(pointer) > (s32)SUCCESS)
#define DONE -255

#define NO_FREE_PAGE -12
#define NO_MEMORY -15
#define READ_FAILED -16
#define BAD_MAGIC -18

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

/* kinds in page headers */
enum {
    CONTENT_ENTRIES = 0,
    CONTENT_TEXTURE = 1,
    CONTENT_SOUND_3 = 3,
    CONTENT_SOUND_4 = 4,
    CONTENT_SOUND_5 = 5
};

enum {
    STATE_FREE = 1,
    STATE_WAITING = 2,
    STATE_READING = 3,
    STATE_READ = 4,
    STATE_SOUND_WAITING = 10,
    STATE_SOUND_SENDING = 11,
    STATE_WAITING_PART = 12,
    STATE_READING_PART = 13,
    STATE_LOADED = 20,
    STATE_LEFT_OVER = 21,
    STATE_UNAVAILABLE = 30,
    STATE_TO_FREE = 31
};

#define IS_LOADED(page) ((page)->state == STATE_LOADED || (page)->state == STATE_LEFT_OVER)

#define BUCKET_COUNT 256
#define PROGRAM_COUNT 128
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
    KIND_VIDO,
    KIND_COUNT
};

typedef struct {
    s32 unk00;
    u32 name;
    s32 kind;
    s32 itemCount;
    u8 *items[1];
} Entry;

typedef struct {
    u16 magic;
    u16 kind;
    s32 unk04;
    u32 entryCount;
    s32 unk0C;
    Entry *entries[1];
} PageHeader;

typedef struct {
    s32 unk00;
    s32 size;
} SoundHeader;

/* files of a level */
typedef struct {
    u32 sector : 23;
    u32 unk00 : 9;
    u32 size : 17;
    u32 unk04 : 15;
    u32 pagesSector : 24;
    u32 unk08 : 8;
} DiscFile;

typedef struct {
    char name[8];
    s32 (*unk08)(void);
    void (*unk0C)(void);
    void (*loaded)(Entry *entry);
    void (*unloaded)(Entry *entry);
    s32 (*unk18)(void);
} EntryKind;

typedef struct {
    Entry *entry; /* or page number or id */
    u32 name;
} EntryPlace;

#define IS_PAGE_NUMBER(entry) ((s32)(entry) & 1)
#define IS_ID(entry) ((s32)(entry) & 2)
#define IS_TEXTURE_ID(entry) (((s32)(entry) & 0xC0000002) == 0x80000002)
#define SOUND_ID(address) ((Entry *)((address) << 2 | 0xC0000002))
#define IS_SOUND_ID(entry) (((s32)(entry) & 0xC0000002) == 0xC0000002)
#define SOUND_ADDRESS(entry) (((u32)(entry) & ~0xC0000002) >> 2)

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
    u32 unk28;
} Page;

typedef struct {
    EntryReference zone;
    s32 pathIndex;
    s32 unk08;
    Vector position;
} LevelStart;

typedef struct {
    s32 unk00;
    s32 unk04;
    u32 levelNumber;
    u8 unk0C[4];
    EntryReference programs[PROGRAM_COUNT];
    u8 unk210[0xCC];
    LevelStart unk2DC[1];
} LevelFileEnd;

typedef struct {
    EntryPlace *buckets[BUCKET_COUNT];
    s32 pageCount;
    s32 entryCount;
    u32 unk408[4];
    s32 unk418;
    s32 unk41C;
    u32 unk420[64];
    EntryPlace places[1];
} LevelFile;

typedef struct {
    s32 unk000;
    s32 unk004;
    EntryPlace **buckets;
    EntryPlace *places;
    u32 *unk010;
    LevelFileEnd *unk014;
    LevelFile *file;
    s32 unk01C;
    s32 sector;
    s32 unk024;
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

extern EntryKind D_8005BC98[KIND_COUNT];
extern Page D_80060BB8[SOUND_PAGE_COUNT];
extern Page D_80060D70[TEXTURE_PAGE_COUNT];
extern Level D_80061030;
extern DiscFile D_8006C4D8[64];

#endif
