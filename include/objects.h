#ifndef OBJECTS_H
#define OBJECTS_H

#include "memory_card.h"
#include "pages.h"
#include "psyq.h"

#define OBJECT_COUNT 96
#define OBJECT_LIST_COUNT 8
#define COLLIDER_COUNT 72
#define COLLIDER_WORDS (COLLIDER_COUNT * 8)
#define INSTRUCTION_COUNT 82

#define PAGES_OF_ENTRY 8
#define MAX_ARGUMENTS 16

#define NOT_A_CHILD -24
#define REMOVE_OBJECT -25
#define NO_FREE_OBJECT ((Object *)-22)

enum {
    OBJECT_FREE = 0,
    OBJECT_USED = 1,
    OBJECT_LIST = 2
};

typedef struct {
    u8 u0;
    u8 v0;
    u16 palette;
    u8 u1;
    u8 v1;
    u16 page;
    u8 u2;
    u8 v2;
    u8 u3;
    u8 v3;
} Texture;

/* first item of KIND_WGEO */
typedef struct {
    Vector position;
    s32 unk0C;
    s32 unk10;
    s32 unk14;
    u8 unk18[4];
    s32 textureCount;
    u8 unk20[8];
    s32 pageCount;
    EntryReference pages[PAGES_OF_ENTRY];
} SceneryHeader;

/* first item of KIND_TGEO */
typedef struct {
    Vector scale;
    EntryReference pages[PAGES_OF_ENTRY];
    u8 unk2C[8];
    s32 textureCount;
    u8 unk38[8];
    s32 pageCount;
} ModelHeader;

enum {
    ANIMATION_MODEL = 1,
    ANIMATION_SPRITE = 2,
    ANIMATION_TEXT = 4,
    ANIMATION_SPRITES = 5
};

typedef struct {
    u8 kind;
    u8 unk01;
    u16 frameCount;
    u32 flags;
    u8 unk08[4];
    EntryReference model;
    EntryReference frames;
} ModelAnimation;

typedef struct {
    CVECTOR color;
    Texture texture;
} Sprite;

typedef struct {
    u8 kind;
    u8 unk01[3];
    EntryReference pages;
    Sprite sprites[1];
} SpriteAnimation;

typedef struct {
    Sprite sprite;
    u8 unk10[8];
} SpritePart;

typedef struct {
    u8 kind;
    u8 unk01[3];
    EntryReference pages;
    s32 partCount;
    SpritePart parts[1];
} SpritesAnimation;

typedef struct {
    u8 kind;
    u8 unk01[7];
    s32 font;
    char text[1];
} TextAnimation;

typedef struct {
    s32 kind;
    Vector position;
    Box box;
} FrameBox;

/* points of a model follow boxes */
typedef struct {
    s16 x;
    s16 y;
    s32 z;
    s16 unk08;
    s16 unk0A;
    s32 unk0C;
    u8 unk10[4];
    u32 boxCount;
    u8 unk18[4];
    FrameBox boxes[1];
} Frame;

typedef struct {
    MATRIX matrix;
    Frame *frames[2];
    Entry *model;
    s32 frameNumber;
} ObjectPose;

typedef struct {
    ObjectPose pose;
    Box box;
    struct Object *floor;
    u32 unk4C[8];
} ObjectBody;

typedef struct {
    s16 red;
    s16 green;
    s16 blue;
} ObjectColor;

typedef struct {
    s16 unk00;
    s16 unk02;
    s16 unk04;
    s16 unk06;
    ObjectColor colors[4];
} ObjectUnk020;

typedef struct Object {
    s32 type;
    s32 unk004;
    ObjectBody *body;
    Entry *program;
    Entry *unk010;
    Entry *unk014;
    Entry *zone;
    s32 state;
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
    Vector unk090;
    Vector unk09C;
    u32 statusA;
    u32 statusB;
    u32 statusC;
    u32 unk0B4;
    s32 id;
    s32 *stack;
    u32 *code;
    s32 *frame;
    u32 *frameCode;
    u32 *eventCode;
    u32 *onceCode;
    s32 result;
    s32 unk0D8;
    u32 unk0DC;
    s32 unk0E0;
    s32 unk0E4;
    void *animation;
    u32 animationFrame;
    void *properties;
    s32 unk0F4;
    s32 unk0F8;
    s32 unk0FC;
    u32 stateFlags;
    s32 unk104;
    s32 unk108;
    u32 unk10C;
    u32 landingTime;
    s32 landingSpeed;
    s32 unk118;
    u32 event;
    u32 unk120;
    s32 unk124;
    s32 unk128;
    s32 sound;
    u8 unk130[4];
    s32 unk134;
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
    u8 size;
    u16 itemCount;
} Property;

typedef struct {
    s16 count;
    s16 unk02;
    Property items[1];
} PropertyTable;

#define PATH_MODE 0x29
#define PROPERTY_POINTS 0x4B

typedef struct PropertyBlock {
    s32 unk00;
    Entry *zone;
    struct PropertyBlock *next;
    PropertyTable table;
} PropertyBlock;

void *func_80032710(PropertyBlock *properties, s32 id, s32 position, s32 index, s32 *count, s32 mode, s32 *buffer,
                    s32 wanted, Property **found);

/* first item of KIND_GOOL */
typedef struct {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    s32 stackPlace;
    s32 eventCount;
} ProgramHeader;

