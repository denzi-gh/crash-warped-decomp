#include "controllers.h"
#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "timer.h"

#define SCENERY_PLACE getScratchAddr(0xA0)
#define SAVED_PLACE getScratchAddr(0x10)
#define SAVED_WORDS 8

#define LEVEL_NONE -1
#define LEVEL_OF_STATE -2

#define PACK_POSITION(position) (((position).y << 16 & 0xFFFE0000) | (u16)(position).x)

#define CLEAR_ORDERING() func_8003AC44(D_80061A78.current->ordering, ORDERING_COUNT)

extern Object *D_80060A90;
extern s32 D_800608A4;
extern s32 D_800608E4;
extern s32 D_80060928;
extern EntryReference D_80060A64;
extern s32 D_80060A94;
extern ModelRequest *D_80060A98;
extern ModelRequest *D_80060A9C;
extern Struct80060AA4 *D_80060AA4;
extern s32 D_80060AC0;

s32 func_800154AC(void);
void func_8001166C(s32 levelNumber);
void func_80011FB8(void);
void func_80011FC0(void);
void func_80012CBC(s32 number);
s32 func_80014BC8(Level *level, s32 levelNumber);
s32 func_80015110(Level *level);
s32 func_80015658(void);
void func_80016634(s32 flag);
void func_80018A54(void);
Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded);
void func_8001C824(Object *object, void *animation, s32 number, u32 *ordering, s32 alignment);
void func_8001CD80(Object *camera, Object *object, ModelRequest *request, s32 index);
void func_8001D16C(s32 isRunning);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E34C(Object *sender, s32 event, s32 condition, s32 count, s32 *arguments);
s32 func_80028A78(void);
void func_8002FA1C(void);
void func_8002FBD0(void);
void func_80030388(LevelState *state);
void func_800308B8(EntryReference *reference);
void func_8003AC44(u32 *ordering, s32 count);
void func_8003F3AC(ModelRequest *request, DrawBuffer *buffer, Struct800676B0 *unknown);
void func_80040ED8(void *unknown, DrawBuffer *buffer, Struct800676B0 *unknown2, s32 unknown3);
void func_80043050(s32 unknown, DrawBuffer *buffer, Struct800676B0 *unknown2);
void func_80043310(s32 unknown, DrawBuffer *buffer, Struct800676B0 *unknown2);
void func_800435DC(DrawBuffer *buffer, Struct800676B0 *unknown);
void func_80043FFC(s32 unknown, DrawBuffer *buffer, Struct800676B0 *unknown2);
void func_800452A0(s32 unknown, DrawBuffer *buffer, Struct800676B0 *unknown2);
void func_8005D370(s32 unknown, DrawBuffer *buffer, Struct800676B0 *unknown2);
extern DrawFunction D_80041550;

s32 D_8006087C = 0;
s32 D_80060888 = 0;
u32 D_80060A58;
u32 D_80060A5C;

int main(void) {
    D_800608A4 = 1;
    func_800154AC();
    func_8001166C(60);
    func_80015658();
    return 0;
}

