#include "collision.h"
#include "graphics.h"
#include "level.h"
#include "memory_card.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ANGLE_MASK 0xFFF /* 0x1000 is one turn */
#define SIGNED_ANGLE(angle) ((angle) << 20 >> 20) /* -0x800 to 0x7FF */

#define NO_ZONE ((Entry *)-23)

#define OBJECT_KIND(object) ((object)->stateFlags >> 28)
#define COLLIDER_KIND(collider) ((collider)->kind & 7)
#define AS_TURNED(collider) ((TurnedCollider *)(collider))
#define COLLIDER_BOX(collider) \
    (COLLIDER_KIND(collider) == 1 ? &AS_TURNED(collider)->box : &(collider)->box)

#define IS_LEAF(node) ((node) & 1 || !(node))
#define IS_MODEL(animation) (((ModelAnimation *)(animation))->kind == ANIMATION_MODEL)
#define SCALED(value, scale) (((value) >> 8) * (scale) >> 4)
#define DEFAULT_SIZE(scale) ((scale) * 200 >> 4)

#define HALF_WIDTH 38400

#define WALL_ROWS 32
#define WALL_CENTER 16
#define WALL_CELL(distance) (((distance) << 2) / 0x2000)

#define NO_CELLS 0xFE21FE21 /* 33 to -2, two rows */
#define NO_CELL 12345

#define EXTEND_ROW(ends, value, x) { \
        value = x; \
        if (value < -1) { \
            value = -1; \
        } \
        if (value > WALL_ROWS) { \
            value = WALL_ROWS; \
        } \
        if (value < (ends)[0]) { \
            (ends)[0] = value; \
        } \
        if (value > (ends)[1]) { \
            (ends)[1] = value; \
        } \
    }

#define PROPERTY_TYPE 0x1F
#define PROPERTY_TIMES 0x20
#define PROPERTY_COUNTS 0x40

#define SKIP_ITEMS() { \
    if (item > 0) { \
        if (counts) { \
            i = 0; \
            skipped = 0; \
            do { \
                skipped += *counts++; \
                i++; \
            } while (i < item); \
        } else { \
            skipped = valueCount * item; \
        } \
        skipped += index; \
    } else { \
        skipped = index; \
    } \
    if (skipped) { \
        values += skipped * property->size; \
    } \
}

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define ID(number) ((u32)(number) >> 8)
#define ATTEMPT_BITS(index) ((index) % 8 * 4)
#define ATTEMPTS(level, index) (D_8006C2D8[level][(index) / 8] >> ATTEMPT_BITS(index) & 0xF)

enum {
    FIND_BEFORE,
    FIND_EXACT,
    FIND_ITEM
};

typedef struct {
    s16 x;
    s16 y;
    s16 z;
} ShortVector;

typedef struct {
    u16 nodes[8];
} NodeChildren;

typedef union {
    u32 value;
    NodeChildren *children;
} NodeContent;

typedef struct {
    s32 min;
    s32 max;
    s32 *values;
} ValueRange;

typedef struct {
    Vector position;
    s32 cellSize;
    u8 unk10[0xC];
    u32 walls[1][3];
} WallMap;

/* ISO 9660, numbers are not aligned */
typedef struct {
    u8 unk00;
    char signature[5];
    u8 unk06[0x86];
    u8 pathTable[4];
} VolumeDescriptor;

typedef struct {
    u8 nameLength;
    u8 unk01;
    u8 sector[4];
    u8 parent[2];
    char name[1];
} PathRecord;

typedef struct {
    u8 length;
    u8 unk01;
    u8 sector[4];
    u8 sectorSwapped[4];
    u8 size[4];
    u8 unk0E[0x12];
    u8 nameLength;
    char name[1];
} FileRecord;

typedef struct {
    s32 x;
    s32 z;
} Point;

typedef union {
    s8 edges[12];
    s32 words[3];
} EdgeFlags;

extern s32 D_80060920;
extern s32 D_80060A2C;
extern s32 D_80060A30;
extern DemoFrame *D_80060A60;
extern DemoRecording *D_80060A88;
extern Struct80060AA4 *D_80060AA4;
extern Struct80060AA4 *D_80060AA8;
extern Struct80060AB0 D_80060AB0;
extern Struct80060AA4 *D_80060AB8;
extern s32 D_80060ABC;
extern u16 D_8006AEE8[0x100];
extern Vector D_8006C2C8;

s32 D_8005C7D4[16] = {
    0,
    -256,
    -128,
    -64,
    -48,
    -40,
    -32,
    -26,
    -20,
    -14,
    -8,
    8,
    16,
    24,
    32,
    64
};

u8 D_8005C814[16] = {
    0,
    16,
    30,
    44,
    58,
    72,
    86,
    100,
    112,
    124,
    136,
    148,
    160,
    172,
    184,
    196
};

/* corners of the six faces */
s32 D_8005C824[6][4] = {
    {5, 6, 7, 4},
    {6, 2, 3, 7},
    {2, 1, 0, 3},
    {1, 5, 4, 0},
    {1, 2, 6, 5},
    {4, 7, 3, 0}
};

/* round area around a wall */
u32 D_8005C884[WALL_ROWS] = {
    0x000FF000,
    0x003FFC00,
    0x00FFFF00,
    0x01FFFF80,
    0x03FFFFC0,
    0x07FFFFE0,
    0x0FFFFFF0,
    0x1FFFFFF8,
    0x3FFFFFFC,
    0x3FFFFFFC,
    0x7FFFFFFE,
    0x7FFFFFFE,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0xFFFFFFFF,
    0x7FFFFFFE,
    0x7FFFFFFE,
    0x3FFFFFFC,
    0x3FFFFFFC,
    0x1FFFFFF8,
    0x0FFFFFF0,
    0x07FFFFE0,
    0x03FFFFC0,
    0x01FFFF80,
    0x00FFFF00,
    0x003FFC00,
    0x000FF000
};

/* edges of the six faces */
s8 D_8005C904[6][4] = {
    {0, 1, 2, 10},
    {3, 4, 5, 1},
    {6, 7, 8, 4},
    {9, 10, 11, 7},
    {6, 3, 0, 9},
    {2, 5, 8, 11}
};

s32 D_800609C0 = 62500;
u32 D_800609D4 = 1;
u32 D_800609D8 = 1;
s32 D_80060AC8;
u32 *D_80060AD8;
u32 *D_80060ADC;
u32 *D_80060AE0;

u32 func_800120AC(char *text);
char func_80012224(s32 digit);
s32 func_800122E4(Level *level, s32 kind);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
void func_80014650(u32 *used);
void func_80014788(u32 *used);
void func_80015798(void);
void func_800165F8(DrawBuffer *buffer);
void func_80018DD4(Vector *vector, MATRIX *matrix, Vector *result);
Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded);
void func_8001AC74(void);
void func_8001AE64(Entry *zone, s32 unknown);
s32 func_8001B328(Object *object, Box *box, Object *other, Box *otherBox);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E34C(Object *sender, s32 event, s32 unknown, s32 count, s32 *arguments);
s32 func_8001FD08(s32 value, s32 target, s32 step);
void func_8001FFF0(Vector *point, Vector *position, Vector *rotation, Vector *scale, s32 unknown, Vector *result);
void func_80020F04(s32 levelNumber);
void func_8002157C(Entry *zone);
void func_800215E8(Entry *zone, PathItem *path, s32 progress, s32 flags);
void func_80026038(void);
void func_80027D6C(s32 unknown, s32 *arguments);
u32 func_80028ED8(ZoneSpace *space, u16 node, Area *area, Vector *position, Vector *step, s32 level);
void func_8002AF70(Object *object, ZoneQuery *query, s32 *position, s32 *move);
s32 func_8002B9A4(Collider *collider, Box *box, s32 isTop, s32 isInside, s32 best, s32 limit, Vector *downhill);
void func_8002CEA8(Object *object, ZoneQuery *query, s32 *position, s32 *step, s32 *result);
void func_8002D85C(void);
void func_8002E4F0(Vector *position, Vector *next, Object *object, ZoneQuery *query, s32 isFirst);
void func_8002EC2C(Vector *position, Vector *next, Object *object, ZoneQuery *query);
s32 func_8002F0F8(Vector *position, s32 x, s32 z, s32 *foundX, s32 *foundZ, Object *object, s32 tries);
void func_8002F678(Vector *position, s32 unknown, s32 unknown2);
void func_8002FCA0(s32 mode);
void func_8002FDC4(s32 isNew);
s32 func_80030AD8(s32 y, Vector *corners, Vector *lines);
s32 func_80030F88(s32 x, s32 z, Vector *corners);
s32 func_8003116C(Point *point, Point *corners);
void func_8003148C(Box *result, Box *box, MATRIX *matrix, Vector *position);
s32 func_80031868(Entry *zone, Vector *position);
s32 func_8003191C(Box *a, Box *b);
s32 func_800319B8(Box *inner, Box *outer);
s32 func_80031CF0(Vector *a, Vector *b);
s32 func_80031FB4(Box *box, Area *area);
void func_80032154(s32 seed);
s32 func_80032160(s32 limit);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
Struct80060AA4 *func_80039E3C(Struct80060AA4 *source, Struct80060AA4 *unknown, Struct80060AA4 *target);
Struct80060AA4 *func_8003A234(Struct80060AA4 *source, Struct80060AA4 *unknown, Struct80060AA4 *target);
void func_8003A928(void *source, void *destination, s32 count);
s32 func_8003AF78(ZoneSpace *space, Box *box, QueryResult *results, s32 count);
void func_8003B874(ZoneQuery *query, Box *nodesBox, s32 unknown, s32 maxY, s32 minY, s32 topY, s32 x, s32 z);
void func_8003BBF0(s32 x, s32 z);
void func_8003BD18(Object *object, ZoneQuery *query, Box *nodesBox, Box *box, s32 limit, QuerySummary *summary,
                   s32 missing, NodeCallback *callback);
s32 func_8003C04C(Object *object, ZoneQuery *query, Box *nodesBox, Box *box, s32 *nodesY, s32 missing, s32 unknown);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
u32 func_8003C990(ZoneSpace *space, Vector *position, s32 flags);
s32 func_8003D9DC(u32 value); /* square root */
void func_8003F520(Vector *points, Vector *results, MATRIX *matrix, Vector *position, s32 count, s32 unknown);
void func_8004F724(s32 distance);
long ratan2(long y, long x);

Entry *func_80028D8C(Entry *zone, Vector *position) {
    ZoneHeader *header = (ZoneHeader *)zone->items[0];
    Entry *neighbor;
    s32 i;

    for (i = header->neighborCount - 1; i >= 0; i--) {
        if (header->neighborFlags[i] & 4) {
            neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
            if (func_80031868(neighbor, position)) {
                return neighbor;
            }
        }
    }
    if (zone != D_80065C90.zone) {
        header = (ZoneHeader *)D_80065C90.zone->items[0];
        for (i = header->neighborCount - 1; i >= 0; i--) {
            if (header->neighborFlags[i] & 4) {
                neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                if (func_80031868(neighbor, position)) {
                    return neighbor;
                }
            }
        }
    }
    return NO_ZONE;
}

u32 func_80028ED8(ZoneSpace *space, u16 node, Area *area, Vector *position, Vector *step, s32 level) {
    NodeContent content;

    if (IS_LEAF(node)) {
        content.value = node;
    } else {
        content.children = (NodeChildren *)((u32)space + node);
    }

    if (IS_LEAF(node)) {
        Vector side;
        s32 best;
        s32 time;
        s32 axis;

        best = 0x7FFFFFFF;
        if (!content.value) {
            if (step->x > 0) {
                side.x = area->position.x + area->size.x;
            } else {
                side.x = area->position.x;
            }
            if (step->y > 0) {
                side.y = area->position.y + area->size.y;
            } else {
                side.y = area->position.y;
            }
            if (step->z > 0) {
                side.z = area->position.z + area->size.z;
            } else {
                side.z = area->position.z;
            }
            if (step->x) {
                time = ((side.x - position->x) << 8) / step->x;
                if (time < best) {
                    best = time;
                }
            }
            if (step->y) {
                time = ((side.y - position->y) << 8) / step->y;
                if (time < best) {
                    best = time;
                }
            }
            if (step->z) {
                time = ((side.z - position->z) << 8) / step->z;
                if (time < best) {
                    best = time;
                }
            }
            best += 0x100;
            position->x += best * step->x >> 8;
            position->y += best * step->y >> 8;
            position->z += best * step->z >> 8;
        } else {
            if (step->x < 0) {
                side.x = area->position.x + area->size.x;
            } else {
                side.x = area->position.x;
            }
            if (step->y < 0) {
                side.y = area->position.y + area->size.y;
            } else {
                side.y = area->position.y;
            }
            if (step->z < 0) {
                side.z = area->position.z + area->size.z;
            } else {
                side.z = area->position.z;
            }
            best = 0x80000000;
            if (step->x) {
                time = ((side.x - (position->x - step->x)) << 8) / step->x;
                if (time > best) {
                    best = time;
                    axis = 0;
                }
            }
            if (step->z) {
                time = ((side.z - (position->z - step->z)) << 8) / step->z;
                if (time > best || ABS(step->z) > ABS(step->x)) {
                    best = time;
                    axis = 2;
                }
            }
            if (step->y) {
                time = ((side.y - (position->y - step->y)) << 8) / step->y;
                if (time > best || (axis == 0 && ABS(step->y) > ABS(step->x))
                    || (axis == 2 && ABS(step->y) > ABS(step->z))) {
                    axis = 1;
                }
            }
            switch (axis) {
            case 0:
                step->x = -step->x;
                position->x = side.x;
                break;
            case 1:
                step->y = -step->y;
                position->y = side.y;
                break;
            case 2:
                step->z = -step->z;
                position->z = side.z;
                break;
            }
        }
        return content.value;
    } else {
        Vector isSplit;
        Area child;
        s32 index;
        s32 x;
        s32 y;
        s32 z;
        u32 result;

        isSplit.x = level < space->depthX;
        if (isSplit.x) {
            child.size.x = area->size.x / 2;
        } else {
            child.size.x = area->size.x;
        }
        isSplit.y = level < space->depthY;
        if (isSplit.y) {
            child.size.y = area->size.y / 2;
        } else {
            child.size.y = area->size.y;
        }
        isSplit.z = level < space->depthZ;
        if (isSplit.z) {
            child.size.z = area->size.z / 2;
        } else {
            child.size.z = area->size.z;
        }
        index = 0;
        for (x = 0; x < (isSplit.x ? 2 : 1); x++) {
            for (y = 0; y < (isSplit.y ? 2 : 1); y++) {
                for (z = 0; z < (isSplit.z ? 2 : 1); z++, index++) {
                    child.position.x = area->position.x + (x ? child.size.x : 0);
                    child.position.y = area->position.y + (y ? child.size.y : 0);
                    child.position.z = area->position.z + (z ? child.size.z : 0);
                    if (child.position.x < position->x && child.position.y < position->y
                        && child.position.z < position->z && child.position.x + child.size.x >= position->x
                        && child.position.y + child.size.y >= position->y
                        && child.position.z + child.size.z >= position->z) {
                        result = func_80028ED8(space, content.children->nodes[index], &child, position, step,
                                               level + 1);
                        if (result) {
                            return result;
                        }
                    }
                }
            }
        }
    }
}

