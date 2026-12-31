#include "controllers.h"
#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "sound.h"
#include "timer.h"
#include "video.h"

#define SIGN_EXTEND(value, bits) ((s32)((value) << (32 - (bits))) >> (32 - (bits)))

/* six vectors in a row */
#define VECTORS(object) ((Vector *)&(object)->transform)

#define FIRST_OPERAND(instruction) ((instruction) >> 12 & 0xFFF)
#define SECOND_OPERAND(instruction) ((instruction) & 0xFFF)
#define VARIABLE(instruction) ((instruction) >> 12 & 0x3F)
#define EVENT_ARGUMENTS(instruction) ((instruction) >> 18 & 7)
#define CODE(instruction) ((instruction) >> 24)
#define ACTION(instruction) ((instruction) >> 20 & 0xF)
#define MODE(instruction) SIGN_EXTEND((instruction) >> 15, 5)
#define UNSIGNED_MODE(instruction) ((instruction) >> 15 & 0x1F)
#define LINK(object, number) ((Object *)VARIABLES(object)[(number) & 7])

#define ANGLE_MASK 0xFFF /* 0x1000 is one turn */
#define ID(number) ((u32)(number) >> 8)

#define VARIABLE_STACK 0x1F
#define OPERAND_VARIABLE 0xE00
#define OPERAND_STACK (OPERAND_VARIABLE | VARIABLE_STACK)
#define OPERAND_NONE 0xBE0
#define OPERAND_ONE 0xBF0

#define BUTTONS(instruction) ((instruction) & 0xFFF)
#define DIRECTION(instruction) ((instruction) >> 16 & 0xF)
#define IS_OPPOSITE(instruction) ((instruction) & 0x100000)
#define DIRECTION_OF(buttons) (D_8005BF00[((buttons) & 0xF000) >> 12].number)

#define CODE_CREATE_NEEDED 0x46


#define STOPS_AT_NEW_STATE 2
#define STOPS_AT_ANIMATION 4

#define STATUS_NEW_STATE 0x20000

enum {
    TEST_PRESSED = 1,
    TEST_HELD,
    TEST_LATELY,
    TEST_HELD_LATELY
};

/* behind the directions of D_8005BF00 */
enum {
    ANY_UP = 9,
    ANY_RIGHT,
    ANY_DOWN,
    ANY_LEFT
};

enum {
    NOT_MIRRORED,
    MIRRORED,
    OTHER_SIDE
};

enum {
    OPEN_ENTRY = 1,
    CLOSE_ENTRY,
    CHECK_ENTRY,
    COUNT_UNUSED_PAGES,
    COUNT_NEEDED_PAGES,
    LOAD_ENTRY
};

#define SPAWN(number) (D_8006B688[ID(number)])

typedef struct {
    u8 x;
    u8 z;
    u8 y;
} FramePoint;

extern Vector D_8005C1A4;
extern s32 D_80060AC0;

s32 D_80060A20 = 0;
s32 *D_80060A24 = (s32 *)getScratchAddr(16);
s32 D_80060A28 = 0;

void func_80012F7C(s32 index);
s32 func_80017CA8(Object *object, s32 unknown, s32 unknown2);
s32 func_8001962C(Object *object, Object *parent);
Object *func_80019844(Object *object, ObjectSearch *search, s32 argument);
Object *func_80019AAC(Object *object, s32 id);
s32 func_80019ACC(Object *object, NearestSearch *search);
void func_8001AAC8(void);
Object *func_8001ABF8(s32 id);
void func_8001B0BC(Object *object, Vector *scale);
void func_8001B630(Object *object, DrawSettings *settings);
s32 func_8001D5E8(Object *object, u32 *unknown);
void func_8001FFF0(Vector *point, Vector *position, Vector *rotation, Vector *scale, s32 unknown, Vector *result);
void func_800200C8(Object *object, s32 unknown, Vector *point, Vector *result);
s32 func_800202CC(Vector *position, Vector *result, s32 unknown);
s32 func_800203A4(Vector *position, Vector *result);
s32 func_80020670(Object *object, s32 progress, Vector *position);
void func_80020F68(s32 number);
void func_80021008(s32 number);
Entry *func_80028D8C(Entry *zone, Vector *position);
Collider *func_8002D0E8(Object *object, s32 unknown, s32 index);
void func_8002D85C(void);
void func_8002FCA0(s32 mode);
void func_8002FF3C(Object *object, LevelState *state, s32 isNew, s32 mode);
void func_800302AC(s32 levelNumber, s32 index, s32 isRestart, s32 isKept);
void func_80030388(LevelState *state);
s32 func_8003188C(Vector *position, Box *box);
s32 func_80031A54(Vector *a, Vector *b);
s32 func_80031B50(Vector *a, Vector *b);
s32 func_80031C74(Vector *a, Vector *b);
s32 func_80031CF0(Vector *a, Vector *b);
s32 func_80031D4C(Vector *a, Vector *b);
s32 func_80031DA8(Vector *from, Vector *to);
s32 func_80031DDC(Vector *from, Vector *to);
u32 *func_80032710(void *properties, s32 id, s32 position, s32 index, s32 *count, s32 mode, s32 *buffer, s32 wanted,
                   Property **found);
