#ifndef OBJECTS_H
#define OBJECTS_H

#include "memory_card.h"
#include "pages.h"

#define OBJECT_COUNT 96
#define OBJECT_LIST_COUNT 8
#define COLLIDER_COUNT 72

#define NOT_A_CHILD -24
#define REMOVE_OBJECT -25
#define NO_FREE_OBJECT ((Object *)-22)

enum {
    OBJECT_FREE = 0,
    OBJECT_LIST = 2
};

typedef struct {
    MATRIX matrix;
    u8 unk20[0x10];
} ObjectPose;

typedef struct {
    ObjectPose pose;
    Box box;
    struct Object *floor;
    u32 unk4C[8];
} ObjectBody;

typedef struct {
    s16 unk00;
    s16 unk02;
    u8 unk04[0x1C];
} ObjectUnk020;

typedef struct Object {
    s32 type;
    s32 unk004;
    ObjectBody *body;
    Entry *program;
    Entry *unk010;
    Entry *unk014;
    Entry *zone;
    u8 unk01C[4];
    ObjectUnk020 unk020;
    struct Object *self;
    struct Object *parent;
    struct Object *sibling;
    struct Object *child;
    struct Object *creator;
    struct Object *unk054;
    struct Object *collider;
    struct Object *unk05C;
    Transform transform;
    Vector velocity;
    s32 unk090;
    s32 unk094;
    u8 unk098[4];
    Vector unk09C;
    u32 statusA;
    u32 statusB;
    u32 statusC;
    u8 unk0B4[2];
    u16 unk0B6;
    s32 id;
    s32 *stack;
    u32 *code;
    s32 *frame;
    u8 unk0C8[0xC];
    s32 result;
    s32 unk0D8;
    u32 unk0DC;
    s32 unk0E0;
    u8 unk0E4[4];
    void *animation;
    s32 animationFrame;
    void *properties;
    u8 unk0F4[0xC];
    u32 stateFlags;
    s32 unk104;
    s32 unk108;
    u8 unk10C[4];
    u32 landingTime;
    s32 landingSpeed;
    s32 unk118;
    u32 event;
    u8 unk120;
    u8 unk121[0xB];
    s32 sound;
    u8 unk130[8];
    s32 unk138;
    s32 memory[64];
} Object;

/* object as programs see it */
typedef struct {
    u8 unk00[0x40];
    s32 variables[0x200];
} ObjectVariables;

#define VARIABLES(object) (((ObjectVariables *)(object))->variables)

typedef struct {
    s32 type;
    Object *child;
} ObjectList;

typedef struct {
    s32 kind;
    Object *object;
    Box box;
} Collider;

typedef struct {
    s16 id;
    u16 offset;
    u8 type;
} Property;

/* first item of KIND_GOOL */
typedef struct {
    s32 unk00;
    s32 unk04;
} ProgramHeader;

/* fifth item of KIND_GOOL */
typedef struct {
    u32 stateFlags;
    u8 unk04[0xC];
} ProgramState;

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
    u8 unk000[0x184];
    s32 pathIndex;
    s32 pathItemCount;
    s32 entityCount;
    s32 neighborCount;
    EntryReference neighbors[8];
    u8 unk1B4[0x20];
    u32 neighborFlags[8];
    u8 unk1F4[0xC8];
    u32 unk2BC;
    u8 unk2C0[0xC];
    s32 unk2CC;
    u8 unk2D0[0xC];
    u32 flags;
    u8 unk2E0[4];
    EntryReference music;
} ZoneHeader;

typedef struct {
    u8 unk00[0xC];
    char text[1];
} TextItem;