/* node, object or 5 */
u32 func_800296F8(Vector *position, Vector *step) {
    Vector start;
    Box box;
    Area area;
    s32 isKind8 = 0;
    s32 lowest = D_80060A90->transform.position.y;
    ZoneHeader *header = (ZoneHeader *)D_80065C90.zone->items[0];
    ZoneSpace *space;
    Collider *collider;
    Object *object;
    Entry *neighbor;
    u32 node = 0;
    s32 steps = 0;
    s32 i;

    if (step->x == 0 && step->y == 0 && step->z == 0) {
        return 0;
    }
    if (OBJECT_KIND(D_80060A90) == 8) {
        isKind8 = 1;
        if (((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x800) {
            lowest -= 3072000;
        }
    }
    do {
        start = *position;
        if (D_80068E98.colliderCount > 0) {
            box.min.x = position->x - 20000;
            box.max.x = position->x + 20000;
            box.min.z = position->z - 20000;
            box.max.z = position->z + 20000;
            box.min.y = position->y - 20000;
            box.max.y = position->y + 20000;
            for (i = 0; i < D_80068E98.colliderCount; i++) {
                collider = D_80068E98.colliders[i];
                if (COLLIDER_KIND(collider) == 0) {
                    object = collider->object;
                    if (object->statusB & 0x10 && !(object->stateFlags & 0x800000) && func_8003191C(&box, &collider->box)) {
                        return (u32)object;
                    }
                }
            }
        }
        if (isKind8 && position->z > D_80060A90->transform.position.z && position->y > lowest) {
            if (++steps > 80) {
                return 5;
            }
            position->x += step->x;
            position->y += step->y;
            position->z += step->z;
        } else {
            for (i = 0; i < header->neighborCount; i++) {
                if (header->neighborFlags[i] & 4) {
                    neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                    if (func_80031868(neighbor, position)) {
                        space = (ZoneSpace *)neighbor->items[1];
                        area.position.x = space->area.position.x << 8;
                        area.position.y = space->area.position.y << 8;
                        area.position.z = space->area.position.z << 8;
                        area.size.x = space->area.size.x << 8;
                        area.size.y = space->area.size.y << 8;
                        area.size.z = space->area.size.z << 8;
                        node = func_80028ED8(space, space->root, &area, position, step, 0);
                        if (position->x == start.x && position->y == start.y && position->z == start.z) {
                            return 0;
                        }
                        steps = 0;
                        break;
                    }
                }
            }
            if (i == header->neighborCount) {
                if (++steps > 40) {
                    return 5;
                }
                position->x += step->x;
                position->y += step->y;
                position->z += step->z;
            }
        }
    } while (!node);
    return node;
}

void func_80029B10(Object *object, s32 index, s32 value) {
    if (object->statusB & 0x4000000) {
        if (index >= 0) {
            object->unk118 = D_8005C7D4[index] + 0x20;
        } else {
            object->unk118 = value + 0x20;
        }
    }
}

void func_80029B5C(s32 effect, s32 *value) {
    if (effect < 0x30 || effect > 0x3F) {
        *value = 0;
        return;
    }
    *value = 0;
    switch (effect) {
    case 0x30 ... 0x3F:
        *value = 0x1000 - D_8005C814[effect - 0x30] * 20;
        break;
    default:
        *value = 0;
        break;
    }
}

void func_80029BBC(Object *object, s32 effect, s32 isSmooth) {
    ObjectUnk020 *part = &object->unk020;
    s32 value;

    func_80029B5C(effect, &value);
    if (!isSmooth) {
        part->unk02 = value;
    } else {
        part->unk02 = func_8001FD08(part->unk02, value, 0x100);
    }
}

/* Returns a node or an object */
u32 func_80029C1C(Object *object, Vector *position) {
    u32 found = 0;
    Vector start = *position;
    ZoneHeader *header = (ZoneHeader *)D_80065C90.zone->items[0];
    Box box;
    Collider *collider;
    Object *highestObject;
    Object *other;
    Entry *neighbor;
    s32 highest;
    s32 top;
    s32 i;

    do {
        for (i = 0; i < header->neighborCount; i++) {
            if (header->neighborFlags[i] & 4) {
                neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                if (func_80031868(neighbor, position)) {
                    found = func_8003C990((ZoneSpace *)neighbor->items[1], position, 9);
                    break;
                }
            }
        }
        if (i == header->neighborCount) {
            found = 0;
            break;
        }
    } while (!found);
    if (D_80068E98.colliderCount > 0) {
        highest = LOWEST;
        highestObject = NULL;
        box.min.x = start.x - 20000;
        box.max.x = start.x + 20000;
        box.min.z = start.z - 20000;
        box.max.z = start.z + 20000;
        box.min.y = box.max.y = start.y;
        for (i = 0; i < D_80068E98.colliderCount; i++) {
            collider = D_80068E98.colliders[i];
            other = collider->object;
            if (other->statusB & 0x20000) {
                top = func_8002B9A4(collider, &box, 1, 0, highest, start.y, NULL);
                if (top != LOWEST) {
                    highestObject = other;
                    highest = top;
                }
            }
        }
        if (highestObject && (!found || highest >= position->y)) {
            position->y = highest;
            found = (u32)highestObject;
        }
    }
    return found;
}

u32 func_80029E40(Object *object, Vector *position) {
    s32 highest = LOWEST;
    u32 found = 0;
    Object *highestObject = NULL;
    s32 isObject = 0;
    Area area;
    Vector start;
    ZoneHeader *header;
    Collider *collider;
    Object *other;
    Entry *neighbor;
    ZoneSpace *space;
    Box *box;
    s32 top;
    s32 value;
    s32 i;

    if (!(object->statusB & 0x4000000)) {
        return 0;
    }
    header = (ZoneHeader *)D_80065C90.zone->items[0];
    start = *position;
    do {
        for (i = 0; i < header->neighborCount; i++) {
            if (header->neighborFlags[i] & 4) {
                neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                if (func_80031868(neighbor, position)) {
                    space = (ZoneSpace *)neighbor->items[1];
                    area.position.x = space->area.position.x << 8;
                    area.position.y = space->area.position.y << 8;
                    area.position.z = space->area.position.z << 8;
                    area.size.x = space->area.size.x << 8;
                    area.size.y = space->area.size.y << 8;
                    area.size.z = space->area.size.z << 8;
                    found = func_8003C990(space, position, 1);
                    break;
                }
            }
        }
        if (i == header->neighborCount) {
            found = 0;
            break;
        }
    } while (!found);
    if (D_80068E98.colliderCount > 0) {
        for (i = 0; i < D_80068E98.colliderCount; i++) {
            collider = D_80068E98.colliders[i];
            other = collider->object;
            if ((other->statusB & 0x40020000) == 0x20000) {
                box = COLLIDER_BOX(collider);
                top = box->max.y;
                if (start.x >= box->min.x - 35000 && start.x <= box->max.x + 35000 && start.z >= box->min.z - 35000
                    && start.z <= box->max.z + 35000) {
                    if (position->y <= top && position->y >= box->min.y && start.y >= (top + box->min.y) / 2) {
                        found = (u32)other;
                        position->y = top;
                        isObject = 1;
                        goto done;
                    }
                    if (top > highest && start.y >= (top + box->min.y) / 2) {
                        highestObject = other;
                        highest = top;
                    }
                }
            }
        }
        if (highestObject && (!found || highest >= position->y)) {
            position->y = highest;
            found = (u32)highestObject;
            isObject = 1;
        }
    }
done:
    if (found) {
        if (isObject) {
            value = ((Object *)found)->unk118;
            func_80029B10(object->parent, -1, value);
        } else {
            func_80029B10(object->parent, (found & 0x3C00) >> 10, -1);
        }
    } else {
        value = ((ZoneHeader *)object->parent->zone->items[0])->settings.unk0C;
        if (value) {
            func_80029B10(object->parent, -1, value);
        } else {
            func_80029B10(object->parent, 0, -1);
        }
    }
    return found;
}

u32 func_8002A22C(Object *object, Vector *source, s32 flags, s32 isSmooth) {
    s32 highest = LOWEST;
    u32 found = 0;
    Object *highestObject = NULL;
    s32 isObject = 0;
    Area area;
    Vector start;
    Vector raised;
    Vector *position;
    ZoneHeader *header;
    Collider *collider;
    Object *other;
    Entry *neighbor;
    ZoneSpace *space;
    Box *box;
    s32 side;
    s32 effect;
    s32 i;

    if (!(object->statusB & 0x4000000) || (flags & 4 && !(object->parent->statusB & 0x4000000))) {
        return 0;
    }
    raised = *source;
    position = &raised;
    position->y += 25000;
    header = (ZoneHeader *)D_80065C90.zone->items[0];
    start = *position;
    do {
        for (i = 0; i < header->neighborCount; i++) {
            if (header->neighborFlags[i] & 4) {
                neighbor = func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0);
                if (func_80031868(neighbor, position)) {
                    space = (ZoneSpace *)neighbor->items[1];
                    area.position.x = space->area.position.x << 8;
                    area.position.y = space->area.position.y << 8;
                    area.position.z = space->area.position.z << 8;
                    area.size.x = space->area.size.x << 8;
                    area.size.y = space->area.size.y << 8;
                    area.size.z = space->area.size.z << 8;
                    found = func_8003C990(space, position, flags & 3);
                    break;
                }
            }
        }
        if (i == header->neighborCount) {
            found = 0;
            break;
        }
    } while (!found);
    if (D_80068E98.colliderCount > 0) {
        for (i = 0; i < D_80068E98.colliderCount; i++) {
            collider = D_80068E98.colliders[i];
            other = collider->object;
            if (other != object && other->unk138 != 0xFFFF) {
                box = COLLIDER_BOX(collider);
                if (flags & 1) {
                    side = box->max.y;
                    if (start.x >= box->min.x && start.x <= box->max.x && start.z >= box->min.z && start.z <= box->max.z) {
                        if (position->y <= side && position->y >= box->min.y) {
                            found = (u32)other;
                            position->y = box->min.y;
                            isObject = 1;
                            goto done;
                        }
                        if (side > highest && start.y >= side) {
                            highestObject = other;
                            highest = side;
                        }
                    }
                } else if (flags & 2) {
                    side = box->max.z;
                    if (start.x >= box->min.x && start.x <= box->max.x && start.y >= box->min.y && start.y <= box->max.y) {
                        if (position->z <= side && position->z >= box->min.z) {
                            found = (u32)other;
                            position->z = box->min.z;
                            isObject = 1;
                            goto done;
                        }
                        if (side > highest && start.z >= side) {
                            highestObject = other;
                            highest = side;
                        }
                    }
                }
            }
        }
        if (highestObject) {
            if (flags & 1) {
                if (!found || highest >= position->y) {
                    position->y = highest;
                    found = (u32)highestObject;
                    isObject = 1;
                }
            } else if (flags & 2) {
                if (!found || highest >= position->z) {
                    position->z = highest;
                    found = (u32)highestObject;
                    isObject = 1;
                }
            }
        }
    }
done:
    effect = -1;
    if (found) {
        if (isObject) {
            effect = ((Object *)found)->unk138;
            if (effect < 0) {
                effect = -effect;
                isSmooth = 0;
            }
        } else {
            effect = NODE_EFFECT(found);
            if (effect < 0x30 || effect > 0x3F) {
                effect = -1;
            }
        }
    }
    func_80029BBC(object, effect, isSmooth);
    if (flags & 4) {
        func_80029BBC(object->parent, effect, isSmooth);
    }
    return found;
}

void func_8002A728(Object *object) {
    void *properties = object->properties;
    u32 node;
    s32 effect;

    if (properties) {
        node = func_80032DF8(properties, 0xF2, 0, 0, NULL, 2, 0);
        if ((u16)node != 0xFFFF) {
            effect = NODE_EFFECT(node);
            if (effect < 0x30 || effect > 0x3F) {
                effect = -1;
            }
            func_80029BBC(object, effect, 0);
        }
    }
}

s32 func_8002A7A8(Vector *position, Object *object, ZoneQuery *query) {
    ZoneHeader *header;
    ZoneSpace *space;
    s32 i;

    query->resultCount = 0;
    query->once = 1;
    query->nodesBox.min.x = position->x - 76800;
    query->nodesBox.min.y = position->y + object->body->box.max.y / 2 - 153600;
    query->nodesBox.min.z = position->z - 76800;
    query->nodesBox.max.x = position->x + 76800;
    query->nodesBox.max.y = position->y + object->body->box.max.y / 2 + 153600;
    query->nodesBox.max.z = position->z + 76800;
    header = (ZoneHeader *)D_80065C90.zone->items[0];
    for (i = 0; i < header->neighborCount; i++) {
        if (header->neighborFlags[i] & 4) {
            space = (ZoneSpace *)func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0)->items[1];
            if (func_80031FB4(&query->nodesBox, &space->area)) {
                query->resultCount = func_8003AF78(space, &query->nodesBox, &query->results[query->resultCount], query->resultCount);
            }
        }
    }
    query->results[query->resultCount].node = 0xFFFF;
    return query->resultCount;
}

s32 func_8002A950(Object *object, ZoneQuery *query) {
    return func_8002A7A8(&object->transform.position, object, query);
}

s32 func_8002A97C(void) {
    D_80060AB8 = D_80060AA4 = malloc(sizeof(Struct80060AA4));
    if (D_80060AB8 == NULL) {
        return NO_MEMORY;
    }
    D_80060AB8->unk02 = 0;
    D_80060AA8 = malloc(sizeof(Struct80060AA4));
    if (D_80060AA8 == NULL) {
        return NO_MEMORY;
    }
    D_80060AA8->unk02 = 0;
    return DONE;
}

s32 func_8002A9DC(void) {
    free(D_80060AB8);
    free(D_80060AA8);
    return DONE;
}

Struct80060AA4 *func_8002AA14(Struct80060AA4 *source, Struct80060AA4 *unknown, Struct80060AA4 *target, s32 unknown2) {
    if (!(source->unk02 & 1)) {
        func_8003A928(source->items, target->items, source->count);
        target->count = source->count;
        return target;
    }
    if (!unknown2) {
        func_8003A234(source, unknown, target);
        return target;
    }
    func_80039E3C(source, unknown, target);
    return target;
}

void func_8002AA94(Object *object, Vector *velocity, ZoneQuery *query) {
    Vector *position;
    Vector next;
    Vector move;
    s32 argument;
    s32 amount;
    s32 unknown;
    s32 angle;
    s32 movedAngle;
    s32 difference;
    s32 speed;
    s32 levelNumber;

    if (!object) {
        D_80060AC8 = 0;
        return;
    }
    object->body->floor = NULL;
    levelNumber = D_80061030.unk014->levelNumber;
    if ((levelNumber == 10 || levelNumber == 17) && object->stateFlags & 0x2000000) {
        D_800609C0 = 162500;
    } else {
        D_800609C0 = 62500;
    }
    position = &object->transform.position;
    next.x = position->x;
    next.y = position->y;
    next.z = position->z;
    move.x = velocity->x;
    move.y = velocity->y;
    move.z = velocity->z;
    if (D_80060AC8 && ABS(D_8006C2C8.x - velocity->x) < 10 && ABS(D_8006C2C8.y - velocity->y) < 10
        && ABS(D_8006C2C8.z - velocity->z) < 10) {
        move.x = move.z = 0;
    }
    func_8002AF70(object, query, &next.x, &move.x);
    if (!D_80060AC8 && (velocity->x || velocity->z) && ABS(position->x - next.x) < 2 && ABS(position->y - next.y) < 2
        && ABS(position->z - next.z) < 2) {
        D_8006C2C8.x = velocity->x;
        D_8006C2C8.y = velocity->y;
        D_8006C2C8.z = velocity->z;
        D_80060AC8 = 1;
    } else {
        D_80060AC8 = 0;
    }
    if ((move.x || move.z) && object->statusA & 0x100) {
        angle = ratan2(velocity->x, velocity->z) & ANGLE_MASK;
        movedAngle = ratan2(next.x - position->x, next.z - position->z) & ANGLE_MASK;
        speed = func_80031CF0(position, &next) * 30;
        difference = SIGNED_ANGLE(angle - movedAngle);
        if (ABS(difference) > 0x3F4) {
            speed = 0;
        }
        object->velocity.x = (func_8003C2F0(movedAngle) >> 4) * speed >> 8;
        object->velocity.z = (func_8003C364(movedAngle) >> 4) * speed >> 8;
    }
    position->x = next.x;
    position->y = next.y;
    position->z = next.z;
    if (object->statusA & 0x400) {
        if (object->event > 0x3FFFF) {
            if (object->event > 0x40024) {
                argument = (object->event - 0x40024) << 8;
                unknown = 0x100;
            } else {
                argument = 0x100 << (object->event - 0x4001D);
                unknown = 0;
            }
            func_80027D6C(unknown, &argument);
        } else {
            amount = 0x6400;
            switch (object->event) {
            case 0x900:
                if (!(object->statusA & 1)) {
                    func_8001DB38(NULL, object, object->event, 1, &amount);
                }
                break;
            case 0x3000:
            case 0x3100:
                func_8001E34C(NULL, object->event, 0, 0, NULL);
                break;
            case 0x1F00:
            default:
                func_8001DB38(NULL, object, object->event, 1, &amount);
                break;
            }
        }
    }
}

void func_8002AF70(Object *object, ZoneQuery *query, s32 *position, s32 *move) {
    s32 part[3];
    s32 next[3];
    s32 done[3];
    s32 moved;
    s32 fraction;
    s32 target;
    s32 stepsX;
    s32 stepsY;
    s32 stepsZ;
    s32 steps;
    s32 step;
    s32 i;

    query->unk1050 = 0;
    stepsX = ABS(move[0]) / 25600;
    stepsZ = ABS(move[2]) / 25600;
    stepsY = ABS(move[1]) / 153600;
    steps = stepsX;
    if (steps < stepsY) {
        steps = stepsY;
    }
    if (steps < stepsZ) {
        steps = stepsZ;
    }
    steps++;
    for (i = 0; i < 3; i++) {
        done[i] = 0;
    }
    for (step = 1; step <= steps; step++) {
        moved = 0;
        fraction = (step << 8) / steps;
        for (i = 0; i < 3; i++) {
            target = move[i] * fraction >> 8;
            part[i] = target - done[i];
            moved |= part[i];
            done[i] = target;
        }
        if (moved) {
            func_8002CEA8(object, query, position, part, next);
            for (i = 0; i < 3; i++) {
                position[i] = next[i];
            }
        }
    }
}

