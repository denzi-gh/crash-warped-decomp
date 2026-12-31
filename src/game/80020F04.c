#include "controllers.h"
#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "timer.h"

#define HEADER(zone) ((ZoneHeader *)(zone)->items[0])
#define ITEMS_PER_PATH 3
#define PATH_ITEM(zone, index, item) \
    ((void *)(zone)->items[(index) * ITEMS_PER_PATH + (item) + HEADER(zone)->pathIndex])
#define PATH(zone, index) ((PathItem *)(zone)->items[(index) * ITEMS_PER_PATH + HEADER(zone)->pathIndex])
#define LAST_PROGRESS(path) ((func_80032EDC(path, PATH_POINTS, 0, 2) - 1) << 8)

#define POINT(path, progress) \
    ((PathPoint *)func_80032710(path, PROPERTY_POINTS, 0, (progress) >> 8, NULL, 2, NULL, 0, NULL))
#define DEGREES(angle) ((angle) * 4096 / 360)
#define ALONG_VIEW(mode, x, z, cosine, sine) \
    ((mode) == 1 ? ((z) * (sine) >> 4) + ((x) * (cosine) >> 4) : -((z) * (cosine) >> 4) + ((x) * (sine) >> 4))

#define NEIGHBORS(path, progress) \
    ((PathNeighbor *)func_80032710(path, PATH_NEIGHBORS, progress, 0, NULL, 1, NULL, 0, NULL))
#define SCENERY(path) ((EntryReference *)func_80032710(path, PATH_SCENERY, 0, 0, NULL, 2, NULL, 0, NULL))
#define NEIGHBOR_COUNT(path, progress) func_80032EDC(path, PATH_NEIGHBORS, progress, 1)
#define FIRST_NEIGHBORS(path) NEIGHBORS(path, 0)
#define LAST_NEIGHBORS(path) NEIGHBORS(path, LAST_PROGRESS(path))
#define FIRST_NEIGHBOR_COUNT(path) NEIGHBOR_COUNT(path, 0)
#define LAST_NEIGHBOR_COUNT(path) NEIGHBOR_COUNT(path, LAST_PROGRESS(path))

#define NEXT_COMMAND(command) ((PathCommand *)((u8 *)(command) + (command)->size))

#define PATH_PROPERTY(properties, id, position, unknown, buffer) \
    func_80032710(properties, id, position, 0, NULL, unknown, buffer, 0, NULL)

/* two coordinates in one register */
#define OFFSET_XY(position, origin) \
    ((((position).y - (origin).y) >> 8 & 0xFFFE) << 16 | (((position).x - (origin).x) >> 8 & 0xFFFF))

#define SPAWN_NUMBER(id) ((id) & 0x1FF)
#define SPAWN_LEVEL(id) ((id) >> 9)
#define SPAWN_FREE 1

#define ZONE_NEAR 1

#define OBJECT_KIND(object) ((object)->stateFlags >> 28)

/* properties of a path */
#define PATH_SCENERY 0x103
#define PATH_NEIGHBORS 0x109
#define PATH_INDEX 0x173
#define PATH_EVENTS 0x198
#define PATH_POINTS 0x27F
#define PATH_GRID 0x309

#define FULL 0x400

#define MESSAGE_COUNT 8
#define BLEND_COUNT 1
#define BLEND_STATE_COUNT 2

enum {
    TO_START = 1,
    TO_END
};

enum {
    AT_START = 1,
    AT_END
};

typedef struct PathItem {
    s32 unk00;
    Entry *zone;
    struct PathItem *path;
} PathItem;

typedef struct {
    Entry *zone;
    PathItem *path;
    s32 progress;
    s32 direction;
} PathPlace;

typedef struct {
    EntryReference zone;
    s32 pathIndex;
    s32 progress;
    s32 direction;
} PathReference;

typedef struct {
    u8 side;
    u8 pathIndex;
    u8 zoneIndex;
    u8 unk3;
} PathNeighbor;

typedef struct {
    s8 unk0;
    s8 unk1;
    s8 kind;
    s8 size;
    s32 flags;
} PathCommand;

typedef struct {
    PathPoint rotation;
    PathPoint unk6;
} PathPointAngles;

/* paths that lie side by side */
typedef struct {
    s32 cellWidth;
    s32 cellDepth;
    s32 columnCount;
    s32 rowCount;
    s32 column;
    s32 row;
    s32 x;
    s32 z;
} PathGrid;

typedef struct {
    s16 min;
    s16 max;
    s16 unk4;
} CommandRange;

typedef struct {
    s32 value;
    s32 speed;
    s32 direction;
} Blend;

typedef struct {
    s32 unk0;
    s32 unk4;
    s32 unk8;
} BlendInput;

typedef struct {
    s32 unk00;
    s32 unk04;
    s32 unk08;
    Blend blend;
} Struct8005C6BC;

typedef struct {
    s32 slowDistance;
    s32 maxSpeed;
    s32 acceleration;
    s32 slowShift;
} BlendLimits;

typedef struct {
    s32 opcode;
    s32 arguments[3];
} CameraMessage;

typedef struct {
    s32 mode;
    u8 unk004[3];
    s8 unk007;
    u8 unk008[2];
    s8 unk00A;
    s8 unk00B;
    Object *unk00C;
    Blend unk010;
    s32 unk01C;
    s32 unk020;
    u8 unk024[0xC];
    s32 unk030;
    s32 unk034;
    s32 unk038;
    u32 unk03C;
    s32 unk040;
    Vector unk044;
    u8 unk050[4];
    s32 messageCount;
    s32 unk058;
    BlendInput unk05C[BLEND_COUNT];
    Blend blends[BLEND_COUNT];
    s32 unk074;
    s32 unk078;
    Vector unk07C;
    Struct8005C6BC unk088[BLEND_STATE_COUNT];
    CameraMessage messages[MESSAGE_COUNT];
    PathReference unk138;
} Struct8005C634;

extern DrawFunction D_8003E520;
extern DrawFunction D_8003F518;
extern DrawFunction D_8003FA00;
extern DrawFunction D_80041550;
extern DrawFunction D_800415A4;
extern DrawFunction D_80041618;
extern DrawFunction D_800418C4;
extern DrawFunction D_80041C64;
extern DrawFunction D_80041CF0;
extern DrawFunction D_80041D28;
extern DrawFunction D_80041DD8;
extern DrawFunction D_80041E1C;
extern DrawFunction D_80041E58;
extern DrawFunction D_80041E88;
extern DrawFunction D_80042648;
extern DrawFunction D_80042764;
extern DrawFunction D_800428D0;
extern DrawFunction D_80042994;
extern DrawFunction D_800429E4;
extern DrawFunction D_80042ADC;
extern DrawFunction D_80042EF8;
extern DrawFunction D_80042F70;
extern DrawFunction D_80043004;
extern s8 D_8005C5E8[37][2];
extern Struct8005C634 D_8005C634;
extern BlendLimits D_8005C794;
extern BlendLimits D_8005C7A4;
extern BlendLimits D_8005C7B4[BLEND_STATE_COUNT];
extern u16 D_8006AEE8[0x100];
extern s32 D_8006087C;
extern EntryReference D_80060A64;

s32 D_80060928 = 0;
s32 D_8006092C = 1;
Struct80060AA4 *D_80060AA4;
Struct80060AA4 *D_80060AA8;
s32 D_80060AB0;
s32 D_80060AB4;
Struct80060AA4 *D_80060AB8;
s32 D_80060ABC;

