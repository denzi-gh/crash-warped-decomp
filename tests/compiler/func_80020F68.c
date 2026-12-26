#include "common.h"

typedef struct {
    /* 0x000 */ u8 unk_000[0x2DC];
    /* 0x2DC */ u32 flags;
} ZoneHeader;

typedef struct {
    /* 0x00 */ u8 unk_00[0x10];
    /* 0x10 */ ZoneHeader *header;
} Zone;

typedef struct {
    /* 0x00 */ u8 unk_00[0xCC];
    /* 0xCC */ Zone *zone;
} Camera;

typedef struct {
    /* 0x0 */ u8 unk_0[8];
    /* 0x8 */ u16 id;
} Level;

typedef struct {
    /* 0x00 */ u8 unk_00[0x14];
    /* 0x14 */ Level *level;
} LevelState;

#define SLOT_END 0
#define SLOT_FREE 1

extern LevelState D_80061030;
extern Camera D_80065C90;
extern u16 D_8006AEE8[];

/* Adds an entity of this level to the list, unless it is already there. */
void func_80020F68(s32 id) {
    u16 *slot = D_8006AEE8;
    u16 *free = NULL;

    id = (id >> 8) | (D_80061030.level->id << 9);
    if (D_80065C90.zone->header->flags & 0x2000) {
        return;
    }
    while (*slot != SLOT_END) {
        if (*slot == (u16)id) {
            return;
        }
        if (*slot == SLOT_FREE) {
            free = slot;
        }
        slot++;
    }
    if (free == NULL) {
        free = slot;
    }
    *free = id;
}