s32 func_8002B1CC(Object *object, u32 node) {
    s32 kind = NODE_KIND(node);

    switch (NODE_EFFECT(node)) {
    case 1:
        object->statusA |= 0x400;
        object->event = 0x700;
        break;
    case 2:
        object->statusA |= 0x400;
        object->event = 0xC00;
        break;
    case 5:
        object->statusA |= 0x400;
        object->event = 0x1E00;
        break;
    case 4:
        object->statusA |= 0x400;
        object->event = 0x1F00;
        break;
    case 3:
        object->statusA |= 0x400;
        object->event = 0x2100;
        break;
    case 12:
        object->statusA |= 0x400;
        object->event = 0x2300;
        break;
    case 11:
        object->statusA |= 0x400;
        object->event = 0x900;
        return 1;
    case 6:
        object->statusA |= 0x400;
        object->event = 0xD00;
        break;
    case 13:
        object->statusA |= 0x400;
        object->event = 0x3300;
        break;
    case 18:
        object->statusA |= 0x400;
        object->event = 0x2100;
        break;
    case 14:
        if (OBJECT_KIND(object) == 14) {
            object->statusA |= 0x400;
        } else {
            object->statusA |= 0x2000400;
        }
        object->event = 0x3500;
        break;
    case 15:
        object->statusA |= 0x4000000;
        break;
    case 7:
    case 8:
    case 9:
    case 10:
        object->statusA |= 0x2000;
        object->event = 0x1200;
        break;
    case 27:
        object->statusA |= 0x400;
        object->event = 0x3000;
        break;
    case 28:
        object->statusA |= 0x400;
        object->event = 0x3100;
        break;
    case 29:
    case 30:
    case 31:
    case 32:
    case 33:
    case 34:
    case 35:
    case 36:
    case 37:
    case 38:
        object->statusA |= 0x400;
        object->event = NODE_EFFECT(node) + 0x40000;
        break;
    }
    if (kind == 4) {
        object->statusA |= 0x400;
        object->event = 0x900;
        return 1;
    }
    if (kind == 6) {
        object->statusA |= 0x400;
        object->event = 0x4000;
        return 0;
    }
    if (kind == 5 || kind == 3) {
        return 1;
    }
    return 0;
}

void func_8002B394(Object *object, Vector *position, Vector *next, ZoneQuery *query, s32 divisor, QuerySummary *summary) {
    Box *box = &query->colliderBox;
    s32 limit = next->y + D_800609C0;
    s32 fall = position->y - next->y;

    if (fall > 0) {
        limit += fall;
    }
    box->min.x = next->x + -HALF_WIDTH / divisor + 3200;
    box->min.y = next->y - 19200;
    box->min.z = next->z + -HALF_WIDTH / divisor + 3200;
    box->max.x = next->x + HALF_WIDTH / divisor - 3200;
    box->max.y = next->y + object->body->box.max.y;
    box->max.z = next->z + HALF_WIDTH / divisor - 3200;
    func_8003BD18(object, query, &query->nodesBox, box, limit, summary, LOWEST, func_8002B1CC);
}

s32 func_8002B4E8(Object *object, Vector *position, Vector *next, ZoneQuery *query) {
    s32 limit;
    s32 result;
    s32 highest;
    s32 fall;
    s32 colliderLimit;
    s32 top;
    Box *box;
    Collider *collider;
    Collider *last;
    Object *other;
    s32 i;

    if (D_80068E98.colliderCount == 0) {
        return LOWEST;
    }
    result = LOWEST;
    highest = LOWEST;
    limit = next->y + 62500;
    fall = position->y - next->y;
    if (fall > 0) {
        limit += fall;
    }
    box = &query->colliderBox;
    box->min.x = next->x - 19200;
    box->min.y = next->y;
    box->min.z = next->z - 19200;
    box->max.x = next->x + 19200;
    box->max.y = next->y + object->body->box.max.y;
    box->max.z = next->z + 19200;
    query->unk1050 += 0x10;
    last = NULL;
    for (i = 0; i < D_80068E98.colliderCount; i++) {
        collider = D_80068E98.colliders[i];
        other = collider->object;
        colliderLimit = (other->statusB & 0x400000) == 1 ? LOWEST : limit;
        top = func_8002B9A4(collider, box, 1, 1, highest, colliderLimit, other->statusB & 0x200 ? &other->unk09C : NULL);
        if (top != LOWEST) {
            if (other->statusB & 0x20000) {
                if (!(((object->stateFlags & 0x10 || object->unk108 == 5)
                       && ((((ProgramHeader *)other->program->items[0])->unk04 == 0x300 && !(other->statusC & 0x412))
                           || other->stateFlags & 0x20))
                      || object->stateFlags & 0x4000)
                    || other->stateFlags & 0x4000) {
                    if ((object->stateFlags & 0x280000) != 0x80000 || other->statusC & 0x80000
                        || (object->stateFlags & 8 ? other->stateFlags & 0x4000000 : other->stateFlags & 0x80)) {
                        other->statusA |= 0x4000;
                        result = top + 1;
                        highest = top;
                        object->body->floor = other;
                    }
                }
            }
            last = collider;
            query->unk1050 += 0x1000;
        }
    }
    if (last) {
        func_8001B328(object, box, last->object, COLLIDER_KIND(last) == 0 ? &last->box : NULL);
    }
    return result;
}

s32 func_8002B838(Object *object, Vector *position, ZoneQuery *query) {
    Box *box = &query->colliderBox;
    Collider *collider;
    Object *other;
    s32 i;

    if (D_80068E98.colliderCount == 0) {
        return 0;
    }
    box->min.x = position->x + object->body->box.min.x;
    box->min.y = position->y;
    box->min.z = position->z + object->body->box.min.z;
    box->max.x = position->x + object->body->box.max.x;
    box->max.y = position->y + object->body->box.max.y;
    box->max.z = position->z + object->body->box.max.z;
    for (i = 0; i < D_80068E98.colliderCount; i++) {
        collider = D_80068E98.colliders[i];
        other = collider->object;
        if (func_8003191C(box, &collider->box)) {
            func_8001B328(object, box, other, COLLIDER_KIND(collider) == 0 ? &collider->box : NULL);
        }
    }
    return 0;
}

s32 func_8002B9A4(Collider *collider, Box *box, s32 isTop, s32 isInside, s32 best, s32 limit, Vector *downhill) {
    Vector corners[8];
    Vector *face[4];
    Vector faceCorners[4];
    Point outline[4];
    Point point;
    Vector *corner;
    Vector *next;
    Vector *previous;
    Point *outlinePoint;
    s32 *indexes;
    s32 margin;
    s32 distanceX;
    s32 distanceZ;
    s32 cross;
    s32 centerX;
    s32 centerY;
    s32 centerZ;
    s32 lowest;
    s32 lowestIndex;
    s32 y;
    s32 i;
    s32 j;

    switch (COLLIDER_KIND(collider)) {
    case 0:
        margin = 0;
        if (D_80060A90->body->unk4C[0] & 1) {
            margin = collider->object->unk128;
        }
        if (isInside && (box->min.y > collider->box.max.y || box->max.y < collider->box.min.y)) {
            break;
        }
        if (isTop) {
            if ((best != LOWEST && collider->box.max.y < best) || (limit != LOWEST && limit < collider->box.max.y)) {
                break;
            }
        } else {
            if ((best != LOWEST && best < collider->box.min.y) || (limit != LOWEST && collider->box.min.y < limit)) {
                break;
            }
        }
        if (box->max.x - margin < collider->box.min.x || collider->box.max.x < box->min.x + margin
            || box->max.z - margin < collider->box.min.z || collider->box.max.z < box->min.z + margin) {
            break;
        }
        return isTop ? collider->box.max.y : collider->box.min.y;
    case 1:
        if (isInside && (box->min.y > AS_TURNED(collider)->box.max.y || box->max.y < AS_TURNED(collider)->box.min.y)) {
            break;
        }
        if (isTop) {
            if ((best != LOWEST && AS_TURNED(collider)->box.max.y < best)
                || (limit != LOWEST && limit < AS_TURNED(collider)->box.min.y)) {
                break;
            }
        } else {
            if ((best != LOWEST && best < AS_TURNED(collider)->box.min.y)
                || (limit != LOWEST && AS_TURNED(collider)->box.max.y < limit)) {
                break;
            }
        }
        if (box->max.x < AS_TURNED(collider)->box.min.x || box->min.x > AS_TURNED(collider)->box.max.x
            || box->max.z < AS_TURNED(collider)->box.min.z || box->min.z > AS_TURNED(collider)->box.max.z) {
            break;
        }
        corners[0].x = corners[1].x = corners[4].x = corners[5].x = AS_TURNED(collider)->ownBox.min.x;
        corners[2].x = corners[3].x = corners[6].x = corners[7].x = AS_TURNED(collider)->ownBox.max.x;
        corners[0].y = corners[3].y = corners[4].y = corners[7].y = AS_TURNED(collider)->ownBox.min.y;
        corners[1].y = corners[2].y = corners[5].y = corners[6].y = AS_TURNED(collider)->ownBox.max.y;
        corners[0].z = corners[1].z = corners[2].z = corners[3].z = AS_TURNED(collider)->ownBox.min.z;
        corners[4].z = corners[5].z = corners[6].z = corners[7].z = AS_TURNED(collider)->ownBox.max.z;
        func_8003F520(corners, corners, &AS_TURNED(collider)->object->body->pose.matrix, &AS_TURNED(collider)->position, 8,
                      7);
        indexes = D_8005C824[0];
        for (i = 0; i < 6; i++) {
            face[0] = &corners[*indexes++];
            face[1] = &corners[*indexes++];
            face[2] = &corners[*indexes++];
            face[3] = &corners[*indexes++];
            distanceZ = (face[1]->z - face[0]->z) >> 7;
            distanceX = (face[2]->x - face[0]->x) >> 7;
            cross = distanceZ * distanceX;
            distanceX = (face[1]->x - face[0]->x) >> 7;
            distanceZ = (face[2]->z - face[0]->z) >> 7;
            cross -= distanceX * distanceZ;
            if (isTop ? cross >= 0 : cross <= 0) {
                continue;
            }
            centerX = (face[0]->x + face[1]->x + face[2]->x + face[3]->x) >> 2;
            centerZ = (face[0]->z + face[1]->z + face[2]->z + face[3]->z) >> 2;
            for (j = 0, outlinePoint = outline; j < 4; j++, outlinePoint++) {
                corner = face[j];
                outlinePoint->x = (corner->x - centerX) >> 7;
                outlinePoint->z = (corner->z - centerZ) >> 7;
            }
            point.x = (((box->min.x + box->max.x) >> 1) - centerX) >> 7;
            point.z = (((box->min.z + box->max.z) >> 1) - centerZ) >> 7;
            if (!func_8003116C(&point, outline)) {
                continue;
            }
            centerY = (face[0]->y + face[1]->y + face[2]->y + face[3]->y) >> 2;
            for (j = 0, corner = faceCorners, outlinePoint = outline; j < 4; j++, corner++, outlinePoint++) {
                corner->x = outlinePoint->x;
                corner->z = outlinePoint->z;
                corner->y = (face[j]->y - centerY) >> 7;
            }
            y = func_80030F88(point.x, point.z, faceCorners);
            if (y == LOWEST) {
                continue;
            }
            y = (y << 7) + centerY;
            if (isInside && (box->max.y < y || y < box->min.y)) {
                break;
            }
            if (isTop) {
                if ((best != LOWEST && y < best) || (limit != LOWEST && limit < y)) {
                    break;
                }
                if (downhill) {
                    lowestIndex = 0;
                    lowest = face[0]->y;
                    for (i = 1; i < 4; i++) {
                        if (face[i]->y < lowest) {
                            lowest = face[i]->y;
                            lowestIndex = i;
                        }
                    }
                    downhill->y = lowest - centerY;
                    corner = face[lowestIndex];
                    next = face[(lowestIndex + 1) & 3];
                    previous = face[(lowestIndex - 1) & 3];
                    if (next->y == lowest) {
                        if (previous->y == lowest) {
                            downhill->x = 0;
                            downhill->z = 0;
                        } else {
                            downhill->x = ((corner->x + next->x) >> 1) - centerX;
                            downhill->z = ((corner->z + next->z) >> 1) - centerZ;
                        }
                    } else if (previous->y == lowest) {
                        downhill->x = ((corner->x + previous->x) >> 1) - centerX;
                        downhill->z = ((corner->z + previous->z) >> 1) - centerZ;
                    } else {
                        downhill->x = corner->x - centerX;
                        downhill->z = corner->z - centerZ;
                    }
                }
            } else {
                if ((best != LOWEST && best < y) || (limit != LOWEST && y < limit)) {
                    break;
                }
            }
            return y;
        }
    }
    return LOWEST;
}

s32 func_8002C230(Object *object, Vector *position, Vector *next, ZoneQuery *query, s32 *limit) {
    QuerySummary summary;
    Box *box = &query->colliderBox;
    s32 solidY;
    s32 floorY;
    s32 objectsY;
    s32 landingY;
    s32 y;
    s32 highest;
    s32 extra = 0;
    s32 status = 0x40001;

    box->min.x = next->x - HALF_WIDTH;
    box->min.y = next->y;
    box->min.z = next->z - HALF_WIDTH;
    box->max.x = next->x + HALF_WIDTH;
    box->max.y = next->y + object->body->box.max.y;
    box->max.z = next->z + HALF_WIDTH;
    if (!query->once || !func_800319B8(box, &query->nodesBox)) {
        func_8002A7A8(next, object, query);
    }
    func_8002B394(object, position, next, query, 8, &summary);
    solidY = summary.solidY;
    floorY = summary.floorY;
    if (OBJECT_KIND(object) == 2) {
        solidY = LOWEST;
        floorY = LOWEST;
    }
    if (floorY == LOWEST) {
        query->floorNodesY = 0;
    } else {
        query->floorNodesY = floorY;
    }
    if (solidY == LOWEST) {
        query->solidNodesY = 0;
    } else {
        query->solidNodesY = solidY;
    }
    objectsY = func_8002B4E8(object, position, next, query);
    if (objectsY == LOWEST) {
        query->solidObjectsY = 0;
    } else if (floorY == LOWEST || objectsY >= floorY) {
        floorY = objectsY;
        query->solidObjectsY = objectsY;
        status &= ~0x40000;
        if (object->collider) {
            if (object->collider->statusB & 0x400000) {
                extra = 102400;
            }
            if (object->unk0DC - object->landingTime > 3) {
                status = 0x4001;
            }
        }
        status |= 0x200000;
    }
    if ((floorY == LOWEST && solidY == LOWEST) || object->velocity.y > 0) {
        if (object->velocity.y > 0) {
            object->statusA &= ~0x244001;
        }
        query->floor = 0;
        landingY = LOWEST;
    } else {
        if (floorY == LOWEST) {
            y = solidY;
            status = 1;
        } else {
            y = floorY;
        }
        query->floor = y;
        landingY = y + 1;
        if (floorY == LOWEST) {
            highest = object->transform.position.y;
        } else {
            highest = object->transform.position.y + D_800609C0 + extra;
        }
        *limit = highest;
        if (highest < landingY) {
            landingY = position->y;
        } else {
            if (landingY >= next->y) {
                if (status & 0x200000 && object->body->floor) {
                    object->body->floor->statusA |= 0x4000;
                }
            } else {
                landingY = next->y;
            }
        }
        box->min.y = landingY;
        box->max.y = landingY + object->body->box.max.y;
        next->y = landingY;
        if (!query->once || !func_800319B8(box, &query->nodesBox)) {
            func_8002A7A8(next, object, query);
        }
        if (object->velocity.y < 0 && status & 1) {
            object->landingSpeed = object->velocity.y;
            object->velocity.y = 0;
        }
        object->statusA |= status;
        object->landingTime = D_80068E98.frameCount;
    }
    return landingY;
}

