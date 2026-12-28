#ifndef OBJECTS_H
#define OBJECTS_H

#include "memory_card.h"
#include "pages.h"

#define OBJECT_LIST_COUNT 8

#define NOT_A_CHILD -24
#define REMOVE_OBJECT -25

enum {
    OBJECT_FREE = 0,
    OBJECT_LIST = 2
};

typedef struct Object {
    s32 type;
    s32 unk04;
    u8 unk08[0x10];
    Entry *zone;
    u8 unk1C[0x28];
    struct Object *parent;
    struct Object *sibling;
    struct Object *child;
    u8 unk50[0x5C];
    u32 unkAC;
    u8 unkB0[8];
    s32 id;
    u8 unkBC[0x44];
    u32 unk100;
} Object;

typedef struct {
    s32 type;
    Object *child;
} ObjectList;

/* lists are parents too */
#define FIRST_CHILD(object) \
    ((object)->type == OBJECT_LIST ? ((ObjectList *)(object))->child : (object)->child)
#define FIRST_CHILD_ADDRESS(object) \
    ((object)->type == OBJECT_LIST ? &((ObjectList *)(object))->child : &(object)->child)
#define LIST(list) ((Object *)&D_80068E98.list)

typedef Object *ObjectSearch(Object *object, s32 argument);
typedef s32 ObjectCallback(Object *object, void *argument);
typedef s32 ObjectVisit(Object *list, ObjectCallback *callback, void *argument);

typedef struct {
    u8 unk000[0x190];
    s32 neighborCount;
    EntryReference neighbors[8];
    u8 unk1B4[0x130];
    u8 unk2E4[4];
} ZoneHeader;

typedef struct {
    u8 unk00[0xC];
    char text[1];
} TextItem;

typedef struct {
    Object *unk000;
    s32 unk004;
    ObjectList lists[OBJECT_LIST_COUNT];
    ObjectList freeObjects;
    u8 unk050[0x20];
    u32 unk070;
    u8 unk074[0x48];
    char *unk0BC;
    u8 unk0C0[0x50];
    s32 unk110;
    s32 unk114;
    u8 unk118[0x34];
    u32 unk14C;
    u8 unk150[4];
    s32 unk154;
    u8 unk158[0xC];
    s32 unk164;
    u8 unk168[0x24];
    s32 unk18C;
    u8 unk190[0x10];
    TextItem *unk1A0;
    void *unk1A4;
    u8 unk1A8[0x30];
    SaveGame *saves;
    s32 unk1DC;
    u8 unk1E0[0x10];
    s32 unk1F0;
    s32 unk1F4;
    u8 unk1F8[0x28];
    s32 unk220;
    s32 unk224;
    u8 unk228[0xB4];
    s32 unk2DC;
} Struct80068E98;

extern Object *D_80060A90;
extern Struct80068E98 D_80068E98;
extern Entry *D_80065D5C;

#endif
