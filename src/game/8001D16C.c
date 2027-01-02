#include "collision.h"
#include "controllers.h"
#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define ANGLE_MASK 0xFFF /* 0x1000 is one turn */
#define SIGNED_ANGLE(angle) ((angle) << 20 >> 20) /* -0x800 to 0x7FF */

#define ONE 0x1000
#define FRACTION_BITS 12
#define HALF_TURN 0x800

#define MAX_TICKS 102
#define TICKS_OF_SPEED 1020
#define TICKS MIN(D_80061A78.shown->unk0018, MAX_TICKS)
#define TICKS_OF_FRAME 34
#define FRAMES_OF_SECOND 30
#define STEP_OF_FRAME(speed) ((s32)((speed) * TICKS) / TICKS_OF_SPEED)

#define SCREEN_CENTER_X 256
#define SCREEN_CENTER_Y 108

#define PLAYER_MEMORY 0x100

/* memory of the player */
#define LOWEST_FLOOR 0
#define STICK_ANGLE 12
#define PROGRAM_FRAME 13
#define SPRING_DEPTH 15
#define SPRING_SPEED 16

#define OBJECT_KIND(object) ((object)->stateFlags >> 28)
#define PROGRAM_KIND(object) (((ProgramHeader *)(object)->program->items[0])->unk04)

#define NO_STATE 0xFF
#define NO_ANSWER -26

/* places in the code */
#define NO_CODE 0x3FFF
#define OWN_CODE 0x4000
#define CODE_OF_EVENT 0x8000
#define CODE_PLACE(place) ((place) & 0x3FFF)
#define CODE_OF_STATE(object, place) \
    ((place) == NO_CODE ? NULL \
     : (place) & OWN_CODE ? (u32 *)(object)->unk014->items[1] + CODE_PLACE(place) \
                          : (u32 *)(object)->program->items[1] + CODE_PLACE(place))

/* first numbers of a wait */
#define WAIT_START(wait) ((wait) & 0xFFFFFF)
#define WAIT_FRAMES(wait) ((wait) >> 24)

#define NO_DIRECTION 8
#define LOWEST_DISTANCE 0x99

#define POINT_SHIFT 0x30E
#define PROGRESS(point) ((point) << 8)
#define POINT_NUMBER(progress) ((progress) >> 8)
#define FRACTION(progress) ((progress) & 0xFF)

/* estimate, within limits */
#define LENGTH(a, b) ((a) > (b) ? (a) + (b) / 2 : (b) + (a) / 2)
#define CLAMP(value, low, high) ((value) >= (high) ? (high) : (value) < (low) ? (low) : (value))

#define ON_FLOOR 0x1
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

typedef struct {
    Vector position;
    Vector rotation;
} OldPlace;

typedef struct {
    s32 speedUp;
    s32 highestSpeed;
    s32 slowDown;
    s32 slowDownTurning;
    s32 slowDownFree;
    s32 turnSpeed;
} Movement;

/* on a slope */
typedef struct {
    s32 floor;
    u8 unk04[0xC];
    Vector *rotation;
} SlopePlace;

extern s32 D_8006087C;
extern ModelRequest *D_80060A98;
extern MATRIX D_80065C70;
extern Vector D_8006AED8;

Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
void func_80015798(void);
void func_80018DD4(Vector *vector, MATRIX *matrix, Vector *result);
s32 func_80019900(Object *object, ObjectCallback *callback, void *argument);
s32 func_8001997C(Object *object, ObjectCallback *callback, void *argument);
void func_80019A38(ObjectVisit *visit, ObjectCallback *callback, void *argument);
void func_8001AB64(void);
void func_8001B0BC(Object *object, Vector *scale);
void func_8001B630(Object *object, DrawSettings *settings);
void func_8001B7A0(Object *object, DrawSettings *settings);
s32 func_8001CA68(Object *object, s32 unknown);
s32 func_8001D588(Object *object, s32 argumentCount, s32 unknown);
s32 func_8001D674(Object *object, s32 isRunning);
s32 func_8001DDF4(Object *object, void *argument);
s32 func_8001E78C(Object *object, OldPlace *old, DrawSettings *settings);
s32 func_8001E4BC(Object *object, Movement *movement, Vector *oldPosition);
s32 func_8001FAC8(s32 angle, s32 target, s32 speed, Object *object);
s32 func_8001FC40(s32 angle, s32 target, s32 speed, Object *object);
void func_8001FFF0(Vector *point, Vector *position, Vector *rotation, Vector *scale, s32 unknown, Vector *result);
s32 func_80020184(Vector *vector, Vector *result);
s32 func_80020670(Object *object, s32 progress, Vector *position);
void func_8002AA94(Object *object, Vector *velocity, ZoneQuery *query);
s32 func_8002B838(Object *object, Vector *position, ZoneQuery *query);
Collider *func_8002D0E8(Object *object, s32 unknown, s32 index);
void func_8002D85C(void);
void func_8002D8C8(void);
s32 func_8002D8E0(void);
s32 func_8003188C(Vector *position, Box *box);
s32 func_8003191C(Box *a, Box *b);
s32 func_80031BD0(Object *object, Vector *a, Vector *b, s32 rangeX, s32 rangeY, s32 rangeZ);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
s32 func_80032EDC(void *properties, s32 id, s32 position, s32 unknown);
s32 func_80038E28(Object *object, s32 flags, EventAnswer *answer);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
s32 func_8003D9DC(u32 value); /* square root */
s32 func_80044CA0(Vector *slope, Object *object, Struct800676B0 *renderer, Vector *velocity);
void func_8004F6A4(MATRIX *matrix);
void func_8004F6C4(s32 *first, s32 *second, s32 *third);
void func_8005D968(Struct800676B0 *renderer);
long ratan2(long y, long x);