s32 func_8002C604(Object *object, Vector *next, ZoneQuery *query, s32 *nodesY, s32 isTight) {
    Vector top;
    Box *box = &query->colliderBox;
    Object *other;
    Collider *collider;
    ZoneSpace *space;
    s32 objectsY = LOWEST;
    Object *hit = NULL;
    s32 bottom;
    s32 damage;
    s32 height;
    s32 depth;
    s32 least;
    s32 headY;
    s32 zoneTop;
    s32 y;
    s32 i;

    if (OBJECT_KIND(object) == 2) {
        box->min.x = next->x - 19200;
        box->min.y = next->y - object->body->box.max.y / 4;
        box->min.z = next->z - 19200;
        box->max.x = next->x + 19200;
        box->max.y = next->y + object->body->box.max.y * 2;
        box->max.z = next->z + 19200;
    } else {
        box->min.x = next->x - 19200;
        if (isTight) {
            box->min.y = next->y + object->body->box.max.y - object->body->box.max.y / 8;
        } else {
            height = object->body->box.max.y;
            headY = next->y + height;
            least = height / 4;
            depth = height / 2;
            if (depth > 102400) {
                depth = 102400;
            }
            if (depth < least) {
                depth = least;
            }
            box->min.y = headY - depth;
        }
        box->min.z = next->z - 19200;
        box->max.x = next->x + 19200;
        box->max.y = next->y + object->body->box.max.y;
        box->max.z = next->z + 19200;
    }
    for (i = 0; i < D_80068E98.colliderCount; i++) {
        collider = D_80068E98.colliders[i];
        other = collider->object;
        if (other->statusB & 0x8000000 && !(other->statusA & 0x4000)) {
            bottom = func_8002B9A4(collider, box, 0, 1, objectsY, LOWEST, NULL);
            if (bottom != LOWEST) {
                objectsY = bottom;
                hit = other;
            }
        }
    }
    box->min.x = next->x - 9600;
    box->min.z = next->z - 9600;
    box->max.x = next->x + 9600;
    box->max.z = next->z + 9600;
    box->max.y = next->y + object->body->box.max.y * 5 / 4;
    *nodesY = 0x7FFFFFFF;
    y = func_8003C04C(object, query, &query->nodesBox, box, nodesY, LOWEST, 1);
    if (((ZoneHeader *)object->zone->items[0])->settings.flags & 0x20000) {
        top.x = next->x;
        top.y = box->max.y;
        top.z = next->z;
        if (IS_ERROR(func_80028D8C(D_80065C90.zone, &top))) {
            space = (ZoneSpace *)object->zone->items[1];
            zoneTop = (space->area.position.y + space->area.size.y) << 8;
            if (zoneTop < top.y) {
                y = zoneTop;
            }
        }
    }
    if (y != LOWEST) {
        object->statusA |= 0x80;
    }
    if (objectsY != LOWEST && (y == LOWEST || objectsY < y)) {
        hit->statusA |= 0x80;
        object->statusA |= 0x80;
        func_8001B328(object, NULL, hit, NULL);
        if (object->velocity.y >= 0 || hit->velocity.y < 0) {
            damage = 0x6400;
            func_8001DB38(object, hit, 0x1700, 1, &damage);
        }
        if (!(object->stateFlags & 0x80000)) {
            return objectsY;
        }
    }
    if (OBJECT_KIND(object) != 2 && next->y + object->body->box.max.y < y) {
        return LOWEST;
    }
    return y;
}

void func_8002CAE4(Object *object, Vector *position, Vector *next, ZoneQuery *query) {
    s32 nodesY;
    s32 argument;
    s32 y;
    s32 limit;

    y = func_8002C604(object, next, query, &nodesY,
                      object->statusA & 0x100000 && object->body->unk4C[0] & 0x100000 && object->body->unk4C[1] & 0x100000
                          && object->body->unk4C[2] & 0x100000 && object->body->unk4C[3] & 0x100000
                          && object->body->unk4C[4] & 0x100000 && object->body->unk4C[5] & 0x100000
                          && object->body->unk4C[6] & 0x100000 && object->body->unk4C[7] & 0x100000);
    if (y == LOWEST) {
        query->ceiling = 0;
        query->ceilingNodesY = 0;
    } else {
        query->ceiling = y;
        query->ceilingNodesY = nodesY;
    }
    if (y != LOWEST && next->y + object->body->box.max.y > MIN(y, nodesY) - 1 && !(object->statusA & 1)) {
        limit = y - object->body->box.max.y - 1;
        if (OBJECT_KIND(object) == 2) {
            next->y = func_8001FD08(position->y, MIN(limit, next->y), 20000);
        } else {
            if (position->y < next->y) {
                next->y = MAX(limit, position->y);
            } else {
                next->y = MAX(limit, next->y);
            }
            if (next->y + object->body->box.max.y > nodesY) {
                next->y = nodesY - object->body->box.max.y - 1;
            }
        }
        object->statusA |= 0x80;
        if (object->velocity.y > 0) {
            object->velocity.y = 0;
        }
    } else if (OBJECT_KIND(object) == 2) {
        if (y == LOWEST) {
            next->y = position->y;
        } else {
            argument = 0;
            next->y = func_8001FD08(position->y, y - object->body->box.max.y - 1, 20000);
            func_8001DB38(NULL, object, 0x3300, 1, &argument);
        }
    }
}

s32 func_8002CD8C(Object *object, Vector *next) {
    Entry *zone = func_80028D8C(D_80065C90.zone, next);
    ZoneSpace *space;
    s32 damage;
    s32 isStopped;

    if (IS_ERROR(zone)) {
        space = (ZoneSpace *)object->zone->items[1];
        if (next->y < (space->area.position.y << 8) - object->body->box.min.y) {
            isStopped = 1;
            if (((ZoneHeader *)object->zone->items[0])->settings.flags & 2 && object->unk108 != 2) {
                damage = 0x6400;
                func_8001DB38(NULL, object, 0x900, 1, &damage);
                isStopped = 0;
            }
            if (isStopped) {
                next->y = (space->area.position.y << 8) - object->body->box.min.y;
                object->landingSpeed = object->velocity.y;
                object->velocity.y = 0;
                object->statusA |= 1;
                object->landingTime = D_80068E98.frameCount;
            }
        }
    } else {
        object->zone = zone;
    }
    return DONE;
}

void func_8002CEA8(Object *object, ZoneQuery *query, s32 *position, s32 *step, s32 *result) {
    s32 next[3];
    s32 part[3];
    Vector found;
    s32 limit;
    s32 foundX;
    s32 foundZ;
    s32 x;
    s32 z;
    s32 i;

    for (i = 0; i < 3; i++) {
        part[i] = step[i];
    }
    for (i = 0; i < 3; i++) {
        next[i] = position[i] + part[i];
    }
    func_8002C230(object, (Vector *)position, (Vector *)next, query, &limit);
    func_8002EC2C((Vector *)position, (Vector *)next, object, query);
    x = WALL_CELL(next[0] - position[0]) + WALL_CENTER;
    z = WALL_CELL(next[2] - position[2]) + WALL_CENTER;
    if (func_8002F0F8((Vector *)position, x, z, &foundX, &foundZ, object, 0)) {
        found.x = ((foundX - WALL_CENTER) << 13 >> 2) + position[0];
        found.z = ((foundZ - WALL_CENTER) << 13 >> 2) + position[2];
        next[0] = found.x;
        next[2] = found.z;
    } else {
        next[0] = position[0];
        next[2] = position[2];
    }
    query->unk1050++;
    if ((x != WALL_CENTER || z != WALL_CENTER) && (x != foundX || z != foundZ)) {
        object->statusA |= 0x100;
    }
    func_8002CAE4(object, (Vector *)position, (Vector *)next, query);
    func_8002CD8C(object, (Vector *)next);
    for (i = 0; i < 3; i++) {
        result[i] = next[i];
    }
}

Collider *func_8002D0E8(Object *object, s32 unknown, s32 index) {
    Frame *frame;
    FrameBox *frameBox;
    Box *shape;
    Collider *collider;
    s32 *next;
    Vector center;
    Vector offset;
    Box bounds;
    Vector scale;
    s32 kind;
    s32 angle;

    if (index == -2 && IS_MODEL(object->animation)) {
        index = 0;
    }
    if (index < 0 || !object->animation || !IS_MODEL(object->animation)) {
        frame = NULL;
        kind = 0;
    } else {
        frame = object->body->pose.frames[0];
        if (index >= frame->boxCount) {
            return NULL;
        }
        frameBox = &frame->boxes[index];
        kind = COLLIDER_KIND(frameBox);
    }
    if (D_80068E98.colliderCount >= COLLIDER_COUNT
        || D_80068E98.nextCollider - D_80068E98.colliderMemory >= COLLIDER_WORDS) {
        func_8002D85C();
    }
    collider = (Collider *)D_80068E98.nextCollider;
    switch (kind) {
    case 1:
        next = (s32 *)(AS_TURNED(collider) + 1);
        break;
    default:
        kind = 0;
    case 0:
        next = (s32 *)(collider + 1);
        break;
    }
    if (next < &D_80068E98.colliderMemory[COLLIDER_WORDS]) {
        D_80068E98.nextCollider = next;
        D_80068E98.colliders[D_80068E98.colliderCount] = collider;
        D_80068E98.colliderCount++;
        collider->object = object;
        collider->kind = kind;
        if (!frame) {
            collider->box.min.x = object->transform.position.x - DEFAULT_SIZE(ABS(object->transform.scale.x));
            collider->box.max.x = object->transform.position.x + DEFAULT_SIZE(ABS(object->transform.scale.x));
            collider->box.min.y = object->transform.position.y - DEFAULT_SIZE(object->transform.scale.y);
            collider->box.max.y = object->transform.position.y + DEFAULT_SIZE(object->transform.scale.y);
            collider->box.min.z = object->transform.position.z - DEFAULT_SIZE(object->transform.scale.z);
            collider->box.max.z = object->transform.position.z + DEFAULT_SIZE(object->transform.scale.z);
        } else {
            switch (kind) {
            case 1:
                AS_TURNED(collider)->ownBox = frame->boxes[index].box;
                AS_TURNED(collider)->position.x = object->transform.position.x;
                AS_TURNED(collider)->position.y = object->transform.position.y;
                AS_TURNED(collider)->position.z = object->transform.position.z;
                func_8003148C(&AS_TURNED(collider)->box, &AS_TURNED(collider)->ownBox, &object->body->pose.matrix,
                              &AS_TURNED(collider)->position);
                break;
            case 0:
                angle = object->transform.rotation.y & ANGLE_MASK;
                if (angle == 0 && object->transform.rotation.y == 0 && object->transform.rotation.x == 0
                    && object->transform.scale.x == 0x1000) {
                    center.x = object->transform.position.x + frameBox->position.x;
                    center.y = object->transform.position.y + frameBox->position.y;
                    center.z = object->transform.position.z + frameBox->position.z;
                } else {
                    offset.x = frameBox->position.x;
                    offset.y = frameBox->position.y;
                    offset.z = frameBox->position.z;
                    func_8001FFF0(&offset, &object->transform.position, &object->transform.rotation,
                                  &object->transform.scale, 0, &center);
                }
                shape = &frame->boxes[index].box;
                scale.x = ABS(object->transform.scale.x);
                scale.y = object->transform.scale.y;
                scale.z = object->transform.scale.z;
                bounds.min.x = SCALED(shape->min.x, scale.x);
                bounds.min.y = SCALED(shape->min.y, scale.y);
                bounds.min.z = SCALED(shape->min.z, scale.z);
                bounds.max.x = SCALED(shape->max.x, scale.x);
                bounds.max.y = SCALED(shape->max.y, scale.y);
                bounds.max.z = SCALED(shape->max.z, scale.z);
                if (angle < 0x200 || angle > 0xE00) {
                    collider->box.min.x = center.x + bounds.min.x;
                    collider->box.min.y = center.y + bounds.min.y;
                    collider->box.min.z = center.z + bounds.min.z;
                    collider->box.max.x = center.x + bounds.max.x;
                    collider->box.max.y = center.y + bounds.max.y;
                    collider->box.max.z = center.z + bounds.max.z;
                } else if (angle < 0x600) {
                    collider->box.min.x = center.x + bounds.min.z;
                    collider->box.max.x = center.x + bounds.max.z;
                    collider->box.min.y = center.y + bounds.min.y;
                    collider->box.max.y = center.y + bounds.max.y;
                    collider->box.min.z = center.z - bounds.max.x;
                    collider->box.max.z = center.z - bounds.min.x;
                } else if (angle < 0xA00) {
                    collider->box.min.x = center.x + bounds.min.x;
                    collider->box.max.x = center.x + bounds.max.x;
                    collider->box.min.y = center.y + bounds.min.y;
                    collider->box.max.y = center.y + bounds.max.y;
                    collider->box.min.z = center.z - bounds.max.z;
                    collider->box.max.z = center.z - bounds.min.z;
                } else {
                    collider->box.min.x = center.x - bounds.max.z;
                    collider->box.max.x = center.x - bounds.min.z;
                    collider->box.min.y = center.y + bounds.min.y;
                    collider->box.max.y = center.y + bounds.max.y;
                    collider->box.min.z = center.z + bounds.min.x;
                    collider->box.max.z = center.z + bounds.max.x;
                }
                switch (OBJECT_KIND(D_80060A90)) {
                case 9:
                case 11:
                    collider->box.min.x -= 30000;
                    collider->box.min.z -= 30000;
                    collider->box.max.x += 30000;
                    collider->box.max.z += 30000;
                    break;
                case 14:
                    collider->box.min.x -= 100000;
                    collider->box.min.z -= 100000;
                    collider->box.max.x += 100000;
                    collider->box.max.z += 100000;
                    break;
                }
                break;
            }
        }
    } else {
        return NULL;
    }
    return collider;
}

void func_8002D85C(void) {
    s32 *next;

    if (D_80068E98.colliderCount != 0) {
        D_80068E98.colliderCount--;
        next = D_80068E98.nextCollider;
        switch (COLLIDER_KIND(D_80068E98.colliders[D_80068E98.colliderCount])) {
        case 0:
            next = (s32 *)((Collider *)next - 1);
            break;
        case 1:
            next = (s32 *)((TurnedCollider *)next - 1);
            break;
        }
        D_80068E98.nextCollider = next;
    }
}

void func_8002D8C8(void) {
    D_80068E98.nextCollider = D_80068E98.colliderMemory;
    D_80068E98.colliderCount = 0;
}

s32 func_8002D8E0(void) {
    s32 i;

    D_80060ADC = getScratchAddr(0x40);
    D_80060AD8 = getScratchAddr(0x60);
    D_80060AE0 = getScratchAddr(0xE0);
    for (i = 0; i < WALL_ROWS; i++) {
        getScratchAddr(0xE0)[i] = D_8005C884[i];
    }
    return DONE;
}

s32 func_8002D93C(void) {
    return DONE;
}

void func_8002D944(s32 x, s32 z) {
    if (ABS(x) < 32 && ABS(z) < 32) {
        func_8003BBF0(x, z);
    }
}

void func_8002D990(s32 minX, s32 minZ, s32 maxX, s32 maxZ, s32 isWall) {
    u32 cells = -1;
    u32 *row;

    maxX += WALL_CENTER;
    if (maxX < WALL_ROWS) {
        if (maxX <= 0) {
            return;
        }
        cells <<= WALL_ROWS - maxX;
    }
    minX += WALL_CENTER - 1;
    if (minX >= WALL_ROWS) {
        return;
    }
    if (minX >= 0) {
        cells &= ~((s32)0x80000000 >> minX);
    }
    if (!cells) {
        return;
    }
    minZ += WALL_CENTER;
    if (minZ < 0) {
        minZ = 0;
    }
    maxZ += WALL_CENTER;
    if (maxZ > WALL_ROWS) {
        maxZ = WALL_ROWS;
    }
    if (minZ >= WALL_ROWS) {
        return;
    }
    row = &D_80060ADC[minZ];
    if (isWall) {
        for (; minZ < maxZ; minZ++) {
            *row++ |= cells;
        }
    } else {
        cells = ~cells;
        for (; minZ < maxZ; minZ++) {
            *row++ &= cells;
        }
    }
}

