#include "common.h"

typedef struct Entry {
    /* 0x00 */ s32 unk_00;
    /* 0x04 */ struct Zone *zone;
    /* 0x08 */ struct Entry *owner;
} Entry;

typedef struct {
    /* 0x000 */ u8 unk_000[0x184];
    /* 0x184 */ s32 first_camera;
    /* 0x188 */ s32 camera_entries;
    /* 0x18C */ s32 entity_count;
} ZoneHeader;

typedef struct Zone {
    /* 0x00 */ u8 unk_00[0x10];
    /* 0x10 */ union {
        ZoneHeader *header;
        Entry *entries[1];
    } u;
} Zone;

typedef struct {
    /* 0x00 */ u8 unk_00[0xCC];
    /* 0xCC */ Zone *zone;
} Camera;

#define ENTRIES_PER_CAMERA 3

extern Camera D_80065C90;

s32 func_800214B8(Zone *zone, Zone *other);
void func_80021530(Zone *zone);

/* Links the entries of a zone that has just been loaded. */
s32 func_80021330(Zone *zone) {
    s32 camera_count = zone->u.header->camera_entries / ENTRIES_PER_CAMERA;
    s32 i;
    s32 j;
    Entry *camera;
    Entry *entry;

    for (i = 0; i < camera_count; i++) {
        camera = zone->u.entries[i * ENTRIES_PER_CAMERA + zone->u.header->first_camera];
        camera->zone = zone;
        for (j = 1; j < ENTRIES_PER_CAMERA; j++) {
            entry = zone->u.entries[i * ENTRIES_PER_CAMERA + j + zone->u.header->first_camera];
            entry->zone = zone;
            entry->owner = camera;
        }
    }
    for (j = 0; j < zone->u.header->entity_count; j++) {
        entry = zone->u.entries[j + zone->u.header->first_camera + zone->u.header->camera_entries];
        entry->zone = zone;
    }
    if (D_80065C90.zone != NULL && func_800214B8(D_80065C90.zone, zone)) {
        func_80021530(zone);
    }
    return RESULT_OK;
}
