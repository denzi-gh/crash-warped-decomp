#include "common.h"

#define ZONE_LOADED 1
#define ZONE_FLAG_2 2

typedef struct {
    /* 0x000 */ u8 unk_000[0x2BC];
    /* 0x2BC */ s32 flags;
} ZoneHeader;

typedef struct Zone {
    /* 0x00 */ u8 unk_00[0x10];
    /* 0x10 */ ZoneHeader *header;
} Zone;

typedef struct {
    /* 0x00 */ u8 unk_00[0x18];
    /* 0x18 */ Zone *zone;
} Player;

typedef struct {
    /* 0x00 */ u8 unk_00[0xD0];
    /* 0xD0 */ Zone *previous_zone;
} Camera;

extern Player *D_80060A90;
extern Camera D_80065C90;

void func_8001AA98(Zone *zone);

/* Leaves a zone: removes its objects and forgets that they were loaded. */
void func_8002157C(Zone *zone) {
    ZoneHeader *header = zone->header;

    if (D_80060A90->zone == zone) {
        D_80060A90->zone = D_80065C90.previous_zone;
    }
    if (header->flags & ZONE_LOADED) {
        func_8001AA98(zone);
        header->flags &= ~(ZONE_LOADED | ZONE_FLAG_2);
    }
}
