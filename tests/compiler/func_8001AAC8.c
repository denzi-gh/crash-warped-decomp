#include "common.h"

typedef struct {
    /* 0x000 */ u8 unk_000[0x190];
    /* 0x190 */ s32 neighbour_count;
    /* 0x194 */ s32 neighbours[8];
} ZoneHeader;

typedef struct Zone {
    /* 0x00 */ u8 unk_00[0x10];
    /* 0x10 */ ZoneHeader *header;
} Zone;

typedef struct {
    /* 0x00 */ u8 unk_00[0xCC];
    /* 0xCC */ Zone *zone;
} Camera;

extern Camera D_80065C90;

s32 func_8001440C(s32 *name, s32 page_type);
Zone *func_800142B4(s32 *name, s32 page_type, s32 flags);
void func_8001AA98(Zone *zone);

/* Removes the objects of all zones around the current one. */
void func_8001AAC8(void) {
    s32 i;

    if (D_80065C90.zone) {
        ZoneHeader *header = D_80065C90.zone->header;

        for (i = 0; i < header->neighbour_count; i++) {
            if (func_8001440C(&header->neighbours[i], 0)) {
                func_8001AA98(func_800142B4(&header->neighbours[i], 1, 0));
            }
        }
    }
}
