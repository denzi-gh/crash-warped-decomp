#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"

#define ABS(value) ((value) < 0 ? -(value) : (value))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ANGLE_MASK 0xFFF /* 0x1000 is one turn */
#define SIGNED_ANGLE(angle) ((angle) << 20 >> 20) /* -0x800 to 0x7FF */

#define ONE 0x1000
#define FRACTION_BITS 12
#define HALF_TURN 0x800

#define MAX_TICKS 102
#define TICKS_OF_SPEED 1020
#define STEP_OF_FRAME(speed) ((s32)((speed) * MIN(D_80061A78.shown->unk0018, MAX_TICKS)) / TICKS_OF_SPEED)

#define SCREEN_CENTER_X 256
#define SCREEN_CENTER_Y 108

#define PLAYER_MEMORY 0x100

#define STATUS_TURNS_BACK 0x8
#define STATUS_TURNED 0x800
#define STATUS_TURNS_SMOOTHLY 0x20000000

/* in bytes, two fit together */
#define TO_PLACE(object, pointer) ((s32)(pointer) - (s32)VARIABLES(object))
#define FROM_PLACE(object, place) ((s32 *)((place) + (s32)VARIABLES(object)))

typedef struct {
    Object *sender;
    s32 event;
    s32 count;
    s32 condition;
    s32 receiverCount;
    s32 answerCount;
    s32 *arguments;
} EventToSend;

extern MATRIX D_80065C70;

void func_80018DD4(Vector *vector, MATRIX *matrix, Vector *result);
s32 func_8001997C(Object *object, ObjectCallback *callback, void *argument);
void func_80019A38(ObjectVisit *visit, ObjectCallback *callback, void *argument);
s32 func_8001DDF4(Object *object, EventToSend *event);
s32 func_80038E28(Object *object, s32 flags, s32 *result);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
void func_8004F6A4(MATRIX *matrix);
void func_8004F6C4(s32 *first, s32 *second, s32 *third);

s32 func_8001D588(Object *object, s32 argumentCount, s32 unknown) {
    s32 *oldFrame = object->frame;
    s32 places;

    object->frame = object->stack;
    places = TO_PLACE(object, object->frame - argumentCount) | TO_PLACE(object, oldFrame) << 16;
    *object->stack++ = unknown;
    *object->stack++ = (s32)object->code;
    *object->stack++ = places;
    return DONE;
}

s32 func_8001D5E8(Object *object, u32 *unknown) {
    u32 places;
    u32 framePlace;
    s32 oldUnknown;

    object->stack = object->frame + 2;
    places = *object->stack;
    framePlace = places >> 16;
    if (!framePlace) {
        return REMOVE_OBJECT;
    }
    object->code = (u32 *)*--object->stack;
    oldUnknown = *--object->stack;
    if (unknown) {
        *unknown = (*unknown & 0xFFFF0000) | (oldUnknown & 0xFFFF);
    }
    object->stack = FROM_PLACE(object, places & 0xFFFF);
    object->frame = FROM_PLACE(object, framePlace);
    return DONE;
}

s32 func_8001E34C(Object *sender, s32 event, s32 condition, s32 count, s32 *arguments) {
    EventToSend sent;

    sent.sender = sender;
    sent.event = event;
    sent.count = count;
    sent.condition = condition;
    sent.receiverCount = 0;
    sent.answerCount = 0;
    sent.arguments = arguments;
    func_80019A38(func_8001997C, (ObjectCallback *)func_8001DDF4, &sent);
    if (sender) {
        sender->result = sent.answerCount;
    }
    return DONE;
}

s32 func_8001E3BC(Object *sender, Object *receiver, s32 event, s32 condition, s32 count, s32 *arguments) {
    EventToSend sent;

    sent.sender = sender;
    sent.event = event;
    sent.count = count;
    sent.condition = condition;
    sent.receiverCount = 0;
    sent.answerCount = 0;
    sent.arguments = arguments;
    func_8001997C(receiver, (ObjectCallback *)func_8001DDF4, &sent);
    if (sender) {
        sender->result = sent.answerCount;
    }
    return DONE;
}