typedef struct {
    Object *unk000;
    Object *objects;
    ObjectList lists[OBJECT_LIST_COUNT];
    ObjectList freeObjects;
    s32 unk050;
    u32 frameCount;
    u8 *nextCollider;
    s32 colliderCount;
    s32 unk060;
    u8 unk064[4];
    s32 unk068;
    u8 unk06C[4];
    u32 unk070;
    s32 unk074;
    u8 unk078[0xC];
    u32 unk084;
    s32 unk088;
    u8 unk08C[0x14];
    s32 unk0A0;
    u32 unk0A4;
    s32 unk0A8;
    s32 unk0AC;
    s32 unk0B0;
    s32 unk0B4;
    u8 unk0B8[4];
    char *unk0BC;
    s32 unk0C0;
    s32 unk0C4;
    s32 unk0C8;
    s32 unk0CC;
    s32 unk0D0;
    u8 unk0D4[8];
    s32 unk0DC;
    s32 unk0E0;
    s32 unk0E4;
    s32 unk0E8;
    s32 unk0EC;
    s32 unk0F0;
    u8 unk0F4[0x1C];
    s32 unk110;
    s32 unk114;
    s32 unk118;
    s32 unk11C;
    s32 unk120;
    s32 unk124;
    u8 unk128[0x18];
    s32 unk140;
    s32 unk144;
    u8 unk148[4];
    u32 unk14C;
    u8 unk150[4];
    s32 unk154;
    s32 boxCount;
    s32 unk15C;
    s32 unk160;
    s32 unk164;
    u8 unk168[8];
    s32 unk170;
    s32 unk174;
    s32 unk178;
    s32 unk17C;
    u8 unk180[4];
    s32 unk184;
    s32 unk188;
    s32 unk18C;
    s32 unk190;
    u8 unk194[8];
    s32 unk19C;
    TextItem *unk1A0;
    void *unk1A4;
    u8 unk1A8[0x1C];
    s32 unk1C4;
    s32 unk1C8;
    u8 unk1CC[0xC];
    SaveGame *saves;
    s32 unk1DC;
    s32 unk1E0;
    s32 unk1E4;
    u8 unk1E8[8];
    s32 unk1F0;
    s32 unk1F4;
    Vector unk1F8;
    s32 unk204;
    s32 unk208;
    s32 unk20C;
    s32 unk210;
    s32 unk214;
    s32 unk218;
    s32 unk21C;
    s32 unk220;
    s32 unk224;
    u8 unk228[4];
    s32 unk22C;
    s32 unk230;
    u8 unk234[0x10];
    s32 unk244;
    s32 unk248;
    s32 unk24C;
    u8 unk250[8];
    s32 unk258;
    u8 unk25C[0x10];
    s32 unk26C;
    u8 unk270[0x10];
    s32 unk280;
    u8 unk284[4];
    s32 unk288;
    s32 unk28C;
    s32 unk290;
    s32 unk294;
    s32 unk298;
    u8 unk29C[8];
    s32 unk2A4;
    s32 unk2A8;
    u8 unk2AC[0xC];
    s32 unk2B8;
    s32 unk2BC;
    s32 unk2C0;
    s32 unk2C4;
    s32 unk2C8;
    s32 unk2CC;
    s32 unk2D0;
    s32 unk2D4;
    s32 unk2D8;
    s32 unk2DC;
    s32 unk2E0;
    u8 unk2E4[0x24];
    s32 unk308;
    u8 unk30C[8];
    s32 unk314;
    u8 unk318[4];
    s32 unk31C;
    s32 unk320;
    s32 unk324;
    s32 unk328;
    s32 unk32C;
    s32 unk330;
    s32 unk334;
    s32 unk338;
    u8 unk33C[0xC];
    s32 unk348;
    u8 unk34C[8];
    s32 unk354;
    u8 unk358[4];
    s32 unk35C;
    u8 unk360[0x18];
    s32 unk378;
    s32 unk37C;
    s32 unk380;
    u8 unk384[0xC];
    Collider *colliders[COLLIDER_COUNT];
    u8 colliderMemory[0x900];
    ObjectBody playerBody;
    ObjectPose poses[OBJECT_COUNT];
} Struct80068E98;

extern Object *D_80060A90;
extern Struct80068E98 D_80068E98;

#endif