Movement D_8005C380[] = {
    {0, 512000, 0, 0, 2048, 0},
    {2560000, 700000, 0, 2560000, 5120000, 0x800},
    {1280000, 700000, 0, 640000, 640000, 0xF00},
    {1638400, 700000, 0, 102400, 24576000, 0x800},
    {2560000, 819200, 0, 2560000, 2560000, 0x800},
    {1706666, 409600, 0, 2560000, 2560000, 0x800},
    {853333, 409600, 0, 640000, 640000, 0xF00},
    {400000, 1200000, 30, 1280000, 1280000, 0x800},
    {400000, 700000, 30, 1280000, 1280000, 0x400},
    {640000, 150000, 0, 5120000, 5120000, 0x4000},
    {3700000, 440000, 0, 5120000, 5120000, 0x4000},
    {400000, 1000000, 248, 0, 0, 0x4000},
    {200000, 1000000, 253, 0, 0, 0x4000},
    {400000, 1800000, 248, 0, 0, 0x4000},
    {400000, 1400000, 30, 1280000, 1280000, 0x800},
    {640000, 300000, 0, 5120000, 5120000, 0x4000},
    {640000, 150000, 0, 5120000, 5120000, 0x4000},
    {2560000, 921600, 0, 2560000, 2560000, 0x800},
    {1280000, 921600, 0, 640000, 640000, 0xF00},
    {2560000, 921600, 30, 2560000, 6400000, 0x800},
    {1280000, 921600, 30, 640000, 920000, 0xF00},
    {2560000, 450000, 0, 2560000, 5120000, 0x800},
    {1280000, 450000, 0, 320000, 640000, 0xF00},
    {2560000, 947200, 0, 2560000, 2560000, 0x800},
    {1280000, 819200, 0, 640000, 640000, 0xF00},
};

Movement *D_80060924 = &D_8005C380[11];

static inline void set_vector(Vector *vector, s32 x, s32 y, s32 z) {
    vector->x = x;
    vector->y = y;
    vector->z = z;
}

void func_8001D16C(s32 isRunning) {
    D_80068E98.frameCount = D_80061A78.drawn->unk0010 / TICKS_OF_FRAME;
    func_8002D8C8();
    switch (OBJECT_KIND(D_80060A90)) {
    case 8:
        set_vector(&D_80068E98.unk384, 0x9C4000, 0x9C4000, 0x9C4000);
        break;
    case 13:
        set_vector(&D_80068E98.unk384, 0x1F4000, 0x1F4000, 0x1F4000);
        break;
    default:
        set_vector(&D_80068E98.unk384, 0x96000, 0xAF000, 0x96000);
        break;
    }
    func_8001AB64();
    if (D_80060A90) {
        D_80060A98 = NULL;
        func_80019A38(func_80019900, (ObjectCallback *)func_8001D674, (void *)isRunning);
        if (OBJECT_KIND(D_80060A90) == 10 || (OBJECT_KIND(D_80060A90) == 14 && D_80068E98.unk084 & 0x40000000)) {
            func_8002B838(D_80060A90, &D_80060A90->transform.position, &D_80067E40);
        }
    }
    *getScratchAddr(23) = (u32)D_8005D120;
}

s32 func_8001D2D4(Object *object, s32 number, s32 count, s32 *arguments) {
    u32 *onceCode = object->onceCode;
    ProgramState *state;
    s32 i; /* counter, then result */

    if (number == NO_STATE) {
        return -14;
    }
    object->state = number;
    state = (ProgramState *)object->program->items[4] + number;
    object->statusC = state->statusC;
    object->unk014 = func_800142B4((EntryReference *)object->unk010->items[2] + state->unk08, OPEN_AND_WAIT, 0);
    object->code = CODE_OF_STATE(object, state->code);
    object->eventCode = CODE_OF_STATE(object, state->eventCode);
    object->frameCode = CODE_OF_STATE(object, state->frameCode);
    object->onceCode = NULL;
    object->frame = VARIABLES(object);
    object->stack = &VARIABLES(object)[((ProgramHeader *)object->program->items[0])->stackPlace];
    object->stateFlags = state->stateFlags;
    object->statusA |= 0x20020;
    for (i = 0; i < count; i++) {
        *object->stack++ = arguments[i];
    }
    func_8001D588(object, count, 0xFFFF);
    if (onceCode) {
        func_8001D588(object, 0, 0xFFFF);
        object->code = onceCode;
        i = func_80038E28(object, 0x13, NULL);
        if (IS_ERROR(i)) {
            return i;
        }
    } else {
        *object->stack++ = 0;
    }
    object->unk0E0 = D_80068E98.frameCount;
    if (object->frameCode && object == D_80068E98.unk050) {
        func_8001D588(object, 0, 0xFFFF);
        object->code = object->frameCode;
        i = func_80038E28(object, 3, NULL);
        if (IS_ERROR(i)) {
            return i;
        }
    }
    return DONE;
}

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