s32 func_8001E42C(Object *object, s32 codePlace, s32 count, s32 *arguments) {
    s32 i;

    for (i = 0; i < count; i++) {
        *object->stack++ = *arguments++;
    }
    func_8001D588(object, count, 0xFFFF);
    object->code = &((u32 *)object->program->items[1])[codePlace & 0x3FFF];
    return func_80038E28(object, 3, NULL);
}

s32 func_8001FAC8(s32 angle, s32 target, s32 speed, Object *object) {
    s32 step = STEP_OF_FRAME(speed);
    s32 difference = SIGNED_ANGLE(target - angle);
    s32 distance = ABS(difference);

    if (object && object->statusB & STATUS_TURNS_SMOOTHLY) {
        if (distance < step * 4) {
            if (distance < step * 2) {
                if (distance < step) {
                    step /= 8;
                } else {
                    step /= 4;
                }
            } else if (distance < step * 3) {
                step /= 2;
            } else {
                step = step * 3 / 4;
            }
        }
    }
    if (distance < step) {
        angle = target;
        if (object) {
            object->statusA |= STATUS_TURNED;
        }
    } else {
        if (ABS(distance) == HALF_TURN && target >= HALF_TURN) {
            difference = -difference;
        }
        if (difference < 0) {
            angle = (angle - step) & ANGLE_MASK;
            if (object) {
                object->statusA |= STATUS_TURNS_BACK;
            }
        } else {
            angle = (angle + step) & ANGLE_MASK;
            if (object) {
                object->statusA &= ~STATUS_TURNS_BACK;
            }
        }
    }
    return angle;
}

s32 func_8001FC40(s32 angle, s32 target, s32 speed, Object *object) {
    s32 step = STEP_OF_FRAME(speed);
    s32 difference = SIGNED_ANGLE(target - angle);

    if (difference == 0 || (ABS(difference) < ABS(step) && (step ^ difference) >= 0)) {
        angle = target;
        if (object) {
            object->statusA |= STATUS_TURNED;
        }
    } else {
        angle = (angle + step) & ANGLE_MASK;
    }
    return angle;
}

s32 func_8001FD08(s32 value, s32 target, s32 step) {
    s32 difference = target - value;

    if (step > 0 && ABS(difference) < step) {
        return target;
    }
    if (difference > 0) {
        return value + step;
    }
    return value - step;
}

s32 func_8001FD58(s32 angle, s32 period, s32 steepness) {
    s32 shift;
    s32 wave;

    angle &= ANGLE_MASK;
    shift = period > 0xFFFF ? 2 : 0;
    wave = func_8003C2F0((angle % period << 11) / period - 0x400) * steepness >> FRACTION_BITS;
    wave = wave >= ONE ? ONE : MAX(-ONE, wave);
    wave = ((wave + ONE) >> shift) * period >> (FRACTION_BITS + 1 - shift);
    return angle / period * period + wave;
}