void func_80033154(s32 unknown);
void func_80034C0C(void);
void func_80034C1C(s32 mode);
void func_80072194(void);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
s32 func_800145A0(void);
s32 func_800148F8(EntryReference **references, s32 count);
Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded);
s32 func_8001D2D4(Object *object, s32 state, s32 count, s32 *arguments);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E34C(Object *sender, s32 event, s32 unknown, s32 count, s32 *arguments);
s32 func_8001E3BC(Object *sender, Object *receiver, s32 event, s32 unknown, s32 count, s32 *arguments);
void func_80027D6C(s32 unknown, s32 *arguments);
u32 func_800296F8(Vector *position, Vector *step);
u32 func_80029C1C(Object *object, Vector *position);
u32 func_80029E40(Object *object, Vector *position);
u32 func_8002A22C(Object *object, Vector *position, s32 flags, s32 isSmooth);
void func_8002A728(Object *object);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
s32 func_80033864(Object *object, s32 addressOrReference, s32 volume);
s32 func_80033C54(s32 id, u32 command, u32 *argument, Object *object);
s32 *func_80035410(Object *object, u32 operand);
s32 func_8003D9DC(u32 value); /* square root */
s32 func_800450D4(s32 *unknown, s32 *unknown2, Struct800676B0 *graphics);
s32 func_8006ECF4(Video *video, s32 position);
void func_8006F21C(Video *video, void *header, s32 index, s32 changes);
Video *func_8006F280(EntryReference *reference);
void func_8006F514(Video *video);
long ratan2(long y, long x);

static inline s32 *find_variable(Object *object, u32 number, s32 isWritten) {
    s32 *place;

    if (number == VARIABLE_STACK) {
        if (!isWritten) {
            place = --object->stack;
        } else {
            place = object->stack++;
        }
    } else {
        place = &VARIABLES(object)[number];
    }
    return place;
}

static inline s32 *find_operand(Object *object, u32 operand, s32 isWritten) {
    if ((operand & OPERAND_VARIABLE) == OPERAND_VARIABLE) {
        if (operand == OPERAND_STACK) {
            return isWritten ? object->stack++ : --object->stack;
        }
        return &VARIABLES(object)[operand & 0x1FF];
    }
    return func_80035410(object, operand);
}

static inline void mirror(Object *object, u32 side) {
    switch (side) {
    case NOT_MIRRORED:
        if (object->transform.scale.x < 0) {
            object->transform.scale.x = -object->transform.scale.x;
        }
        break;
    case MIRRORED:
        if (object->transform.scale.x > 0) {
            object->transform.scale.x = -object->transform.scale.x;
        }
        break;
    case OTHER_SIDE:
        object->transform.scale.x = -object->transform.scale.x;
        break;
    }
}

static inline s32 end_event(Object *object, u32 instruction, s32 flags) {
    if (!(object->statusA & STATUS_NEW_STATE)) {
        object->stack -= EVENT_ARGUMENTS(instruction);
    } else if (flags & STOPS_AT_NEW_STATE) {
        return DONE;
    } else {
        object->stack--;
    }
    return 0;
}

s32 *func_80035410(Object *object, u32 operand) {
    s32 *numbers = (s32 *)getScratchAddr(16);
    Object *linked;
    u32 number;

    if (operand & 0x800) {
        if (operand & 0x400) {
            linked = LINK(object, operand >> 6);
            if (!linked) {
                return NULL;
            }
            return &VARIABLES(linked)[operand & 0x3F];
        }
        if (operand & 0x200) {
            if (operand & 0x100) {
                if (operand & 0x80) {
                    if (operand == OPERAND_NONE) {
                        return NULL;
                    }
                    if (operand == OPERAND_ONE) {
                        return (s32 *)1;
                    }
                } else {
                    return &object->frame[SIGN_EXTEND(operand, 7)];
                }
            } else {
                D_80060A20 = !D_80060A20;
                numbers[D_80060A20] = SIGN_EXTEND(operand, 8) << 4;
                return &numbers[D_80060A20];
            }
        } else {
            D_80060A20 = !D_80060A20;
            numbers[D_80060A20] = SIGN_EXTEND(operand, 9) << 8;
            return &numbers[D_80060A20];
        }
    } else {
        number = operand & 0x3FF;
        if (operand & 0x400) {
            return &((s32 *)object->unk014->items[2])[number];
        }
        return &((s32 *)object->unk010->items[2])[number];
    }
}