s32 func_8001D674(Object *object, s32 isRunning) {
    DrawSettings settings;
    OldPlace old;
    s32 isAllowed;
    s32 result;
    u32 wait;

    if (object == D_80060A90) {
        func_80015798();
    }
    D_80068E98.unk050 = object;
    isAllowed = D_80068E98.unk084 & 8;
    if (isAllowed) {
        if (object->stateFlags & 0x40000) {
            isRunning = 1;
        }
        if ((object->statusB & 0x2000000 || object->stateFlags & 0x8000) && D_80068E98.unk084 & 0x8000) {
            isAllowed = 1;
        } else {
            switch (PROGRAM_KIND(object)) {
            case 0x100:
                isAllowed = D_80068E98.unk084 & 0x20;
                break;
            case 0x300:
            case 0x500:
            case 0x600:
                isAllowed = D_80068E98.unk084 & 0x80;
                break;
            case 0x200:
                isAllowed = D_80068E98.unk084 & 0x100;
                break;
            case 0x400:
            case 0x900:
                isAllowed = D_80068E98.unk084 & 0x400;
                break;
            }
        }
    }
    if (isRunning && isAllowed) {
        object->unk0DC = D_80068E98.frameCount;
        if (object->statusB & 0x10) {
            old.position = object->transform.position;
            old.rotation = object->transform.rotation;
        }
        if (object->frameCode) {
            func_8001D588(object, 0, 0xFFFF);
            object->code = object->frameCode;
            result = func_80038E28(object, 3, NULL);
            if (IS_ERROR(result)) {
                return result;
            }
        }
        wait = object->stack[-1];
        if (D_80068E98.frameCount - WAIT_START(wait) >= WAIT_FRAMES(wait) || WAIT_FRAMES(wait) < 2) {
            object->stack--;
            result = func_80038E28(object, 4, NULL);
            if (IS_ERROR(result)) {
                return result;
            }
        }
        func_8001CA68(object, isRunning);
        func_8001E78C(object, &old, &settings);
        object->statusA &= ~0x20;
    } else {
        func_8001B630(object, &settings);
    }
    if (object->animation && (object->unk120 & 0xFF) != 1 && !(object->statusB & 0x100) && D_80068E98.unk084 & 4) {
        if ((object->statusB & 0x2000000 || object->stateFlags & 0x8000) && D_80068E98.unk084 & 0x4000) {
            isAllowed = 1;
        } else {
            isAllowed = 0;
            switch (PROGRAM_KIND(object)) {
            case 0x100:
                if (D_80068E98.unk084 & 0x10 && (D_80068E98.unk19C & 1 || D_8006087C || object->unk108 != 4)) {
                    isAllowed = 1;
                }
                break;
            case 0x300:
            case 0x500:
            case 0x600:
                isAllowed = D_80068E98.unk084 & 0x40;
                break;
            case 0x200:
                isAllowed = D_80068E98.unk084 & 0x200;
                if (!isRunning && !(object->stateFlags & 0x40000) && D_80068E98.unk090) {
                    isAllowed = 0;
                }
                break;
            case 0x400:
            case 0x900:
                isAllowed = D_80068E98.unk084 & 0x800;
                break;
            }
        }
        if (!isRunning && !(D_80068E98.unk084 & 0x8000000) && !(object->stateFlags & 0x40000)) {
            isAllowed = 0;
        }
        if (isAllowed) {
            func_8001B7A0(object, &settings);
        }
    }
    D_80068E98.unk050 = NULL;
    return DONE;
}

s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments) {
    EventAnswer answer;
    s32 state;
    u32 status;
    u32 blocked;
    s32 isBlocked;
    s32 result = NO_ANSWER;
    s32 i;

    if (!receiver || receiver->type == OBJECT_FREE
        || event >> 8 >= ((ProgramHeader *)receiver->program->items[0])->eventCount) {
        if (sender) {
            sender->result = 0;
        }
        return DONE;
    }
    if (sender) {
        sender->result = 1;
    }
    receiver->unk05C = sender;
    if (receiver->eventCode) {
        *receiver->stack++ = event;
        *receiver->stack++ = (s32)arguments;
        func_8001D588(receiver, 2, 0xFFFF);
        receiver->code = receiver->eventCode;
        result = func_80038E28(receiver, 8, &answer);
        if (result != NO_ANSWER) {
            if (IS_ERROR(result)) {
                return result;
            }
            state = answer.state;
        }
        if (sender) {
            sender->result = answer.isAccepted;
        }
    }
    if (IS_ERROR(result)) {
        state = ((u16 *)receiver->program->items[3])[event >> 8];
        if (sender) {
            sender->result = state != NO_STATE;
        }
        if (state & CODE_OF_EVENT) {
            receiver->event = event;
            for (i = 0; i < count; i++) {
                *receiver->stack++ = arguments[i];
            }
            func_8001D588(receiver, count, 0xFFFF);
            receiver->code = (u32 *)receiver->program->items[1] + CODE_PLACE(state);
            return func_80038E28(receiver, 3, NULL);
        }
    }
    if (state != NO_STATE) {
        status = receiver->statusC;
        if (event == 0x1800 || event == 0x2600 || event == 0x1900 || event == 0x2500) {
            status &= ~2;
        }
        blocked = ((ProgramState *)receiver->program->items[4])[state].stateFlags;
        if (receiver == D_80060A90 && (receiver->unk108 >= 2 && receiver->unk108 <= 4)) {
            isBlocked = (status | 0x402) & blocked;
        } else {
            isBlocked = status & blocked;
        }
        if (!isBlocked) {
            receiver->event = event;
            if (event == 0x1800 || event == 0x1900) {
                receiver->statusA |= 0x10000;
            }
            func_8001D2D4(receiver, state, count, arguments);
            return DONE;
        }
    }
    if (state != NO_STATE && sender) {
        sender->result = 0;
    }
    return DONE;
}