/* fifth item of KIND_GOOL */
typedef struct {
    u32 stateFlags;
    u32 statusC;
    u16 unk08;
    u16 eventCode;
    u16 frameCode;
    u16 code;
} ProgramState;

/* lists are parents too */
#define FIRST_CHILD(object) \
    ((object)->type == OBJECT_LIST ? ((ObjectList *)(object))->child : (object)->child)
#define FIRST_CHILD_ADDRESS(object) \
    ((object)->type == OBJECT_LIST ? &((ObjectList *)(object))->child : &(object)->child)
#define LIST(list) ((Object *)&D_80068E98.list)

#define STATUS_C(object) ((object)->statusC | ((object)->unk108 >= 2 && (object)->unk108 <= 4 ? 0x402 : 0))

typedef struct {
    u32 programs;
    Object *object;
    Object *found;
    s32 distance;
    s32 event;
} NearestSearch;

typedef struct {
    s32 state;
    s32 isAccepted;
    s32 count;
    s32 arguments[MAX_ARGUMENTS];
} EventAnswer;

typedef Object *ObjectSearch(Object *object, s32 argument);
typedef s32 ObjectCallback(Object *object, void *argument);
typedef s32 ObjectVisit(Object *list, ObjectCallback *callback, void *argument);

typedef struct {
    EntryReference reference;
    Vector position;
    SceneryHeader *header;
    u8 *unk14;
    u8 *unk18;
    u8 *unk1C;
    u8 *unk20;
    u8 *unk24;
    Texture *textures;
    EntryReference *pages;
} ZoneScenery;

typedef struct {
    u8 unk00[0xC];
    s32 unk0C;
    u8 unk10[0xC];
    u32 flags;
    u8 unk20[4];
    EntryReference music;
} ZoneSettings;

typedef struct {
    s32 sceneryCount;
    ZoneScenery sceneries[8];
    s32 pathIndex;
    s32 pathItemCount;
    s32 entityCount;
    s32 neighborCount;
    EntryReference neighbors[16];
    u32 neighborFlags[16];
    u8 unk214[0xA8];
    u32 unk2BC;
    ZoneSettings settings;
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
    Object *unk050;
    u32 frameCount;
    s32 *nextCollider;
    s32 colliderCount;
    s32 unk060;
    u8 unk064[4];
    s32 unk068;
    u8 unk06C[4];
    u32 unk070;
    s32 unk074;
    Object *unk078;
    Object *unk07C;
    u8 unk080[4];
    u32 unk084;
    s32 unk088;
    u8 unk08C[4];
    Object *unk090;
    u8 unk094[4];
    Object *unk098;
    s32 unk09C;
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
    Object *unk0D4;
    u32 unk0D8;
    s32 unk0DC;
    s32 unk0E0;
    s32 unk0E4;
    s32 unk0E8;
    s32 unk0EC;
    s32 unk0F0;
    Vector unk0F4;
    Vector unk100;
    s32 unk10C;
    s32 unk110;
    s32 unk114;
    s32 unk118;
    s32 unk11C;
    s32 unk120;
    s32 unk124;
    u8 unk128[0x10];
    Object *unk138;
    u8 unk13C[4];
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
    Object *unk190;
    u8 unk194[8];
    s32 unk19C;
    TextItem *unk1A0;
    void *unk1A4;
    u8 unk1A8[0xC];
    Vector unk1B4;
    s32 unk1C0;
    s32 unk1C4;
    s32 unk1C8;
    s32 unk1CC;
    u8 unk1D0[4];
    s32 unk1D4;
    SaveGame *saves;
    s32 unk1DC;
    s32 unk1E0;
    s32 unk1E4;
    u8 unk1E8[8];
    s32 unk1F0;
    s32 unk1F4;
    Vector unk1F8;
    u32 unk204;
    s32 unk208;
    s32 unk20C;
    s32 unk210;
    s32 unk214;
    s32 unk218;
    s32 unk21C;
    s32 unk220;
    s32 unk224;
    u8 unk228[4];
    Object *unk22C;
    s32 unk230;
    u8 unk234[4];
    s32 unk238;
    u32 unk23C;
    Object *unk240;
    s32 unk244;
    s32 unk248;
    s32 unk24C;
    s32 unk250;
    s32 unk254;
    s32 unk258;
    s32 unk25C;
    Vector unk260;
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
    s32 unk2E4;
    s32 unk2E8;
    u8 unk2EC[4];
    s32 unk2F0;
    s32 unk2F4;
    s32 unk2F8;
    s32 unk2FC;
    s32 unk300;
    s32 unk304;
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
    u8 unk33C[8];
    s32 unk344;
    Object *unk348;
    u8 unk34C[8];
    s32 unk354;
    u8 unk358[4];
    s32 unk35C;
    s32 unk360;
    s32 unk364;
    u8 unk368[4];
    s32 unk36C;
    s32 unk370;
    s32 unk374;
    Object *unk378;
    s32 unk37C;
    void *unk380;
    Vector unk384;
    Collider *colliders[COLLIDER_COUNT];
    s32 colliderMemory[COLLIDER_WORDS];
    ObjectBody playerBody;
    ObjectPose poses[OBJECT_COUNT];
} Struct80068E98;

extern void *D_8005D120[INSTRUCTION_COUNT];
extern Object *D_80060A90;
extern Struct80068E98 D_80068E98;

#endif
