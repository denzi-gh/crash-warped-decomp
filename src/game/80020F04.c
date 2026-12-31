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

#define SPAWN_NUMBER(id) ((id) & 0x1FF)
#define SPAWN_LEVEL(id) ((id) >> 9)
#define SPAWN_FREE 1

#define ZONE_NEAR 1

/* properties of a path */
#define PATH_INDEX 0x173
#define PATH_EVENTS 0x198
#define PATH_POINTS 0x27F

#define FULL 0x400

#define MESSAGE_COUNT 8
#define BLEND_COUNT 1

enum {
    TO_START = 1,
    TO_END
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
    u8 unk004[6];
    s8 unk00A;
    s8 unk00B;
    s32 unk00C;
    u8 unk010[0x10];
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
    u8 unk074[0x38];
    s32 unk0AC;
    u8 unk0B0[8];
    CameraMessage messages[MESSAGE_COUNT];
    PathReference unk138;
} Struct8005C634;

extern Struct8005C634 D_8005C634;
extern u16 D_8006AEE8[0x100];

void func_80012EAC(void);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
void func_80018A54(void);
void func_8001AA98(Entry *zone);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
void func_800215E8(Entry *zone, void *path, s32 progress, s32 flags);
s32 func_800214B8(Entry *zone, Entry *other);
void func_80021530(Entry *zone);
void func_8002157C(Entry *zone);
void func_80022DA0(s32 count, u32 *references, s32 flags, s32 users);
void func_800233DC(Vector *position, s32 isSudden);
s32 func_80023B68(s32 mode, PathReference *found, s32 sides);
void func_80024590(Vector *position);
void func_800247DC(Vector *position, s32 isSudden);
void func_80024E80(Vector *position);
void func_8002513C(void);
void func_80025188(Vector *position);
s32 func_80025CE8(PathPlace *places, s32 count, PathPlace *result, s32 unknown);
void func_80026038(void);
s32 func_8002616C(PathPlace *place, Vector *position, s32 *distanceToStart, s32 *distanceToEnd, s32 *angle);
s32 func_80026464(PathPlace *places, Vector *position, s32 distance, s32 toStart, s32 angle, s32 count);
s32 func_8002697C(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
s32 func_80027298(PathPlace *place, Vector *position, s32 distance, s32 cosine, s32 sine, s32 mode, s32 *progress);
void CamProcessMessage(CameraMessage *message);
void func_800280A4(s32 flags);
s32 func_800284E8(PathPlace *found, PathPlace *place, s32 all);
void func_80028740(void *path, s32 progress, Transform *result, Vector *unknown, s32 unknown2);
s32 func_80028A78(void);
s32 func_80031E10(s32 angle, s32 target, s32 factor);
u32 *func_80032710(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 *unknown3,
                   s32 unknown4, Property **property);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
s32 func_80032EDC(void *properties, s32 id, s32 position, s32 unknown);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
s32 func_8003D9DC(u32 value); /* square root */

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

void func_80022C9C(void *path, s32 position, s32 direction) {
    s32 count;
    u32 *references;

    references = func_80032710(path, direction == TO_END ? 0x209 : 0x208,
                               direction == TO_END ? position - 0x100 : position + 0x100, 0, &count, 1, NULL, 0, NULL);
    if (references && count) {
        func_80022DA0(count, references, 0x14, 1);
    }
    references = func_80032710(path, direction == TO_END ? 0x208 : 0x209, position, 0, &count, 1, NULL, 0, NULL);
    if (references && count) {
        func_80022DA0(count, references, 0xC, 1);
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

s32 func_80023DBC(PathReference *reference, Vector *position, Transform *result) {
    PathPlace place;
    s32 distanceToStart;
    s32 distanceToEnd;
    s32 angle;
    s32 progress;
    s32 cosine;
    s32 sine;

    place.zone = func_800142B4(&reference->zone, OPEN_AND_WAIT, 0);
    place.path = PATH(place.zone, reference->pathIndex);
    place.progress = reference->progress;
    place.direction = reference->direction;
    func_8002616C(&place, position, &distanceToStart, &distanceToEnd, &angle);
    cosine = func_8003C364(angle);
    sine = func_8003C2F0(angle);
    if (func_8002697C(&place, position, distanceToStart, cosine, sine, 4, &progress)) {
        return 1;
    }
    func_80028740(place.path, progress, result, NULL, 0);
    return 0;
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
    s32 distanceToStart;
    s32 distanceToEnd;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &distanceToStart, &distanceToEnd, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, distanceToEnd, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, distanceToStart, 1, angle, 1);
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
    s32 distanceToStart;
    s32 distanceToEnd;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &distanceToStart, &distanceToEnd, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, distanceToEnd, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, distanceToStart, 1, angle, 1);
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
    s32 distanceToStart;
    s32 distanceToEnd;
    s32 angle;
    s32 direction;
    s32 count;

    places[0].zone = D_80065C90.zone;
    places[0].path = D_80065C90.path;
    places[0].progress = D_80065C90.progress;
    direction = func_8002616C(places, position, &distanceToStart, &distanceToEnd, &angle);
    if (direction > 0) {
        count = func_80026464(places, position, distanceToEnd, 0, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else if (direction < 0) {
        count = func_80026464(places, position, distanceToStart, 1, angle, 1);
        func_80025CE8(places, count, &next, isSudden ? 0x100 : -1);
        func_800215E8(next.zone, next.path, next.progress, 0);
    } else {
        func_800215E8(D_80065C90.zone, D_80065C90.path, D_80065C90.progress, 0);
    }
    func_80025188(position);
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
    if (D_8005C634.unk0AC) {
        otherAngle = angles[1];
        if (D_8005C634.unk0AC == FULL) {
            angle = otherAngle;
        } else {
            angle = func_80031E10(angle, otherAngle, D_8005C634.unk0AC >> 2);
        }
    }
    return angle;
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
        D_8005C634.unk00C = message->arguments[0];
        break;
    default:
        printf("ERROR CamProcessMessage():  Unknown opcode (%d)\n", message->opcode);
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