void func_8001FE98(MATRIX *matrix, Vector *rotation, Vector *scale) {
    MATRIX turn;
    s32 sineZ;
    s32 cosineZ;
    s32 sineX;
    s32 cosineX;
    s32 sineY;
    s32 cosineY;

    sineZ = func_8003C2F0(rotation->z & ANGLE_MASK);
    cosineZ = func_8003C364(rotation->z & ANGLE_MASK);
    matrix->m[0][0] = cosineZ;
    matrix->m[0][1] = 0;
    matrix->m[0][2] = sineZ;
    matrix->m[1][0] = 0;
    matrix->m[1][1] = ONE;
    matrix->m[1][2] = 0;
    matrix->m[2][0] = -sineZ;
    matrix->m[2][1] = 0;
    matrix->m[2][2] = cosineZ;
    sineX = func_8003C2F0(rotation->x);
    cosineX = func_8003C364(rotation->x);
    turn.m[0][0] = ONE;
    turn.m[0][1] = 0;
    turn.m[0][2] = 0;
    turn.m[1][0] = 0;
    turn.m[1][1] = cosineX;
    turn.m[1][2] = -sineX;
    turn.m[2][0] = 0;
    turn.m[2][1] = sineX;
    turn.m[2][2] = cosineX;
    MulMatrix(matrix, &turn);
    sineY = func_8003C2F0(-((rotation->z - rotation->y) & ANGLE_MASK));
    cosineY = func_8003C364(-((rotation->z - rotation->y) & ANGLE_MASK));
    turn.m[0][0] = cosineY;
    turn.m[0][1] = 0;
    turn.m[0][2] = sineY;
    turn.m[1][0] = 0;
    turn.m[1][1] = ONE;
    turn.m[1][2] = 0;
    turn.m[2][0] = -sineY;
    turn.m[2][1] = 0;
    turn.m[2][2] = cosineY;
    MulMatrix(matrix, &turn);
    if (scale) {
        ScaleMatrix(matrix, scale);
    }
}

void func_8001FFF0(Vector *point, Vector *position, Vector *rotation, Vector *scale, s32 unknown, Vector *result) {
    MATRIX matrix;
    Vector turned;
    Vector vector;

    func_8001FE98(&matrix, rotation, scale);
    vector.x = point->x >> 4;
    vector.y = point->y >> 4;
    vector.z = point->z >> 4;
    func_80018DD4(&vector, &matrix, &turned);
    turned.x <<= 4;
    turned.y <<= 4;
    turned.z <<= 4;
    result->x = turned.x + position->x;
    result->y = turned.y + position->y;
    result->z = turned.z + position->z;
}

void func_800200C8(Object *object, s32 unknown, Vector *point, Vector *result) {
    MATRIX *matrix = &object->body->pose.matrix;
    Vector turned;
    Vector vector;

    vector.x = point->x >> 4;
    vector.y = point->y >> 4;
    vector.z = point->z >> 4;
    func_80018DD4(&vector, matrix, &turned);
    turned.x <<= 4;
    turned.y <<= 4;
    turned.z <<= 4;
    result->x = turned.x + object->transform.position.x;
    result->y = turned.y + object->transform.position.y;
    result->z = turned.z + object->transform.position.z;
}

s32 func_80020184(Vector *vector, Vector *result) {
    MATRIX matrix;
    MATRIX turn;
    Transform *view = &D_80065C90.transform;
    s32 sineZ;
    s32 cosineZ;
    s32 sineY;
    s32 cosineY;

    sineZ = func_8003C2F0(-view->rotation.z);
    cosineZ = func_8003C364(-view->rotation.z);
    matrix.m[0][0] = cosineZ;
    matrix.m[0][1] = -sineZ;
    matrix.m[0][2] = 0;
    matrix.m[1][0] = sineZ;
    matrix.m[1][1] = cosineZ;
    matrix.m[1][2] = 0;
    matrix.m[2][0] = 0;
    matrix.m[2][1] = 0;
    matrix.m[2][2] = ONE;
    sineY = func_8003C2F0(-D_80065C90.unk114);
    cosineY = func_8003C364(-D_80065C90.unk114);
    turn.m[0][0] = cosineY;
    turn.m[0][1] = 0;
    turn.m[0][2] = sineY;
    turn.m[1][0] = 0;
    turn.m[1][1] = ONE;
    turn.m[1][2] = 0;
    turn.m[2][0] = -sineY;
    turn.m[2][1] = 0;
    turn.m[2][2] = cosineY;
    MulMatrix(&matrix, &turn);
    turn.m[0][0] = matrix.m[0][0];
    turn.m[0][1] = matrix.m[1][0];
    turn.m[0][2] = matrix.m[2][0];
    turn.m[1][0] = matrix.m[0][1];
    turn.m[1][1] = matrix.m[1][1];
    turn.m[1][2] = matrix.m[2][1];
    turn.m[2][0] = matrix.m[0][2];
    turn.m[2][1] = matrix.m[1][2];
    turn.m[2][2] = matrix.m[2][2];
    func_80018DD4(vector, &turn, result);
    return DONE;
}