void func_80011F68(void);
u32 func_800120AC(char *text);
void func_80012EAC(void);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001439C(EntryPlace *place, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
void func_80014468(void);
void func_800188EC(void);
void func_80018A54(void);
Entry *func_80019090(Texture *texture, EntryReference *pages);
Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded);
void func_8001AA98(Entry *zone);
void func_8001AC74(void);
void func_8001AD68(void *properties, s32 position, s32 direction);
void func_8001AE64(Entry *zone, s32 unknown);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E34C(Object *sender, s32 event, s32 unknown, s32 count, s32 *arguments);
void func_800215E8(Entry *zone, void *path, s32 progress, s32 flags);
s32 func_800214B8(Entry *zone, Entry *other);
void func_80021530(Entry *zone);
void func_8002157C(Entry *zone);
void func_80021E60(ZoneSettings *settings, s32 flags);
void func_80022DA0(s32 count, EntryReference *references, s32 flags, s32 users);
void func_80022C9C(void *path, s32 position, s32 direction);
s32 func_80023170(s32 column, s32 row, PathReference *found);
void func_800233DC(Vector *position, s32 isSudden);
void func_80023A94(Vector *position, s32 isSudden);
s32 func_80023B68(s32 mode, PathReference *found, s32 sides);
s32 func_80023DBC(PathReference *reference, Vector *position, Transform *result);
void func_80024330(s32 mode);
void func_8002437C(s32 item);
void func_80024590(Vector *position);
void func_800247DC(Vector *position, s32 isSudden);
void func_80024E80(Vector *position);
void func_80025070(void *path, s32 progress);
void func_8002513C(void);
void func_80025188(Vector *position);
s32 func_800255BC(Blend *blend, BlendLimits *limits, s32 direction);
void func_800259A0(PathPlace *place, s32 *nearest, s32 *farthest);
s32 func_80025C0C(void);
s32 func_80025C54(void);
void func_80025CE8(PathPlace *places, s32 count, PathPlace *result, s32 factor);
void func_80026038(void);
s32 func_800260B4(PathPlace *place, s32 distance, s32 *progress);
s32 func_80026140(s32 mode);
s32 func_8002616C(PathPlace *place, Vector *position, s32 *nearest, s32 *farthest, s32 *angle);
s32 func_80026464(PathPlace *places, Vector *position, s32 distance, s32 side, s32 angle, s32 count);
s32 func_80026880(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
s32 func_8002697C(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
s32 func_8002719C(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
s32 func_80027298(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
void func_80027D6C(s32 opcode, s32 *arguments);
void CamProcessMessage(CameraMessage *message);
void func_800280A4(s32 flags);
void func_800281F8(PathCommand *command, s32 side);
s32 func_80028484(PathPlace *place, PathPlace *result);
s32 func_800284E8(PathPlace *found, PathPlace *place, s32 all);
void func_80028740(PathItem *path, s32 progress, Transform *result, Vector *unknown, s32 unknown2);
s32 func_80028A78(void);
Struct80060AA4 *func_8002AA14(Struct80060AA4 *source, Struct80060AA4 *unknown, Struct80060AA4 *target, s32 unknown2);
void func_8002FF3C(Object *player, LevelState *state, s32 isNew, s32 mode);
void func_80030940(EntryReference *reference);
void func_80030A34(Vector *result, s32 length, s32 pitch, s32 yaw);
s32 func_80031E10(s32 angle, s32 target, s32 factor);
s32 func_80031E34(s32 angle, s32 target, s32 factor, s32 limit);
void func_80031E84(Vector *rotation, Vector *direction, s32 yaw);
s32 func_80031F9C(s32 angle, s32 target);
u32 *func_80032710(void *properties, s32 id, s32 position, s32 index, s32 *count, s32 mode, s32 *buffer, s32 wanted,
                   Property **found);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
s32 func_80032EDC(void *properties, s32 id, s32 position, s32 unknown);
void func_8003505C(EntryReference *reference);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
s32 func_8003D9DC(u32 value); /* square root */
void func_80041648(void);
void func_800418CC(void);
void func_8004F724(s32 distance);
long ratan2(long y, long x);

void func_80020F04(s32 levelNumber) {
    u16 *id;

    for (id = D_8006AEE8; *id; id++) {
        if (SPAWN_LEVEL(*id) == levelNumber) {
            D_8006B688[SPAWN_NUMBER(*id)] |= 8;
        }
    }
}

void func_80020F68(s32 number) {
    u16 *place = D_8006AEE8;
    u16 *freePlace = NULL;
    u16 id = number >> 8 | D_80061030.unk014->levelNumber << 9;

    if (HEADER(D_80065C90.zone)->settings.flags & 0x2000) {
        return;
    }
    for (; *place; place++) {
        if (*place == id) {
            return;
        }
        if (*place == SPAWN_FREE) {
            freePlace = place;
        }
    }
    if (!freePlace) {
        freePlace = place;
    }
    *freePlace = id;
}

void func_80021008(s32 number) {
    u16 *place = D_8006AEE8;
    u16 id = number >> 8 | D_80061030.unk014->levelNumber << 9;

    for (; *place; place++) {
        if (*place == id) {
            if (place[1]) {
                *place = SPAWN_FREE;
            } else {
                *place = 0;
            }
            return;
        }
    }
}

s32 func_80021084(void) {
    s8 *start;
    Entry *zone;
    s32 number;
    s32 unknown;
    s32 startNumber;
    s32 progress;

    D_80068E98.unk204 = 0;
    if (D_80061030.unk010[0] != NAME_NONE) {
        D_80060AB0 = 0;
        D_80060AB4 = 0;
        D_80068E98.unk084 = D_80068E98.unk070 = 0xC01FFFF;
        progress = 0;
        startNumber = D_80068E98.unk26C;
        if (D_80060ABC != D_80061030.unk014->levelNumber) {
            while (1) {
            }
        }
        if (D_80061030.unk014->levelNumber == 2) {
            startNumber = 2;
            if (!(D_80068E98.unk1C8 & 1)) {
                number = D_80068E98.unk1C4 == 99 ? D_80068E98.unk0B0 : D_80068E98.unk1C4;
                if (number != 99) {
                    number >>= 8;
                }
                start = D_8005C5E8[0];
                while (1) {
                    unknown = *start++;
                    startNumber = *start++;
                    if (unknown < 0) {
                        startNumber = 1;
                        break;
                    }
                    if (unknown == number) {
                        break;
                    }
                }
            }
        }
        D_80068E98.unk26C = startNumber;
        if (startNumber >= D_80061030.unk014->unk00) {
            startNumber = 0;
            D_80068E98.unk26C = 0;
        }
        memset(D_8006B688, 0, SPAWN_COUNT * sizeof(u32));
        func_80020F04(D_80061030.unk014->levelNumber);
        func_800188EC();
        if (D_80060928 == 1) {
            D_80060928 = 0;
            D_80061030.unk014->unk2DC[startNumber].zone.name = D_80065C90.states->zoneName;
            D_80061030.unk014->unk2DC[startNumber].pathIndex = D_80065C90.states->pathIndex;
            progress = D_80065C90.states->progress;
        }
        D_80065C90.zone = NULL;
        D_80065C90.path = NULL;
        D_80065C90.progress = 0;
        zone = func_800142B4(&D_80061030.unk014->unk2DC[startNumber].zone, OPEN_AND_WAIT, 1);
        D_80060A64.name = NAME_NONE;
        if (D_80068E98.unk0A4 == 0x600) {
            func_80030940(&D_80060A64);
        }
        func_800215E8(zone, PATH(zone, D_80061030.unk014->unk2DC[startNumber].pathIndex), progress, 0);
        func_8001440C(&D_80061030.unk014->unk2DC[startNumber].zone, 1);
    } else {
        D_80061030.unk014->unk04 = 0;
    }
    D_8006092C = 0;
    return DONE;
}

s32 func_80021330(Entry *zone) {
    s32 pathCount = HEADER(zone)->pathItemCount / ITEMS_PER_PATH;
    PathItem *path;
    PathItem *item;
    s32 i;
    s32 j;
    s32 entity;

    for (i = 0; i < pathCount; i++) {
        path = PATH(zone, i);
        path->zone = zone;
        for (j = 1; j < ITEMS_PER_PATH; j++) {
            item = PATH_ITEM(zone, i, j);
            item->zone = zone;
            item->path = path;
        }
    }
    for (entity = 0; entity < HEADER(zone)->entityCount; entity++) {
        item = (PathItem *)zone->items[entity + HEADER(zone)->pathIndex + HEADER(zone)->pathItemCount];
        item->zone = zone;
    }
    if (D_80065C90.zone && func_800214B8(D_80065C90.zone, zone)) {
        func_80021530(zone);
    }
    return DONE;
}

s32 func_80021474(Entry *zone) {
    Entry *old = D_80065C90.unk0D0;

    D_80065C90.unk0D0 = D_80065C90.zone;
    func_8002157C(zone);
    D_80065C90.unk0D0 = old;
    return DONE;
}

s32 func_800214B8(Entry *zone, Entry *other) {
    ZoneHeader *header = HEADER(zone);
    s32 i;

    for (i = 0; i < header->neighborCount; i++) {
        if ((header->neighbors[i].name & 1 ? header->neighbors[i].name : header->neighbors[i].place->name)
            == other->name) {
            return 1;
        }
    }
    return 0;
}

void func_80021530(Entry *zone) {
    ZoneHeader *header = HEADER(zone);

    if (!(header->unk2BC & ZONE_NEAR)) {
        D_80068E98.unk378 = 0;
        D_80068E98.unk380 = 0;
        D_80068E98.unk37C = 0x19000;
        header->unk2BC |= ZONE_NEAR;
    }
}

void func_8002157C(Entry *zone) {
    ZoneHeader *header = HEADER(zone);

    if (D_80060A90->zone == zone) {
        D_80060A90->zone = D_80065C90.unk0D0;
    }
    if (header->unk2BC & ZONE_NEAR) {
        func_8001AA98(zone);
        header->unk2BC &= ~3;
    }
}

void func_800215E8(Entry *zone, void *path, s32 progress, s32 flags) {
    s32 pointNumber;
    s32 mode;
    s32 oldMode;
    s32 last;
    s32 isKept = 1;
    Entry *scenery;
    s32 changes = 0;
    s32 pointCount;
    s32 hasScenery;
    ZoneHeader *header;
    ZoneHeader *newHeader;
    Entry *other;
    Entry *neighbor;
    Struct80060AA4 *swapped;
    s16 *value;
    s32 i;
    s32 index;
    s32 rest;
    s32 distance;
    s32 unknown;

    if (flags & 8) {
        changes = 7;
    }
    if (path && zone) {
        if (zone != D_80065C90.zone) {
            changes |= 1;
            if (D_80065C90.zone) {
                isKept = flags & 2;
                if (!(flags & 0x10)) {
                    header = HEADER(D_80065C90.zone);
                    D_80065C90.unk0D0 = zone;
                    for (i = 0; i < header->neighborCount; i++) {
                        if (func_8001440C(&header->neighbors[i], 0)) {
                            other = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                            if (!func_800214B8(zone, other)) {
                                func_8002157C(other);
                            }
                        }
                    }
                }
            }
        }
        if (path != D_80065C90.path || flags & 8) {
            changes |= 2;
            pointCount = func_80032EDC(path, PATH_POINTS, 0, 2);
            last = (pointCount - 1) << 8;
            mode = func_80032DF8(path, PATH_MODE, 0, 0, NULL, 2, 0);
        } else {
            pointCount = D_80065C90.unk0EC;
            last = D_80065C90.unk0E4;
            mode = D_80065C90.unk0F0;
        }
        oldMode = D_80065C90.unk0F0;
        if (mode != oldMode) {
            changes |= 0x10;
        }
        if (progress < 0) {
            progress = 0;
        } else if (progress > last) {
            progress = last;
        }
        if (progress != D_80065C90.progress) {
            changes |= 4;
        }
        pointNumber = progress >> 8;
        if (pointNumber != D_80065C90.unk0E8) {
            changes |= 8;
        }
        D_80065C90.unk118 = D_80065C90.transform.rotation;
        hasScenery = HEADER(zone)->sceneryCount;
        if (changes & 7) {
            if (hasScenery) {
                scenery = func_800142B4(SCENERY(path), OPEN_AND_WAIT, 1);
            }
            if (changes & 2) {
                func_8001AC74();
                func_80014468();
                swapped = D_80060AA8;
                D_80060AA8 = D_80060AB8;
                D_80060AB8 = swapped;
                if (pointNumber < pointCount >> 1) {
                    if (hasScenery) {
                        D_80060AA4 = func_8002AA14((Struct80060AA4 *)scenery->items[0], D_80060AA4, D_80060AB8, 1);
                    }
                    index = 0;
                    func_80022C9C(path, 0, TO_END);
                    func_8001AD68(path, 0, TO_END);
                } else {
                    if (hasScenery) {
                        D_80060AA4 = func_8002AA14((Struct80060AA4 *)scenery->items[pointCount], D_80060AA4,
                                                   D_80060AB8, 0);
                    }
                    index = pointCount - 1;
                    func_80022C9C(path, index << 8, TO_START);
                    func_8001AD68(path, index << 8, TO_START);
                }
            } else {
                index = D_80065C90.unk0E8;
            }
            rest = pointNumber - index;
            while (rest) {
                swapped = D_80060AA8;
                D_80060AA8 = D_80060AB8;
                D_80060AB8 = swapped;
                if (rest > 0) {
                    index++;
                    if (hasScenery) {
                        D_80060AA4 = func_8002AA14((Struct80060AA4 *)scenery->items[index], D_80060AA4, D_80060AB8, 1);
                    }
                    func_80022C9C(path, index << 8, TO_END);
                    func_8001AD68(path, index << 8, TO_END);
                    rest--;
                } else {
                    if (hasScenery) {
                        D_80060AA4 = func_8002AA14((Struct80060AA4 *)scenery->items[index], D_80060AA4, D_80060AB8, 0);
                    }
                    index--;
                    func_80022C9C(path, index << 8, TO_START);
                    func_8001AD68(path, index << 8, TO_START);
                    rest++;
                }
            }
            if (hasScenery) {
                func_8001440C(SCENERY(path), 1);
            }
            func_8001AE64(((PathItem *)path)->zone, 0x13B);
        }
        if (changes & 7) {
            if (changes & 1) {
                newHeader = HEADER(zone);
                if (D_80068E98.unk0A4 == 0x600 && !(flags & 2)) {
                    isKept = 0;
                }
                D_80065C90.zone = zone;
                D_80065C90.path = path;
                D_80065C90.progress = progress;
                D_80065C90.unk0E8 = pointNumber;
                D_80065C90.unk0EC = pointCount;
                D_80065C90.unk0E4 = last;
                D_80065C90.unk0F0 = mode;
                func_80021E60(&newHeader->settings, flags);
                if (isKept) {
                    func_80012EAC();
                }
                for (i = 0; i < newHeader->neighborCount; i++) {
                    if (newHeader->neighborFlags[i] & 0x10 && func_8001440C(&newHeader->neighbors[i], 0)) {
                        neighbor = func_800142B4(&newHeader->neighbors[i], OPEN_AND_WAIT, 0);
                        if (!(HEADER(neighbor)->unk2BC & ZONE_NEAR)) {
                            func_80021530(neighbor);
                        }
                    }
                }
            } else {
                D_80065C90.zone = zone;
                D_80065C90.path = path;
                D_80065C90.progress = progress;
                D_80065C90.unk0E8 = pointNumber;
                D_80065C90.unk0EC = pointCount;
                D_80065C90.unk0E4 = last;
                D_80065C90.unk0F0 = mode;
            }
            if (changes & 0x10) {
                func_80024330(oldMode);
            }
            func_8002437C(D_80065C90.unk0FC);
            func_80028740(D_80065C90.path, D_80065C90.progress, &D_80065C90.unk084, &D_80065C90.unk124, 0);
            D_80065C90.unk0C8 = func_80032DF8(D_80065C90.path, 0x1AA, D_80065C90.progress, 0, NULL, 3, 0);
            if (changes & 3) {
                unknown = 0xFFFF;
                value = (s16 *)func_80032710(D_80065C90.path, 0x176, 0, 0, NULL, 1, NULL, 0, NULL);
                if (value) {
                    unknown = *value;
                }
                D_80065C90.unk100 = unknown;
                unknown = 0xFFFF;
                value = (s16 *)func_80032710(D_80065C90.path, 0x176, D_80065C90.unk0E4, 0, NULL, 1, NULL, 0, NULL);
                if (value) {
                    unknown = *value;
                }
                D_80065C90.unk104 = unknown;
            }
            func_8001AE64(D_80065C90.zone, -1);
        }
        D_80065C90.transform = D_80065C90.unk084;
        distance = func_80025C0C();
        if (D_80065C90.unk0C4 != distance) {
            D_80065C90.unk0C4 = distance;
            func_8004F724(distance);
        }
    }
    D_80061030.unkA40 = 0;
    if (!D_80060A90 && D_80061030.unk014->programs[0].name != NAME_NONE) {
        func_8001A42C(LIST(lists[6]), 0, 0, 0, NULL, 1);
        D_80060A90->transform.position = D_80061030.unk014->unk2DC[D_80068E98.unk26C].position;
        D_80060A90->zone = D_80065C90.zone;
        D_80068E98.unk174 = -1;
        func_8002FF3C(D_80060A90, &D_80065C90.states[0], 1, 0);
    }
}

void func_80021E60(ZoneSettings *settings, s32 flags) {
    D_80068E98.unk0D8 = settings->flags;
    if (!(flags & 4)) {
        func_8003505C(&settings->music);
    }
}

void func_80021E94(void) {
    s32 shortsBuffer[2];
    s32 unusedBuffer[2];
    s32 offsetsBuffer[3];
    s32 numbersBuffer[2];
    Vector *view;
    EntryReference first;
    EntryReference second;
    EntryReference third;
    EntryReference terrain;
    u16 *unknown;
    u32 *flags;
    u32 *words;
    s16 *shorts;
    s16 *offsets;
    s16 *numbers;
    s32 *longs;
    u32 nibble;
    s32 row;
    s32 column;
    Object *object;
    Entry *entry;
    TextureGroup *group;
    u8 *cell;
    s32 i;

    D_80065C90.unk1A20.unk000 = &D_80065C90.transform.position;
    D_80065C90.unk1A20.unk004 = &D_80065C90.unk084.rotation;
    D_80065C90.unk1A20.unk008 = &D_80065C90.unk124;
    D_80065C90.unk1A20.unk00C = &D_80065C90.unk020;
    D_80065C90.unk1A20.unk010 = &D_80065C90.unk000;
    D_80065C90.unk1A20.unk384 = 3;
    D_80065C90.unk1A20.unk36C = 6;
    D_80065C90.unk1A20.unk380 = 4;
    D_80065C90.unk1A20.unk37C = 4;
    D_80065C90.unk1A20.unk014 = D_8003F518;
    D_80065C90.unk1A20.unk340 = (D_80060A90->transform.position.x - D_80065C90.unk1A20.unk000->x) >> 8;
    D_80065C90.unk1A20.unk342 = (D_80060A90->transform.position.y - D_80065C90.unk1A20.unk000->y) >> 8;
    D_80065C90.unk1A20.unk344 = (D_80060A90->transform.position.z - D_80065C90.unk1A20.unk000->z) >> 8;
    unknown = (u16 *)PATH_PROPERTY(D_80065C90.path, 0x307, D_80065C90.progress, 0, NULL);
    if (unknown) {
        D_80065C90.unk1A20.unk030 = *unknown;
    } else {
        D_80065C90.unk1A20.unk030 = 6;
    }
    flags = PATH_PROPERTY(D_80065C90.unk0DC, 0x185, D_80065C90.progress, 0, NULL);
    if (flags) {
        D_80065C90.unk1A20.unk378 = *flags;
    } else {
        D_80065C90.unk1A20.unk378 = 0;
    }
    D_80068E98.unk23C = D_80065C90.unk1A20.unk378;
    func_80011F68();
    D_80065C90.unk1A20.unk028 = D_80065C90.unk1A20.unk378 & 0x80000000 ? D_80041618 : D_80041550;

    words = NULL;
    if (D_80065C90.unk1A20.unk378 & 0x1001) {
        words = PATH_PROPERTY(D_80065C90.unk0DC, 0x186, D_80065C90.progress, 0, NULL);
    }
    if (words) {
        if (D_80065C90.unk1A20.unk378 & 1) {
            D_80065C90.unk1A20.unk36C = 10;
        }
        D_80065C90.unk1A20.unk038 = words[2];
        D_80065C90.unk1A20.unk03C = words[1];
        D_80068E98.unk370 = D_80065C90.unk1A20.unk370 = words[3];
        D_80068E98.unk374 = D_80065C90.unk1A20.unk374 = words[4];
        if (!(D_80065C90.unk1A20.unk378 & 0x40000000)) {
            D_80065C90.unk1A20.unk034 = words[0] << 4;
            D_80068E98.unk1D4 = D_80068E98.unk238 = words[0];
        } else {
            D_80065C90.unk1A20.unk034 = D_80068E98.unk238 << 4;
        }
    } else {
        D_80065C90.unk1A20.unk370 = 0;
        D_80065C90.unk1A20.unk374 = 0;
        D_80068E98.unk238 = 0x80000000;
    }

    if (D_80065C90.unk1A20.unk378 & 0x400000) {
        shorts = (s16 *)PATH_PROPERTY(D_80065C90.unk0DC, 0x2AA, D_80065C90.progress, 3, shortsBuffer);
        if (D_80061030.unk014->levelNumber == 40) {
            D_80065C90.unk1A20.unk028 = D_800415A4;
        }
        if (shorts) {
            D_80065C90.unk1A20.unk098 = shorts[0];
            D_80065C90.unk1A20.unk08C = shorts[1];
            D_80065C90.unk1A20.unk094 = shorts[2];
            D_80065C90.unk1A20.unk090 = shorts[3];
        }
    } else {
        D_80065C90.unk1A20.unk098 = 0;
    }

    if (D_80065C90.unk1A20.unk378 & 0x10) {
        offsets = (s16 *)PATH_PROPERTY(D_80065C90.unk0DC, 0x1B5, D_80065C90.progress, 3, offsetsBuffer);
        if (offsets) {
            if (!D_8006087C) {
                D_80065C90.unk1A20.unk064 = D_80065C90.unk1A20.unk06C;
                D_80065C90.unk1A20.unk066 = D_80065C90.unk1A20.unk06E;
                D_80065C90.unk1A20.unk068 = D_80065C90.unk1A20.unk070;
                if (D_80068E98.unk084 & 0x10000000) {
                    D_80065C90.unk1A20.unk06C -= D_80068E98.unk1B4.x;
                    D_80065C90.unk1A20.unk06E -= D_80068E98.unk1B4.y;
                    D_80065C90.unk1A20.unk070 -= D_80068E98.unk1B4.z;
                } else {
                    D_80065C90.unk1A20.unk06C -= offsets[0];
                    D_80065C90.unk1A20.unk06E -= offsets[1];
                    D_80065C90.unk1A20.unk070 -= offsets[2];
                }
            }
            if (D_80068E98.unk084 & 0x10000000) {
                D_80065C90.unk1A20.unk088 = D_80068E98.unk1C0;
            } else {
                D_80068E98.unk1C0 = D_80065C90.unk1A20.unk088 = offsets[3];
            }
            D_80065C90.unk1A20.unk080 = offsets[4];
            D_80065C90.unk1A20.unk084 = offsets[5];
        }
        words = PATH_PROPERTY(D_80065C90.unk0DC, 0x1B6, D_80065C90.progress, 0, NULL);
        if (words) {
            D_80065C90.unk1A20.unk074 = words[0];
            D_80065C90.unk1A20.unk078 = words[1];
            D_80065C90.unk1A20.unk07C = words[2];
        }
    } else {
        D_80065C90.unk1A20.unk088 = 0;
    }

    if (D_80065C90.unk1A20.unk378 & 0x800004) {
        PATH_PROPERTY(D_80065C90.unk0DC, 0x1B7, D_80065C90.progress, 0, NULL);
        object = D_80068E98.unk240;
        D_80065C90.unk1A20.unk014 = D_80041E88;
        D_80065C90.unk1A20.transformTriangle = func_80041648;
        D_80065C90.unk1A20.transformQuad = D_800418C4;
        D_80065C90.unk1A20.writeTriangle = D_80042EF8;
        D_80065C90.unk1A20.writeQuad = D_80042F70;
        D_80065C90.unk1A20.unk02C = D_8003E520;
        D_80065C90.unk1A20.unk36C = 8;
        D_80065C90.unk1A20.unk37C = 5;
        if (object) {
            view = &D_80065C90.transform.position;
            D_80065C90.unk1A20.unk058 = OFFSET_XY(object->transform.position, *view);
            D_80065C90.unk1A20.unk05C = (object->transform.position.z - view->z) >> 8;
        } else {
            D_80065C90.unk1A20.unk058 = 0x80008000;
            D_80065C90.unk1A20.unk05C = -0x8000;
        }
        object = D_80068E98.unk138;
        if (object) {
            view = &D_80065C90.transform.position;
            D_80065C90.unk1A20.unk050 = OFFSET_XY(object->transform.position, *view);
            D_80065C90.unk1A20.unk054 = (object->transform.position.z - view->z) >> 8;
        } else {
            D_80065C90.unk1A20.unk050 = 0x80008000;
            D_80065C90.unk1A20.unk054 = -0x8000;
        }
    }
    if (D_80065C90.unk1A20.unk378 & 8) {
        longs = (s32 *)PATH_PROPERTY(D_80065C90.unk0DC, 0x1B8, D_80065C90.progress, 0, NULL);
        if (longs) {
            D_80065C90.unk1A20.unk040 = longs[0];
            D_80065C90.unk1A20.unk044 = longs[1];
        }
        D_80065C90.unk1A20.unk014 = D_80041E1C;
        D_80065C90.unk1A20.transformTriangle = D_80041C64;
        D_80065C90.unk1A20.transformQuad = D_80041D28;
        D_80065C90.unk1A20.writeTriangle = D_80041CF0;
        D_80065C90.unk1A20.writeQuad = D_80041DD8;
        D_80065C90.unk1A20.unk360 = D_80068E98.unk280;
    }
    if (D_80065C90.unk1A20.unk378 & 0x8000000) {
        longs = (s32 *)PATH_PROPERTY(D_80065C90.unk0DC, 0x1B8, D_80065C90.progress, 0, NULL);
        if (longs) {
            D_80065C90.unk1A20.unk040 = longs[0];
            D_80065C90.unk1A20.unk044 = longs[1];
        }
        D_80065C90.unk1A20.unk014 = D_80043004;
        D_80065C90.unk1A20.transformTriangle = D_800428D0;
        D_80065C90.unk1A20.transformQuad = D_800429E4;
        D_80065C90.unk1A20.writeTriangle = D_80042994;
        D_80065C90.unk1A20.writeQuad = D_80042ADC;
        D_80065C90.unk1A20.unk02C = D_8003FA00;
        D_80065C90.unk1A20.unk36C = 8;
        D_80065C90.unk1A20.unk360 = 0x282C300;
        D_80065C90.unk1A20.unk37C = 5;
    }
    if (D_80065C90.unk1A20.unk378 & 0x40) {
        D_80065C90.unk1A20.unk014 = D_80041E58;
        D_80065C90.unk1A20.transformTriangle = func_80041648;
        D_80065C90.unk1A20.transformQuad = func_800418CC;
        D_80065C90.unk1A20.writeTriangle = D_80042648;
        D_80065C90.unk1A20.writeQuad = D_80042764;
    }
    if (D_80065C90.unk1A20.unk378 & 0x4000000) {
        numbers = (s16 *)PATH_PROPERTY(D_80065C90.unk0D8, 0x2F9, D_80065C90.progress, 3, numbersBuffer);
        D_80068E98.unk2F0 = numbers[0] << 8;
        D_80068E98.unk2F4 = numbers[1] << 8;
        D_80068E98.unk2F8 = numbers[2] << 8;
        D_80068E98.unk2FC = numbers[3] << 8;
    }
    D_80068E98.unk360 = func_80032DF8(D_80065C90.unk0DC, 0x345, D_80065C90.progress, 0, NULL, 3, 0);

    if (D_80065C90.unk1A20.unk378 & 0x1000000) {
        PATH_PROPERTY(D_80065C90.unk0D8, 0x2ED, D_80065C90.progress, 3, unusedBuffer);
        first.name = func_800120AC("Wat1R");
        entry = func_800142B4(&first, OPEN_AND_WAIT, 0);
        for (i = 0; i < 14; i++) {
            D_80065C90.unk1A20.unk0B8[i] = entry->items[i];
        }
        first.name = func_800120AC("Wat2R");
        entry = func_800142B4(&first, OPEN_AND_WAIT, 0);
        for (i = 0; i < 14; i++) {
            D_80065C90.unk1A20.unk0B8[i + 14] = entry->items[i];
        }
        D_80065C90.unk1A20.unk128 = D_80065C90.unk1A20.unk0B8[0];
        if (D_80065C90.unk1A20.unk378 & 0x8000000) {
            D_80065C90.unk1A20.unk09C = -0x12C0;
            D_80065C90.unk1A20.unk028 = D_800415A4;
            D_80065C90.unk1A20.unk0AC = NULL;
            D_80065C90.unk1A20.unk0B0 = NULL;
            group = (TextureGroup *)entry->items[14];
            for (i = 0; i < group->count; i++) {
                func_80019090(&group->items[i].texture, group->pages);
            }
            D_80065C90.unk1A20.unk0B4 = group->items;
        } else {
            D_80065C90.unk1A20.unk09C = 0;
            switch (D_80061030.unk014->levelNumber) {
            case 25:
                first.name = func_800120AC("Wat6R");
                second.name = func_800120AC("Wat7R");
                third.name = func_800120AC("Wat8R");
                break;
            case 13:
                first.name = func_800120AC("Wat3R");
                second.name = func_800120AC("Wat4R");
                third.name = func_800120AC("Wat5R");
                break;
            case 33:
                first.name = func_800120AC("Wat9R");
                second.name = func_800120AC("WatAR");
                third.name = func_800120AC("WatBR");
                break;
            case 39:
                first.name = func_800120AC("WatCR");
                second.name = func_800120AC("WatDR");
                third.name = func_800120AC("WatER");
                break;
            }
            D_80065C90.unk1A20.unk0AC = func_800142B4(&first, OPEN_AND_WAIT, 0)->items[0];
            D_80065C90.unk1A20.unk0B0 = func_800142B4(&second, OPEN_AND_WAIT, 0)->items[0];
            entry = func_800142B4(&third, OPEN_AND_WAIT, 0);
            D_80065C90.unk1A20.unk130 = entry->items[0];
            group = (TextureGroup *)entry->items[1];
            for (i = 0; i < group->count; i++) {
                func_80019090(&group->items[i].texture, group->pages);
            }
            D_80065C90.unk1A20.unk134 = group->items;
            group = (TextureGroup *)entry->items[2];
            for (i = 0; i < group->count; i++) {
                func_80019090(&group->items[i].texture, group->pages);
            }
            D_80065C90.unk1A20.unk13C = group->items;
            group = (TextureGroup *)entry->items[3];
            for (i = 0; i < group->count; i++) {
                func_80019090(&group->items[i].texture, group->pages);
            }
            D_80065C90.unk1A20.unk0B4 = group->items;
            D_80065C90.unk1A20.unk12C = entry->items[4];
            cell = D_80065C90.unk1A20.unk12C;
            row = D_80060A90->transform.position.z >> 19;
            column = D_80060A90->transform.position.x >> 19;
            cell += (row << 6) + (column >> 1);
            nibble = *cell;
            if (column & 1) {
                nibble >>= 4;
            } else {
                nibble &= 0xF;
            }
            D_80068E98.unk2F0 = -(nibble << 8);
        }
    }
    if (D_80065C90.unk1A20.unk378 & 0x10000000) {
        switch (D_80061030.unk014->levelNumber) {
        case 19:
            terrain.name = func_800120AC("Ter1R");
            break;
        case 23:
            terrain.name = func_800120AC("Ter2R");
            break;
        case 31:
            terrain.name = func_800120AC("Ter3R");
            break;
        case 5:
            terrain.name = func_800120AC("Ter4R");
            break;
        }
        entry = func_800142B4(&terrain, OPEN_AND_WAIT, 0);
        group = (TextureGroup *)entry->items[0];
        for (i = 0; i < group->count; i++) {
            func_80019090(&group->items[i].texture, group->pages);
        }
        D_80065C90.unk1A20.unk0B4 = group->items;
        D_80065C90.unk1A20.unk0B8[0] = entry->items[1];
    }
}

void func_80022C9C(void *path, s32 position, s32 direction) {
    s32 count;
    EntryReference *references;

    references = (EntryReference *)func_80032710(path, direction == TO_END ? 0x209 : 0x208,
                                                 direction == TO_END ? position - 0x100 : position + 0x100, 0, &count,
                                                 1, NULL, 0, NULL);
    if (references && count) {
        func_80022DA0(count, references, 0x14, 1);
    }
    references = (EntryReference *)func_80032710(path, direction == TO_END ? 0x208 : 0x209, position, 0, &count, 1,
                                                 NULL, 0, NULL);
    if (references && count) {
        func_80022DA0(count, references, 0xC, 1);
    }
}

void func_80022DA0(s32 count, EntryReference *references, s32 flags, s32 users) {
    EntryPlace *place = NULL;
    EntryPlace *first;
    u32 name;

    do {
        name = references->name;
        if (name & 1) {
            first = D_80061030.buckets[BUCKET(name)];
            if (!place || place < first) {
                place = first;
            }
            while (place->name != name) {
                place++;
            }
        } else {
            place = references->place;
        }
        if (flags & 8) {
            func_800142B4((EntryReference *)place, flags | OPEN_PLACE, users);
        } else {
            func_8001439C(place, flags & 4 ? -users : users);
        }
        references++;
    } while (--count);
}

void func_80022EB4(Vector *position, s32 isSudden) {
    Object *object = D_8005C634.unk00C;
    Transform *camera;
    PathReference found;
    PathGrid *grid;
    Entry *zone;
    PathItem *path;
    s32 row;
    s32 column;
    s32 rowCount;
    s32 columnCount;
    s32 currentRow;
    s32 currentColumn;
    s32 pathColumn;
    s32 pointCount;
    s32 point;

    if (object) {
        path = D_80065C90.path;
        zone = D_80065C90.zone;
        grid = (PathGrid *)func_80032710(path, PATH_GRID, 0, 0, NULL, 2, NULL, 0, NULL);
        row = ((object->transform.position.z >> 8) - grid->z) / grid->cellDepth;
        rowCount = grid->rowCount;
        if (row < 0) {
            row = 0;
        }
        if (row >= rowCount) {
            row = rowCount - 1;
        }
        column = ((object->transform.position.x >> 8) - grid->x) / grid->cellWidth;
        currentRow = grid->row;
        columnCount = grid->columnCount;
        if (column < 0) {
            column = 0;
        }
        if (column >= columnCount) {
            column = columnCount - 1;
        }
        pointCount = func_80032EDC(path, PATH_POINTS, 0, 2);
        currentColumn = grid->column;
        pathColumn = column / pointCount;
        point = column % pointCount;
        if (row != currentRow || pathColumn != currentColumn) {
            if (row > currentRow) {
                row = currentRow + 1;
            } else if (row < currentRow) {
                row = currentRow - 1;
            }
            if (pathColumn > currentColumn) {
                pathColumn = currentColumn + 1;
            } else if (pathColumn < currentColumn) {
                pathColumn = currentColumn - 1;
            }
            func_80023170(pathColumn, row, &found);
            zone = func_800142B4(&found.zone, OPEN_AND_WAIT, 0);
            path = PATH(zone, found.pathIndex);
        }
        func_800215E8(zone, path, point << 8, 0);
        camera = &D_80065C90.transform;
        camera->position.x = object->transform.position.x;
        camera->position.y = object->transform.position.y;
        camera->position.z = object->transform.position.z;
        camera->rotation.x = object->transform.rotation.x & 0xFFF;
        camera->rotation.y = (object->transform.rotation.y + 0x800) & 0xFFF;
        camera->rotation.z = object->transform.rotation.z & 0xFFF;
        D_80065C90.unk114 = camera->rotation.y;
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
}

s32 func_80023170(s32 column, s32 row, PathReference *found) {
    PathNeighbor *neighbor;
    EntryReference *reference;
    Entry *zone;
    PathItem *path;
    PathGrid *grid;
    s32 count;
    s32 side;
    s32 i;
    s32 j;

    for (i = 0; i < 2; i++) {
        neighbor = i ? LAST_NEIGHBORS(D_80065C90.path) : FIRST_NEIGHBORS(D_80065C90.path);
        if (neighbor) {
            count = i ? LAST_NEIGHBOR_COUNT(D_80065C90.path) : FIRST_NEIGHBOR_COUNT(D_80065C90.path);
            for (j = 0; j < count; neighbor++, j++) {
                reference = &HEADER(((PathItem *)D_80065C90.path)->zone)->neighbors[neighbor->zoneIndex];
                zone = func_800142B4(reference, OPEN_AND_WAIT, 0);
                path = PATH(zone, neighbor->pathIndex);
                grid = (PathGrid *)func_80032710(path, PATH_GRID, 0, 0, NULL, 2, NULL, 0, NULL);
                if (grid && grid->row == row && grid->column == column) {
                    side = i ? AT_END : AT_START;
                    goto out;
                }
            }
        }
    }
    return 0;
out:
    found->zone = *reference;
    found->pathIndex = neighbor->pathIndex;
    if (neighbor->side == AT_START) {
        found->direction = TO_END;
        found->progress = 0;
    } else {
        found->direction = TO_START;
        found->progress = LAST_PROGRESS(path);
    }
    return side;
}

void func_800233DC(Vector *position, s32 isSudden) {
    PathPlace place;
    PathPlace next;
    Vector target;
    Vector offset;
    Vector rotation;
    Transform transform;
    s32 progress;
    Transform *camera;
    Transform *unturned;
    s32 x;
    s32 z;
    s32 newX;
    s32 newY;
    s32 newZ;
    s32 angle;
    s32 yaw;
    s32 distance;
    s32 difference;
    s32 rest;
    s32 blend;
    s32 length;
    s32 targetLength;
    s32 amount;
    s32 part;
    s32 side;

    if (isSudden) {
        D_8005C634.unk020 = 0x1001;
    }
    func_800255BC(&D_8005C634.blends[0], &D_8005C794, 0);
    func_800255BC(&D_8005C634.unk010, &D_8005C7A4, 0);
    target.x = position->x;
    target.y = position->y;
    target.z = position->z;
    x = -target.x;
    z = -target.z;
    angle = ratan2(x, z) & 0xFFF;
    yaw = angle;
    distance = func_8003D9DC((z >> 8) * (z >> 8) + (x >> 8) * (x >> 8)) << 8;
    if (distance > 0x138800) {
        part = angle % 682;
        if (part < 228 || part > 454) {
            side = AT_START;
            if (D_80065C90.progress >= D_80065C90.unk0E4 >> 1) {
                side = AT_END;
            }
            if (func_80023B68(0x400, &D_8005C634.unk138, side)) {
                D_8005C634.unk00B = 1;
                func_80024E80(position);
                func_8002513C();
                func_80023A94(position, 1);
                return;
            }
        }
    }
    if (D_8005C634.unk00A) {
        if (distance > 0x209E0) {
            D_8005C634.unk010.value = FULL;
            D_8005C634.unk00A = 0;
            D_8005C634.unk010.speed = 0;
            D_8005C634.unk010.direction = -1;
        }
    } else if (distance < 0x14050) {
        D_8005C634.unk00A = 1;
        D_8005C634.unk01C = yaw;
    }
    if (D_8005C634.unk00A) {
        yaw = D_8005C634.unk01C;
    } else if (D_8005C634.unk010.value) {
        yaw = func_80031E10(yaw, D_8005C634.unk01C, D_8005C634.unk010.value >> 2);
        D_8005C634.unk01C = yaw;
    }
    if (D_8005C634.blends[0].value) {
        yaw = func_80031E10(yaw, D_8005C634.unk05C[0].unk4, D_8005C634.blends[0].value >> 2);
    }
    D_80065C90.unk114 = yaw;
    if (D_8005C634.unk020 != 0x1001) {
        yaw = func_80031E10(D_8005C634.unk020, yaw, 0x80);
    }
    D_8005C634.unk020 = yaw;
    difference = yaw - (ratan2(D_80065C90.unk084.position.x, D_80065C90.unk084.position.z) & 0xFFF);
    if (difference > 0x800) {
        difference -= 0x1000;
    }
    if (difference < -0x800) {
        difference += 0x1000;
    }
    if (difference < -2 || difference > 2) {
        if (difference < 0) {
            D_80065C90.unk0F8 = TO_START;
        } else {
            D_80065C90.unk0F8 = TO_END;
        }
    } else {
        D_80065C90.unk0F8 = 0;
    }
    if (D_80065C90.unk0F8) {
        if (difference < 0) {
            difference = -difference;
        }
        place.zone = D_80065C90.zone;
        place.path = D_80065C90.path;
        place.progress = D_80065C90.progress;
        place.direction = D_80065C90.unk0F8;
        rest = func_800260B4(&place, difference * 0x1200 >> 8, &progress);
        if (rest && func_80028484(&place, &next)) {
            D_80065C90.unk0F8 = next.direction;
            func_800260B4(&next, rest, &progress);
            func_800215E8(next.zone, next.path, progress, 0);
        } else {
            func_800215E8(D_80065C90.zone, D_80065C90.path, progress, 0);
        }
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    amount = D_8005C634.blends[0].value;
    if (amount) {
        D_80065C90.transform.position.y -= amount * 0x194B0 >> 10;
    }
    blend = 0;
    if (distance >= 0xC8000) {
        part = angle % 682;
        if (part < 228 || part > 454) {
            side = AT_START;
            if (D_80065C90.progress >= D_80065C90.unk0E4 >> 1) {
                side = AT_END;
            }
            if (func_80023B68(0x400, &D_8005C634.unk138, side)
                && !func_80023DBC(&D_8005C634.unk138, position, &transform)) {
                blend = distance - 0xC8000;
                if (blend > 0x64000) {
                    blend = 0x64000;
                }
                blend = (blend << 8) / 0x64000;
            }
        }
    }
    if (blend) {
        unturned = &D_80065C90.unk084;
        rotation.x = unturned->rotation.x;
        rotation.y = unturned->rotation.y;
        unturned->rotation.x = func_80031E10(unturned->rotation.x, transform.rotation.x, blend);
        unturned->rotation.y = func_80031E10(unturned->rotation.y, transform.rotation.y, blend);
        func_80025188(&target);
        unturned->rotation.x = rotation.x;
        unturned->rotation.y = rotation.y;
    } else {
        func_80025188(&target);
    }
    length = distance;
    if (length > 0xEB1B8) {
        length = 0xEB1B8;
    }
    length -= 0x416E0;
    if (length < 0) {
        length = 0;
    }
    amount = D_8005C634.blends[0].value;
    targetLength = D_8005C634.unk05C[0].unk8;
    if (amount && targetLength >= 0) {
        length += (targetLength - length) * amount >> 10;
    }
    camera = &D_80065C90.transform;
    func_80030A34(&offset, -length, camera->rotation.x, camera->rotation.y);
    newX = camera->position.x + offset.x;
    newY = camera->position.y + offset.y;
    newZ = camera->position.z + offset.z;
    camera->position.x = newX;
    camera->position.y = newY;
    camera->position.z = newZ;
    if (blend) {
        camera->position.x = newX + ((transform.position.x - newX) * blend >> 8);
        camera->position.y = newY + ((transform.position.y - newY) * blend >> 8);
        camera->position.z = newZ + ((transform.position.z - newZ) * blend >> 8);
    }
}

void func_80023A94(Vector *position, s32 isSudden) {
    s32 z = -position->z >> 8;
    s32 x = -position->x >> 8;

    if (func_8003D9DC(z * z + x * x) << 8 <= 0x12C000 && func_80023B68(8, &D_8005C634.unk138, 3)) {
        D_8005C634.unk00B = 1;
        func_80024E80(position);
        func_8002513C();
        func_800233DC(position, 1);
    } else {
        func_800247DC(position, isSudden);
    }
}

s32 func_80023B68(s32 mode, PathReference *found, s32 sides) {
    PathNeighbor *neighbor;
    EntryReference *reference;
    Entry *zone;
    PathItem *path;
    s32 count;
    s32 side;
    s32 i;
    s32 j;

    for (i = 0, side = AT_START; i < 2; i++, side = AT_END) {
        if (sides & side) {
            neighbor = i ? LAST_NEIGHBORS(D_80065C90.path) : FIRST_NEIGHBORS(D_80065C90.path);
            if (neighbor) {
                count = i ? LAST_NEIGHBOR_COUNT(D_80065C90.path) : FIRST_NEIGHBOR_COUNT(D_80065C90.path);
                for (j = 0; j < count; neighbor++, j++) {
                    reference = &HEADER(((PathItem *)D_80065C90.path)->zone)->neighbors[neighbor->zoneIndex];
                    zone = func_800142B4(reference, OPEN_AND_WAIT, 0);
                    path = PATH(zone, neighbor->pathIndex);
                    if (func_80032DF8(path, PATH_MODE, 0, 0, NULL, 2, 0) == mode) {
                        goto out;
                    }
                }
            }
        }
    }
    return 0;
out:
    found->zone = *reference;
    found->pathIndex = neighbor->pathIndex;
    if (neighbor->side == AT_START) {
        found->direction = TO_END;
        found->progress = 0;
    } else {
        found->direction = TO_START;
        found->progress = LAST_PROGRESS(path);
    }
    return side;
}

s32 func_80023DBC(PathReference *reference, Vector *position, Transform *result) {
    PathPlace place;
    s32 near;
    s32 far;
    s32 angle;
    s32 progress;
    s32 cosine;
    s32 sine;

    place.zone = func_800142B4(&reference->zone, OPEN_AND_WAIT, 0);
    place.path = PATH(place.zone, reference->pathIndex);
    place.progress = reference->progress;
    place.direction = reference->direction;
    func_8002616C(&place, position, &near, &far, &angle);
    cosine = func_8003C364(angle);
    sine = func_8003C2F0(angle);
    if (func_8002697C(&place, position, near, cosine, sine, 4, &progress)) {
        return 1;
    }
    func_80028740(place.path, progress, result, NULL, 0);
    return 0;
}

void func_80023EBC(Vector *position, s32 isSudden) {
    Object *object = D_8005C634.unk00C;
    Transform *camera;
    Transform transform;
    PathPlace places[2];
    PathPlace next;
    Vector target;
    s32 angle;
    s32 sine;
    s32 cosine;
    s32 near;
    s32 far;
    s32 distance;
    s32 direction;
    s32 count;

    if (!object) {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
        return;
    }
    target.x = D_80060A90->transform.position.x;
    target.y = D_80060A90->transform.position.y;
    target.z = D_80060A90->transform.position.z;
    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    func_80028740(D_80065C90.path, D_80065C90.progress, &transform, NULL, 0);
    near = 0xE1000;
    far = 0xE5E20;
    angle = -transform.rotation.y;
    sine = func_8003C2F0(angle);
    cosine = func_8003C364(angle);
    distance = (((target.x - transform.position.x) >> 8) * sine >> 4)
             - (((target.z - transform.position.z) >> 8) * cosine >> 4);

    if (distance > far) {
        direction = 1;
    } else if (distance < near) {
        direction = -1;
    } else {
        direction = 0;
    }
    if (direction > 0) {
        count = func_80026464(places, &target, far, 0, angle, 1);
        func_80025CE8(places, count, &next, 0x100);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, &target, near, 1, angle, 1);
        func_80025CE8(places, count, &next, 0x100);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    camera = &D_80065C90.transform;
    camera->position.x = object->transform.position.x;
    camera->position.y = object->transform.position.y;
    camera->position.z = object->transform.position.z;
    camera->rotation.x = object->transform.rotation.x & 0xFFF;
    camera->rotation.y = (object->transform.rotation.y + 0x800) & 0xFFF;
    camera->rotation.z = object->transform.rotation.z & 0xFFF;
}

void func_80024124(Vector *position, s32 isSudden) {
    Object *object = D_8005C634.unk00C;
    Transform *camera;
    Transform transform;
    PathPlace places[2];
    PathPlace next;
    Vector target;
    s32 near;
    s32 far;
    s32 distance;
    s32 direction;
    s32 count;

    if (!object) {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
        return;
    }
    near = 0x7D000;
    far = 0x83400;
    target.x = object->transform.position.x;
    target.y = object->transform.position.y;
    target.z = object->transform.position.z + 0x5DC000;
    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    func_80028740(D_80065C90.path, D_80065C90.progress, &transform, NULL, 0);
    distance = transform.position.z - target.z;
    if (distance > far) {
        direction = 1;
    } else if (distance < near) {
        direction = -1;
    } else {
        direction = 0;
    }
    if (direction > 0) {
        count = func_80026464(places, &target, far, 0, 0, 1);
        func_80025CE8(places, count, &next, 0x100);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, &target, near, 1, 0, 1);
        func_80025CE8(places, count, &next, 0x100);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    camera = &D_80065C90.transform;
    camera->position.x = object->transform.position.x;
    camera->position.y = object->transform.position.y;
    camera->position.z = object->transform.position.z;
    camera->rotation.x = object->transform.rotation.x & 0xFFF;
    camera->rotation.y = (object->transform.rotation.y + 0x800) & 0xFFF;
    camera->rotation.z = object->transform.rotation.z & 0xFFF;
    D_80065C90.unk114 = camera->rotation.y;
}

void func_80024330(s32 mode) {
    D_80065C90.unk0F8 = 0;
    if (D_8005C634.unk00B) {
        D_8005C634.unk038 = 0;
    } else if (mode != 0x10) {
        func_8002513C();
    }
}

void func_8002437C(s32 item) {
    s32 index;

    D_80065C90.unk0FC = item;
    if (D_80065C90.path && D_80065C90.zone) {
        index = func_80032DF8(D_80065C90.path, PATH_INDEX, 0, 0, NULL, 2, 0);
        D_80065C90.unk0D8 = PATH_ITEM(D_80065C90.zone, index, 1);
        if (item != 1) {
            D_80065C90.unk0DC = PATH_ITEM(D_80065C90.zone, index, item);
        } else {
            D_80065C90.unk0DC = D_80065C90.unk0D8;
        }
    }
}

void func_8002444C(Vector *position, s32 isSudden) {
    PathPlace places[2];
    PathPlace next;
    s32 near;
    s32 far;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &near, &far, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, far, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, near, 1, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    func_80024590(position);
    func_80025188(position);
}

void func_80024590(Vector *position) {
    s32 buffer[2];
    s16 *values;
    s32 near;
    s32 far;
    s32 factor;
    s32 distance;
    Vector *view;

    if (!func_80032710(D_80065C90.unk0D8, 0x252, D_80065C90.progress, 0, NULL, 0, NULL, 0, NULL)) {
        return;
    }
    values = (s16 *)func_80032710(D_80065C90.unk0D8, 0x254, D_80065C90.progress, 0, NULL, 3, buffer, 0, NULL);
    if (!values) {
        return;
    }
    near = values[0] << 8;
    far = values[1] << 8;
    factor = values[2];
    if (D_80068E98.unk288 != 0x100) {
        factor = factor * D_80068E98.unk288 >> 8;
    }
    view = &D_80065C90.transform.position;
    distance = view->z - position->z;
    if (distance > far) {
        distance = far;
    }
    distance -= near;
    if (distance < 0) {
        distance = 0;
    }
    view->z -= distance * factor >> 8;
}

void func_800246A0(Vector *position, s32 isSudden) {
    PathPlace places[2];
    PathPlace next;
    s32 near;
    s32 far;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &near, &far, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, far, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, near, 1, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    func_80025188(position);
}

void func_800247DC(Vector *position, s32 isSudden) {
    PathPlace places[2];
    PathPlace next;
    s32 near;
    s32 far;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &near, &far, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, far, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, near, 1, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    func_80025188(position);
}

void func_80024918(Vector *position) {
    PathPlace place;
    PathPlace next;
    s32 progress;
    s32 distance;
    s32 rest;

    if (!D_80065C90.unk0F8) {
        D_80065C90.unk0F8 = D_80065C90.unk0E8 * 2 > D_80065C90.unk0EC ? TO_START : TO_END;
    }
    distance = func_80032DF8(D_80065C90.unk0DC, 0x160, D_80065C90.progress, 0, NULL, 3, 0x100);
    if (distance < 0) {
        distance = -distance;
        D_80065C90.unk0F8 = D_80065C90.unk0F8 == TO_START ? TO_END : TO_START;
    }
    place.zone = D_80065C90.zone;
    place.path = D_80065C90.path;
    place.progress = D_80065C90.progress;
    place.direction = D_80065C90.unk0F8;
    rest = func_800260B4(&place, distance, &progress);
    if (rest && func_80028484(&place, &next)) {
        D_80065C90.unk0F8 = next.direction;
        progress = next.progress;
        if (func_80032DF8(next.path, PATH_MODE, 0, 0, NULL, 2, 0) == 2) {
            func_800260B4(&next, rest, &progress);
        } else {
            func_80025070(next.path, next.progress);
        }
        func_800215E8(next.zone, next.path, progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, progress, 0);
    }
    func_80024590(position);
    func_80025188(position);
}

void func_80024AD4(Vector *position) {
    PathPlace places[2];
    PathPlace next;
    Transform transform;
    Transform *camera;
    s32 near;
    s32 far;
    s32 angle;
    s32 side;
    s32 count;
    s32 blend;
    s32 remaining;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    places[0].direction = D_8005C634.unk138.direction;
    places[1].zone = func_800142B4(&D_8005C634.unk138.zone, OPEN_AND_WAIT, 0);
    places[1].path = PATH(places[1].zone, D_8005C634.unk138.pathIndex);
    places[1].progress = D_80065C90.path == places[1].path ? D_80065C90.progress : D_8005C634.unk138.progress;
    places[1].direction = D_8005C634.unk138.progress == 0 ? TO_END : TO_START;
    side = func_8002616C(&places[1], position, &near, &far, &angle);
    if (D_8005C634.unk074) {
        count = D_80065C90.path == places[1].path ? 1 : 2;
        if (side > 0) {
            count = func_80026464(places, position, far, 0, angle, count);
        } else if (side < 0) {
            count = func_80026464(places, position, near, 1, angle, count);
        } else {
            places[1] = places[0];
        }
        func_80028740(places[1].path, places[1].progress, &transform, NULL, 0);
        blend = 0x100 / D_8005C634.unk074;
        if (side) {
            func_80025CE8(places, count, &next, blend);
            func_800215E8(next.zone, next.path, next.progress, 0);
        } else {
            func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
        }
        camera = &D_80065C90.transform;
        remaining = D_8005C634.unk074 - 1;
        blend = ((D_8005C634.unk078 - remaining) << 10) / D_8005C634.unk078;
        camera->position.x = ((transform.position.x - D_8005C634.unk07C.x) * blend >> 10) + D_8005C634.unk07C.x;
        camera->position.y = ((transform.position.y - D_8005C634.unk07C.y) * blend >> 10) + D_8005C634.unk07C.y;
        camera->position.z = ((transform.position.z - D_8005C634.unk07C.z) * blend >> 10) + D_8005C634.unk07C.z;
        func_80025188(position);
        if (--D_8005C634.unk074) {
            return;
        }
    } else {
        count = 2;
        if (side > 0) {
            count = func_80026464(places, position, far, 0, angle, count);
        } else if (side < 0) {
            count = func_80026464(places, position, near, 1, angle, count);
        }
        func_80025CE8(places, count, &next, -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
        func_80025188(position);
        if (D_80065C90.path != places[1].path) {
            return;
        }
    }
    D_8005C634.mode = 0x10;
    func_80025070(D_80065C90.path, D_8005C634.unk138.progress);
}

void func_80024E80(Vector *position) {
    Entry *zone;

    if (D_8005C634.unk00B) {
        zone = func_800142B4(&D_8005C634.unk138.zone, OPEN_AND_WAIT, 0);
        func_800215E8(zone, PATH(zone, D_8005C634.unk138.pathIndex), D_8005C634.unk138.progress, 0);
        D_8005C634.mode = 0x10;
        D_80065C90.unk0F8 = 0;
        D_80060A90->zone = D_80065C90.zone;
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
        func_80025188(position);
    }
}

void func_80024F54(Vector *position) {
    PathPlace found[6];
    PathPlace place;

    do {
        place.zone = D_80065C90.zone;
        place.path = D_80065C90.path;
        place.progress = D_80065C90.progress;
        place.direction = D_80065C90.unk0F8;
        if (func_800284E8(found, &place, 1) == 1) {
            if (func_80032DF8(found[0].path, PATH_MODE, 0, 0, NULL, 2, 0) != D_80065C90.unk0F0) {
                D_8005C634.mode = 0x10;
            }
            func_800215E8(found[0].zone, found[0].path, found[0].progress, 0);
        } else {
            func_800215E8(D_80065C90.zone, D_80065C90.path, LAST_PROGRESS(D_80065C90.path), 0);
            D_8005C634.mode = 0x10;
        }
        func_80025188(position);
    } while (D_8005C634.mode != 0x10);
}

void func_80025070(void *path, s32 progress) {
    s32 *values = (s32 *)func_80032710(path, PATH_EVENTS, progress, 0, NULL, 1, NULL, 0, NULL);
    s32 length;
    s32 event;
    s32 count;

    if (values) {
        count = func_80032EDC(path, PATH_EVENTS, progress, 1);
        while (count) {
            length = values[0];
            event = values[1];
            if (event >= 0) {
                func_8001DB38(NULL, D_80060A90, event, length - 2, &values[2]);
            } else {
                func_80012EAC();
            }
            values += length;
            count -= length;
        }
    }
}

void func_8002513C(void) {
    D_8005C634.unk038 = 1;
    D_8005C634.unk040 = 0x154;
    D_8005C634.unk03C = D_8003AE8C;
    D_8005C634.unk044 = D_80065C90.unk118;
}

void func_80025188(Vector *position) {
    Vector rotation;
    Vector direction;
    s32 limitsBuffer[2];
    s32 buffer[2];
    Vector *view = &D_80065C90.transform.position;
    Transform *camera;
    Transform *next = &D_80065C90.unk084;
    s16 *factors;
    s16 *limits;
    s32 x;
    s32 y;
    s32 z;
    u32 elapsed;
    s32 base;
    s32 difference;
    s32 min;
    s32 max;

    direction.x = position->x - view->x;
    direction.y = position->y - view->y;
    direction.z = position->z - view->z;
    func_80031E84(&rotation, &direction, next->rotation.y);
    rotation.x = (rotation.x + D_80065C90.unk0C8) & 0xFFF;
    if (D_8005C634.unk007) {
        if (D_8005C634.unk007 == 1) {
            x = next->rotation.x;
            y = next->rotation.y;
            z = next->rotation.z;
        } else {
            x = rotation.x;
            y = rotation.y;
            z = rotation.z;
        }
    } else {
        factors = (s16 *)func_80032710(D_80065C90.unk0DC, 0x183, D_80065C90.progress, 0, NULL, 3, buffer, 0, NULL);
        if (!factors) {
            factors = (s16 *)func_80032710(D_80065C90.unk0D8, 0x183, D_80065C90.progress, 0, NULL, 3, buffer, 0,
                                           NULL);
        }
        if (factors) {
            x = func_80031E10(rotation.x, next->rotation.x, factors[0]);
            y = func_80031E10(rotation.y, next->rotation.y, factors[1]);
            z = func_80031E10(rotation.z, next->rotation.z, factors[2]);
        } else {
            x = func_80031F9C(rotation.x, next->rotation.x);
            y = func_80031F9C(rotation.y, next->rotation.y);
            z = func_80031F9C(rotation.z, next->rotation.z);
        }
        if (D_8005C634.blends[0].value) {
            x = func_80031E10(x, D_8005C634.unk05C[0].unk0, D_8005C634.blends[0].value >> 2);
        }
        x = (x + func_80025C54()) & 0xFFF;
        if (D_8005C634.unk038) {
            elapsed = D_8003AE8C - D_8005C634.unk03C;
            if (elapsed >= D_8005C634.unk040) {
                D_8005C634.unk038 = 0;
            } else {
                elapsed = (elapsed << 8) / D_8005C634.unk040;
                x = func_80031E10(D_8005C634.unk044.x, x, elapsed);
                y = func_80031E10(D_8005C634.unk044.y, y, elapsed);
                z = func_80031E10(D_8005C634.unk044.z, z, elapsed);
            }
        }
        if (!D_8005C634.unk00B && D_80065C90.unk118.x != 0x1001 && D_80065C90.unk0F0 != 2) {
            x = func_80031E34(D_80065C90.unk118.x, x, 0x80, 0x2D);
            y = func_80031E34(D_80065C90.unk118.y, y, 0x80, 0x2D);
            z = func_80031E34(D_80065C90.unk118.z, z, 0x80, 0x2D);
        }
    }
    limits = (s16 *)func_80032710(D_80065C90.unk0D8, 0x119, D_80065C90.progress, 0, NULL, 3, limitsBuffer, 0, NULL);
    if (limits) {
        base = D_80065C90.unk084.rotation.x & 0xFFF;
        difference = (x & 0xFFF) - base;
        if (difference > 0x800) {
            difference -= 0x1000;
        } else if (difference < -0x800) {
            difference += 0x1000;
        }
        if (difference > limits[2]) {
            difference = limits[2];
        }
        if (difference < -limits[3]) {
            difference = -limits[3];
        }
        x = (base + difference) & 0xFFF;
        base = D_80065C90.unk084.rotation.y & 0xFFF;
        difference = (y & 0xFFF) - base;
        if (difference > 0x800) {
            difference -= 0x1000;
        } else if (difference < -0x800) {
            difference += 0x1000;
        }
        max = limits[0];
        min = -limits[1];
        if (difference > max) {
            difference = max;
        }
        if (difference < min) {
            difference = min;
        }
        y = (base + difference) & 0xFFF;
        z &= 0xFFF;
    }
    camera = &D_80065C90.transform;
    camera->rotation.x = x;
    camera->rotation.y = y;
    camera->rotation.z = z;
}

s32 func_800255BC(Blend *blend, BlendLimits *limits, s32 direction) {
    s32 value = blend->value;
    s32 speed;
    s32 step;
    s32 distance;
    s32 target;

    if (!direction) {
        direction = blend->direction;
    }
    if (direction) {
        target = direction >= 0 ? FULL : 0;
        if (value != target) {
            step = target - value;
            distance = abs(step);
            speed = blend->speed;
            if (limits->slowDistance >= distance) {
                distance >>= limits->slowShift;
                if (distance == 0) {
                    distance = 1;
                }
                step = step < 0 ? -distance : distance;
            }
            if (limits->maxSpeed < distance) {
                step = step < 0 ? -limits->maxSpeed : limits->maxSpeed;
            }
            if (speed < step) {
                speed += limits->acceleration;
                if (step < speed) {
                    speed = step;
                }
            } else if (step < speed) {
                speed -= limits->acceleration;
                if (speed < step) {
                    speed = step;
                }
            }
            value += speed;
            if (value < 0) {
                value = 0;
            } else if (value > FULL) {
                value = FULL;
            }
            blend->speed = speed;
            blend->value = value;
        } else {
            blend->speed = 0;
        }
    }
    return value;
}

void func_800256D4(void) {
    Struct8005C6BC *state;
    BlendLimits *limits;
    s32 isBlocked = 0;
    s32 directions;
    s32 angle;
    s32 i;

    if (!(D_80060A90->statusB & 0x80) || OBJECT_KIND(D_80060A90) == 8 || OBJECT_KIND(D_80060A90) == 1) {
        isBlocked = 1;
    }
    directions = 0;
    if (!isBlocked) {
        angle = (D_80060A90->transform.rotation.y - D_80065C90.unk114) << 20 >> 20;
        if (angle >= DEGREES(10) && angle <= DEGREES(170)) {
            directions = 2;
        } else if (angle <= -DEGREES(10) && angle >= -DEGREES(170)) {
            directions = 8;
        }
        if (angle > -DEGREES(80) && angle < DEGREES(80)) {
            directions |= 4;
        } else if (angle < -DEGREES(100) || angle > DEGREES(100)) {
            directions |= 1;
        }
        if (D_8005C634.unk030 != directions) {
            D_8005C634.unk030 = directions;
            directions = 0;
            D_8005C634.unk034 = 0;
        } else {
            D_8005C634.unk034++;
            if (D_8005C634.unk034 >= 16) {
                D_8005C634.unk034 = 15;
            } else {
                directions = 0;
            }
        }
        if (D_80065BC8.controllers[0].held & 0x1000) {
            directions |= 1;
        } else if (D_80065BC8.controllers[0].held & 0x4000) {
            directions |= 4;
        }
        if (D_80065BC8.controllers[0].held & 0x2000) {
            directions |= 2;
        } else if (D_80065BC8.controllers[0].held & 0x8000) {
            directions |= 8;
        }
    }
    state = D_8005C634.unk088;
    limits = D_8005C7B4;
    for (i = 0; i < BLEND_STATE_COUNT; state++, limits++, i++) {
        if (!isBlocked) {
            if (i == 1) {
                if (directions & 1) {
                    if (state->unk04 == 1) {
                        state->unk04 = 0;
                        state->unk08 = 0;
                    }
                } else if (directions & 4) {
                    if (state->unk04 == 0) {
                        state->unk04 = 1;
                        state->unk08 = 0;
                    }
                }
            } else {
                if (directions & 2) {
                    if (state->unk04 == 1) {
                        state->unk04 = 0;
                        state->unk08 = 0;
                    }
                } else if (directions & 8) {
                    if (state->unk04 == 0) {
                        state->unk04 = 1;
                        state->unk08 = 0;
                    }
                }
            }
        }
        if (state->unk04 != state->unk00) {
            state->unk08++;
            if (state->unk08 > 0) {
                state->unk00 = state->unk04;
                state->blend.speed = 0;
            }
        }
        func_800255BC(&state->blend, limits, state->unk00 == 0 ? -1 : 1);
    }
}

void func_800259A0(PathPlace *place, s32 *nearest, s32 *farthest) {
    s32 buffer[2];
    s16 *distances;
    Struct8005C6BC *state;
    void *item;
    s32 mode;
    s32 index;
    s32 progress;
    s32 near;
    s32 far;
    s32 otherNear;
    s32 otherFar;

    if (place->path == D_80065C90.path) {
        mode = D_80065C90.unk0F0;
        item = D_80065C90.unk0DC;
    } else {
        mode = func_80032DF8(place->path, PATH_MODE, 0, 0, NULL, 2, 0);
        index = func_80032DF8(place->path, PATH_INDEX, 0, 0, NULL, 2, 0);
        item = PATH_ITEM(place->zone, index, D_80065C90.unk0FC);
    }
    progress = place->progress;
    if (mode & 0x2401) {
        state = &D_8005C634.unk088[1];
    } else {
        state = &D_8005C634.unk088[0];
    }
    distances = (s16 *)func_80032710(item, 0x142, progress, 0, NULL, 3, buffer, 0, NULL);
    if (!distances) {
        if (place->path == D_80065C90.path) {
            item = D_80065C90.unk0D8;
        } else {
            item = PATH_ITEM(place->zone, index, 1);
        }
        distances = (s16 *)func_80032710(item, 0x142, progress, 0, NULL, 3, buffer, 0, NULL);
    }
    if (mode & 0x240D) {
        near = distances[0] << 8;
        far = distances[1] << 8;
        if (state->blend.value) {
            otherNear = distances[2] << 8;
            otherFar = distances[3] << 8;
            if (state->blend.value == FULL) {
                near = otherNear;
                far = otherFar;
            } else {
                near += (otherNear - near) * state->blend.value >> 10;
                far += (otherFar - far) * state->blend.value >> 10;
            }
        }
    } else {
        near = distances[0] << 8;
        far = distances[1] << 8;
    }
    *nearest = near;
    *farthest = far;
}

s32 func_80025C0C(void) {
    return func_80032DF8(D_80065C90.path, 0x130, D_80065C90.progress, 0, NULL, 3, 0x120);
}

s32 func_80025C54(void) {
    s32 buffer[2];
    s16 *angles = (s16 *)func_80032710(D_80065C90.unk0DC, 0x16E, D_80065C90.progress, 0, NULL, 3, buffer, 0, NULL);
    s32 angle;
    s32 otherAngle;

    if (!angles) {
        return 0;
    }
    angle = angles[0];
    if (D_8005C634.unk088[1].blend.value) {
        otherAngle = angles[1];
        if (D_8005C634.unk088[1].blend.value == FULL) {
            angle = otherAngle;
        } else {
            angle = func_80031E10(angle, otherAngle, D_8005C634.unk088[1].blend.value >> 2);
        }
    }
    return angle;
}

void func_80025CE8(PathPlace *places, s32 count, PathPlace *result, s32 factor) {
    PathPlace *last = &places[count - 1];
    PathPlace *place;
    s32 distance;
    s32 amount;
    s32 length;
    s32 value;
    s32 end;
    s32 progress;
    s32 i;

    if (places->path == last->path) {
        distance = last->progress - places->progress;
        if (distance < 0) {
            distance = -distance;
        }
    } else {
        amount = places->progress;
        if (places->direction == TO_END) {
            amount = LAST_PROGRESS(places->path) - amount;
        }
        distance = amount;
        amount = last->progress;
        if (last->direction == TO_START) {
            amount = LAST_PROGRESS(last->path) - amount;
        }
        distance += amount;
        i = count - 2;
        if (i > 0) {
            place = &places[1];
            do {
                distance += LAST_PROGRESS(place->path) - 2;
                place++;
            } while (--i);
        }
    }
    if (factor < 0) {
        value = func_80032DF8(places->path, 0xC9, 0, 0, NULL, 2, 0);
        length = distance * value >> 8;
        if (length <= 8) {
            *result = *last;
            return;
        }
        amount = length;
        if (amount > 0x7D000) {
            amount = 0x7D000;
        }
        amount = amount * 300 / 0x7D000 + 100;
        amount = (amount << 16) / value;
        if (amount < distance) {
            distance = amount;
        }
    } else {
        distance = distance * factor >> 8;
    }
    place = places;
    end = place->direction == TO_END ? LAST_PROGRESS(place->path) : 0;
    progress = place->progress;
    while (1) {
        if (place->direction == TO_END) {
            amount = end - progress;
            if (amount >= distance) {
                progress += distance;
                break;
            }
            distance -= amount;
        } else {
            if (progress >= distance) {
                progress -= distance;
                break;
            }
            distance -= progress;
        }
        place++;
        amount = LAST_PROGRESS(place->path);
        if (place->direction == TO_END) {
            end = amount;
            progress = 1;
        } else {
            end = 0;
            progress = amount - 1;
        }
    }
    result->zone = place->zone;
    result->path = place->path;
    result->progress = progress;
    result->direction = place->direction;
}

s32 func_80026018(void) {
    func_80026038();
    return DONE;
}

void func_80026038(void) {
    D_80065C90.unk0F8 = 0;
    D_8005C634.mode = 0x10;
    D_8005C634.messageCount = 0;
    D_8005C634.unk058 = 0;
    D_8005C634.unk038 = 0;
    D_8005C634.unk00A = 0;
    D_80065C90.unk118.x = 0x1001;
    D_8005C634.unk020 = 0x1001;
    D_8005C634.unk030 = 0;
    D_8005C634.unk034 = 0;
    D_80065C90.unk0F0 = 0x10;
    D_8005C634.blends[0].direction = 0;
    D_8005C634.blends[0].speed = 0;
    D_8005C634.blends[0].value = 0;
    D_80068E98.unk288 = 0x100;
    func_8002437C(1);
}

s32 func_800260B4(PathPlace *place, s32 distance, s32 *progress) {
    s32 next = place->progress;
    s32 last;
    s32 rest;

    if (place->direction == TO_END) {
        next += distance;
        last = LAST_PROGRESS(place->path);
        rest = next - last;
        if (rest > 0) {
            *progress = last;
            return rest;
        }
    } else {
        next -= distance;
        if (next < 0) {
            *progress = 0;
            return -next;
        }
    }
    *progress = next;
    return 0;
}

s32 func_80026140(s32 mode) {
    if (mode & 0x3E01) {
        return 4;
    }
    if (mode & 4) {
        return 1;
    }
    return mode & 0x80 ? 2 : 0;
}

s32 func_8002616C(PathPlace *place, Vector *position, s32 *nearest, s32 *farthest, s32 *angle) {
    s32 near;
    s32 far;
    Vector offset;
    PathItem *path;
    PathPoint *point;
    PathPointAngles *angles;
    Vector *origin;
    Vector *view;
    void *item;
    s32 progress;
    s32 mode;
    s32 index;
    s32 pointNumber;
    s32 turn;
    s32 cosine;
    s32 sine;
    s32 x;
    s32 z;
    s32 distance;

    func_800259A0(place, &near, &far);
    if (nearest) {
        *nearest = near;
    }
    if (farthest) {
        *farthest = far;
    }
    path = place->path;
    progress = place->progress;
    mode = func_80026140(func_80032DF8(path, PATH_MODE, 0, 0, NULL, 2, 0));
    if (path == D_80065C90.path) {
        view = &D_80065C90.transform.position;
        offset.x = position->x - view->x;
        offset.y = position->y - view->y;
        offset.z = position->z - view->z;
        turn = D_80065C90.unk084.rotation.y;
    } else {
        pointNumber = progress >> 8;
        point = (PathPoint *)func_80032710(path, PROPERTY_POINTS, 0, pointNumber, NULL, 2, NULL, 0, NULL);
        origin = (Vector *)path->zone->items[1];
        offset.x = position->x - ((origin->x + point->x) << 8);
        offset.y = position->y - ((origin->y + point->y) << 8);
        offset.z = position->z - ((origin->z + point->z) << 8);
        if (mode != 2) {
            index = func_80032DF8(path, PATH_INDEX, 0, 0, NULL, 2, 0);
            item = PATH_ITEM(place->zone, index, 1);
            angles = (PathPointAngles *)func_80032710(item, PROPERTY_POINTS, 0, pointNumber * 2, NULL, 2, NULL, 0,
                                                      NULL);
            turn = angles->rotation.y;
        }
    }
    if (mode == 2) {
        distance = -offset.y;
    } else {
        turn = -turn;
        if (angle) {
            *angle = turn;
        }
        cosine = func_8003C364(turn);
        sine = func_8003C2F0(turn);
        x = offset.x >> 8;
        z = offset.z >> 8;
        if (mode == 1) {
            distance = (z * sine >> 4) + (x * cosine >> 4);
        } else {
            distance = (x * sine >> 4) - (z * cosine >> 4);
        }
    }
    return distance > far ? 1 : distance < near ? -1 : 0;
}

s32 func_80026464(PathPlace *places, Vector *position, s32 distance, s32 side, s32 angle, s32 count) {
    PathPlace found[6];
    PathPlace *place;
    s32 progress;
    s32 near;
    s32 far;
    s32 otherAngle;
    s32 mode;
    s32 otherMode;
    s32 cosine;
    s32 sine;
    s32 resultCount = count;
    s32 foundCount;
    s32 best;
    s32 other;

    place = &places[count - 1];
    mode = func_80026140(func_80032DF8(place->path, PATH_MODE, 0, 0, NULL, 2, 0));
    if (mode != 2) {
        cosine = func_8003C364(angle);
        sine = func_8003C2F0(angle);
    }
    if (count == 1) {
        if (side) {
            best = func_8002719C(place, position, distance, cosine, sine, mode, &progress);
        } else {
            best = func_80026880(place, position, distance, cosine, sine, mode, &progress);
        }
    } else {
        if (side) {
            best = func_80027298(place, position, distance, cosine, sine, mode, &progress);
        } else {
            best = func_8002697C(place, position, distance, cosine, sine, mode, &progress);
        }
    }
    if (count == 1) {
        resultCount = 2;
        places[1].zone = places[0].zone;
        places[1].path = places[0].path;
        places[1].direction = places[0].direction;
        place++;
    }
    place->progress = progress;
    if (!best || count != 1) {
        return resultCount;
    }
    foundCount = func_800284E8(found, places, 0);
    place = found;
    while (foundCount--) {
        otherMode = func_80026140(func_80032DF8(place->path, PATH_MODE, 0, 0, NULL, 2, 0));
        if (mode == otherMode) {
            if (side) {
                other = func_80027298(place, position, distance, cosine, sine, otherMode, &progress);
            } else {
                other = func_8002697C(place, position, distance, cosine, sine, otherMode, &progress);
            }
            if (best < 0 || (other >= 0 && other < best)) {
                place->progress = progress;
                places[1] = *place;
                best = other;
            }
        } else if (otherMode) {
            side = func_8002616C(place, position, &near, &far, &otherAngle);
            if (!side) {
                places[1] = *place;
                return resultCount;
            }
            if (otherMode != 2) {
                cosine = func_8003C364(otherAngle);
                sine = func_8003C2F0(otherAngle);
            }
            if (side < 0) {
                other = func_80027298(place, position, far, cosine, sine, otherMode, &progress);
            } else {
                other = func_8002697C(place, position, near, cosine, sine, otherMode, &progress);
            }
            if (best < 0 || (other >= 0 && other < best)) {
                place->progress = progress;
                places[1] = *place;
                best = other;
            }
        }
        place++;
    }
    return resultCount;
}

s32 func_80026880(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress) {
    s32 direction = TO_END;
    s32 found;
    s32 other;
    s32 foundProgress;
    s32 otherProgress;

    place->direction = direction;
    found = func_8002697C(place, position, distance, cosine, sine, mode, &foundProgress);
    if (found) {
        place->direction = TO_START;
        other = func_8002697C(place, position, distance, cosine, sine, mode, &otherProgress);
        if (other >= 0 && (found < 0 || other < found)) {
            found = other;
            foundProgress = otherProgress;
            direction = TO_START;
        }
    }
    place->direction = direction;
    *progress = foundProgress;
    return found;
}

s32 func_8002697C(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress) {
    Vector target;
    Vector start;
    Vector end;
    s32 last;
    PathItem *path = place->path;
    s32 oldProgress = place->progress;
    Vector *origin;
    PathPoint *point;
    PathPoint *nextPoint;
    s32 index;
    s32 nextIndex;
    s32 fraction;
    s32 x;
    s32 y;
    s32 z;
    s32 current;
    s32 startDistance;
    s32 endDistance;
    s32 best;
    s32 bestProgress;
    s32 rest;
    s32 tries;

    target.x = position->x >> 8;
    target.y = position->y >> 8;
    target.z = position->z >> 8;
    origin = (Vector *)path->zone->items[1];
    index = oldProgress >> 8;
    last = func_80032EDC(path, PATH_POINTS, 0, 2) - 1;
    point = POINT(path, oldProgress);
    if (index >= last) {
        nextIndex = index;
        nextPoint = point;
    } else {
        nextIndex = index + 1;
        nextPoint = point + 1;
    }
    fraction = oldProgress & 0xFF;
    if (mode & 5) {
        start.x = point->x + origin->x;
        start.z = point->z + origin->z;
        end.x = nextPoint->x + origin->x;
        end.z = nextPoint->z + origin->z;
        x = target.x - (start.x + ((end.x - start.x) * fraction >> 8));
        z = target.z - (start.z + ((end.z - start.z) * fraction >> 8));
        current = ALONG_VIEW(mode, x, z, cosine, sine);
    } else {
        start.y = point->y + origin->y;
        end.y = nextPoint->y + origin->y;
        y = target.y - (start.y + ((end.y - start.y) * fraction >> 8));
        current = -y << 8;
    }
    if (current <= distance) {
        *progress = oldProgress;
        return distance - current;
    }
    bestProgress = oldProgress;
    best = current - distance;
    if (place->direction == TO_END) {
        if (mode & 5) {
            x = target.x - end.x;
            z = target.z - end.z;
            endDistance = ALONG_VIEW(mode, x, z, cosine, sine);
        } else {
            y = target.y - end.y;
            endDistance = -y << 8;
        }
        if (endDistance <= distance) {
            fraction = ((current - distance) << 8) / (current - endDistance);
            *progress = oldProgress + (((nextIndex << 8) - oldProgress) * fraction >> 8);
            return 0;
        }
        rest = endDistance - distance;
        if (rest < best) {
            best = rest;
            bestProgress = nextIndex << 8;
        }
        tries = 0;
        while (1) {
            if (nextIndex == last) {
                *progress = bestProgress;
                return best;
            }
            index = nextIndex;
            startDistance = endDistance;
            nextIndex = index + 1;
            point = POINT(path, nextIndex << 8);
            if (mode & 5) {
                x = target.x - (point->x + origin->x);
                z = target.z - (point->z + origin->z);
                endDistance = ALONG_VIEW(mode, x, z, cosine, sine);
            } else {
                y = target.y - (point->y + origin->y);
                endDistance = -y << 8;
            }
            if (endDistance <= distance) {
                fraction = ((startDistance - distance) << 8) / (startDistance - endDistance);
                *progress = (index << 8) + fraction;
                return 0;
            }
            rest = endDistance - distance;
            if (rest < best) {
                best = rest;
                bestProgress = nextIndex << 8;
                tries = 0;
            } else {
                tries++;
                if (tries >= 3) {
                    *progress = bestProgress;
                    return -1;
                }
            }
        }
    } else {
        if (mode & 5) {
            x = target.x - start.x;
            z = target.z - start.z;
            startDistance = ALONG_VIEW(mode, x, z, cosine, sine);
        } else {
            y = target.y - start.y;
            startDistance = -y << 8;
        }
        if (startDistance <= distance) {
            fraction = ((current - distance) << 8) / (current - startDistance);
            *progress = oldProgress - ((oldProgress - (index << 8)) * fraction >> 8);
            return 0;
        }
        rest = startDistance - distance;
        if (rest < best) {
            best = rest;
            bestProgress = index << 8;
        }
        tries = 0;
        while (1) {
            nextIndex = index;
            if (index == 0) {
                *progress = bestProgress;
                return best;
            }
            endDistance = startDistance;
            index--;
            point = POINT(path, index << 8);
            if (mode & 5) {
                x = target.x - (point->x + origin->x);
                z = target.z - (point->z + origin->z);
                startDistance = ALONG_VIEW(mode, x, z, cosine, sine);
            } else {
                y = target.y - (point->y + origin->y);
                startDistance = -y << 8;
            }
            if (startDistance <= distance) {
                fraction = ((endDistance - distance) << 8) / (endDistance - startDistance);
                *progress = (nextIndex << 8) - fraction;
                return 0;
            }
            rest = startDistance - distance;
            if (rest < best) {
                best = rest;
                bestProgress = index << 8;
                tries = 0;
            } else {
                tries++;
                if (tries >= 3) {
                    *progress = bestProgress;
                    return -1;
                }
            }
        }
    }
}

s32 func_8002719C(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress) {
    s32 direction = TO_END;
    s32 found;
    s32 other;
    s32 foundProgress;
    s32 otherProgress;

    place->direction = direction;
    found = func_80027298(place, position, distance, cosine, sine, mode, &foundProgress);
    if (found) {
        place->direction = TO_START;
        other = func_80027298(place, position, distance, cosine, sine, mode, &otherProgress);
        if (other >= 0 && (found < 0 || other < found)) {
            found = other;
            foundProgress = otherProgress;
            direction = TO_START;
        }
    }
    place->direction = direction;
    *progress = foundProgress;
    return found;
}

s32 func_80027298(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress) {
    Vector target;
    Vector start;
    Vector end;
    s32 last;
    PathItem *path = place->path;
    s32 oldProgress = place->progress;
    Vector *origin;
    PathPoint *point;
    PathPoint *nextPoint;
    s32 index;
    s32 nextIndex;
    s32 fraction;
    s32 x;
    s32 y;
    s32 z;
    s32 current;
    s32 startDistance;
    s32 endDistance;
    s32 best;
    s32 bestProgress;
    s32 rest;
    s32 tries;

    target.x = position->x >> 8;
    target.y = position->y >> 8;
    target.z = position->z >> 8;
    origin = (Vector *)path->zone->items[1];
    index = oldProgress >> 8;
    last = func_80032EDC(path, PATH_POINTS, 0, 2) - 1;
    point = POINT(path, oldProgress);
    if (index >= last) {
        nextIndex = index;
        nextPoint = point;
    } else {
        nextIndex = index + 1;
        nextPoint = point + 1;
    }
    fraction = oldProgress & 0xFF;
    if (mode & 5) {
        start.x = point->x + origin->x;
        start.z = point->z + origin->z;
        end.x = nextPoint->x + origin->x;
        end.z = nextPoint->z + origin->z;
        x = target.x - (start.x + ((end.x - start.x) * fraction >> 8));
        z = target.z - (start.z + ((end.z - start.z) * fraction >> 8));
        current = ALONG_VIEW(mode, x, z, cosine, sine);
    } else {
        start.y = point->y + origin->y;
        end.y = nextPoint->y + origin->y;
        y = target.y - (start.y + ((end.y - start.y) * fraction >> 8));
        current = -y << 8;
    }
    if (current >= distance) {
        *progress = oldProgress;
        return current - distance;
    }
    best = distance - current;
    bestProgress = oldProgress;
    if (place->direction == TO_END) {
        if (mode & 5) {
            x = target.x - end.x;
            z = target.z - end.z;
            endDistance = ALONG_VIEW(mode, x, z, cosine, sine);
        } else {
            y = target.y - end.y;
            endDistance = -y << 8;
        }
        if (endDistance >= distance) {
            fraction = ((distance - current) << 8) / (endDistance - current);
            *progress = oldProgress + (((nextIndex << 8) - oldProgress) * fraction >> 8);
            return 0;
        }
        rest = distance - endDistance;
        if (rest < best) {
            best = rest;
            bestProgress = nextIndex << 8;
        }
        tries = 0;
        while (1) {
            if (nextIndex == last) {
                *progress = bestProgress;
                return best;
            }
            index = nextIndex;
            startDistance = endDistance;
            nextIndex = index + 1;
            point = POINT(path, nextIndex << 8);
            if (mode & 5) {
                x = target.x - (point->x + origin->x);
                z = target.z - (point->z + origin->z);
                endDistance = ALONG_VIEW(mode, x, z, cosine, sine);
            } else {
                y = target.y - (point->y + origin->y);
                endDistance = -y << 8;
            }
            if (endDistance >= distance) {
                fraction = ((distance - startDistance) << 8) / (endDistance - startDistance);
                *progress = (index << 8) + fraction;
                return 0;
            }
            rest = distance - endDistance;
            if (rest <= best) {
                best = rest;
                bestProgress = nextIndex << 8;
                tries = 0;
            } else {
                tries++;
                if (tries >= 3) {
                    *progress = bestProgress;
                    return -1;
                }
            }
        }
    } else {
        if (mode & 5) {
            x = target.x - start.x;
            z = target.z - start.z;
            startDistance = ALONG_VIEW(mode, x, z, cosine, sine);
        } else {
            y = target.y - start.y;
            startDistance = -y << 8;
        }
        if (startDistance >= distance) {
            fraction = ((distance - current) << 8) / (startDistance - current);
            *progress = oldProgress - ((oldProgress - (index << 8)) * fraction >> 8);
            return 0;
        }
        rest = distance - startDistance;
        if (rest < best) {
            best = rest;
            bestProgress = index << 8;
        }
        tries = 0;
        while (1) {
            nextIndex = index;
            if (index == 0) {
                *progress = bestProgress;
                return best;
            }
            endDistance = startDistance;
            index--;
            point = POINT(path, index << 8);
            if (mode & 5) {
                x = target.x - (point->x + origin->x);
                z = target.z - (point->z + origin->z);
                startDistance = ALONG_VIEW(mode, x, z, cosine, sine);
            } else {
                y = target.y - (point->y + origin->y);
                startDistance = -y << 8;
            }
            if (startDistance >= distance) {
                fraction = ((distance - endDistance) << 8) / (startDistance - endDistance);
                *progress = (nextIndex << 8) - fraction;
                return 0;
            }
            rest = distance - startDistance;
            if (rest < best) {
                best = rest;
                bestProgress = index << 8;
                tries = 0;
            } else {
                tries++;
                if (tries >= 3) {
                    *progress = bestProgress;
                    return -1;
                }
            }
        }
    }
}

void func_80027AB8(Vector *position) {
    CommandRange *height;
    CommandRange *side;
    CommandRange *depth;
    Transform *camera;
    s32 argument;
    s32 distance;
    s32 min;
    s32 max;
    s32 depthMin;
    s32 depthMax;
    s32 x;
    s32 z;
    s32 angle;
    s32 cosine;
    s32 sine;
    s32 offsetX;
    s32 offsetZ;

    height = (CommandRange *)func_80032710(D_80065C90.unk0D8, 0x1E3, D_80065C90.progress, 0, NULL, 0, NULL, 0, NULL);
    if (height) {
        min = height->min;
        max = height->max;
        if (min <= max) {
            distance = position->y - D_80065C90.transform.position.y;
            if (distance < min << 8 || distance > max << 8) {
                argument = height->unk4 << 8;
                func_80027D6C(0, &argument);
            }
        }
    }
    side = (CommandRange *)func_80032710(D_80065C90.unk0D8, 0x1E2, D_80065C90.progress, 0, NULL, 0, NULL, 0, NULL);
    if (side) {
        min = side->min;
        max = side->max;
        if (min > max) {
            side = NULL;
        }
    }
    depth = (CommandRange *)func_80032710(D_80065C90.unk0D8, 0x1E4, D_80065C90.progress, 0, NULL, 0, NULL, 0, NULL);
    if (depth) {
        depthMin = depth->min;
        depthMax = depth->max;
        if (depthMin > depthMax) {
            depth = NULL;
        }
    }
    if (side || depth) {
        camera = &D_80065C90.transform;
        x = position->x - camera->position.x;
        z = position->z - camera->position.z;
        angle = -D_80065C90.unk084.rotation.y;
        cosine = func_8003C364(angle);
        sine = func_8003C2F0(angle);
        offsetX = x >> 8;
        offsetZ = z >> 8;
        x = (offsetZ * sine >> 4) + (offsetX * cosine >> 4);
        z = (offsetX * sine >> 4) - (offsetZ * cosine >> 4);
        if (side && (x < min << 8 || x > max << 8)) {
            argument = side->unk4 << 8;
            func_80027D6C(0, &argument);
        }
        if (depth && (z < depthMin << 8 || z > depthMax << 8)) {
            argument = depth->unk4 << 8;
            func_80027D6C(0, &argument);
        }
    }
}

void func_80027D6C(s32 opcode, s32 *arguments) {
    CameraMessage *message;
    s32 *target;
    s32 count;

    if (D_8005C634.messageCount < MESSAGE_COUNT) {
        switch (opcode) {
        case 0x500:
        case 0x600:
            count = 3;
            break;
        case 0xB00:
            if (D_80068E98.unk0A4 <= 0x100) {
                func_80028A78();
                func_80018A54();
            }
            return;
        case 0x900:
        default:
            count = 1;
            break;
        }
        message = &D_8005C634.messages[D_8005C634.messageCount];
        message->opcode = opcode;
        target = message->arguments;
        while (--count >= 0) {
            *target++ = *arguments++;
        }
        D_8005C634.messageCount++;
    }
}

void func_80027E68(void) {
    CameraMessage *message = D_8005C634.messages;
    s32 i;

    for (i = D_8005C634.messageCount; i > 0; i--, message++) {
        CamProcessMessage(message);
    }
    D_8005C634.messageCount = 0;
}

void CamProcessMessage(CameraMessage *message) {
    BlendInput *input;
    Blend *blend;
    s32 index;

    switch (message->opcode) {
    case 0:
        func_800280A4(message->arguments[0] >> 8);
        break;
    case 0x100:
        if (D_80065C90.unk0FC != message->arguments[0] >> 8) {
            func_8002437C(message->arguments[0] >> 8);
            func_8002513C();
        }
        break;
    case 0x200:
        D_8005C634.unk058 |= message->arguments[0] >> 8;
        break;
    case 0x300:
        D_8005C634.unk058 &= ~(message->arguments[0] >> 8);
        break;
    case 0x400:
        D_8005C634.unk00B = 1;
        break;
    case 0x500:
        index = message->arguments[0];
        input = &D_8005C634.unk05C[index];
        input->unk0 = message->arguments[1];
        input->unk4 = message->arguments[2];
        break;
    case 0x600:
        index = message->arguments[0];
        blend = &D_8005C634.blends[index];
        if (message->arguments[1]) {
            blend->direction = 1;
            D_8005C634.unk05C[index].unk8 = message->arguments[2];
        } else {
            blend->direction = -1;
        }
        blend->speed = 0;
        break;
    case 0x900:
        break;
    case 0xA00:
        D_8005C634.unk00C = (Object *)message->arguments[0];
        break;
    default:
        printf("ERROR CamProcessMessage():  Unknown opcode (%d)\n", message->opcode);
        break;
    }
}

void func_800280A4(s32 flags) {
    PathCommand *command;

    flags &= ~D_8005C634.unk058;
    if (flags) {
        command = (PathCommand *)func_80032710(D_80065C90.path, 0x1A8, LAST_PROGRESS(D_80065C90.path), 0, NULL, 1,
                                               NULL, 0, NULL);
        if (command) {
            for (; command->size; command = NEXT_COMMAND(command)) {
                if (command->flags == flags) {
                    func_800281F8(command, AT_END);
                }
            }
        }
        command = (PathCommand *)func_80032710(D_80065C90.path, 0x1A8, 0, 0, NULL, 1, NULL, 0, NULL);
        if (command) {
            for (; command->size; command = NEXT_COMMAND(command)) {
                if (command->flags == flags) {
                    func_800281F8(command, AT_START);
                }
            }
        }
    }
}

void func_800281F8(PathCommand *command, s32 side) {
    PathNeighbor *neighbor;
    EntryReference *reference;
    Transform *camera;
    Entry *zone;
    PathItem *path;
    s32 mask;

    switch (command->kind) {
    case 4:
        if (D_80065C90.unk0FC != command->unk1) {
            func_8002437C(command->unk1);
            func_8002513C();
        }
        break;
    case 2:
        mask = (u8)command->unk1;
        if (side == AT_START) {
            D_80065C90.unk100 = mask;
        } else {
            D_80065C90.unk104 = mask;
        }
        break;
    case 6:
        D_8005C634.unk00B = 1;
        break;
    case 1:
        if (D_8005C634.mode == 0x40) {
            break;
        }
        D_8005C634.mode = 0x40;
        goto enter;
    case 3:
        if (D_8005C634.mode == 0x20) {
            break;
        }
        D_8005C634.mode = 0x20;
    enter:
        neighbor = NEIGHBORS(D_80065C90.path, side == AT_START ? 0 : D_80065C90.unk0E4) + command->unk1;
        reference = &HEADER(((PathItem *)D_80065C90.path)->zone)->neighbors[neighbor->zoneIndex];
        zone = func_800142B4(reference, OPEN_AND_WAIT, 0);
        path = PATH(zone, neighbor->pathIndex);
        D_8005C634.unk138.zone = *reference;
        D_8005C634.unk138.pathIndex = neighbor->pathIndex;
        if (neighbor->side == AT_START) {
            D_8005C634.unk138.progress = 0;
        } else {
            D_8005C634.unk138.progress = LAST_PROGRESS(path);
        }
        D_8005C634.unk138.direction = side;
        if (command->kind == 3 && command->unk0) {
            camera = &D_80065C90.transform;
            D_8005C634.unk074 = D_8005C634.unk078 = 16;
            D_8005C634.unk07C.x = camera->position.x;
            D_8005C634.unk07C.y = camera->position.y;
            D_8005C634.unk07C.z = camera->position.z;
        }
        if (command->kind == 1) {
            func_80025070(path, D_8005C634.unk138.progress);
        }
        break;
    case 5:
        if (D_8005C634.mode != 0x100) {
            D_8005C634.mode = 0x100;
            D_80065C90.unk0F8 = side;
        }
        break;
    }
}

s32 func_80028484(PathPlace *place, PathPlace *result) {
    PathPlace found[6];

    if (func_800284E8(found, place, 0)) {
        *result = found[0];
        return 1;
    }
    return 0;
}

s32 func_800284E8(PathPlace *found, PathPlace *place, s32 all) {
    PathNeighbor *neighbor;
    Entry *zone;
    PathItem *path;
    s32 count;
    s32 mask;
    s32 bit;
    s32 foundCount;
    s32 i;

    if (place->direction == TO_START) {
        neighbor = FIRST_NEIGHBORS(place->path);
        if (neighbor) {
            count = FIRST_NEIGHBOR_COUNT(place->path);
            mask = all ? 0xFFFF : D_80065C90.unk100;
        } else {
            count = 0;
        }
    } else {
        neighbor = LAST_NEIGHBORS(place->path);
        if (neighbor) {
            count = LAST_NEIGHBOR_COUNT(place->path);
            mask = all ? 0xFFFF : D_80065C90.unk104;
        } else {
            count = 0;
        }
    }
    if (!count) {
        return 0;
    }
    bit = 1;
    for (i = 0, foundCount = 0; i < count; neighbor++, i++, bit <<= 1) {
        if (mask & bit) {
            zone = func_800142B4(&HEADER(place->zone)->neighbors[neighbor->zoneIndex], OPEN_AND_WAIT, 0);
            path = PATH(zone, neighbor->pathIndex);
            found->zone = zone;
            found->path = path;
            if (neighbor->side == AT_START) {
                found->direction = TO_END;
                found->progress = 0;
            } else {
                found->direction = TO_START;
                found->progress = LAST_PROGRESS(path);
            }
            found++;
            foundCount++;
        }
    }
    return foundCount;
}

void func_80028740(PathItem *path, s32 progress, Transform *result, Vector *unknown, s32 unknown2) {
    Transform next;
    Entry *zone;
    Vector *origin;
    PathItem *item;
    PathPoint *point;
    PathPoint *nextPoint;
    PathPointAngles *angles;
    PathPointAngles *nextAngles;
    s32 pointNumber;
    s32 index;
    s32 rest;

    zone = path->zone;
    origin = (Vector *)zone->items[1];
    point = POINT(path, progress);
    if (!point) {
        result->position.x = result->position.y = result->position.z = 0;
        result->rotation.x = result->rotation.y = result->rotation.z = 0;
        if (unknown) {
            unknown->x = unknown->y = unknown->z = 0;
        }
        return;
    }
    if (path == D_80065C90.path) {
        angles = (PathPointAngles *)func_80032710(D_80065C90.unk0D8, PROPERTY_POINTS, 0, (progress >> 8) * 2, NULL, 2,
                                                  NULL, 0, NULL);
    } else {
        index = func_80032DF8(path, PATH_INDEX, 0, 0, NULL, 2, 0);
        item = PATH_ITEM(zone, index, 1);
        angles = (PathPointAngles *)func_80032710(item, PROPERTY_POINTS, 0, (progress >> 8) * 2, NULL, 2, NULL, 0,
                                                  NULL);
    }
    result->position.x = (origin->x + point->x) << 8;
    result->position.y = (origin->y + point->y) << 8;
    result->position.z = (origin->z + point->z) << 8;
    result->rotation.x = angles->rotation.x;
    result->rotation.y = angles->rotation.y;
    result->rotation.z = angles->rotation.z;
    pointNumber = progress >> 8;
    if (unknown) {
        unknown->x = angles->unk6.x;
        unknown->y = angles->unk6.y;
        unknown->z = angles->unk6.z;
    }
    rest = progress & 0xFF;
    if (rest && pointNumber + 1 < func_80032EDC(path, PATH_POINTS, 0, 2)) {
        nextPoint = point + 1;
        next.position.x = (origin->x + nextPoint->x) << 8;
        next.position.y = (origin->y + nextPoint->y) << 8;
        next.position.z = (origin->z + nextPoint->z) << 8;
        nextAngles = angles + 1;
        next.rotation.x = nextAngles->rotation.x;
        next.rotation.y = nextAngles->rotation.y;
        next.rotation.z = nextAngles->rotation.z;
        result->position.x += (next.position.x - result->position.x) * rest >> 8;
        result->position.y += (next.position.y - result->position.y) * rest >> 8;
        result->position.z += (next.position.z - result->position.z) * rest >> 8;
        result->rotation.x = func_80031E10(result->rotation.x, next.rotation.x, rest);
        result->rotation.y = func_80031E10(result->rotation.y, next.rotation.y, rest);
        result->rotation.z = func_80031E10(result->rotation.z, next.rotation.z, rest);
    }
}

s32 func_80028A78(void) {
    Vector *position;
    s32 argument;
    s32 isSudden;

    if (D_80061030.unk014->levelNumber < 8 && !D_80068E98.unk208 && D_80065BC8.controllers[0].held & 0x10
        && D_80065C90.unk1A20.unk378 & 0x400) {
        argument = 0x8000;
        func_80027D6C(0, &argument);
        func_8001E34C(NULL, 0x4300, 0, 0, NULL);
    }
    if (!D_80060A90) {
        return 0;
    }
    if (!(D_80068E98.unk084 & 2)) {
        return 0;
    }
    D_8005C634.unk00B = 0;
    isSudden = 0;
    if (D_80068E98.unk084 & 0x20000) {
        position = &D_80068E98.unk260;
    } else {
        position = &D_80060A90->transform.position;
    }
    func_80027AB8(position);
    func_800256D4();
    func_80027E68();
    D_80068E98.unk0A4 = D_80065C90.unk1A20.unk378 & 0x400 ? 0 : 0x100;
    if (D_8005C634.mode != 0x10) {
        switch (D_8005C634.mode) {
        case 0x20:
            func_80024AD4(position);
            break;
        case 0x40:
            func_80024E80(position);
            isSudden = 1;
            break;
        case 0x100:
            func_80024F54(position);
            isSudden = 1;
            break;
        }
        if (D_8005C634.mode != 0x10) {
            return 1;
        }
    }
    switch (D_80065C90.unk0F0) {
    case 1:
        func_800247DC(position, isSudden);
        break;
    case 2:
        func_80024918(position);
        break;
    case 8:
        func_800233DC(position, isSudden);
        break;
    case 4:
        func_8002444C(position, isSudden);
        break;
    case 0x80:
        func_800246A0(position, isSudden);
        break;
    case 0x200:
        func_80023EBC(position, isSudden);
        break;
    case 0x1000:
        func_80022EB4(position, isSudden);
        break;
    case 0x800:
        func_80024124(position, isSudden);
        break;
    case 0x400:
        func_80023A94(position, isSudden);
        break;
    default:
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
        break;
    }
    return 1;
}