void func_8002DA74(TurnedCollider *collider, Box *bounds, Vector *position, s32 isFirst) {
    Vector corners[8];
    Vector lines[12];
    s8 rows[WALL_ROWS * 2];
    Vector *point;
    s8 *ends;
    u32 *row;
    s32 top;
    s32 middle;
    s32 bottom;
    s32 y;
    s32 count;
    s32 minX;
    s32 maxX;
    s32 minZ;
    s32 maxZ;
    s32 startX;
    s32 startZ;
    s32 endX;
    s32 endZ;
    s32 lastX;
    s32 lastZ;
    s32 width;
    s32 depth;
    s32 step;
    s32 straight;
    s32 diagonal;
    s32 error;
    s32 distance;
    s32 value;
    s32 firstRow;
    s32 i;

    if (!func_8003191C(bounds, &collider->box)) {
        return;
    }
    corners[0].x = corners[1].x = corners[4].x = corners[5].x = collider->ownBox.min.x;
    corners[2].x = corners[3].x = corners[6].x = corners[7].x = collider->ownBox.max.x;
    corners[0].y = corners[3].y = corners[4].y = corners[7].y = collider->ownBox.min.y;
    corners[1].y = corners[2].y = corners[5].y = corners[6].y = collider->ownBox.max.y;
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = collider->ownBox.min.z;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = collider->ownBox.max.z;
    func_8003F520(corners, corners, &collider->object->body->pose.matrix, &collider->position, 8, 7);
    top = bounds->max.y;
    bottom = bounds->min.y;
    middle = (top + bottom) >> 1;
    if (top > collider->box.max.y) {
        top = collider->box.max.y;
    }
    if (bottom < collider->box.min.y) {
        bottom = collider->box.min.y;
    }
    if (middle > collider->box.max.y) {
        middle = collider->box.max.y;
    }
    if (middle < collider->box.min.y) {
        middle = collider->box.min.y;
    }
    y = bottom;
    while (1) {
        count = func_80030AD8(y, corners, lines);
        if (count < 3) {
            goto nextHeight;
        }
        point = lines;
        minX = maxX = point->x;
        minZ = maxZ = point->z;
        point++;
        for (i = count * 2 - 2; i >= 0; i--) {
            if (point->x < minX) {
                minX = point->x;
            }
            if (point->x > maxX) {
                maxX = point->x;
            }
            if (point->z < minZ) {
                minZ = point->z;
            }
            if (point->z > maxZ) {
                maxZ = point->z;
            }
            point++;
        }
        maxX = WALL_CELL(maxX - position->x) + WALL_CENTER;
        maxZ = WALL_CELL(maxZ - position->z) + WALL_CENTER;
        minX = WALL_CELL(minX - position->x) + WALL_CENTER;
        minZ = WALL_CELL(minZ - position->z) + WALL_CENTER;
        if (isFirst) {
            if (maxX + WALL_CENTER < 0 || maxZ + WALL_CENTER < 0 || minX - WALL_CENTER >= WALL_ROWS
                || minZ - WALL_CENTER >= WALL_ROWS) {
                goto nextHeight;
            }
            minZ = minX = -WALL_CENTER;
            maxZ = maxX = WALL_ROWS + WALL_CENTER - 1;
        } else {
            if (maxX < 0 || maxZ < 0 || minX >= WALL_ROWS || minZ >= WALL_ROWS) {
                goto nextHeight;
            }
            minX = minZ = 0;
            maxZ = maxX = WALL_ROWS - 1;
        }
        value = NO_CELLS;
        ends = rows;
        for (i = WALL_ROWS / 2 - 1; i >= 0; i--) {
            *(u32 *)ends = value;
            ends += 4;
        }
        point = lines;
        for (i = count - 1; i >= 0; i--) {
            startX = WALL_CELL(point->x - position->x) + WALL_CENTER;
            startZ = WALL_CELL(point->z - position->z) + WALL_CENTER;
            point++;
            endX = WALL_CELL(point->x - position->x) + WALL_CENTER;
            endZ = WALL_CELL(point->z - position->z) + WALL_CENTER;
            point++;
            if (endZ < startZ) {
                value = startZ;
                startZ = endZ;
                endZ = value;
                value = startX;
                startX = endX;
                endX = value;
            }
            if (startZ > maxZ || endZ < minZ) {
                continue;
            }
            depth = endZ - startZ;
            width = endX - startX;
            if (depth == 0) {
                if (startZ >= 0 && startZ < WALL_ROWS) {
                    ends = &rows[startZ * 2];
                    EXTEND_ROW(ends, value, startX);
                    EXTEND_ROW(ends, value, endX);
                }
                if (isFirst) {
                    if (endX < startX) {
                        value = startX;
                        startX = endX;
                        endX = value;
                    }
                    if (startX > maxX || endX < minX) {
                        continue;
                    }
                    if (startX < minX) {
                        startX = minX;
                    }
                    if (endX > maxX) {
                        endX = maxX;
                    }
                    do {
                        func_8002D944(startX - WALL_CENTER, startZ - WALL_CENTER);
                        startX += 8;
                    } while (startX <= endX);
                    if (startX != endX) {
                        func_8002D944(endX - WALL_CENTER, startZ - WALL_CENTER);
                    }
                }
                continue;
            }
            step = 1;
            if (width < 0) {
                width = -width;
                step = -1;
            }
            if (endZ > maxZ) {
                endZ = maxZ;
            }
            if (depth < width) {
                straight = depth * 2;
                diagonal = (depth - width) * 2;
                error = straight - width;
                while (startZ < minZ) {
                    if (error <= 0) {
                        error += straight;
                    } else {
                        error += diagonal;
                        startZ++;
                    }
                    startX += step;
                }
                firstRow = startZ;
                if (firstRow < 0) {
                    firstRow = 0;
                }
                ends = &rows[firstRow * 2];
                if (startZ >= 0 && startZ < WALL_ROWS) {
                    EXTEND_ROW(ends, value, startX);
                }
                distance = 0;
                lastX = NO_CELL;
                while (1) {
                    if (isFirst && startX >= minX && startX <= maxX) {
                        if (--distance <= 0) {
                            distance = 8;
                            func_8002D944(startX - WALL_CENTER, startZ - WALL_CENTER);
                            lastX = NO_CELL;
                        } else {
                            lastX = startX;
                            lastZ = startZ;
                        }
                    }
                    if (error <= 0) {
                        error += straight;
                        startX += step;
                        if (startX == endX + step) {
                            break;
                        }
                    } else {
                        error += diagonal;
                        if (startZ >= 0 && startZ < WALL_ROWS) {
                            EXTEND_ROW(ends, value, startX);
                            ends += 2;
                        }
                        startX += step;
                        if (startX == endX + step) {
                            break;
                        }
                        startZ++;
                        if (startZ > endZ) {
                            break;
                        }
                        if (startZ >= 0 && startZ < WALL_ROWS) {
                            EXTEND_ROW(ends, value, startX);
                        }
                    }
                }
            } else {
                straight = width * 2;
                diagonal = (width - depth) * 2;
                error = straight - depth;
                while (startZ < minZ) {
                    if (error <= 0) {
                        error += straight;
                    } else {
                        error += diagonal;
                        startX += step;
                    }
                    startZ++;
                }
                firstRow = startZ;
                if (firstRow < 0) {
                    firstRow = 0;
                }
                ends = &rows[firstRow * 2];
                distance = 0;
                lastX = NO_CELL;
                do {
                    if (startZ >= 0 && startZ < WALL_ROWS) {
                        EXTEND_ROW(ends, value, startX);
                        ends += 2;
                    }
                    if (isFirst && startX >= minX && startX <= maxX) {
                        if (--distance <= 0) {
                            distance = 8;
                            func_8002D944(startX - WALL_CENTER, startZ - WALL_CENTER);
                            lastX = NO_CELL;
                        } else {
                            lastX = startX;
                            lastZ = startZ;
                        }
                    }
                    if (error <= 0) {
                        error += straight;
                    } else {
                        error += diagonal;
                        startX += step;
                    }
                    startZ++;
                } while (startZ <= endZ);
            }
            if (isFirst && lastX != NO_CELL) {
                func_8002D944(lastX - WALL_CENTER, lastZ - WALL_CENTER);
            }
        }
        for (i = WALL_ROWS - 1, ends = rows, row = D_80060ADC; i >= 0; i--) {
            minX = *ends++;
            maxX = *ends++;
            if (maxX >= -1) {
                if (minX < 0 && maxX >= 0) {
                    minX = 0;
                }
                if (maxX >= WALL_ROWS && minX < WALL_ROWS) {
                    maxX = WALL_ROWS - 1;
                }
                if ((minX >= 0 && minX < WALL_ROWS) && (maxX >= 0 && maxX < WALL_ROWS)) {
                    *row |= (u32)-1 >> minX & (u32)-1 << (WALL_ROWS - 1 - maxX);
                }
            }
            row++;
        }
    nextHeight:
        if (y == top) {
            break;
        }
        if (y == middle) {
            y = top;
        } else {
            y = middle;
        }
    }
}