void func_8001166C(s32 levelNumber) {
    u32 saved[SAVED_WORDS];
    s32 arguments[1];
    s32 isSceneryDrawn;
    s32 isOldState;
    s32 nextLevel;
    s32 alignment;
    ZoneHeader *header;
    ZoneScenery *scenery;
    TextRequest *text;
    Object *object;
    u32 *scratch;
    u32 *source;
    u32 *target;
    s16 *element;
    s32 count;
    s32 i;

    func_8002FBD0();
    func_80014BC8(&D_80061030, levelNumber);
    func_8002FA1C();
    do {
        if ((D_80065BC8.controllers[0].pressed & 0x800 || (D_8006087C == 1 && !D_80068E98.unk090)
             || (!D_8006087C && D_80065BC8.controllers[0].data.status))
            && ((!D_80068E98.unk204 && (!D_80068E98.unk208 || D_80068E98.unk084 & 0x800000) && D_80068E98.unk188)
                || D_8006087C)) {
            D_8006087C = !D_8006087C;
            if (D_8006087C) {
                if (!D_80068E98.unk090) {
                    D_80068E98.unk090 = func_8001A42C(LIST(lists[7]), 4, 4, 0, NULL, 1);
                    if (IS_ERROR(D_80068E98.unk090)) {
                        D_8006087C = 0;
                        D_80068E98.unk090 = NULL;
                        D_80060888 = 0;
                    } else {
                        D_80060888 = 1;
                        D_80060A58 = D_8003AE8C;
                        D_80060A5C = D_80061A78.drawn->unk0010;
                    }
                }
                func_80018A54();
            } else if (D_80068E98.unk090) {
                arguments[0] = 1;
                func_8001DB38(NULL, D_80068E98.unk090, 0xC00, 1, arguments);
                D_8006087C = 1;
            } else {
                D_80060888 = -1;
                D_8003AE8C = D_80060A58;
                D_80061A78.drawn->unk0010 = D_80060A5C;
            }
        } else {
            D_80060888 = 0;
        }
        func_80011FB8();
        if (D_80060A90 && D_80060A64.name != NAME_NONE) {
            func_800308B8(&D_80060A64);
        }
        if (D_80060AC0 == LEVEL_NONE && D_80061030.unk014->levelNumber != 2
            && (D_80068E98.unk0A4 == 0x200 || D_80068E98.unk0A4 == 0x300 || D_80068E98.unk0A4 == 0x400)) {
            printf("dead\n");
            D_80060AC0 = 59;
            D_80068E98.unk26C = 0;
        }
        if (D_80060AC0 != LEVEL_NONE) {
            isOldState = 0;
            nextLevel = D_80060AC0;
            func_8001E34C(NULL, 0x2900, 0, 0, NULL);
            if (D_80060AC0 == LEVEL_OF_STATE) {
                nextLevel = D_80065C90.states[0].levelNumber;
                isOldState = 1;
                D_80060928 = 1;
            } else {
                D_80060928 = 0;
            }
            D_80061030.unk024 = 2;
            func_80015110(&D_80061030);
            D_8006087C = 0;
            D_80060A94 = 0;
            if (nextLevel == 2 || nextLevel == 59 || nextLevel == 60 || nextLevel == 58) {
                D_80068E98.unk088 = D_80068E98.unk0A4;
                D_80068E98.unk344 = D_80068E98.unk074;
            }
            if (nextLevel != 58) {
                D_80068E98.unk35C = -1;
            }
            func_80014BC8(&D_80061030, nextLevel);
            func_8002FA1C();
            if (isOldState) {
                D_80060AC0 = LEVEL_NONE;
                func_80030388(&D_80065C90.states[0]);
            }
            D_80060928 = 0;
        }
        func_80012CBC(-1);
        if (!(D_80068E98.unk084 & 0x40000000)) {
            if (!D_8006087C) {
                func_80028A78();
            }
            func_80018A54();
        } else {
            if (!(D_80068E98.unk084 & 1)) {
                CLEAR_ORDERING();
                D_80061A78.current->unk000C = 1;
            }
            func_8001D16C(!D_8006087C);
        }
        isSceneryDrawn = D_80068E98.unk084 & 1 && ((ZoneHeader *)D_80065C90.zone->items[0])->sceneryCount
            && D_80065C90.unk144;
        if (isSceneryDrawn) {
            SetRotMatrix(&D_80065C90.unk020);
            for (element = D_80065C90.unk020.m[0], i = 0; i < 9; i++) {
                *element++ &= ~3;
            }
            header = (ZoneHeader *)D_80065C90.zone->items[0];
            scratch = SCENERY_PLACE;
            for (count = header->sceneryCount, scenery = header->sceneries; count; count--, scenery++) {
                *scratch++ = PACK_POSITION(scenery->position);
                *scratch++ = scenery->position.z;
                *scratch++ = (u32)(scenery->unk14 + scenery->header->unk14 * 4);
                *scratch++ = (u32)scenery->unk18;
                *scratch++ = (u32)(scenery->unk1C + scenery->header->unk10 * 4);
                *scratch++ = (u32)scenery->unk20;
                *scratch++ = (u32)scenery->unk24;
                *scratch++ = (u32)scenery->textures;
            }
            if (D_80065C90.unk1A20.unk028 != D_80041550) {
                CLEAR_ORDERING();
            }
            func_80040ED8(D_80060AA4, D_80061A78.current, &D_80065C90.unk1A20, D_80068E98.unk19C);
            D_80061A78.current->unk000C = 1;
        } else {
            SetRotMatrix(&D_80065C90.unk020);
            if (!(D_80068E98.unk084 & 0x40000000)) {
                CLEAR_ORDERING();
                D_80061A78.current->unk000C = 1;
            }
        }
        if (D_80068E98.unk084 & 0x20000001) {
            if (D_80065C90.unk1A20.unk088 && D_80065C90.unk1A20.unk378 & 0x10) {
                func_80043050(D_80065C90.unk1A20.unk088, D_80061A78.current, &D_80065C90.unk1A20);
            }
            if (D_80065C90.unk1A20.unk098 && D_80065C90.unk1A20.unk378 & 0x400000) {
                func_80043310(D_80065C90.unk1A20.unk098, D_80061A78.current, &D_80065C90.unk1A20);
            }
            if (D_80065C90.unk1A20.unk378 & 0x1000000) {
                func_80043FFC(D_80068E98.unk19C, D_80061A78.current, &D_80065C90.unk1A20);
                if (D_80061030.unk014->levelNumber != 14 && D_80061030.unk014->levelNumber != 28) {
                    func_800452A0(D_80068E98.unk19C, D_80061A78.current, &D_80065C90.unk1A20);
                    if (D_80060A90->stateFlags >> 28 == 10) {
                        func_8005D370(D_80068E98.unk19C, D_80061A78.current, &D_80065C90.unk1A20);
                    }
                }
            }
            if (D_80065C90.unk1A20.unk378 & 0x10000000) {
                func_800435DC(D_80061A78.current, &D_80065C90.unk1A20);
            }
        }
        if (!(D_80068E98.unk084 & 0x40000000)) {
            func_8001D16C(!D_8006087C);
        }
        func_80011FC0();
        for (source = SAVED_PLACE, target = saved, i = 0; i < SAVED_WORDS; i++) {
            *target++ = *source++;
        }
        func_8003F3AC((ModelRequest *)D_80061A78.current->chunks, D_80061A78.current, &D_80065C90.unk1A20);
        if (D_80068E98.unk364 == -1) {
            if (D_80068E98.unk22C) {
                func_8001CD80(D_80068E98.unk22C, D_80068E98.unk22C->parent, D_80060A98, 0);
            }
            if (D_80068E98.unk348) {
                func_8001CD80(D_80068E98.unk348, D_80068E98.unk348->parent, D_80060A9C, 1);
            }
        }
        D_80060A9C = NULL;
        D_80060A98 = NULL;
        if (D_8006087C) {
            func_80018A54();
        }
        for (source = saved, target = SAVED_PLACE, i = 0; i < SAVED_WORDS; i++) {
            *target++ = *source++;
        }
        for (text = D_80061A78.current->unk209C; text; text = text->next) {
            object = text->object;
            alignment = object->statusB & 0x200000 ? -1 : 1;
            if (object->statusB & 0x400) {
                alignment = 0;
            }
            func_8001C824(object, object->animation, object->animationFrame >> 8, D_80061A78.current->ordering,
                          alignment);
        }
        func_80016634(0);
    } while (!D_800608E4);
    D_80068E98.unk084 = 0;
    func_80016634(0);
    func_80016634(0);
    func_80015110(&D_80061030);
}
