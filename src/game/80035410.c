#include "controllers.h"
#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "sound.h"
#include "video.h"

#define ABS(value) ((value) < 0 ? -(value) : (value))
#define SIGN_EXTEND(value, bits) ((s32)((value) << (32 - (bits))) >> (32 - (bits)))

#define VARIABLES(object) (((ObjectVariables *)(object))->variables)
#define VECTORS(object) (&(object)->transform.position)

#define FIRST_OPERAND(instruction) ((instruction) >> 12 & 0xFFF)
#define SECOND_OPERAND(instruction) ((instruction) & 0xFFF)
#define VARIABLE(instruction) ((instruction) >> 12 & 0x3F)
#define EVENT_ARGUMENTS(instruction) ((instruction) >> 18 & 7)
#define CODE(instruction) ((instruction) >> 24)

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

#define MAX_ARGUMENTS 16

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

/* object as programs see it */
typedef struct {
    u8 unk00[0x40];
    s32 variables[0x200];
} ObjectVariables;

s32 D_80060A20 = 0;
s32 *D_80060A24 = (s32 *)getScratchAddr(16);
s32 D_80060A28 = 0;

Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
s32 func_800145A0(void);
s32 func_800148F8(EntryReference **references, s32 count);
Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded);
s32 func_8001D2D4(Object *object, s32 state, s32 count, s32 *arguments);
void func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
void func_8001E34C(Object *sender, s32 event, s32 unknown, s32 count, s32 *arguments);
void func_8001E3BC(Object *sender, Object *receiver, s32 event, s32 unknown, s32 count, s32 *arguments);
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
                      ((ZoneHeader *)zone->items[0])->flags & 1 ? (includesParent ? 6 : 2) : (includesParent ? 5 : 1),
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

    *object->stack++ = func_800450D4(unknown, unknown2, &D_800676B0);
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