void func_8002E4F0(Vector *position, Vector *next, Object *object, ZoneQuery *query, s32 isFirst) {
    Box ownBox;
    Box bounds;
    Box solidBox;
    s32 i;
    s32 isSolid = !(((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x100000);
    s32 positionX = position->x;
    s32 positionZ = position->z;
    Object *standing;
    Object *other;
    Collider *collider;
    Box *box;
    s32 column;
    s32 row;
    u32 wasSet;
    u32 isSet;
    s32 kind;
    s32 minX;
    s32 maxX;
    s32 minZ;
    s32 maxZ;
    s32 x;
    s32 z;

    if (D_80068E98.colliderCount == 0) {
        return;
    }
    standing = object->collider;
    row = WALL_CELL(next->z - positionZ) + WALL_CENTER;
    column = WALL_CELL(next->x - positionX) + WALL_CENTER;
    if (column >= 0 && column < WALL_ROWS && row >= 0 && row < WALL_ROWS) {
        column = 0x80000000 >> column; /* number becomes bit */
        wasSet = D_80060ADC[row] & column;
    } else {
        column = 0;
        row = 0;
        wasSet = 0;
    }
    ownBox.min.x = position->x + object->body->box.min.x;
    ownBox.min.y = position->y + object->body->box.min.y;
    ownBox.min.z = position->z + object->body->box.min.z;
    ownBox.max.x = position->x + object->body->box.max.x;
    ownBox.max.y = position->y + object->body->box.max.y;
    ownBox.max.z = position->z + object->body->box.max.z;
    bounds.min.x = MIN(ownBox.min.x, position->x - 32700) - 25600;
    bounds.min.y = ownBox.min.y;
    bounds.min.z = MIN(ownBox.min.z, position->z - 32700) - 25600;
    /* z instead of x */
    bounds.max.x = MAX(ownBox.max.z, position->x + 32700) + 25600;
    bounds.max.y = ownBox.max.y;
    bounds.max.z = MAX(ownBox.max.z, position->z + 32700) + 25600;
    query->unk1050 += 0x100;
    for (i = 0; i < D_80068E98.colliderCount; i++) {
        collider = D_80068E98.colliders[i];
        other = collider->object;
        kind = COLLIDER_KIND(collider);
        box = kind == 0 ? &collider->box : &AS_TURNED(collider)->box;
        if (other == standing && isFirst && box->max.y <= bounds.min.y) {
            continue;
        }
        if (!func_8003191C(&bounds, box)) {
            continue;
        }
        if (isSolid && other->statusB & 0x10000) {
            if (!(((object->stateFlags & 0x10 || object->unk108 == 5)
                   && ((((ProgramHeader *)other->program->items[0])->unk04 == 0x300 && !(other->statusC & 0x412))
                       || other->stateFlags & 0x20))
                  || object->stateFlags & 0x4000)
                || other->stateFlags & 0x4000) {
                if (!(other->statusA & 0x4000) && (other->unk0B4 >> 16 != 14 || bounds.min.y < box->min.y)) {
                    D_80060ADC[row] &= ~column;
                    switch (kind) {
                    case 0:
                        solidBox.min.x = collider->box.min.x + other->unk128;
                        solidBox.min.y = collider->box.min.y;
                        solidBox.min.z = collider->box.min.z + other->unk128;
                        solidBox.max.x = collider->box.max.x - other->unk128;
                        solidBox.max.y = collider->box.max.y;
                        solidBox.max.z = collider->box.max.z - other->unk128;
                        x = minX = WALL_CELL(solidBox.min.x - positionX);
                        maxX = WALL_CELL(solidBox.max.x - positionX);
                        z = minZ = WALL_CELL(solidBox.min.z - positionZ);
                        maxZ = WALL_CELL(solidBox.max.z - positionZ);
                        func_8002D990(minX, minZ, maxX, maxZ, 1);
                        if (isFirst) {
                            for (; x < maxX; x += 8) {
                                func_8002D944(x, z);
                            }
                            for (x = maxX; z < maxZ; z += 8) {
                                func_8002D944(x, z);
                            }
                            for (z = maxZ; x > minX; x -= 8) {
                                func_8002D944(x, z);
                            }
                            for (x = minX; z > minZ; z -= 8) {
                                func_8002D944(x, z);
                            }
                        }
                        break;
                    case 1:
                        func_8002DA74(AS_TURNED(collider), &bounds, position, isFirst);
                        break;
                    }
                    if (isFirst) {
                        isSet = D_80060ADC[row] & column;
                        wasSet |= isSet;
                        if (isSet) {
                            func_8001B328(object, &ownBox, collider->object, kind == 0 ? box : NULL);
                        }
                    }
                }
            }
        }
        if (kind == 0 && isFirst && func_8003191C(&ownBox, &collider->box)) {
            func_8001B328(object, &ownBox, collider->object, &collider->box);
        }
    }
    D_80060ADC[row] |= wasSet;
}

void func_8002EC2C(Vector *position, Vector *next, Object *object, ZoneQuery *query) {
    s32 i;

    if (!(((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x100000)) {
        for (i = WALL_ROWS - 1; i >= 0; i--) {
            D_80060ADC[i] = 0;
        }
        for (i = 127; i >= 0; i--) {
            D_80060AD8[i] = 0;
        }
        func_8003B874(query, &query->nodesBox, STATUS_C(object) & 2,
                      object->transform.position.y + D_800609C0, object->transform.position.y + 0x3200,
                      position->y + object->body->box.max.y, position->x, position->z);
        if (D_80068E98.unk084 & 0x4000000 && UNK1A20->unk378 & 0x20000
            && (!(UNK1A20->unk378 & 0x40000) || object->stateFlags & 0x2000000)) {
            func_8002F678(position, 0, 0x40);
        }
    }
    func_8002E4F0(position, next, object, query, 1);
}

s32 func_8002EDA8(s32 x, s32 z) {
    if ((x >= 0 && x < WALL_ROWS) && (z >= 0 && z < WALL_ROWS) && !(D_80060ADC[z] & 0x80000000 >> x)) {
        return 1;
    }
    return 0;
}

s32 func_8002EDF0(s32 isWall, s32 mode, Vector *position, Object *object) {
    ZoneQuery *query = &D_80067E40;
    QueryResult *result;
    Box box;
    Vector size;
    u16 depthX;
    u16 depthY;
    u16 depthZ;
    u16 level;
    s32 count = 0;
    s32 kind;
    s32 minX;
    s32 maxX;
    s32 minZ;
    s32 maxZ;
    s32 i;

    for (i = 0; i < query->resultCount; i++) {
        result = &query->results[i];
        if (result->node == 0) {
            size.x = (u16)result->x << 8;
            size.y = (u16)result->y << 8;
            size.z = (u16)result->z << 8;
            i++;
            result = &query->results[i];
            depthX = result->x;
            depthY = result->y;
            depthZ = result->z;
            continue;
        }
        kind = NODE_KIND(result->node >> 2 | 1);
        if (kind == 5 || kind == 0) {
            continue;
        }
        switch (mode) {
        case 0:
            if (kind != 2 && kind != 6) {
                continue;
            }
            break;
        case 1:
            if (kind == 2 || kind == 6) {
                continue;
            }
            break;
        }
        box.min.y = query->nodesBox.min.y + (result->y << 4) - position->y;
        box.max.y = box.min.y + (size.y >> MIN(depthY, level));
        switch (mode) {
        case 0:
            if (box.min.y > 25600 || box.max.y < -102400) {
                continue;
            }
            break;
        case 1:
            if (box.max.y < 0) {
                continue;
            }
            break;
        }
        box.min.x = query->nodesBox.min.x + (result->x << 4) - position->x;
        box.min.z = query->nodesBox.min.z + (result->z << 4) - position->z;
        level = result->node & 7;
        box.max.x = box.min.x + (size.x >> MIN(depthX, level));
        box.max.z = box.min.z + (size.z >> MIN(depthZ, level));
        minX = WALL_CELL(box.min.x);
        maxX = WALL_CELL(box.max.x);
        minZ = WALL_CELL(box.min.z);
        maxZ = WALL_CELL(box.max.z);
        func_8002D990(minX, minZ, maxX, maxZ, isWall);
        count++;
    }
    return count;
}

s32 func_8002F0F8(Vector *position, s32 x, s32 z, s32 *foundX, s32 *foundZ, Object *object, s32 tries) {
    WallOffset *offset = D_8005C074;
    s32 offsetX;
    s32 offsetZ;
    s32 farX;
    s32 nearX;
    s32 farZ;
    s32 nearZ;
    s32 turnedFarX;
    s32 turnedNearX;
    s32 turnedFarZ;
    s32 turnedNearZ;
    s32 i;

    if (func_8002EDA8(x, z) || ((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x100000) {
        *foundX = x;
        *foundZ = z;
        return tries + 2;
    }
    for (i = 0; i < WALL_OFFSET_COUNT; i++) {
        offsetX = offset->x;
        offsetZ = offset->z;
        offset++;
        farX = x + offsetX;
        farZ = z + offsetZ;
        if (func_8002EDA8(farX, farZ)) {
            *foundX = farX;
            *foundZ = farZ;
            return tries + 2;
        }
        nearZ = z - offsetZ;
        if (func_8002EDA8(farX, nearZ)) {
            *foundX = farX;
            *foundZ = nearZ;
            return tries + 2;
        }
        nearX = x - offsetX;
        if (func_8002EDA8(nearX, farZ)) {
            *foundX = nearX;
            *foundZ = farZ;
            return tries + 2;
        }
        if (func_8002EDA8(nearX, nearZ)) {
            *foundX = nearX;
            *foundZ = nearZ;
            return tries + 2;
        }
        if (offsetX != offsetZ) {
            turnedFarX = x + offsetZ;
            turnedFarZ = z + offsetX;
            if (func_8002EDA8(turnedFarX, turnedFarZ)) {
                *foundX = turnedFarX;
                *foundZ = turnedFarZ;
                return tries + 2;
            }
            turnedNearZ = z - offsetX;
            if (func_8002EDA8(turnedFarX, turnedNearZ)) {
                *foundX = turnedFarX;
                *foundZ = turnedNearZ;
                return tries + 2;
            }
            turnedNearX = x - offsetZ;
            if (func_8002EDA8(turnedNearX, turnedFarZ)) {
                *foundX = turnedNearX;
                *foundZ = turnedFarZ;
                return tries + 2;
            }
            if (func_8002EDA8(turnedNearX, turnedNearZ)) {
                *foundX = turnedNearX;
                *foundZ = turnedNearZ;
                return tries + 2;
            }
        }
    }
    if ((x != WALL_CENTER || z != WALL_CENTER) && !(object->collider && object->collider->unk0B4 >> 16 == 0x22)) {
        for (i = 0; i < WALL_ROWS; i++) {
            if (D_80060ADC[i] != -1) {
                return func_8002F0F8(position, WALL_CENTER, WALL_CENTER, foundX, foundZ, object, tries + 1);
            }
        }
    }
    if (tries < 0x100 && !(object->collider && object->collider->unk0B4 >> 16 == 0x22)) {
        object->statusA |= 0x8000;
        if (func_8002EDF0(0, 0, position, object)) {
            func_8002EDF0(1, 1, position, object);
            func_8002E4F0(position, position, object, &D_80067E40, 0);
        }
        return func_8002F0F8(position, x, z, foundX, foundZ, object, 0x100);
    }
    object->statusA |= 0x100000;
    *foundX = WALL_CENTER;
    *foundZ = WALL_CENTER;
    return 0;
}

s32 *func_8002F42C(s32 *start, s32 value, s32 size, ValueRange *range) {
    s32 *found;
    s32 index;

    for (; range->values; range++) {
        if (value >= range->min && value <= range->max) {
            index = (value - range->min) / size;
            found = &range->values[index >> 8];
            *start = range->min + index * size;
            return found;
        }
    }
    return NULL;
}

void func_8002F4DC(Vector *result, Vector *point, s32 startX, s32 endX, s32 startZ, s32 endZ) {
    s32 lineX = (endX - startX) >> 8;
    s32 lineZ = (endZ - startZ) >> 8;
    s32 distance = (point->z - startZ) >> 8;
    s32 pointX = (point->x - startX) >> 8;
    s32 length = func_8003D9DC(lineX * lineX + lineZ * lineZ);

    lineZ = (lineZ << 12) / length;
    lineX = (lineX << 12) / length;
    distance = (distance * lineZ - pointX * lineX) >> 12;
    result->x = startX - (distance * lineX >> 16);
    result->y = point->y;
    result->z = (distance * lineZ >> 16) + startZ;
}

void func_8002F648(Vector *result, Vector *a, Vector *b) {
    result->x = a->x - (b->x - a->x);
    result->y = b->y;
    result->z = b->z;
}

void func_8002F678(Vector *position, s32 unknown, s32 unknown2) {
    char name[8] = "vcm?X";
    EntryReference reference;
    WallMap *map;
    u32 *walls;
    u32 wall;
    s32 size;
    s32 distance;
    s32 firstRow;
    s32 lastRow;
    s32 left;
    s32 right;
    s32 front;
    s32 back;
    s32 center;
    s32 row;
    s32 i;

    name[3] = func_80012224(D_80061030.unk004);
    reference.name = func_800120AC(name);
    map = (WallMap *)func_800142B4(&reference, OPEN_AND_WAIT, 0)->items[0];
    size = map->cellSize;
    center = ((position->z - map->position.z) >> 8) / size;
    distance = (position->x - map->position.x) >> 8;
    walls = map->walls[0];
    firstRow = center - 1;
    lastRow = center + 1;
    for (i = 0; i < 2; i++) {
        for (row = firstRow; row <= lastRow; row++) {
            if ((walls[row * 3] & 0x1FFF) + 3 < distance / size) {
                walls++;
                break;
            }
        }
    }
    for (row = firstRow; row <= lastRow; row++) {
        front = WALL_CELL((row * size << 8) + map->position.z - position->z) + WALL_CENTER;
        back = WALL_CELL(((row + 1) * size << 8) + map->position.z - position->z) + WALL_CENTER;
        wall = walls[row * 3];
        if (wall != -1) {
            left = (wall >> 16 & 0x1FFF) + (wall >> 16 & 0x4000 ? 1 : 0);
            left = WALL_CELL((left * size << 8) + map->position.x - position->x) + WALL_CENTER;
            right = (wall & 0x1FFF) - (wall & 0xC000 ? 0 : 1);
            right = WALL_CELL(((right * size + size / 2) << 8) + map->position.x - position->x) + WALL_CENTER;
            for (i = front; i <= back; i++) {
                if (wall >> 16 & 0x4000) {
                    left--;
                } else if (!(wall >> 16 & 0x8000)) {
                    left++;
                }
                if (wall & 0x4000) {
                    right--;
                } else if (!(wall & 0x8000)) {
                    right++;
                }
                func_8002D944(left, i);
                func_8002D944(right, i);
            }
        }
    }
}

void func_8002FA1C(void) {
    D_80068E98.unk164 = 0;
    D_80068E98.unk18C = 0;
    D_80068E98.unk1F0 = 0;
    D_80068E98.unk1F4 = 0;
    D_80068E98.unk224 = 0;
    D_80068E98.unk220 = 0;
    func_80015798();
    D_80068E98.unk090 = 0;
    switch (D_80060ABC) {
    case 40:
    case 41:
    case 42:
    case 58:
    case 59:
    case 60:
        break;
    default:
        D_80068E98.unk07C = func_8001A42C(LIST(lists[1]), 4, 0, 0, NULL, 0);
        D_80068E98.unk078 = func_8001A42C(LIST(lists[1]), 4, 1, 0, NULL, 0);
        D_80068E98.unk098 = func_8001A42C(LIST(lists[1]), 4, 5, 0, NULL, 0);
        D_80068E98.unk0D4 = func_8001A42C(LIST(lists[1]), 4, 22, 0, NULL, 0);
        func_800142B4(&D_80061030.unk014->programs[0], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[5], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[29], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[34], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[3], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[4], 0, 1);
        func_800142B4(&D_80061030.unk014->programs[9], 0, 1);
        break;
    }
    func_8002FDC4(1);
    *getScratchAddr(0x17) = (u32)D_8005D120;
}

void func_8002FBD0(void) {
    D_80068E98.unk0B0 = 99;
    D_80068E98.unk0AC = -1;
    D_80068E98.unk0A8 = 7;
    D_80068E98.unk170 = 0;
    D_80068E98.unk214 = 0;
    D_80068E98.unk1DC = 42;
    D_80068E98.unk1E0 = 0;
    D_80068E98.unk2D8 = 0;
    D_80068E98.unk354 = 0;
    D_80068E98.unk35C = -1;
    D_80068E98.unk2BC = 0;
    memset(D_8006B0E8, 0, SAVE_LEVEL_COUNT * sizeof(LevelRecords));
    D_80068E98.unk0A4 = 0;
    func_8002FCA0(1);
}

void func_8002FC50(void) {
    D_80068E98.unk0E8 = 0x100;
    D_80068E98.unk0EC = 0xC0;
    D_80068E98.unk0DC = 0x400;
    D_80068E98.unk0E0 = 0;
    D_80068E98.unk0E4 = 0;
    D_80068E98.unk0B4 = 0;
    D_80068E98.unk2C0 = 0x80;
    D_80068E98.unk2C4 = 0x80;
    D_80068E98.unk2C8 = 0;
    D_80068E98.unk2CC = 0;
    D_80068E98.unk2D0 = 0xFF;
    D_80068E98.unk2D4 = 0xFF;
}

void func_8002FCA0(s32 mode) {
    if (mode) {
        func_8002FC50();
        D_80068E98.unk26C = 0;
        D_80068E98.unk210 = 0;
        D_80068E98.unk074 = 0;
        D_80068E98.unk0F0 = 0;
        D_80068E98.unk230 = 0;
        D_80068E98.unk0C4 = 0;
        D_80068E98.unk0C8 = 0;
        D_80068E98.unk0CC = 0;
        D_80068E98.unk0D0 = 0;
        D_80068E98.unk118 = 0;
        D_80068E98.unk11C = 0;
        D_80068E98.unk294 = 0;
        D_80068E98.unk298 = 0;
        D_80068E98.unk31C = 0;
        D_80068E98.unk320 = 0;
        D_80068E98.unk324 = 0;
        D_80068E98.unk328 = 0;
        D_80068E98.unk2B8 = 0;
        D_80068E98.unk2E0 = 0;
        D_80068E98.unk140 = 0;
        D_80068E98.unk144 = 0;
        D_80068E98.unk120 = 0;
        D_80068E98.unk124 = 0;
        D_80068E98.unk32C = 0;
        D_80068E98.unk330 = 0;
        D_80068E98.unk334 = 0;
        D_80068E98.unk338 = 0;
        D_80068E98.unk174 = -1;
        D_80068E98.unk0B0 = 99;
        D_80068E98.unk1C4 = 99;
        D_80068E98.unk1C8 = 0;
        D_80068E98.unk0C0 = D_80068E98.unk0DC;
        D_80068E98.unk088 = 0;
        D_80068E98.unk15C = 0;
        D_80068E98.unk160 = 0;
        D_80068E98.unk178 = 0;
        D_80068E98.unk17C = 0;
        D_80068E98.unk2A4 = -1;
        D_80068E98.unk2A8 = 0;
        if (mode != 2) {
            memset(D_8006C2D8, 0, sizeof(D_8006C2D8));
        }
        D_80068E98.unk244 = 0;
        D_80068E98.unk248 = 0;
        D_80068E98.unk24C = 0;
        D_80068E98.unk0BC = NULL;
    }
    memset(D_8006AEE8, 0, sizeof(D_8006AEE8));
}

void func_8002FDC4(s32 isNew) {
    s32 i;

    D_80068E98.unk184 = 0;
    D_80068E98.boxCount = 0;
    if (D_80068E98.unk204 != 2) {
        D_80068E98.unk190 = 0;
    }
    D_80068E98.unk188 = 1;
    D_80068E98.unk258 = 0;
    D_80068E98.unk280 = 0;
    D_80068E98.unk314 = 0;
    if (isNew) {
        D_80068E98.unk174 = -1;
        D_80068E98.unk28C = 0;
        D_80068E98.unk290 = 0;
        D_80068E98.unk074 = 0;
        D_80068E98.unk0F0 = 0;
        D_80068E98.unk0A0 = 0;
        D_80068E98.unk230 = 0;
        D_80068E98.unk210 = 0;
        D_80068E98.unk2A8 = ATTEMPTS(D_80061030.unk014->levelNumber, 0) << 8;
        if (D_80068E98.unk2A8 < 0) {
            D_80068E98.unk2A8 = 0;
        }
        D_80068E98.unk2A4 = 0;
        D_80068E98.unk308 = 0;
        D_80068E98.unk1E4 = 0;
        D_80068E98.unk218 = 0;
        D_80068E98.unk22C = 0;
        D_80068E98.unk348 = 0;
    }
    func_8002AA94(NULL, NULL, NULL);
    D_80067E40.once = 0;
    D_80068E98.unk20C = 0x20;
    if (D_80068E98.unk0A4 != 0x600) {
        D_80068E98.unk208 = 0x120;
    }
    D_80060920 = 0;
    if (D_80068E98.unk084 & 0x20000001 && UNK1A20->unk378 & 0x1000000 && D_80061030.unk014->levelNumber != 14
        && D_80061030.unk014->levelNumber != 28) {
        for (i = 63; i >= 0; i--) {
            UNK1A20->unk140[i] = 0;
        }
        UNK1A20->unk138 = 0;
    }
}

void func_8002FF3C(Object *object, LevelState *state, s32 isNew, s32 mode) {
    s32 isRestart;
    s32 i;

    if (((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x2000) {
        return;
    }
    isRestart = state == &D_80065C90.states[1];
    if (mode == 0) {
        func_8001DB38(object, D_80060A90, 0x4400, 0, NULL);
        if (isNew) {
            D_80068E98.unk0F0 = 0;
            D_80068E98.boxCount = 0;
        } else {
            D_80068E98.unk0F0 += 0x100;
        }
        state->unk034 = isNew;
        state->transform = D_80060A90->transform;
        if ((object->unk120 & 0xFF) != 6 && (object->unk120 & 0xFF) != 7) {
            state->transform.position = object->transform.position;
        }
        if (D_80068E98.unk174 >= 0) {
            if (D_80068E98.unk174 != 0) {
                state->transform.position = D_80068E98.unk1F8;
            }
        }
        state->transform.rotation.x = 0;
        state->transform.rotation.y = 0;
        state->transform.rotation.z = 0;
        state->zoneName = D_80065C90.zone->name;
        state->progress = D_80065C90.progress;
        state->levelNumber = D_80061030.unk014->levelNumber;
        state->pathIndex = func_80032DF8(D_80065C90.path, 0x173, 0, 0, NULL, 2, 0);
        if (D_80068E98.unk174 >= -1 && object->properties && !isRestart) {
            state->unk038 = func_80032DF8(object->properties, 0x288, 0, 0, NULL, 2, 0);
            if (state->unk038) {
                D_80068E98.unk2A8 = ATTEMPTS(state->levelNumber, state->unk038) << 8;
                if (D_80068E98.unk2A8 < 0) {
                    D_80068E98.unk2A8 = 0;
                }
                D_80068E98.unk2A4 = state->unk038;
            }
        } else {
            state->unk038 = -1;
        }
        func_80014650(state->unkC4C);
    }
    if (mode == 2) {
        state->boxCount += D_80068E98.boxCount;
        for (i = 0; i < COUNT(state->spawns); i++) {
            state->spawns[i] |= ~state[1].spawns[i] & D_8006B688[i];
        }
    } else {
        state->boxCount = D_80068E98.boxCount;
        state->unk03C = D_80068E98.unk308;
    }
    if (mode != 2) {
        for (i = 0; i < COUNT(state->spawns); i++) {
            state->spawns[i] = D_8006B688[i];
        }
    }
}

void func_800302AC(s32 levelNumber, s32 index, s32 isRestart, s32 isKept) {
    if (index >= 0 && !isRestart) {
        if (ATTEMPTS(levelNumber, index) < 0xF && !isKept) {
            D_8006C2D8[levelNumber][index / 8] += 1 << ATTEMPT_BITS(index);
        }
        D_80068E98.unk2A8 = ATTEMPTS(levelNumber, index) << 8;
        if (D_80068E98.unk2A8 < 0) {
            D_80068E98.unk2A8 = 0;
        }
        D_80068E98.unk2A4 = index;
    } else {
        D_80068E98.unk2A8 = 0;
        D_80068E98.unk2A4 = 0;
    }
}

void func_80030388(LevelState *state) {
    s32 isRestart = state == &D_80065C90.states[1];
    EntryReference reference;
    ZoneHeader *header;
    Entry *zone;
    PathItem *path;
    s32 flags;
    s32 i;

    func_800302AC(state->levelNumber, state->unk038, isRestart, D_80068E98.unk314);
    func_8001E34C(NULL, 0x1300, 0, 0, NULL);
    if (D_80065C90.zone) {
        func_8001AC74();
        func_8001AE64(D_80065C90.zone, -1);
        header = (ZoneHeader *)D_80065C90.zone->items[0];
        D_80065C90.unk0D0 = (Entry *)-1;
        for (i = 0; i < header->neighborCount; i++) {
            if (func_8001440C(&header->neighbors[i], 0)) {
                func_8002157C(func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0));
            }
        }
        func_80014788(state->unkC4C);
        func_800165F8(D_80061A78.current);
    }
    D_80065C90.zone = NULL;
    D_80065C90.path = NULL;
    func_8004F724(D_80065C90.unk0C4);
    func_80026038();
    for (i = 0; i < COUNT(state->spawns); i++) {
        D_8006B688[i] = state->spawns[i];
    }
    if (!isRestart && D_80068E98.unk174 > 0) {
        CLEAR_FLAG(D_8006B688, SPAWN_GONE(ID(D_80068E98.unk174)));
        SET_FLAG(D_8006B688, SPAWN_UNK3(ID(D_80068E98.unk174)));
    }
    for (i = 0; i < SPAWN_COUNT; i++) {
        CLEAR_FLAG(D_8006B688, SPAWN_USED(i));
    }
    func_80020F04(D_80061030.unk014->levelNumber);
    reference.name = state->zoneName;
    zone = func_800142B4(&reference, OPEN_AND_WAIT, 1);
    path = (PathItem *)zone->items[state->pathIndex * 3 + ((ZoneHeader *)zone->items[0])->pathIndex];
    flags = 0x1A;
    if (!isRestart) {
        flags = 0x1B;
    }
    func_800215E8(zone, path, state->progress, flags);
    func_8001440C(&reference, 1);
    if (!D_80060A90) {
        func_8001A42C(LIST(lists[6]), 0, 0, 0, NULL, 1);
    }
    D_80060A90->transform = state->transform;
    D_80060A90->zone = D_80065C90.zone;
    D_80060A90->landingTime = 0;
    D_80060A90->velocity.x = 0;
    D_80060A90->velocity.y = 0;
    D_80060A90->velocity.z = 0;
    D_80060A90->unk104 = 0;
    D_80060A90->unk090.y = D_80060A90->transform.rotation.y;
    if (D_80060A90->collider) {
        D_80060A90->collider->collider = NULL;
        D_80060A90->collider = NULL;
    }
    D_80068E98.unk19C = 0;
    D_80068E98.unk068 = 0;
    D_80060AB0.unk4 = 0;
    D_80068E98.unk070 = 0xC01FFFF;
    if (!isRestart) {
        D_80068E98.unk074 += 0x100;
        if (state->unk034) {
            D_80068E98.unk210 = 0;
        } else {
            D_80068E98.unk210 += 0x100;
        }
    } else if (D_80068E98.unk074 == 0) {
        D_80068E98.unk074 = 0x100;
    }
    func_8002FDC4(0);
    D_80068E98.boxCount = state->boxCount;
    D_80068E98.unk308 = state->unk03C;
}

void func_80030780(void) {
    D_80060A88 = NULL;
    D_80068E98.unk204 = 0;
}

void func_80030794(void) {
}

void func_8003079C(void) {
    D_80060A2C = 12345;
    D_80060A30 = 0xBAEC2;
    D_80068E98.unk074 = 0x100;
    D_80068E98.unk2E0 = 0x1F;
    D_80068E98.unk210 = 0;
    D_80068E98.unk0F0 = 0;
    D_80068E98.unk0E0 = 0;
    D_80068E98.unk2A4 = -1;
    D_80068E98.unk2A8 = 0;
}

void func_800307EC(void) {
}

void func_800307F4(void) {
    s32 value;
    ObjectBody *body;

    D_80068E98.unk204 = 2;
    D_80060A60 = D_80060A88->frames;
    func_80032154(D_80060A88->seed);
    value = D_80060A88->unk00C;
    D_80061A78.drawn->unk0010 = D_80060A88->unkC7C;
    body = D_80060A90->body;
    D_80068E98.unk19C = value;
    body->box = D_80060A88->playerBox;
    D_80068E98.unk174 = -1;
    func_80030388(&D_80060A88->state);
    func_8003079C();
}

void func_800308B8(EntryReference *reference) {
    s32 arguments[2];
    Entry *entry;

    D_80061030.unk024 = 0;
    entry = func_800142B4(reference, OPEN_AND_WAIT, 1);
    reference->name = NAME_NONE;
    D_80060A88 = (DemoRecording *)entry->items[0];
    arguments[0] = 0;
    arguments[1] = 0x6400;
    func_8001A42C(LIST(lists[1]), 4, 8, 2, arguments, 1);
    func_800307F4();
}

void func_80030940(EntryReference *reference) {
    s32 count = func_800122E4(&D_80061030, KIND_PBAK);
    char name[8] = "pb??B";

    if (count == 0) {
        reference->name = NAME_NONE;
        if (D_80060ABC != 2) {
            D_80068E98.unk0A4 = 0;
        }
    } else {
        name[2] = func_80032160(count) + '0';
        name[3] = func_80012224(D_80061030.unk004);
        reference->name = func_800120AC(name);
        D_80061030.unk024 = -1;
        D_80068E98.unk204 = 3;
    }
}

void func_80030A34(Vector *result, s32 length, s32 pitch, s32 yaw) {
    s32 sine = func_8003C2F0(pitch);

    length >>= 8;
    result->y = length * sine >> 4;
    length = length * func_8003C364(pitch);
    sine = func_8003C2F0(yaw);
    length >>= 12;
    result->x = length * sine >> 4;
    result->z = length * func_8003C364(yaw) >> 4;
}

s32 func_80030AD8(s32 y, Vector *corners, Vector *lines) {
    Vector *points[4];
    Vector crossings[12]; /* y says whether crossed */
    EdgeFlags isUsed;
    s32 *index;
    Vector *crossing;
    Vector *firstCrossing;
    Vector *point;
    Vector *next;
    Vector *firstPoint;
    s8 *edge;
    s8 *usedFlag;
    s32 count;
    s32 ratio;
    s32 previous;
    s32 face;
    s32 i;

    crossing = crossings;
    for (face = 0, index = D_8005C824[0]; face < 4; face++) {
        points[0] = &corners[*index++];
        points[1] = &corners[*index++];
        points[2] = &corners[*index++];
        points[3] = &corners[*index++];
        point = points[0];
        for (i = 0; i < 3; i++, point = next) {
            crossing->y = 0;
            next = points[i + 1];
            if (point->y <= next->y) {
                if (y > point->y && y < next->y) {
                    ratio = ((y - point->y) << 8) / (next->y - point->y);
                    crossing->x = ((next->x - point->x) * ratio >> 8) + point->x;
                    crossing->z = ((next->z - point->z) * ratio >> 8) + point->z;
                    crossing->y = 1;
                }
            } else if (y > next->y && y < point->y) {
                ratio = ((y - next->y) << 8) / (point->y - next->y);
                crossing->x = ((point->x - next->x) * ratio >> 8) + next->x;
                crossing->z = ((point->z - next->z) * ratio >> 8) + next->z;
                crossing->y = 1;
            }
            crossing++;
        }
    }
    isUsed.words[0] = isUsed.words[1] = isUsed.words[2] = 0;
    count = 0;
    for (face = 0, index = D_8005C824[0]; face < 6; face++) {
        points[0] = &corners[*index++];
        points[1] = &corners[*index++];
        points[2] = &corners[*index++];
        points[3] = &corners[*index++];
        firstCrossing = NULL;
        firstPoint = NULL;
        for (i = 0, edge = D_8005C904[face]; i < 4; i++) {
            crossing = &crossings[*edge++];
            point = points[i];
            if (crossing->y == 1) {
                if (!firstCrossing) {
                    firstCrossing = crossing;
                } else {
                    lines->x = firstCrossing->x;
                    lines->z = firstCrossing->z;
                    lines->y = y;
                    lines++;
                    lines->x = crossing->x;
                    lines->z = crossing->z;
                    lines->y = y;
                    lines++;
                    count++;
                    goto nextFace;
                }
            } else if (point->y == y) {
                if (!firstPoint) {
                    firstPoint = point;
                } else {
                    previous = (i - 1) & 3;
                    if (points[previous]->y == y) {
                        usedFlag = &isUsed.edges[D_8005C904[face][previous]];
                        if (*usedFlag) {
                            goto nextFace;
                        }
                        *usedFlag = 1;
                    }
                    *lines++ = *firstPoint;
                    *lines++ = *point;
                    count++;
                    goto nextFace;
                }
            }
        }
        if (firstCrossing) {
            lines->x = firstCrossing->x;
            lines->z = firstCrossing->z;
            lines->y = y;
            lines++;
            *lines++ = *firstPoint;
            count++;
        } else if (firstPoint) {
            *lines++ = *firstPoint;
            *lines++ = *firstPoint;
            count = 1;
            break;
        }
    nextFace:;
    }
    return count;
}

s32 func_80030F88(s32 x, s32 z, Vector *corners) {
    Vector *corner;
    Vector *next;
    Vector *firstCorner;
    Vector *firstNext;
    s32 isFound = 0;
    s32 before;
    s32 after;
    s32 firstBefore;
    s32 firstAfter;
    s32 leftX;
    s32 leftY;
    s32 rightX;
    s32 rightY;
    s32 width;
    s32 ratio;
    s32 i;

    corner = corners;
    for (i = 0; i < 4; i++) {
        next = &corners[(i + 1) & 3];
        after = next->z - z;
        before = z - corner->z;
        if ((before <= 0 && after <= 0) || (before >= 0 && after >= 0)) {
            if (!isFound) {
                isFound = 1;
                firstBefore = before;
                firstAfter = after;
                firstCorner = corner;
                firstNext = next;
            } else {
                width = firstBefore + firstAfter;
                if (width == 0) {
                    width = 1;
                }
                ratio = (firstBefore << 12) / width;
                leftX = (ratio * (firstNext->x - firstCorner->x) >> 12) + firstCorner->x;
                leftY = (ratio * (firstNext->y - firstCorner->y) >> 12) + firstCorner->y;
                width = before + after;
                if (width == 0) {
                    width = 1;
                }
                ratio = (before << 12) / width;
                rightX = (ratio * (next->x - corner->x) >> 12) + corner->x;
                rightY = (ratio * (next->y - corner->y) >> 12) + corner->y;
                width = rightX - leftX;
                if (width == 0) {
                    width = 1;
                }
                ratio = ((x - leftX) << 12) / width;
                return (ratio * (rightY - leftY) >> 12) + leftY;
            }
        }
        corner = next;
    }
    return LOWEST;
}

s32 func_8003116C(Point *point, Point *corners) {
    s32 crossings[8];
    s32 *crossing;
    s32 *last;
    Point *corner;
    s32 minX;
    s32 maxX;
    s32 minZ;
    s32 maxZ;
    s32 x;
    s32 z;
    s32 pointX;
    s32 pointZ;
    s32 nextX;
    s32 nextZ;
    s32 ratio;
    s32 count;
    s32 isSwapped;
    s32 value;
    s32 swap;
    s32 i;

    minX = maxX = corners->x;
    minZ = maxZ = corners->z;
    for (i = 1, corner = &corners[1]; i < 4; i++) {
        value = corner->x;
        if (value < minX) {
            minX = value;
        }
        if (value > maxX) {
            maxX = value;
        }
        value = corner->z;
        if (value < minZ) {
            minZ = value;
        }
        if (value > maxZ) {
            maxZ = value;
        }
        corner++;
    }
    pointX = point->x;
    pointZ = point->z;
    if (pointX < minX || pointX > maxX || pointZ < minZ || pointZ > maxZ) {
        return 0;
    }
    if (minX != maxX && minZ != maxZ) {
        count = 0;
        crossing = crossings;
        x = corners->x;
        z = corners->z;
        for (i = 0; i < 4; i++, x = nextX, z = nextZ) {
            corner = &corners[(i + 1) & 3];
            nextX = corner->x;
            nextZ = corner->z;
            if (z == pointZ) {
                if (nextZ == z) {
                    *crossing++ = nextX;
                    count++;
                }
                *crossing++ = x;
                count++;
            } else if (nextZ == pointZ) {
                *crossing++ = nextX;
                count++;
            } else {
                if (z < nextZ) {
                    if (nextZ < pointZ || z > pointZ) {
                        continue;
                    }
                    ratio = ((pointZ - z) << 12) / (nextZ - z);
                    value = (ratio * (nextX - x) >> 12) + x;
                } else {
                    if (nextZ > pointZ || z < pointZ) {
                        continue;
                    }
                    ratio = ((pointZ - nextZ) << 12) / (z - nextZ);
                    value = (ratio * (x - nextX) >> 12) + nextX;
                }
                *crossing++ = value;
                count++;
            }
        }
        do {
            isSwapped = 0;
            crossing = crossings;
            for (i = count - 1; i > 0; i--) {
                swap = crossing[0];
                if (crossing[1] < swap) {
                    crossing[0] = crossing[1];
                    crossing[1] = swap;
                    isSwapped = 1;
                }
                crossing++;
            }
        } while (isSwapped);
        crossing = crossings;
        if (count > 1) {
            value = crossing[0];
            while (count > 1 && crossing[1] == value) {
                crossing++;
                count--;
            }
        }
        if (count > 2) {
            last = &crossing[count - 2];
            value = last[1];
            while (count > 2 && last[0] == value) {
                last--;
                count--;
            }
        }
        if (count == 1) {
            if (pointX == crossing[0]) {
                return 1;
            }
        } else {
            do {
                if (pointX >= crossing[0] && pointX <= crossing[1]) {
                    return 1;
                }
                count -= 2;
                crossing += 2;
            } while (count > 0);
        }
        return 0;
    }
    return 1;
}

void func_8003148C(Box *result, Box *box, MATRIX *matrix, Vector *position) {
    Vector turned;
    Vector center;
    Vector sideX;
    Vector sideY;
    Vector sideZ;
    s32 size;

    center.x = (box->min.x + box->max.x) >> 1;
    center.y = (box->min.y + box->max.y) >> 1;
    center.z = (box->min.z + box->max.z) >> 1;
    center.x /= 16;
    center.y /= 16;
    center.z /= 16;
    func_80018DD4(&center, matrix, &turned);
    turned.x <<= 4;
    turned.y <<= 4;
    turned.z <<= 4;
    turned.x += position->x;
    turned.y += position->y;
    turned.z += position->z;
    size = (box->max.x - box->min.x) >> 2;
    sideX.x = size * matrix->m[0][0] >> 12;
    if (sideX.x < 0) {
        sideX.x = -sideX.x;
    }
    sideX.y = size * matrix->m[1][0] >> 12;
    if (sideX.y < 0) {
        sideX.y = -sideX.y;
    }
    sideX.z = size * matrix->m[2][0] >> 12;
    if (sideX.z < 0) {
        sideX.z = -sideX.z;
    }
    size = (box->max.y - box->min.y) >> 2;
    sideY.x = size * matrix->m[0][1] >> 12;
    if (sideY.x < 0) {
        sideY.x = -sideY.x;
    }
    sideY.y = size * matrix->m[1][1] >> 12;
    if (sideY.y < 0) {
        sideY.y = -sideY.y;
    }
    sideY.z = size * matrix->m[2][1] >> 12;
    if (sideY.z < 0) {
        sideY.z = -sideY.z;
    }
    size = (box->max.z - box->min.z) >> 2;
    sideZ.x = size * matrix->m[0][2] >> 12;
    if (sideZ.x < 0) {
        sideZ.x = -sideZ.x;
    }
    sideZ.y = size * matrix->m[1][2] >> 12;
    if (sideZ.y < 0) {
        sideZ.y = -sideZ.y;
    }
    sideZ.z = size * matrix->m[2][2] >> 12;
    if (sideZ.z < 0) {
        sideZ.z = -sideZ.z;
    }
    size = (sideX.x + sideY.x + sideZ.x) * 2;
    result->max.x = turned.x + size;
    result->min.x = turned.x - size;
    size = (sideX.y + sideY.y + sideZ.y) * 2;
    result->max.y = turned.y + size;
    result->min.y = turned.y - size;
    size = (sideX.z + sideY.z + sideZ.z) * 2;
    result->max.z = turned.z + size;
    result->min.z = turned.z - size;
}

s32 func_800317C0(Area *area, Vector *position) {
    if (position->x >= area->position.x << 8 && position->y >= area->position.y << 8
        && position->z >= area->position.z << 8 && position->x < (area->position.x + area->size.x) << 8
        && position->y < (area->position.y + area->size.y) << 8 && position->z < (area->position.z + area->size.z) << 8) {
        return 1;
    }
    return 0;
}

s32 func_80031868(Entry *zone, Vector *position) {
    return func_800317C0(&((ZoneSpace *)zone->items[1])->area, position);
}

s32 func_8003188C(Vector *position, Box *box) {
    if (position->x >= box->min.x && position->y >= box->min.y && position->z >= box->min.z && position->x < box->max.x
        && position->y < box->max.y && position->z < box->max.z) {
        return 1;
    }
    return 0;
}

s32 func_8003191C(Box *a, Box *b) {
    if (a->min.y <= b->max.y && a->max.y > b->min.y && a->max.x > b->min.x && a->max.z > b->min.z
        && a->min.x <= b->max.x && a->min.z <= b->max.z) {
        return 1;
    }
    return 0;
}

s32 func_800319B8(Box *inner, Box *outer) {
    if (inner->min.x >= outer->min.x && inner->min.y >= outer->min.y && inner->min.z >= outer->min.z
        && inner->max.x < outer->max.x && inner->max.y < outer->max.y && inner->max.z < outer->max.z) {
        return 1;
    }
    return 0;
}

/* Estimates of the distance */
s32 func_80031A54(Vector *a, Vector *b) {
    Vector delta;

    delta.x = ABS(a->x - b->x);
    delta.y = ABS(a->y - b->y);
    delta.z = ABS(a->z - b->z);
    if (delta.x >= delta.y && delta.x >= delta.z) {
        return delta.x + (delta.y + delta.z) / 4;
    }
    if (delta.y >= delta.x && delta.y >= delta.z) {
        return delta.y + (delta.x + delta.z) / 4;
    }
    return delta.z + (delta.y + delta.x) / 4;
}

s32 func_80031B50(Vector *a, Vector *b) {
    Vector delta;

    delta.x = ABS(a->x - b->x);
    delta.z = ABS(a->z - b->z);
    if (delta.x >= delta.z) {
        return delta.x + delta.z / 4;
    }
    return delta.z + delta.x / 4;
}

s32 func_80031BD0(Object *object, Vector *a, Vector *b, s32 rangeX, s32 rangeY, s32 rangeZ) {
    s32 lowestX = -rangeX;
    s32 lowestY = -rangeY;
    s32 lowestZ = -rangeZ;
    s32 distance;

    if ((distance = a->x - b->x) > rangeX || distance < lowestX || (distance = a->y - b->y) > rangeY
        || distance < lowestY || (distance = a->z - b->z) > rangeZ || distance < lowestZ) {
        if (object) {
            object->statusA |= 0x8000;
        }
        return 1;
    }
    return 0;
}

s32 func_80031C74(Vector *a, Vector *b) {
    Vector delta;

    delta.x = (a->x - b->x) >> 8;
    delta.y = (a->y - b->y) >> 8;
    delta.z = (a->z - b->z) >> 8;
    return func_8003D9DC(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z) << 8;
}

s32 func_80031CF0(Vector *a, Vector *b) {
    Vector delta;

    delta.x = (a->x - b->x) >> 8;
    delta.z = (a->z - b->z) >> 8;
    return func_8003D9DC(delta.x * delta.x + delta.z * delta.z) << 8;
}

/* Less exact, for long distances */
s32 func_80031D4C(Vector *a, Vector *b) {
    Vector delta;

    delta.x = (a->x - b->x) >> 16;
    delta.z = (a->z - b->z) >> 16;
    return func_8003D9DC(delta.x * delta.x + delta.z * delta.z) << 16;
}

s32 func_80031DA8(Vector *from, Vector *to) {
    return ratan2(to->x - from->x, to->z - from->z) & ANGLE_MASK;
}

s32 func_80031DDC(Vector *from, Vector *to) {
    return ratan2(to->x - from->x, to->y - from->y) & ANGLE_MASK;
}

/* Factor 0x100 reaches the target */
s32 func_80031E10(s32 angle, s32 target, s32 factor) {
    s32 difference = SIGNED_ANGLE(target - angle);

    return (angle + ((factor * difference) >> 8)) & ANGLE_MASK;
}

s32 func_80031E34(s32 angle, s32 target, s32 factor, s32 limit) {
    s32 difference = SIGNED_ANGLE(target - angle);

    if (difference > 0 && difference > limit) {
        difference = limit;
    } else if (difference < 0 && difference < -limit) {
        difference = -limit;
    }
    return (angle + ((factor * difference) >> 8)) & ANGLE_MASK;
}

void func_80031E84(Vector *rotation, Vector *direction, s32 yaw) {
    s32 x = -direction->x;
    s32 z = -direction->z;
    s32 angle = ratan2(x, z) & ANGLE_MASK;
    s32 difference = angle - (yaw & ANGLE_MASK);
    s32 length;

    if (difference > 0x800) {
        difference -= 0x1000;
    } else if (difference < -0x800) {
        difference += 0x1000;
    }
    rotation->y = angle;
    if (difference >= -0x400 && difference <= 0x400) {
        angle = -angle;
        length = ((z >> 8) * func_8003C364(angle) >> 4) - ((x >> 8) * func_8003C2F0(angle) >> 4);
        func_8003C2F0(angle);
        func_8003C364(angle);
        rotation->x = ratan2(direction->y, length) & ANGLE_MASK;
    } else {
        rotation->x = -0x400;
    }
    rotation->z = 0;
}

s32 func_80031F9C(s32 angle, s32 target) {
    s32 difference = SIGNED_ANGLE(target - angle);

    return (angle + (difference >> 1)) & ANGLE_MASK;
}

s32 func_80031FB4(Box *box, Area *area) {
    if (area->position.x << 8 < box->max.x && area->position.y << 8 < box->max.y && area->position.z << 8 < box->max.z
        && (area->position.x + area->size.x) << 8 >= box->min.x && (area->position.y + area->size.y) << 8 >= box->min.y
        && (area->position.z + area->size.z) << 8 >= box->min.z) {
        return 1;
    }
    return 0;
}

void func_8003205C(void) {
}

s32 func_80032064(s32 limit) {
    s32 value;

    if (!limit) {
        return 0;
    }
    D_800609D4 = D_800609D4 * 0x41C64E6D + 12345;
    value = D_800609D4 / 15 % 0x7FFFFFF;
    return ABS(value) % limit;
}

void func_80032144(void) {
    D_800609D4 = 12345;
}

void func_80032154(s32 seed) {
    D_800609D4 = seed;
}

/* Not repeated by demos */
s32 func_80032160(s32 limit) {
    s32 value;

    if (!limit) {
        return 0;
    }
    D_800609D8 = D_800609D8 * 0x41C64E6D + 12345;
    value = D_800609D8 / 15 % 0x7FFFFFF;
    return ABS(value) % limit;
}

void func_80032240(void) {
    D_800609D8 = 12345;
}

s32 func_80032250(s32 a, s32 b) {
    return ABS(a - b);
}

s32 func_80032268(s32 sectors, s32 sector, u32 *buffer) {
    CdlLOC position;

    CdIntToPos(sector, &position);
    CdControl(CdlSetloc, &position.minute, NULL);
    CdRead(sectors, buffer, CdlModeSpeed);
    return CdReadSync(0, NULL) == 0;
}

/* names and places of ISO 9660 */
s32 func_800322D0(void) {
    char name[32];
    s32 folders[4];
    s32 sector;
    s32 folderSector;
    s32 size;
    s32 number;
    s32 i;
    s32 j;
    PathRecord *folder;
    FileRecord *file;
    u8 *buffer = malloc(SECTOR_SIZE);

    if (func_80032268(1, 16, (u32 *)buffer) != 1 || strncmp(((VolumeDescriptor *)buffer)->signature, "CD001", 5) != 0) {
        goto failed;
    }
    printf("rfs\n");
    memcpy(&sector, ((VolumeDescriptor *)buffer)->pathTable, sizeof(sector));
    if (func_80032268(1, sector, (u32 *)buffer) != 1) {
        goto failed;
    }
    folder = (PathRecord *)buffer;
    for (i = 0; i < 4; i++) {
        folders[i] = -1;
    }
    j = 0;
    while ((u8 *)folder < buffer + SECTOR_SIZE) {
        if (!folder->nameLength) {
            break;
        }
        memcpy(name, folder->name, folder->nameLength);
        name[folder->nameLength] = '\0';
        memcpy(&folderSector, folder->sector, sizeof(folderSector));
        if (strlen(name) == 2 && (name[0] == 'S' || name[0] == 's')) {
            folders[name[1] - '0'] = folderSector;
        }
        j++;
        folder = (PathRecord *)((u8 *)folder + (folder->nameLength + 8 + (folder->nameLength & 1)));
        if (j >= 128) {
            break;
        }
    }
    for (i = 0; i < 4; i++) {
        if (folders[i] != -1 && func_80032268(1, folders[i], (u32 *)buffer) != 1) {
            goto failed;
        }
        file = (FileRecord *)buffer;
        j = 0;
        while ((u8 *)file < buffer + SECTOR_SIZE) {
            if (!file->length) {
                break;
            }
            memcpy(&sector, file->sector, sizeof(sector));
            memcpy(&size, file->size, sizeof(size));
            switch (j) {
            case 0:
                strcpy(name, ".");
                break;
            case 1:
                strcpy(name, "..");
                break;
            default:
                memcpy(name, file->name, file->nameLength);
                name[file->nameLength] = '\0';
                break;
            }
            if (name[0] == 'S' || name[0] == 's') {
                if (name[7] >= 'A') {
                    number = (name[6] - '0') * 16 + (name[7] - 'A' + 10);
                } else {
                    number = (name[6] - '0') * 16 + (name[7] - '0');
                }
                if (name[11] == 'D' || name[11] == 'd') {
                    D_8006C4D8[number].sector = sector;
                    D_8006C4D8[number].size = size;
                } else {
                    D_8006C4D8[number].pagesSector = sector;
                }
            }
            if (strncmp(name, "WARP", 4) == 0) {
                D_8006C4D8[61].sector = sector;
                D_8006C4D8[61].size = size;
            }
            j++;
            file = (FileRecord *)((u8 *)file + file->length);
            if (j >= 64) {
                break;
            }
        }
    }
    free(buffer);
    return 1;

failed:
    free(buffer);
    return 0;
}

static inline s32 interpolate(s32 from, s32 to, s32 fraction) {
    return ((((to - from) * fraction >> 7) + 1) >> 1) + from;
}

void *func_80032710(PropertyBlock *properties, s32 id, s32 position, s32 index, s32 *count, s32 mode, s32 *buffer,
                    s32 wanted, Property **found) {
    PropertyTable *table;
    Property *items;
    Property *property;
    u16 *counts;
    s16 *times;
    u8 *values;
    u8 *next;
    u8 *target;
    s32 itemCount;
    s32 valueCount;
    s32 amount;
    s32 low;
    s32 high;
    s32 middle;
    s32 item;
    s32 time;
    s32 skipped;
    s32 start;
    s32 duration;
    s32 passed;
    s32 fraction;
    s32 type;
    s32 from;
    s32 to;
    s32 i;

    table = &properties->table;
    high = table->count;
    if (high > 0) {
        high--;
        low = 0;
        items = table->items;
        while (1) {
            middle = (low + high) >> 1;
            property = &items[middle];
            if (id == property->id) {
                break;
            }
            if (property->id < id) {
                low = middle + 1;
            } else {
                high = middle - 1;
            }
            if (high < low) {
                goto nextBlock;
            }
        }
        if (found) {
            *found = property;
        }
        counts = (u16 *)((u8 *)table + property->offset);
        itemCount = property->itemCount;
        if (property->type & PROPERTY_COUNTS) {
            times = (s16 *)(counts + itemCount);
        } else {
            times = (s16 *)(counts + 1);
            valueCount = *counts;
            counts = NULL;
        }
        if (property->type & PROPERTY_TIMES) {
            values = (u8 *)(times + itemCount);
        } else {
            values = (u8 *)times;
            times = NULL;
        }
        values = (u8 *)(((u32)values + 3) & ~3);
        if (mode == FIND_ITEM) {
            if (position >= itemCount) {
                return NULL;
            }
            item = position;
        } else {
            if (!times) {
                return NULL;
            }
            time = position >> 8;
            if (time < times[0]) {
                return NULL;
            }
            high = property->itemCount - 1;
            item = 0;
            if (time >= times[high]) {
                item = high;
            } else {
                while (1) {
                    middle = (item + high) >> 1;
                    if (time >= times[middle]) {
                        item = middle;
                        if (time < times[middle + 1]) {
                            break;
                        }
                        item++;
                    } else {
                        high = middle;
                    }
                }
            }
            if (mode != FIND_BEFORE) {
                if (mode == FIND_EXACT) {
                    if (times[item] != time) {
                        return NULL;
                    }
                } else {
                    if (counts) {
                        valueCount = counts[item];
                    }
                    amount = wanted;
                    if (!amount) {
                        amount = valueCount;
                    }
                    if (valueCount < index + amount) {
                        return NULL;
                    }
                    if (count) {
                        *count = valueCount;
                    }
                    SKIP_ITEMS();
                    target = (u8 *)buffer;
                    if (item != property->itemCount - 1 && (!counts || valueCount == counts[1])) {
                        next = values + valueCount * property->size;
                        start = times[item] << 8;
                        duration = (times[item + 1] << 8) - start;
                        passed = position - start;
                        if (passed) {
                            fraction = (passed << 8) / duration;
                            type = property->type & PROPERTY_TYPE;
                            switch (type) {
                            case 1:
                            case 0x11:
                                while (amount--) {
                                    if (type == 1) {
                                        from = *values;
                                        to = *next;
                                    } else {
                                        from = *(s8 *)values;
                                        to = *(s8 *)next;
                                    }
                                    *target = interpolate(from, to, fraction);
                                    target += sizeof(u8);
                                    values += sizeof(u8);
                                    next += sizeof(u8);
                                }
                                break;
                            case 2:
                            case 0x12:
                                while (amount--) {
                                    if (type == 2) {
                                        from = *(u16 *)values;
                                        to = *(u16 *)next;
                                    } else {
                                        from = *(s16 *)values;
                                        to = *(s16 *)next;
                                    }
                                    *(u16 *)target = interpolate(from, to, fraction);
                                    target += sizeof(u16);
                                    values += sizeof(u16);
                                    next += sizeof(u16);
                                }
                                break;
                            case 3:
                            case 4:
                            case 5:
                            case 0x13:
                                while (amount--) {
                                    from = *(s32 *)values;
                                    to = *(s32 *)next;
                                    *(s32 *)target = interpolate(from, to, fraction);
                                    target += sizeof(s32);
                                    values += sizeof(s32);
                                    next += sizeof(s32);
                                }
                                break;
                            case 6:
                                while (amount--) {
                                    from = ((ShortVector *)values)->x;
                                    to = ((ShortVector *)next)->x;
                                    ((ShortVector *)target)->x = interpolate(from, to, fraction);
                                    from = ((ShortVector *)values)->y;
                                    to = ((ShortVector *)next)->y;
                                    ((ShortVector *)target)->y = interpolate(from, to, fraction);
                                    from = ((ShortVector *)values)->z;
                                    to = ((ShortVector *)next)->z;
                                    ((ShortVector *)target)->z = interpolate(from, to, fraction);
                                    target += sizeof(ShortVector);
                                    values += sizeof(ShortVector);
                                    next += sizeof(ShortVector);
                                }
                                break;
                            case 7:
                                while (amount--) {
                                    from = ((Vector *)values)->x;
                                    to = ((Vector *)next)->x;
                                    ((Vector *)target)->x = interpolate(from, to, fraction);
                                    from = ((Vector *)values)->y;
                                    to = ((Vector *)next)->y;
                                    ((Vector *)target)->y = interpolate(from, to, fraction);
                                    from = ((Vector *)values)->z;
                                    to = ((Vector *)next)->z;
                                    ((Vector *)target)->z = interpolate(from, to, fraction);
                                    target += sizeof(Vector);
                                    values += sizeof(Vector);
                                    next += sizeof(Vector);
                                }
                                break;
                            }
                            return buffer;
                        }
                    }
                    i = amount * property->size;
                    while (i--) {
                        *target++ = *values++;
                    }
                    return buffer;
                }
            }
        }
        if (counts) {
            valueCount = counts[item];
        }
        if (index >= valueCount) {
            return NULL;
        }
        if (count) {
            *count = valueCount;
        }
        SKIP_ITEMS();
        return values;
    }
nextBlock:
    if (properties->next) {
        return func_80032710(properties->next, id, position, index, count, mode, buffer, wanted, found);
    }
    return NULL;
}

s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing) {
    s32 buffer[4];
    Property *property;
    void *value = func_80032710(properties, id, position, unknown, count, unknown2, buffer, 1, &property);

    if (!value) {
        return missing;
    }
    switch (property->type & 0x1F) {
    case 1:
        return *(u8 *)value;
    case 0x11:
        return *(s8 *)value;
    case 2:
        return *(u16 *)value;
    case 0x12:
        return *(s16 *)value;
    default:
        return *(s32 *)value;
    }
}

s32 func_80032EDC(void *properties, s32 id, s32 position, s32 unknown) {
    s32 buffer[4];
    s32 count;

    if (!func_80032710(properties, id, position, 0, &count, unknown, buffer, 1, NULL)) {
        return 0;
    }
    return count;
}

void _SsSetNrpnVabAttr0(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr1(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr2(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr3(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr4(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr5(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr6(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr7(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr8(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr9(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr10(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr11(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr12(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr13(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr14(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr15(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr16(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr17(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr18(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}

void _SsSetNrpnVabAttr19(s16 vab, s16 program, s16 tone, VagAtr attributes, s16 unknown, u8 unknown2) {
}