s32 *func_80035538(Object *object, u32 operand, s32 isWritten) {
    Object *linked;
    u32 number;

    if (operand & 0x800) {
        if (operand & 0x400) {
            if (operand & 0x200) {
                return find_variable(object, operand & 0x1FF, isWritten);
            }
            linked = (Object *)VARIABLES(object)[operand >> 6 & 7];
            if (!linked) {
                return NULL;
            }
            return &VARIABLES(linked)[operand & 0x3F];
        }
        if (operand & 0x200) {
            if (operand & 0x100) {
                if (operand & 0x80) {
                    if (operand == OPERAND_NONE) {
                        return NULL;
                    }
                    if (operand == OPERAND_ONE) {
                        return (s32 *)1;
                    }
                } else {
                    return &object->frame[SIGN_EXTEND(operand, 7)];
                }
            } else {
                D_80060A28 = !D_80060A28;
                D_80060A24[D_80060A28] = SIGN_EXTEND(operand, 8) << 4;
                return &D_80060A24[D_80060A28];
            }
        } else {
            D_80060A28 = !D_80060A28;
            D_80060A24[D_80060A28] = SIGN_EXTEND(operand, 9) << 8;
            return &D_80060A24[D_80060A28];
        }
    } else {
        number = operand & 0x3FF;
        if (operand & 0x400) {
            return &((s32 *)object->unk014->items[2])[number];
        }
        return &((s32 *)object->unk010->items[2])[number];
    }
}

s32 func_800356B8(u32 instruction, s32 index) {
    s32 isPressed = 1;
    s32 direction;

    switch (instruction >> 12 & 3) {
    case TEST_PRESSED:
        isPressed = D_80065BC8.controllers[index].pressed & BUTTONS(instruction);
        break;
    case TEST_HELD:
        isPressed = D_80065BC8.controllers[index].held & BUTTONS(instruction);
        break;
    case TEST_HELD_LATELY:
        isPressed = (D_80065BC8.controllers[index].held & BUTTONS(instruction))
            | (D_80065BC8.controllers[index].heldBefore & BUTTONS(instruction));
        break;
    case TEST_LATELY:
        isPressed = (D_80065BC8.controllers[index].pressed & BUTTONS(instruction))
            | (D_80065BC8.controllers[index].pressedBefore & BUTTONS(instruction));
        break;
    }
    if (!isPressed) {
        return IS_OPPOSITE(instruction) ? !isPressed : isPressed;
    }
    direction = DIRECTION(instruction);
    switch (instruction >> 14 & 3) {
    case TEST_PRESSED:
        switch (direction) {
        case ANY_UP:
            isPressed = D_80065BC8.controllers[index].pressed & PADLup;
            break;
        case ANY_RIGHT:
            isPressed = D_80065BC8.controllers[index].pressed & PADLright;
            break;
        case ANY_DOWN:
            isPressed = D_80065BC8.controllers[index].pressed & PADLdown;
            break;
        case ANY_LEFT:
            isPressed = D_80065BC8.controllers[index].pressed & PADLleft;
            break;
        default:
            isPressed = direction == DIRECTION_OF(D_80065BC8.controllers[index].held)
                && direction != DIRECTION_OF(D_80065BC8.controllers[index].heldBefore);
            break;
        }
        break;
    case TEST_HELD:
        switch (direction) {
        case ANY_UP:
            isPressed = D_80065BC8.controllers[index].held & PADLup;
            break;
        case ANY_RIGHT:
            isPressed = D_80065BC8.controllers[index].held & PADLright;
            break;
        case ANY_DOWN:
            isPressed = D_80065BC8.controllers[index].held & PADLdown;
            break;
        case ANY_LEFT:
            isPressed = D_80065BC8.controllers[index].held & PADLleft;
            break;
        default:
            isPressed = direction == DIRECTION_OF(D_80065BC8.controllers[index].held);
            break;
        }
        break;
    case TEST_LATELY:
    case TEST_HELD_LATELY:
        isPressed = DIRECTION(instruction) == DIRECTION_OF(D_80065BC8.controllers[index].held)
            || DIRECTION(instruction) == DIRECTION_OF(D_80065BC8.controllers[index].heldBefore);
        break;
    }
    return IS_OPPOSITE(instruction) ? !isPressed : isPressed;
}

void func_80035ABC(void) {
}

void func_80035AC4(Object *object, u32 instruction) {
    s32 position = *find_operand(object, FIRST_OPERAND(instruction), 0);
    u32 id = *find_operand(object, SECOND_OPERAND(instruction), 0);

    *object->stack++ = object->properties ? func_80032DF8(object->properties, id >> 8, position, 0, NULL, 0, 0) : 0;
}

void func_80035BE0(Object *object, u32 instruction) {
    u32 id = *find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *target = find_operand(object, SECOND_OPERAND(instruction), 1);

    if (target) {
        *target = object->properties ? func_80032DF8(object->properties, id >> 8, 0, 0, NULL, 2, 0) : 0;
    }
}

