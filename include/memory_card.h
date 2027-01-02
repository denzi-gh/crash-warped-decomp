#ifndef MEMORY_CARD_H
#define MEMORY_CARD_H

#include "common.h"
#include "psyq.h"

#define SAVE_COUNT 4
#define SAVE_VERSION 6
#define SAVE_LEVEL_COUNT 20
#define LEVEL_COUNT 40

#define CARD_BLOCK_COUNT 15
#define CARD_FRAME_SIZE 128
#define CARD_ICON_COUNT 3
#define TITLE_LENGTH 64
#define PLAYER_NAME_LENGTH 20
#define CODED_LETTER_COUNT 37

#define SAVE_FRAMES ((sizeof(SaveGame) * SAVE_COUNT + CARD_FRAME_SIZE - 1) / CARD_FRAME_SIZE)

enum {
    CARD_BUSY = 0x01,
    CARD_FAILED = 0x02,
    CARD_MISSING = 0x04,
    CARD_UNFORMATTED = 0x08,
    CARD_CHANGED = 0x10,
    CARD_FULL = 0x40,
    CARD_DAMAGED = 0x80
};

enum {
    CARD_STATE_IDLE = 0,
    CARD_STATE_LOAD = 1,
    CARD_STATE_FORMAT = 3,
    CARD_STATE_CHECK = 4,
    CARD_STATE_READ = 5,
    CARD_STATE_DELETE = 6,
    CARD_STATE_CREATE = 7,
    CARD_STATE_WRITE = 8
};

enum {
    NO_EVENT = -1,
    EVENT_DONE,
    EVENT_ERROR,
    EVENT_TIMEOUT,
    EVENT_NEW_CARD
};

typedef struct {
    u8 time[3];
    u8 name[6];
} Record;

/* three best, last one unknown */
typedef Record LevelRecords[4];

typedef struct {
    s32 version;
    s32 isEmpty;
    s32 unk08;
    char name[PLAYER_NAME_LENGTH];
    s32 unk20;
    u32 checksum;
    s32 unk28;
    s32 unk2C;
    u8 unk30[0x40];
    s32 unk70;
    s32 unk74;
    s32 unk78[128];
    s32 key;
    u8 unk27C[0x40];
    LevelRecords records[SAVE_LEVEL_COUNT];
} SaveGame;

typedef struct {
    s32 isOurs;
    s32 iconCount;
    s32 directoryIndex;
    char title[TITLE_LENGTH];
} CardBlock;

typedef struct {
    s32 state;
    u32 flags;
    s32 usedBlocks;
    s32 selectedBlock;
    s32 limit;
    s32 ticks;
    s32 isWaiting;
    s32 retries;
    s32 fileCount;
    s32 fileIndex;
    CardBlock blocks[CARD_BLOCK_COUNT];
    DIRENTRY directory[CARD_BLOCK_COUNT];
    union {
        SaveGame saves[SAVE_COUNT];
        u8 frames[SAVE_FRAMES][CARD_FRAME_SIZE];
    } data;
} MemoryCard;

typedef struct {
    u8 letter;
    u8 code;
} CodedLetter;

extern char D_8005C014[PLAYER_NAME_LENGTH];
extern CodedLetter D_8005C028[CODED_LETTER_COUNT];
extern LevelRecords D_8006B0E8[LEVEL_COUNT];
extern u32 D_8006C2D8[64][2];

#endif