s32 func_800202CC(Vector *position, Vector *result, s32 unknown) {
    Vector *view;
    SVECTOR distance;
    Vector point;
    s32 flags;

    point.x = position->x;
    point.y = position->y;
    point.z = position->z;
    SetRotMatrix(&D_80065C90.unk020);
    func_8004F6A4(&D_80065C70);
    view = &D_80065C90.transform.position;
    distance.vx = (point.x - view->x) >> 8;
    distance.vy = (point.y - view->y) >> 8;
    distance.vz = (point.z - view->z) >> 8;
    RotTrans(&distance, result, &flags);
    result->x <<= 8;
    result->y = -(result->y << 8);
    result->z <<= 8;
    return DONE;
}

s32 func_800203A4(Vector *position, Vector *result) {
    Vector *view;
    SVECTOR distance;
    Vector point;
    s32 screen;
    s32 depth;
    s32 flags;
    s32 first;
    s32 second;
    s32 third;

    point.x = position->x;
    point.y = position->y;
    point.z = position->z;
    SetRotMatrix(&D_80065C90.unk020);
    func_8004F6A4(&D_80065C70);
    view = &D_80065C90.transform.position;
    distance.vx = (point.x - view->x) >> 8;
    distance.vy = (point.y - view->y) >> 8;
    distance.vz = (point.z - view->z) >> 8;
    RotTransPers(&distance, &screen, &depth, &flags);
    result->x = ((s16)screen - SCREEN_CENTER_X) << 8;
    result->y = (SCREEN_CENTER_Y - (screen >> 16)) << 8;
    func_8004F6C4(&first, &second, &third);
    result->z = third << 8;
    return DONE;
}

s32 func_8002049C(void) {
    Object *object;
    ObjectList *list;
    s32 i;

    D_80060A90 = NULL;
    D_80068E98.objects = malloc(sizeof(Object) * OBJECT_COUNT);
    D_80068E98.unk000 = malloc(sizeof(Object) + PLAYER_MEMORY);
    if (!D_80068E98.objects || !D_80068E98.unk000) {
        return NO_MEMORY;
    }
    D_80068E98.unk050 = 0;
    D_80068E98.frameCount = 0;
    D_80068E98.unk000->body = &D_80068E98.playerBody;
    D_80068E98.freeObjects.type = OBJECT_LIST;
    D_80068E98.freeObjects.child = D_80068E98.objects;
    for (i = 0; i < OBJECT_COUNT; i++) {
        object = &D_80068E98.objects[i];
        object->body = (ObjectBody *)&D_80068E98.poses[i];
        object->type = OBJECT_FREE;
        object->parent = LIST(freeObjects);
        object->child = NULL;
        object->sibling = i < OBJECT_COUNT - 1 ? &D_80068E98.objects[i + 1] : NULL;
    }
    for (i = 0; i < OBJECT_LIST_COUNT; i++) {
        list = &D_80068E98.lists[i];
        list->type = OBJECT_LIST;
        list->child = NULL;
    }
    D_80068E98.unk000->type = OBJECT_FREE;
    D_80068E98.unk000->parent = NULL;
    D_80068E98.unk000->child = NULL;
    D_80068E98.unk000->sibling = NULL;
    return DONE;
}

void func_800205F4(void) {
    free(D_80068E98.objects);
    D_80060A90 = NULL;
    free(D_80068E98.unk000);
}

s32 func_80020638(void) {
    D_80068E98.unk060 = D_80061030.unk014->levelNumber << 8;
    if (D_80061030.unk014->unk04 == 0) {
        return -14;
    }
    return DONE;
}