void func_80035D08(Object *object, u32 instruction) {
    s32 *operand = find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 mode = MODE(instruction);

    switch (ACTION(instruction)) {
    case 1:
    case 6: {
        Vector *from = ACTION(instruction) == 6 ? (Vector *)operand : &object->transform.position;
        Vector *to;

        if (mode & 8) {
            to = &D_8005C1A4;
        } else {
            to = &LINK(object, instruction >> 12)->transform.position;
        }
        switch (mode & 7) {
        case 0:
        case 4:
            *object->stack++ = func_80031A54(from, to);
            break;
        case 1:
            *object->stack++ = func_80031C74(from, to);
            break;
        case 2:
        case 6:
            *object->stack++ = func_80031B50(from, to);
            break;
        case 3:
            *object->stack++ = func_80031CF0(from, to);
            break;
        case 7:
            *object->stack++ = func_80031D4C(from, to);
            break;
        }
        break;
    }
    case 5: {
        s32 wanted = *--object->stack >> 8;
        Vector *vector = (Vector *)operand;
        s32 x = vector->x >> 8;
        s32 z = vector->z >> 8;
        s32 y;
        s32 length;

        if (mode & 1) {
            length = func_8003D9DC(x * x + z * z);
        } else {
            y = vector->y >> 8;
            length = func_8003D9DC(x * x + y * y + z * z);
            if (length) {
                vector->y = y * wanted / length << 8;
            } else {
                vector->y = 0;
            }
        }
        if (wanted > 16) {
            length /= 16;
            if (length) {
                vector->x = x * wanted / 16 / length << 8;
                vector->z = z * wanted / 16 / length << 8;
            } else {
                vector->x = vector->z = 0;
            }
        } else if (length == 0) {
            vector->x = vector->z = 0;
        } else if (wanted >= 0x1000) {
            vector->x = x * wanted / length << 8;
            vector->z = z * wanted / length << 8;
        } else {
            vector->x = vector->x * wanted / length;
            vector->z = vector->z * wanted / length;
        }
        break;
    }
    case 2:
        if ((object->unk120 & 0xFF) != 6 && (object->unk120 & 0xFF) != 7) {
            *object->stack++ =
                func_80031DA8(mode & 1 ? &D_8005C1A4 : &LINK(object, instruction >> 12)->transform.position,
                              (Vector *)operand);
        } else {
            *object->stack++ = func_80031DDC(&LINK(object, instruction >> 12)->transform.position, (Vector *)operand);
        }
        break;
    case 3:
        *object->stack++ = VARIABLES(LINK(object, instruction >> 12))[ID(*operand)];
        break;
    case 4:
        VARIABLES(LINK(object, instruction >> 12))[ID(*operand)] = *--object->stack;
        break;
    case 7:
        if (operand) {
            if (*operand && SPAWN(*operand) & 1) {
                Object *found;
                s32 i = 3;

                do {
                    found = func_80019844(LIST(lists[i++]), (ObjectSearch *)func_80019AAC, *operand);
                } while (!found && i < 5);
                *object->stack++ = (s32)found;
            } else {
                *object->stack++ = 0;
            }
        }
        break;
    case 8:
        if (operand) {
            if (mode) {
                SPAWN(*operand) &= ~2;
            } else {
                SPAWN(*operand) |= 2;
            }
        }
        break;
    case 10:
        if (operand) {
            switch (mode) {
            case 0:
                SPAWN(*operand) &= ~4;
                break;
            case 1:
                SPAWN(*operand) |= 4;
                break;
            case 4:
                func_80021008(*operand);
            case 2:
                SPAWN(*operand) &= ~8;
                break;
            case 5:
                func_80020F68(*operand);
            case 3:
                SPAWN(*operand) |= 8;
                break;
            case 9:
                SPAWN(*operand) |= 1;
                break;
            case 8:
                SPAWN(*operand) &= ~1;
                break;
            }
        }
        break;
    case 11:
        switch (mode) {
        case 1:
            *object->stack++ = operand ? !(SPAWN(*operand) & 2) : 0;
            break;
        case 2:
            *object->stack++ = operand ? SPAWN(*operand) & 4 : 0;
            break;
        case 3:
            *object->stack++ = operand ? SPAWN(*operand) & 8 : 0;
            break;
        }
        break;
    case 9: {
        Entry *zone;

        if (!operand) {
            zone = D_80065C90.zone;
        } else {
            zone = func_80028D8C(D_80065C90.zone, (Vector *)operand);
        }
        if (!IS_ERROR(zone)) {
            LINK(object, instruction >> 12)->zone = zone;
        }
        break;
    }
    case 12:
        switch (UNSIGNED_MODE(instruction)) {
        case 0:
            func_8002FF3C(object, &D_80065C90.states[*operand >> 8 & 0xFF], 0, (u32)*operand >> 16);
            break;
        case 1:
            func_80030388(&D_80065C90.states[ID(*operand)]);
            break;
        case 2:
            switch (instruction >> 12 & 7) {
            case 0:
                func_8001962C(object, LIST(lists[ID(*operand)]));
                break;
            case 1:
                func_8001962C(object, (Object *)*operand);
                break;
            }
            break;
        case 3:
            func_80033154(*operand);
            break;
        case 4:
            ((Object *)*operand)->zone = D_80065C90.unk0D0;
            break;
        case 5:
            func_80034C0C();
            break;
        case 6:
            func_80034C1C(*operand);
            break;
        case 7:
            func_8001AAC8();
            break;
        case 8: {
            Vector *position = &LINK(object, instruction >> 12)->transform.position;
            s32 distance = func_80031CF0(position, (Vector *)operand);

            *object->stack++ = ratan2(position->y - ((Vector *)operand)->y, distance);
            break;
        }
        case 9:
            D_80060AC0 = ID(*operand);
            break;
        case 10:
            func_80012F7C(ID(*operand));
            break;
        case 11:
            switch (instruction >> 12 & 7) {
            case 0:
                func_8002FCA0(1);
                break;
            case 1:
                func_8002FCA0(0);
                break;
            }
            break;
        case 12:
            *operand = D_8003AE8C;
            break;
        case 13:
            D_8003AE8C = *operand;
            break;
        case 14:
            LINK(object, instruction >> 12)->unk014 = (Entry *)*operand;
            break;
        case 15:
            *object->stack++ = (s32)((Object *)*operand)->unk014;
            break;
        case 16:
            LINK(object, instruction >> 12)->unk010 = (Entry *)*operand;
            break;
        case 17:
            *object->stack++ = (s32)((Object *)*operand)->unk010;
            break;
        case 20: {
            ControllerData *data = &D_80065BC8.controllers[0].data;
            s32 kind = 0;

            if (data->status == 0) {
                kind = data->type;
                if ((kind == 0x53 || kind == 0x73) && operand) {
                    operand[0] = data->stickX;
                    operand[1] = data->stickY;
                }
            }
            *object->stack++ = kind;
            break;
        }
        case 18: {
            s32 count;
            s32 argument = 1;
            s16 *numbers = (s16 *)func_80032710(object->properties, 0x287, 0, 0, &count, 2, NULL, 0, NULL);
            Object *receiver;
            u32 *spawn;
            s32 i;

            if (numbers) {
                for (i = 0; i < count; i++) {
                    spawn = &D_8006B688[numbers[i]];
                    if (*spawn & 1) {
                        receiver = func_8001ABF8(numbers[i] << 8);
                        if (receiver) {
                            func_8001DB38(object, receiver, 0x300, 1, &argument);
                        }
                    } else if (!(*spawn & 2)) {
                        func_8001DB38(object, D_80060A90, 0x4800, 0, NULL);
                        *spawn |= 2;
                    }
                }
            }
            break;
        }
        case 21: {
            DrawSettings settings;

            func_8001B0BC(object, &object->transform.scale);
            func_8001B630(object, &settings);
            break;
        }
        case 22:
            func_80072194();
            break;
        case 23:
            func_800302AC(D_80061030.unk014->levelNumber, D_80068E98.unk2A4, 0, D_80068E98.unk314);
            break;
        }
        break;
    case 13: {
        NearestSearch search;

        search.programs = UNSIGNED_MODE(instruction);
        search.object = LINK(object, instruction >> 12);
        search.distance = 0x7FFFFFFF;
        search.found = NULL;
        search.event = *operand;
        func_80019844(LIST(lists[4]), (ObjectSearch *)func_80019ACC, (s32)&search);
        if (UNSIGNED_MODE(instruction) & 0x17) {
            func_80019844(LIST(lists[3]), (ObjectSearch *)func_80019ACC, (s32)&search);
        }
        if (search.found) {
            *object->stack++ = (s32)search.found;
        } else {
            *object->stack++ = 0;
        }
        break;
    }
    case 14: {
        Object *linked = LINK(object, instruction >> 12);
        Collider *collider;

        if (((u32)linked & 0xFF800003) != 0x80000000 || !(collider = func_8002D0E8(linked, 0, -2))) {
            *object->stack++ = 0;
        } else {
            *object->stack++ = func_8003188C((Vector *)operand, &collider->box);
            func_8002D85C();
        }
        break;
    }
    case 15:
        object->result = func_80017CA8(object, UNSIGNED_MODE(instruction), *operand);
        break;
    }
}