s32 func_8001DDF4(Object *object, void *argument) {
    EventToSend *sent = argument;
    Vector position;
    Vector step;
    Box area;
    Collider *own;
    s32 isHit;
    s32 hits;
    s32 count;
    s32 i;
    s32 j;

    if (sent->condition) {
        switch (sent->condition) {
        case 4:
            if (PROGRAM_KIND(object) != 0x300 && PROGRAM_KIND(object) != 0x400) {
                return DONE;
            }
        case 1: {
            Collider *collider;

            if (object == sent->sender) {
                return DONE;
            }
            if (sent->condition == 1) {
                if (!(object->statusB & 0x10)) {
                    return DONE;
                }
                if (sent->sender->collider == object) {
                    break;
                }
            }
            collider = func_8002D0E8(object, 0, -2);
            if (!collider) {
                return DONE;
            }
            own = func_8002D0E8(sent->sender, 0, -2);
            if (!own) {
                func_8002D85C();
                return DONE;
            }
            isHit = func_8003191C(&collider->box, &own->box);
            func_8002D85C();
            func_8002D85C();
            if (!isHit) {
                return DONE;
            }
            break;
        }
        case 3:
            if (PROGRAM_KIND(object) != 0x300 && PROGRAM_KIND(object) != 0x400) {
                return DONE;
            }
        case 2:
            own = func_8002D0E8(sent->sender, 0, -2);
            if (!own) {
                return DONE;
            }
            isHit = func_8003188C(&object->transform.position, &own->box);
            func_8002D85C();
            if (!isHit) {
                return DONE;
            }
            break;
        case 6:
            if (PROGRAM_KIND(object) != 0x300) {
                return DONE;
            }
            if (func_80031BD0(NULL, &object->transform.position, &sent->sender->transform.position, 0xC8000,
                              0x12C000, 0xC8000)) {
                return DONE;
            }
            hits = 0;
            if (object->animation && *(u8 *)object->animation == 1) {
                count = object->body->pose.frames[0]->boxCount;
            } else {
                count = 1;
            }
            step.x = sent->sender->velocity.x / 16;
            step.y = sent->sender->velocity.y / 16;
            step.z = sent->sender->velocity.z / 16;
            for (i = 0; i < count; i++) {
                Collider *collider;

                collider = func_8002D0E8(object, 0, i);
                if (!collider) {
                    return DONE;
                }
                position.x = sent->sender->transform.position.x;
                position.y = sent->sender->transform.position.y;
                position.z = sent->sender->transform.position.z;
                for (j = 0; j < 16; j++) {
                    hits |= func_8003188C(&position, &collider->box);
                    position.x += step.x;
                    position.y += step.y;
                    position.z += step.z;
                }
                func_8002D85C();
            }
            if (!hits) {
                return DONE;
            }
            break;
        case 5: {
            Collider *collider;

            if (PROGRAM_KIND(object) != 0x300 && PROGRAM_KIND(object) != 0x400) {
                return DONE;
            }
            collider = func_8002D0E8(object, 0, -2);
            if (!collider) {
                return DONE;
            }
            area.min.x = sent->sender->transform.position.x - sent->sender->unk090.x;
            area.min.y = sent->sender->transform.position.y - sent->sender->unk090.y;
            area.min.z = sent->sender->transform.position.z - sent->sender->unk090.z;
            area.max.x = sent->sender->unk090.x + sent->sender->transform.position.x;
            area.max.y = sent->sender->unk090.y + sent->sender->transform.position.y;
            area.max.z = sent->sender->unk090.z + sent->sender->transform.position.z;
            isHit = func_8003191C(&collider->box, &area);
            func_8002D85C();
            if (!isHit) {
                return DONE;
            }
            if (sent->receiverCount >= 3 && sent->receiverCount % 5) {
                sent->receiverCount++;
                return DONE;
            }
            break;
        }
        }
    }
    sent->receiverCount++;
    func_8001DB38(sent->sender, object, sent->event, sent->count, sent->arguments);
    if (sent->sender && sent->sender->result) {
        sent->answerCount++;
        if (sent->sender == D_80060A90 && sent->event == 0x2E00) {
            object->statusB &= ~0x10;
        }
    }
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
    func_80019A38(func_8001997C, func_8001DDF4, &sent);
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
    func_8001997C(receiver, func_8001DDF4, &sent);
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

s32 func_8001E4BC(Object *object, Movement *movement, Vector *oldPosition) {
    Vector step;
    Vector turned;
    s32 angle = D_80065BC8.controllers[0].stickAngle;
    s32 distance = D_80065BC8.controllers[0].stickDistance;
    s32 direction = D_80065BC8.controllers[0].stickDirection;
    s32 slowdown;
    s32 x;
    s32 z;

    if (distance < LOWEST_DISTANCE || !(object->statusB & 0x80)) {
        direction = NO_DIRECTION;
        distance = 0;
    } else {
        object->unk090.y =
            func_8001FAC8(object->unk090.y, (D_80065C90.unk114 + angle) & ANGLE_MASK, movement->turnSpeed, NULL);
    }
    distance = distance * STEP_OF_FRAME(movement->speedUp) >> 8;
    step.x = (func_8003C2F0(angle) >> 4) * distance >> 8;
    step.y = 0;
    step.z = (func_8003C364(angle) >> 4) * distance >> 8;
    func_80020184(&step, &turned);
    object->velocity.x += turned.x;
    object->velocity.z += turned.z;
    if (direction == NO_DIRECTION || !(object->statusA & 0x2000000)) {
        slowdown = movement->slowDown;
        if (!(object->statusA & 0x2000000)) {
            slowdown = 199;
        }
        object->velocity.x = object->velocity.x * slowdown >> 8;
        object->velocity.z = object->velocity.z * slowdown >> 8;
    }
    object->velocity.x = CLAMP(object->velocity.x, -movement->highestSpeed, movement->highestSpeed);
    object->velocity.z = CLAMP(object->velocity.z, -movement->highestSpeed, movement->highestSpeed);
    x = (object->transform.position.x - oldPosition->x) >> 6;
    z = (object->transform.position.z - oldPosition->z) >> 6;
    object->unk104 = (func_8003D9DC(x * x + z * z) << 8) * 30;
    if (object->unk104 < 0x6400) {
        if (direction != NO_DIRECTION) {
            object->unk104 = 0x6400;
        }
    } else if (object->unk104 > movement->highestSpeed) {
        object->unk104 = movement->highestSpeed;
    }
}

s32 func_8001E78C(Object *object, OldPlace *old, DrawSettings *settings) {
    Movement *movement;
    Object *carried;
    u32 oldStatus;
    u32 isMoving;
    s32 gravity;
    s32 distance;
    s32 angle;
    s32 target;
    s32 difference;
    s32 pitch;
    s32 height;
    s32 step;

    if (!object->statusB) {
        object->statusA &= 0xF8CA207E;
        func_8001B0BC(object, &object->transform.scale);
        func_8001B630(object, settings);
        object->collider = NULL;
        return DONE;
    }
    isMoving = object->statusB & 0x80;
    oldStatus = object->statusA;
    carried = object->collider;
    if (object == D_80060A90) {
        if (oldStatus & 0x2000000
            || (D_80068E98.frameCount - object->memory[PROGRAM_FRAME] < 11 && !(object->stateFlags & 0x282000))) {
            if (!(object->stateFlags & 0x282000)) {
                D_80060924 = &D_8005C380[11];
                func_8001E4BC(object, D_80060924, &D_8006AED8);
            } else {
                if (!(oldStatus & 0x2000000)) {
                    object->velocity.x = object->velocity.x * 230 >> 8;
                    object->velocity.z = object->velocity.z * 230 >> 8;
                }
                object->velocity.x = CLAMP(object->velocity.x, -D_8005C380[13].highestSpeed,
                                           D_8005C380[13].highestSpeed);
                object->velocity.y = CLAMP(object->velocity.y, -D_8005C380[13].highestSpeed,
                                           D_8005C380[13].highestSpeed);
                object->velocity.z = CLAMP(object->velocity.z, -D_8005C380[13].highestSpeed,
                                           D_8005C380[13].highestSpeed);
            }
            goto moved;
        }
        switch (OBJECT_KIND(object)) {
        case 1:
        case 8:
        case 9:
        case 10:
            isMoving = 0;
            break;
        }
    }
    if (isMoving && D_80068E98.unk0A4 == 0x100) {
        movement = &D_8005C380[0];
        if (object->stateFlags & 4) {
            if (OBJECT_KIND(object) == 2) {
                movement = object->unk108 == 5 ? &D_8005C380[4] : &D_8005C380[10];
            } else if (OBJECT_KIND(object) == 4) {
                movement = &D_8005C380[15];
            } else if (object->stateFlags & 0x200000) {
                movement = &D_8005C380[9];
            } else if (object->stateFlags & 0x80000) {
                movement = OBJECT_KIND(object) == 3 || object->unk108 == 5 ? &D_8005C380[14] : &D_8005C380[7];
            } else if (object->statusA & 0x2000) {
                movement = &D_8005C380[5];
            } else {
                switch (OBJECT_KIND(object)) {
                case 3:
                    movement = object->unk108 == 5 ? &D_8005C380[23] : &D_8005C380[17];
                    break;
                case 11:
                    movement = &D_8005C380[19];
                    break;
                case 12:
                    movement = &D_8005C380[21];
                    break;
                default:
                    movement = object->unk108 == 5 ? &D_8005C380[4] : &D_8005C380[1];
                    break;
                }
            }
        }
        if (object->stateFlags & 8) {
            if (object->stateFlags & 0x80000) {
                movement = OBJECT_KIND(object) == 3 || object->unk108 == 5 ? &D_8005C380[14] : &D_8005C380[8];
            } else if (object->statusA & 0x2000) {
                movement = &D_8005C380[6];
            } else {
                switch (OBJECT_KIND(object)) {
                case 3:
                    movement = &D_8005C380[18];
                    break;
                case 2:
                    movement = &D_8005C380[2];
                    break;
                case 11:
                    movement = &D_8005C380[20];
                    break;
                case 12:
                    movement = &D_8005C380[22];
                    break;
                default:
                    movement = object->unk108 == 5 ? &D_8005C380[24] : &D_8005C380[2];
                    break;
                }
            }
        }
        if (object->stateFlags & 0x10) {
            movement = &D_8005C380[3];
        }
        distance = D_80065BC8.controllers[0].stickDistance;
        if (D_80065BC8.controllers[0].stickDirection != NO_DIRECTION) {
            angle = D_80065BC8.controllers[0].stickAngle;
            target = (D_80065C90.unk114 + angle) & ANGLE_MASK;
            object->memory[STICK_ANGLE] = target;
            difference = ABS(target - object->unk090.y);
            if (difference > HALF_TURN) {
                difference = ONE - difference;
            }
            if (object->stateFlags & 8) {
                object->unk104 += STEP_OF_FRAME(movement->speedUp) * (func_8003C364(difference) >> 6) >> 6;
                if (object->unk104 <= 0x100 && !(object->stateFlags & 0x80000)) {
                    object->unk090.y = target;
                } else if (difference < 0x7C8 || object->stateFlags & 0x80000) {
                    object->unk090.y = func_8001FAC8(object->unk090.y, target, movement->turnSpeed, NULL);
                } else {
                    object->unk104 -= STEP_OF_FRAME(movement->slowDownTurning);
                    if (object->unk104 < 0) {
                        object->unk104 = 0;
                    }
                }
            } else if (object->unk104 <= 0x100 || difference <= 0x400) {
                if (object->stateFlags & 0x80000) {
                    object->unk090.y = func_8001FAC8(object->unk090.y, target, movement->turnSpeed, NULL);
                } else {
                    object->unk090.y = target;
                }
                object->unk104 += STEP_OF_FRAME(movement->speedUp);
            } else if (movement->slowDown) {
                object->unk104 -= STEP_OF_FRAME(movement->slowDownTurning);
                if (object->unk104 < 0) {
                    object->unk104 = 0;
                }
            } else {
                object->unk104 = 0;
            }
            if (object->unk104 > movement->highestSpeed) {
                object->unk104 = movement->highestSpeed;
            }
        } else {
            distance = 0x100;
            if (!(object->statusA & 0x2000000) && movement != &D_8005C380[7] && movement != &D_8005C380[14]) {
                object->unk104 -= movement->slowDownFree / TICKS_OF_SPEED * TICKS;
                if (object->unk104 < 0) {
                    object->unk104 = 0;
                }
            }
        }
        distance = distance * object->unk104 >> 8;
        object->velocity.x = (func_8003C2F0(object->unk090.y) >> 4) * distance >> 8;
        object->velocity.z = (func_8003C364(object->unk090.y) >> 4) * distance >> 8;
    }
moved:
    if (object == D_80060A90) {
        s32 i;

        D_8006AED8 = object->transform.position;
        for (i = 7; i > 0; i--) {
            object->body->unk4C[i] = object->body->unk4C[i - 1];
        }
        object->body->unk4C[0] = oldStatus;
    }
    if (!(object->statusA & ON_FLOOR) || object->stateFlags & 8) {
        object->statusA &= 0xFACA207E;
    } else {
        object->statusA &= 0xF8CA207E;
    }
    if (object->statusB & 1) {
        object->transform.rotation.y =
            func_8001FAC8(object->transform.rotation.y, object->unk090.y, object->unk090.x, object);
    }
    if (object->statusB & 0x80000) {
        object->transform.rotation.y =
            func_8001FC40(object->transform.rotation.y, object->unk090.y, object->unk090.x, object);
    }
    if (object->statusB & 0x2000) {
        object->transform.rotation.x =
            func_8001FAC8(object->transform.rotation.x, object->unk090.z, object->unk124, NULL);
    }
    func_8001B0BC(object, &object->transform.scale);
    func_8001B630(object, settings);
    object->collider = NULL;
    if (object->statusB & 0x40) {
        Vector move;
        Vector oldPosition;
        Vector slope;
        Vector pathPosition;

        oldPosition = object->transform.position;
        move.x = STEP_OF_FRAME(object->velocity.x);
        move.y = STEP_OF_FRAME(object->velocity.y);
        move.z = STEP_OF_FRAME(object->velocity.z);
        if (object->statusB & 8) {
            object->event = 0xFF;
            *getScratchAddr(23) = (u32)D_8005D120;
            if (OBJECT_KIND(object) == 10) {
                Vector *rotation = ((SlopePlace *)object->unk134)->rotation;
                s32 x;
                s32 z;

                object->unk0FC = func_80044CA0(&slope, object, UNK1A20, &move);
                UNK1A20->unk348 = D_80060A90;
                func_8005D968(UNK1A20);
                x = ABS(slope.x) >> 8;
                z = ABS(slope.z) >> 8;
                rotation->y = ratan2(slope.x, slope.z);
                rotation->x = 0x400 - ratan2(slope.y, func_8003D9DC(x * x + z * z) << 8);
                rotation->z = 0;
                if (object->memory[LOWEST_FLOOR] > object->unk0FC) {
                    object->unk0FC = object->memory[LOWEST_FLOOR];
                }
                object->memory[LOWEST_FLOOR] = 0x80000000;
                ((SlopePlace *)object->unk134)->floor = object->unk0FC;
            } else {
                func_8002D8E0();
                func_8002AA94(object, &move, &D_80067E40);
                if (oldStatus & 0x2000000 && !(object->statusA & ON_FLOOR) && oldStatus & ON_FLOOR) {
                    object->statusA |= 0x2000000;
                }
            }
            func_8001AB64();
        } else {
            object->transform.position.x += move.x;
            object->transform.position.y += move.y;
            object->transform.position.z += move.z;
        }
        if (object->statusB & 0x8000) {
            func_80020670(object, 0, &pathPosition);
            object->unk0FC = pathPosition.y;
            if (object->statusA & 0x200) {
                object->transform.position = oldPosition;
            }
        }
        if (object->statusB & 0x1000) {
            s32 limit = object->unk090.z;

            object->velocity.x = CLAMP(object->velocity.x, -limit, limit);
            object->velocity.y = CLAMP(object->velocity.y, -limit, limit);
            object->velocity.z = CLAMP(object->velocity.z, -limit, limit);
        }
        if (object->statusB & 0x4000 && object->transform.position.y <= object->unk0FC) {
            if (OBJECT_KIND(object) == 10) {
                gravity = TICKS * 512000 / TICKS_OF_FRAME;
                if (object->memory[SPRING_SPEED] >= 0 && object->velocity.y < -gravity
                    && object->unk0DC - object->landingTime >= 2) {
                    pitch = SIGNED_ANGLE(object->transform.rotation.x) / 4;
                    pitch = CLAMP(pitch, -0x2D, 0x71);
                    object->landingSpeed = object->velocity.y;
                    object->memory[SPRING_SPEED] = object->landingSpeed * (0x80 + ABS(pitch)) >> 8;
                    object->memory[SPRING_DEPTH] = 0;
                } else {
                    height = object->unk0FC - object->transform.position.y;
                    if (height < gravity / FRAMES_OF_SECOND) {
                        goto floor;
                    }
                }
                object->landingTime = D_80068E98.frameCount;
                object->statusA |= ON_FLOOR;
                object->memory[SPRING_SPEED] += 0x1D292;
                step = object->memory[SPRING_SPEED] / FRAMES_OF_SECOND;
                object->memory[SPRING_DEPTH] += step;
                if (object->memory[SPRING_DEPTH] > 0) {
                    object->memory[SPRING_DEPTH] = 0;
                }
                object->transform.position.y =
                    MAX(object->unk0FC + object->memory[SPRING_DEPTH], object->transform.position.y);
                if (object->memory[SPRING_SPEED] > 0) {
                    object->velocity.y = step * 22;
                    object->velocity.y = object->velocity.y * TICKS_OF_FRAME / TICKS;
                }
            } else {
            floor:
                if (OBJECT_KIND(object) == 10) {
                    object->velocity.y = height * (object->unk104 * 44 / 2048000);
                    object->velocity.y = object->velocity.y * TICKS_OF_FRAME / TICKS;
                    object->memory[SPRING_SPEED] = 0;
                }
                object->statusA |= ON_FLOOR;
                object->transform.position.y = object->unk0FC;
                object->landingTime = D_80068E98.frameCount;
                if (object->velocity.y < 0) {
                    object->landingSpeed = object->velocity.y;
                    object->velocity.y = 0;
                }
            }
        }
    }
    if (object->statusB & 0x200000 && carried && oldStatus & 0x4000) {
        Vector *position = &carried->transform.position;
        Vector offset;
        Vector turn;

        offset.x = object->transform.position.x - old->position.x;
        offset.y = object->transform.position.y - old->position.y;
        offset.z = object->transform.position.z - old->position.z;
        position->x += offset.x;
        position->y += offset.y;
        position->z += offset.z;
        offset.x = position->x - object->transform.position.x;
        offset.y = position->y - object->transform.position.y;
        offset.z = position->z - object->transform.position.z;
        turn.x = SIGNED_ANGLE(object->transform.rotation.x - old->rotation.x);
        turn.y = SIGNED_ANGLE(object->transform.rotation.y - old->rotation.y);
        turn.z = object->transform.rotation.z;
        if (turn.x || turn.y) {
            func_8001FFF0(&offset, &object->transform.position, &turn, NULL, 0, position);
            carried->unk090.y += turn.y;
        }
    }
    if (object->statusB & 0x20) {
        object->velocity.y -= STEP_OF_FRAME(4096000);
        if (object->velocity.y < -3072000) {
            object->velocity.y = -3072000;
        }
    }
    if (object->statusB & 0x10) {
        Vector *range = &D_80068E98.unk384;
        s32 count;
        s32 i;

        if (!func_80031BD0(object, &object->transform.position, &D_80060A90->transform.position, range->x, range->y,
                           range->z)) {
            if (object->animation && *(u8 *)object->animation == 1) {
                count = object->body->pose.frames[0]->boxCount;
            } else {
                count = 1;
            }
            for (i = 0; i < count; i++) {
                func_8002D0E8(object, 1, i);
            }
        }
    }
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
    s32 sineZ;
    s32 cosineZ;
    s32 sineY;
    s32 cosineY;

    sineZ = func_8003C2F0(-CAMERA->rotation.z);
    cosineZ = func_8003C364(-CAMERA->rotation.z);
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
    SVECTOR distance;
    Vector point;
    s32 flags;

    point.x = position->x;
    point.y = position->y;
    point.z = position->z;
    SetRotMatrix(&D_80065C90.unk020);
    func_8004F6A4(&D_80065C70);
    distance.vx = (point.x - CAMERA->position.x) >> 8;
    distance.vy = (point.y - CAMERA->position.y) >> 8;
    distance.vz = (point.z - CAMERA->position.z) >> 8;
    RotTrans(&distance, result, &flags);
    result->x <<= 8;
    result->y = -(result->y << 8);
    result->z <<= 8;
    return DONE;
}

s32 func_800203A4(Vector *position, Vector *result) {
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
    distance.vx = (point.x - CAMERA->position.x) >> 8;
    distance.vy = (point.y - CAMERA->position.y) >> 8;
    distance.vz = (point.z - CAMERA->position.z) >> 8;
    RotTransPers(&distance, &screen, &depth, &flags);
    result->x = ((s16)screen - SCREEN_CENTER_X) << 8;
    result->y = (SCREEN_CENTER_Y - (screen >> 16)) << 8;
    func_8004F6C4(&first, &second, &third);
    result->z = third << 8;
    return DONE;
}

s32 func_8002049C(void) {
    Object *object;
    s32 i;

    D_80060A90 = NULL;
    D_80068E98.objects = malloc(sizeof(Object) * OBJECT_COUNT);
    D_80068E98.unk000 = malloc(sizeof(Object) + PLAYER_MEMORY);
    if (!D_80068E98.objects || !D_80068E98.unk000) {
        return NO_MEMORY;
    }
    D_80068E98.unk050 = NULL;
    D_80068E98.frameCount = 0;
    D_80068E98.unk000->body = &D_80068E98.playerBody;
    LIST(freeObjects)->type = OBJECT_LIST;
    *FIRST_CHILD_ADDRESS(LIST(freeObjects)) = D_80068E98.objects;
    for (i = 0; i < OBJECT_COUNT; i++) {
        object = &D_80068E98.objects[i];
        object->body = (ObjectBody *)&D_80068E98.poses[i];
        object->type = OBJECT_FREE;
        object->parent = LIST(freeObjects);
        object->child = NULL;
        object->sibling = i < OBJECT_COUNT - 1 ? &D_80068E98.objects[i + 1] : NULL;
    }
    for (i = 0; i < OBJECT_LIST_COUNT; i++) {
        LIST(lists[i])->type = OBJECT_LIST;
        *FIRST_CHILD_ADDRESS(LIST(lists[i])) = NULL;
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

s32 func_80020670(Object *object, s32 progress, Vector *position) {
    PropertyBlock *path = object->properties;
    Vector next;
    Vector direction;
    Vector nearest;
    Vector *origin;
    PathPoint *point;
    s32 shift;
    s32 count;
    s32 pointCount;
    s32 index;
    s32 fraction;
    s32 distanceX;
    s32 distanceZ;
    s32 length;
    s32 projected;
    s32 side;
    u32 status;

    if (!object || !path) {
        return -14;
    }
    if (path->zone->kind == KIND_ZDAT) {
        origin = &((ZoneSpace *)path->zone->items[1])->area.position;
        shift = func_80032DF8(path, POINT_SHIFT, 0, 0, NULL, 2, 2);
    }
    count = func_80032EDC(path, PROPERTY_POINTS, 0, 2);
again:
    index = ABS(progress) >> 8;
    pointCount = func_80032EDC(path, PROPERTY_POINTS, 0, 2);
    if (index == pointCount - 1 && index != 0) {
        fraction = FRACTION(progress) + 0x100;
        index = pointCount - 2;
    } else {
        fraction = FRACTION(progress);
    }
    point = (PathPoint *)func_80032710(path, PROPERTY_POINTS, 0, 0, NULL, 2, NULL, 0, NULL)
        + POINT_NUMBER(PROGRESS(index));
    position->x = ((point->x << shift) + origin->x) << 8;
    position->y = ((point->y << shift) + origin->y) << 8;
    position->z = ((point->z << shift) + origin->z) << 8;
    if (count == 1) {
        return count;
    }
    point++;
    next.x = ((point->x << shift) + origin->x) << 8;
    next.y = ((point->y << shift) + origin->y) << 8;
    next.z = ((point->z << shift) + origin->z) << 8;
    direction.x = next.x - position->x;
    direction.y = next.y - position->y;
    direction.z = next.z - position->z;
    if (object->statusB & 0x8000) {
        distanceX = object->transform.position.x - position->x;
        distanceZ = object->transform.position.z - position->z;
        if (POINT_NUMBER(progress) < count - 1
            && (ABS(distanceX) > object->unk134 * 2 || ABS(distanceZ) > object->unk134 * 2)) {
            progress = PROGRESS(index + 1);
            goto again;
        }
        length = func_8003D9DC(((next.x - position->x) >> 8) * ((next.x - position->x) >> 8)
                               + ((next.z - position->z) >> 8) * ((next.z - position->z) >> 8));
        if (length) {
            CVECTOR color;
            s32 offX;
            s32 offZ;

            memset(&color, 0, sizeof(color));
            color.r = 0x80;
            projected = ((distanceX >> 4) * ((next.x - position->x) >> 4)
                         + (distanceZ >> 4) * ((next.z - position->z) >> 4)) / length;
            fraction = projected / length;
            if (fraction >= 0x100 && POINT_NUMBER(progress) < count - 1) {
                progress = PROGRESS(index + 1);
                goto again;
            }
            nearest.x = (projected >> 4) * ((next.x - position->x) >> 4) / length + position->x;
            nearest.z = (projected >> 4) * ((next.z - position->z) >> 4) / length + position->z;
            offX = ABS(nearest.x - object->transform.position.x);
            offZ = ABS(nearest.z - object->transform.position.z);
            object->unk09C.y = LENGTH(offX, offZ);
            if (object->unk09C.y > object->unk134 || (fraction < 0 && index == 0) || fraction >= 0x100) {
                object->statusA |= 0x200;
            }
            side = (next.z - position->z) * (object->transform.position.x >> 8)
                - (next.x - position->x) * (object->transform.position.z >> 8)
                - next.z * (position->x >> 8) + next.x * (position->z >> 8);
            if (side < 0) {
                object->unk09C.y = -object->unk09C.y;
            }
            object->result = (progress & ~0xFF) + CLAMP(fraction, 0, 0xFF);
        } else {
            object->statusA |= 0x200;
            object->result = (progress & ~0xFF) + CLAMP(fraction, 0, 0xFF);
            object->unk09C.y = 0;
        }
    }
    status = object->statusA;
    if (object->unk0F4 < 0 || POINT_NUMBER(progress) >= count - 1) {
        object->statusA |= 4;
    } else {
        object->statusA &= ~4;
    }
    if ((object->statusA & 4) != (status & 4) && !(object->statusA & 0x10)) {
        object->statusA |= 0x10;
    } else {
        object->statusA &= ~0x10;
    }
    if (object->statusB & 4) {
        if (object->statusB & 2 && object->statusA & 4) {
            object->unk090.y = ratan2(-direction.x, -direction.z);
        } else {
            object->unk090.y = ratan2(direction.x, direction.z);
        }
        if (object->statusB & 0x800) {
            s32 x = ABS(direction.x);
            s32 z = ABS(direction.z);

            object->transform.rotation.z = ratan2(direction.x, direction.z);
            object->unk090.z = -ratan2(direction.y, LENGTH(x, z));
        }
    } else if (object->statusB & 0x800) {
        s32 x = ABS(direction.x);
        s32 z = ABS(direction.z);

        object->unk090.z = ratan2(direction.y, LENGTH(x, z));
        object->transform.rotation.z = ratan2(-direction.x, -direction.z);
    }
    next.x = (next.x - position->x) * fraction >> 8;
    next.y = (next.y - position->y) * fraction >> 8;
    next.z = (next.z - position->z) * fraction >> 8;
    position->x += next.x;
    position->y += next.y;
    position->z += next.z;
    return count;
}
