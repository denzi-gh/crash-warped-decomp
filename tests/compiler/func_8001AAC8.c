#include "common.h"

typedef struct {
    u8 unk_000[0x190];
    s32 neighbour_count;
    s32 neighbours[8];
} ZoneHeader;

typedef struct Zone {
    u8 unk_00[0x10];
    ZoneHeader *header;
} Zone;

typedef struct {
    u8 unk_00[0xCC];
    Zone *zone;
} Camera;

extern Camera D_80065C90;

s32 func_8001440C(s32 *name, s32 page_type);
Zone *func_800142B4(s32 *name, s32 page_type, s32 flags);
void func_8001AA98(Zone *zone);

/* Removes objects of neighboring zones */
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