void func_80036B88(Object *object, u32 instruction) {
    Vector *source = &VECTORS(object)[instruction >> 12 & 7];
    s32 *operand = find_operand(object, SECOND_OPERAND(instruction), 0);
    Vector position;
    Vector point;
    Vector size;
    Vector rotation;
    Vector *scale;
    Object *linked;
    Frame *frame;
    Frame *other;
    FramePoint *place;

    switch (instruction >> 18 & 7) {
    case 0:
        if (operand && object->properties) {
            position = *source;
            func_80020670(object, *operand, &position);
            *source = position;
            object->unk0FC = source->y;
        }
        break;
    case 2:
        source->x = (func_8003C2F0(object->unk090.y & ANGLE_MASK) >> 4) * *operand >> 8;
        if ((object->unk120 & 0xFF) != 6 && (object->unk120 & 0xFF) != 7) {
            source->z = (func_8003C364(object->unk090.y & ANGLE_MASK) >> 4) * *operand >> 8;
        } else {
            source->y = (func_8003C364(object->unk090.y & ANGLE_MASK) >> 4) * *operand >> 8;
        }
        object->unk104 = *operand;
        break;
    case 4:
    case 5: {
        Vector *target;
        Object *parent;
        s32 flat;

        point.z = *operand;
        point.y = *--object->stack;
        point.x = *--object->stack;
        target = &VECTORS(object)[instruction >> 15 & 7];
        if ((instruction >> 18 & 7) == 4) {
            parent = LINK(object, instruction >> 21);
            flat = (point.z >> 2) * func_8003C364(-parent->transform.rotation.x) >> 12;
            target->y =
                ((point.z >> 2) * func_8003C2F0(-parent->transform.rotation.x) >> 10) + parent->transform.position.y;
            target->x = (flat * func_8003C2F0(parent->transform.rotation.y) >> 10) + parent->transform.position.x;
            target->z = (flat * func_8003C364(parent->transform.rotation.y) >> 10) + parent->transform.position.z;
        } else {
            func_8001FFF0(&point, source, &object->unk090, NULL, 0, target);
        }
        break;
    }
    case 3:
    case 6:
        linked = LINK(object, instruction >> 21);
        if (linked->animation && *(u8 *)linked->animation == 1) {
            frame = linked->body->pose.frames[0];
            other = linked->body->pose.frames[1];
            scale = (Vector *)linked->body->pose.model->items[0];
            place = (FramePoint *)&frame->boxes[frame->boxCount] + ID(*operand);
            point.x = (frame->x + place->x * 32) << 8;
            point.y = (frame->y + place->y * 32) << 8;
            point.z = (frame->z + place->z * 32) << 8;
            if (frame != other) {
                place = (FramePoint *)&other->boxes[other->boxCount] + ID(*operand);
                point.x += (other->x + place->x * 32) << 8;
                point.y += (other->y + place->y * 32) << 8;
                point.z += (other->z + place->z * 32) << 8;
                point.x >>= 1;
                point.y >>= 1;
                point.z >>= 1;
            }
            if ((instruction >> 18 & 7) == 3) {
                memset(&rotation, 0, sizeof(rotation));
                func_8001FFF0(&point, &linked->transform.position, &rotation, scale, 0, source);
            } else {
                func_800200C8(linked, 0, &point, source);
                size.x = scale->x * linked->transform.scale.x >> 12;
                size.y = scale->y * linked->transform.scale.y >> 12;
                size.z = scale->z * linked->transform.scale.z >> 12;
                if (frame != other) {
                    source->x += (frame->unk08 + other->unk08) * size.x >> 5;
                    source->y += (frame->unk0A + other->unk0A) * size.y >> 5;
                    source->z += (frame->unk0C + other->unk0C) * size.z >> 5;
                } else {
                    source->x += frame->unk08 * size.x >> 4;
                    source->y += frame->unk0A * size.y >> 4;
                    source->z += frame->unk0C * size.z >> 4;
                }
            }
        }
        break;
    case 1: {
        Vector *target;
        s32 depth;

        target = &VECTORS(object)[instruction >> 15 & 7];
        func_800203A4(source, target);
        if (*operand) {
            depth = target->z >> 8;
            if (depth) {
                operand[0] = operand[0] * 280 / depth;
                operand[1] = operand[1] * 280 / depth;
                operand[2] = operand[2] * 280 / depth;
            }
        }
        break;
    }
    case 7:
        func_800202CC(source, &VECTORS(object)[instruction >> 15 & 7], 0);
        break;
    }
}

void func_80037300(Object *object, u32 instruction) {
    Vector center;
    Vector step;
    Vector playerPosition;
    Vector ownPosition;
    Vector position;
    Vector unset;
    Vector *source = &VECTORS(object)[instruction >> 12 & 7];
    Entry *zone;
    s32 mode;
    s32 isSudden;
    s32 includesParent;

    func_80035538(object, SECOND_OPERAND(instruction), 0);
    switch (instruction >> 18 & 7) {
    case 0:
        center = object->transform.position;
        step = *source;
        center.y += object->body->box.max.y / 2;
        object->result = func_800296F8(&center, &step);
        if (SECOND_OPERAND(instruction) != OPERAND_NONE) {
            *(Vector *)find_operand(object, SECOND_OPERAND(instruction), 1) = step;
        }
        VECTORS(object)[instruction >> 15 & 7] = center;
        break;
    case 1:
        playerPosition = object->transform.position;
        ownPosition = object->transform.position;
        if (object == D_80060A90 || object->parent == D_80060A90) {
            func_80029E40(object, &playerPosition);
        }
        object->result = func_80029C1C(object, &ownPosition);
        if (SECOND_OPERAND(instruction) != OPERAND_NONE) {
            *(Vector *)find_operand(object, SECOND_OPERAND(instruction), 1) = position;
        }
        VECTORS(object)[instruction >> 15 & 7] = ownPosition;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        mode = instruction >> 18 & 7;
        isSudden = mode == 4 || mode == 5;
        includesParent = mode == 5 || mode == 3;
        position = object->transform.position;
        zone = object->zone ? object->zone : D_80065C90.zone;
        func_8002A22C(object, &position,
                      ((ZoneHeader *)zone->items[0])->settings.flags & 1 ? (includesParent ? 6 : 2) : (includesParent ? 5 : 1),
                      !isSudden);
        if (SECOND_OPERAND(instruction) != OPERAND_NONE) {
            *(Vector *)find_operand(object, SECOND_OPERAND(instruction), 1) = unset;
        }
        VECTORS(object)[instruction >> 15 & 7] = position;
        break;
    case 6:
        func_8002A728(object);
        break;
    }
}

void func_800376F8(Object *object, u32 instruction) {
    Object *child;
    s32 count = instruction & 0x3F;
    s32 takenCount = instruction >> 20 & 0xF;
    s32 i;

    if (count == 0) {
        count = object->stack[-(takenCount + 1)];
        takenCount++;
    }
    for (i = 0; i < count; i++) {
        child = func_8001A42C(object, instruction >> 12 & 0xFF, instruction >> 6 & 0x3F, instruction >> 20 & 0xF,
                              &object->stack[-(instruction >> 20 & 0xF)], CODE(instruction) == CODE_CREATE_NEEDED);
        if (!IS_ERROR(child)) {
            child->creator = object;
            object->result = (s32)child;
        } else {
            object->result = 0;
        }
    }
    object->stack -= takenCount;
}

void func_8003780C(Object *object, u32 instruction) {
    s32 *volume = find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *reference = find_operand(object, SECOND_OPERAND(instruction), 0);

    object->sound = func_80033864(object, (s32)reference, (s16)*volume);
}

void func_800378F8(Object *object, u32 instruction) {
    s32 *argument = find_operand(object, SECOND_OPERAND(instruction), 0);
    u32 command = instruction >> 20 & 0xF;
    s32 id;

    if (!VARIABLE(instruction)) {
        id = 0;
    } else {
        id = *find_variable(object, VARIABLE(instruction), 0);
    }
    if (command == 15) {
        command = COMMAND_STOP;
    }
    if (instruction & 0x40000) {
        command |= COMMAND_STOP_AFTER_STEPS;
    }
    if (instruction & 0x80000) {
        command |= COMMAND_IN_STEPS;
    }
    object->result = func_80033C54(id, command, argument, object);
}

void func_80037A00(Object *object, u32 instruction) {
    s32 *arguments = find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *unknown = find_operand(object, SECOND_OPERAND(instruction), 0);

    func_80027D6C(*unknown, arguments);
}

void func_80037AE4(Object *object, u32 instruction) {
    s32 action = *func_80035538(object, FIRST_OPERAND(instruction), 0);
    s32 *operand = func_80035538(object, SECOND_OPERAND(instruction), 0);
    s32 count;
    s32 result;

    switch (action) {
    case OPEN_ENTRY:
        object->result = (s32)func_800142B4((EntryReference *)operand, 0, 1);
        break;
    case LOAD_ENTRY:
        object->result = (s32)func_800142B4((EntryReference *)operand, OPEN_AND_WAIT, 1);
        break;
    case CLOSE_ENTRY:
        object->result = func_8001440C((EntryReference *)operand, 1);
        break;
    case CHECK_ENTRY:
        *object->stack++ = func_8001440C((EntryReference *)operand, 0);
        break;
    case COUNT_UNUSED_PAGES:
        *object->stack++ = func_800145A0();
        break;
    case COUNT_NEEDED_PAGES:
        count = *operand;
        result = func_800148F8((EntryReference **)&object->stack[-count], count);
        object->stack -= count;
        *object->stack++ = result;
        break;
    }
}

s32 func_80037BEC(Object *object, u32 instruction, s32 flags) {
    s32 arguments[MAX_ARGUMENTS];
    s32 count = instruction >> 10 & 0xF;
    u32 blocked;
    u32 status;
    s32 isBlocked;
    s32 result;
    s32 i;

    for (i = count - 1; i >= 0; i--) {
        arguments[i] = *--object->stack;
    }
    status = object->statusC;
    blocked = ((ProgramState *)object->program->items[4])[instruction & 0x3FF].stateFlags;
    isBlocked = (object->unk108 >= 2 && object->unk108 <= 4 ? status | 0x402 : status) & blocked;
    if (!isBlocked) {
        result = func_8001D2D4(object, instruction & 0x3FF, count, arguments);
        if (!IS_ERROR(result) && flags & STOPS_AT_NEW_STATE) {
            return result;
        }
        object->stack--;
    }
    return 0;
}

s32 func_80037CD8(Object *object, u32 instruction, s32 flags) {
    s32 *animations = (s32 *)object->program->items[5];

    object->animationFrame = (instruction & 0x7F) << 8;
    object->animation = animations + (instruction >> 7 & 0x1FF);
    *object->stack++ = (instruction >> 16 & 0x3F) << 24 | D_80068E98.frameCount;
    mirror(object, instruction >> 22 & 3);
    if (flags & STOPS_AT_ANIMATION) {
        return DONE;
    }
    return 0;
}

s32 func_80037DAC(Object *object, u32 instruction, s32 flags) {
    object->animationFrame = *find_operand(object, SECOND_OPERAND(instruction), 0);
    *object->stack++ = (instruction >> 16 & 0x3F) << 24 | D_80068E98.frameCount;
    mirror(object, instruction >> 22 & 3);
    if (flags & STOPS_AT_ANIMATION) {
        return DONE;
    }
    return 0;
}

s32 func_80037EDC(Object *object, u32 instruction, s32 flags) {
    s32 arguments[MAX_ARGUMENTS];
    Object *receiver = (Object *)VARIABLES(object)[instruction >> 21 & 7];
    s32 *event = find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 count;
    s32 i;

    object->statusA &= ~STATUS_NEW_STATE;
    if (*find_variable(object, VARIABLE(instruction), 0) && receiver && event) {
        count = EVENT_ARGUMENTS(instruction);
        for (i = 0; i < count; i++) {
            arguments[i] = object->stack[i - count];
        }
        func_8001DB38(object, receiver, *event, count, arguments);
    } else {
        object->result = 0;
    }
    return end_event(object, instruction, flags);
}

s32 func_8003808C(Object *object, u32 instruction, s32 flags) {
    s32 arguments[MAX_ARGUMENTS];
    Object *receiver = (Object *)VARIABLES(object)[instruction >> 21 & 7];
    s32 *event = find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 count;
    s32 i;

    object->statusA &= ~STATUS_NEW_STATE;
    if (*find_variable(object, VARIABLE(instruction), 0) && receiver && event) {
        count = EVENT_ARGUMENTS(instruction);
        for (i = 0; i < count; i++) {
            arguments[i] = object->stack[i - count];
        }
        func_8001E3BC(object, receiver, *event, instruction >> 21 & 7, count, arguments);
    } else {
        object->result = 0;
    }
    return end_event(object, instruction, flags);
}

s32 func_80038248(Object *object, u32 instruction, s32 flags) {
    s32 arguments[MAX_ARGUMENTS];
    s32 *event = find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 count;
    s32 i;

    object->statusA &= ~STATUS_NEW_STATE;
    if (*find_variable(object, VARIABLE(instruction), 0) && event) {
        count = EVENT_ARGUMENTS(instruction);
        for (i = 0; i < count; i++) {
            arguments[i] = object->stack[i - count];
        }
        func_8001E34C(object, *event, instruction >> 21 & 7, count, arguments);
    } else {
        object->result = 0;
    }
    return end_event(object, instruction, flags);
}

s32 func_800383DC(Object *object, u32 instruction, s32 flags, EventAnswer *answer) {
    s32 action = instruction >> 22 & 3;
    u32 condition = instruction >> 20 & 3;
    s32 isMet;
    s32 count;
    s32 result;
    s32 i;

    *getScratchAddr(18) = flags;
    if (!(flags & 8)) {
        return -14;
    }
    switch (condition) {
    case 0:
        isMet = 1;
        break;
    case 1:
        isMet = *find_variable(object, instruction >> 14 & 0x3F, 0);
        break;
    case 2:
        isMet = !*find_variable(object, instruction >> 14 & 0x3F, 0);
        break;
    }
    if (isMet) {
        flags |= 0x20;
        answer->isAccepted = CODE(instruction) != 0x3D;
        *getScratchAddr(18) = flags;
        switch (action) {
        case 2:
            result = func_8001D5E8(object, NULL);
            if (IS_ERROR(result)) {
                return result;
            }
            answer->state = 0xFF;
            return DONE;
        case 1:
            count = instruction >> 10 & 0xF;
            for (i = count - 1; i >= 0; i--) {
                answer->arguments[i] = *--object->stack;
            }
            answer->count = count;
            result = func_8001D5E8(object, NULL);
            if (IS_ERROR(result)) {
                return result;
            }
            answer->state = instruction & 0x3FF;
            return DONE;
        }
    } else if (action == 0) {
        object->code += SIGN_EXTEND(instruction, 10);
        object->stack -= instruction >> 10 & 0xF;
    }
    return 0;
}

void func_800385C0(Object *object, u32 instruction) {
    EntryReference *reference = (EntryReference *)find_operand(object, SECOND_OPERAND(instruction), 0);

    *object->stack++ = (s32)func_8006F280(reference);
}

void func_8003864C(Object *object, u32 instruction) {
    func_8006F514((Video *)*find_operand(object, SECOND_OPERAND(instruction), 0));
}

void func_800386BC(Object *object, u32 instruction) {
    s32 *position = find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *video = find_operand(object, SECOND_OPERAND(instruction), 0);

    object->result = func_8006ECF4((Video *)*video, *position);
}

void func_800387A8(Object *object, u32 instruction) {
    s32 *changes = find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *index = find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 *header = (s32 *)object->program->items[5] + ((u32)*--object->stack >> 8);
    Video *video = (Video *)*--object->stack;

    func_8006F21C(video, header, *index, *changes);
}

void func_800388C8(Object *object, u32 instruction) {
    s32 *unknown = find_operand(object, FIRST_OPERAND(instruction), 0);
    s32 *unknown2 = find_operand(object, SECOND_OPERAND(instruction), 0);

    *object->stack++ = func_800450D4(unknown, unknown2, &D_80065C90.unk1A20);
}

void func_800389C8(Object *object, u32 instruction) {
    Vector *rotation = (Vector *)find_operand(object, FIRST_OPERAND(instruction), 0);
    Vector *direction = (Vector *)find_operand(object, SECOND_OPERAND(instruction), 0);
    s32 width = ABS(direction->x) >> 8;
    s32 depth = ABS(direction->z) >> 8;

    rotation->y = ratan2(direction->x, direction->z);
    rotation->x = 0x400 - ratan2(direction->y, func_8003D9DC(width * width + depth * depth) << 8);
    rotation->z = 0;
}

s32 func_80038B2C(s32 value, s32 bits) {
    return SIGN_EXTEND(value, bits);
}
