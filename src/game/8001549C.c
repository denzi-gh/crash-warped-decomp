#include "controllers.h"
#include "graphics.h"
#include "gte.h"
#include "level.h"
#include "memory_card.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "timer.h"

#define EVENT_REMOVING 0x1A00

#define NOT_CREATED ((Object *)-14)

#define STATE_NONE 0xFF
#define STATE_IS_EVENT 0x8000

#define ONE 0x1000
#define FRACTION_BITS 12

#define VRAM_WIDTH 1024
#define VRAM_HEIGHT 512

#define FILL_LENGTH 3
#define FILL_CODE 2

#define BUFFER_COUNT 2

#define ADDRESS_BITS 0xFFFFFF
#define QUAD_LENGTH 9
#define SHADED_QUAD_LENGTH 12
#define SHADED_QUAD_CODE 0x3C
#define PACK_XY(x, y) ((u16)(x) | (y) << 16)
#define SHADE(part, brightness) ((part) * (brightness) >> 7)

#define FADE_FULL 256
#define VISIBLE_HEIGHT 216
#define PICTURE_HALF 134
#define PICTURE_X 256
#define PICTURE_Y 108

#define SKY_NONE 0
#define SKY_PLAIN 1
#define SKY_SPLIT 2
#define COLOR_PARTS(color) (color) & 0xFF, (color) >> 8 & 0xFF, (color) >> 16 & 0xFF

#define TO_VRAM 1
#define IMAGE_ALIGNMENT 16
#define TEXTURE_PIXELS 1
#define TEXTURE_PALETTE 2

#define CHUNK_MEMORY 0x1A40
#define PRIMITIVE_MEMORY_SMALL 0x16400
#define PRIMITIVE_MEMORY_MEDIUM 0x18000
#define PRIMITIVE_MEMORY_LARGE 0x1E400

#define TEXTURE_LOADED 0x200
#define TEXTURE_PAGE(texture) ((texture)->page >> 10)
#define TEXTURE_DEPTH(texture) ((texture)->page >> 7 & 3)

#define SCRATCHPAD_SIZE 0x400
#define OVERLAY_FILE (&D_8006C4D8[61])
#define SECTOR_WORDS (SECTOR_SIZE / sizeof(u32))

#define PORT(i) ((i) * 16)
#define PAD_STABLE 6
#define PAD_MODE_ANALOG 7
#define TYPE_MOUSE 0x12
#define TYPE_ANALOG_STICK 0x53
#define TYPE_ANALOG 0x73
#define NO_DIRECTION 8
#define DEAD_ZONE 102
#define PRESSED_BUTTONS(data) ~(((data).buttons & 0xFF) << 8 | (data).buttons >> 8)

#define OBJECT_PROPERTY(id) func_80032DF8(properties, id, 0, 0, NULL, 2, 0)
#define POINTS(properties) func_80032710(properties, PROPERTY_POINTS, 0, 0, NULL, 2, NULL, 0, NULL)
#define PROPERTY_ID 0x9F
#define PROPERTY_ARGUMENTS 0xA4
#define PROPERTY_PROGRAM 0xA9
#define PROPERTY_KIND 0xAA
#define PROPERTY_HORIZON 0x1F9
#define PROPERTY_SKY 0x1FA

#define PROGRAM_BOX 0x22
#define BOX_HEIGHT 0x19000

#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define LIMIT(value, low, high) ((value) < (high) ? ((value) < (low) ? (low) : (value)) : (high))

typedef struct {
    u32 next : 24;
    u32 length : 8;
    u8 red;
    u8 green;
    u8 blue;
    u8 code;
    s16 x;
    s16 y;
    s16 width;
    s16 height;
} Fill;

typedef struct {
    u32 value;
    Object *object;
    s32 unk8;
} Struct80067A38;

extern u8 D_8005D268[]; /* end of D_8005D120 */
extern u8 D_8005F408;
extern s32 D_8006087C;
extern s32 D_800608A4;
extern s32 D_80060ABC;
extern s32 D_80060AC0;
extern u32 D_80060B90[SOUND_PAGE_COUNT];
extern MATRIX D_80065C70;
extern Struct80067A38 D_80067A38[86];
extern u32 D_8006EA78[];
extern u8 D_8006EA80;
extern u8 D_80072230;
extern u32 _ramsize;
extern u32 _stacksize;

Direction D_8005BF00[DIRECTION_COUNT] = {
    {NO_DIRECTION, 0, 256},
    {0, 0x800, 256, 0, 127},
    {2, 0x400, 256, 127, 0},
    {1, 0x600, 327, 127, 127},
    {4, 0, 256, 0, -128},
    {NO_DIRECTION},
    {3, 0x200, 327, 127, -128},
    {NO_DIRECTION},
    {6, 0xC00, 256, -128, 0},
    {7, 0xA00, 327, -128, 127},
    {NO_DIRECTION},
    {NO_DIRECTION},
    {5, 0xE00, 327, -128, -128},
    {NO_DIRECTION},
    {NO_DIRECTION},
    {NO_DIRECTION}
};

u8 D_8005C000[] = {12, 25, 38, 51, 64, 77, 91, 105, 120, 135, 151, 167, 185, 203, 225, 255, 255, 255, 255};

char D_8005C014[PLAYER_NAME_LENGTH] = "CRASH B.";

CodedLetter D_8005C028[CODED_LETTER_COUNT] = {
    {' ', 0x40},
    {'!', 0x49},
    {'"', 0x68},
    {'#', 0x94},
    {'$', 0x90},
    {'%', 0x93},
    {'&', 0x95},
    {'\'', 0x66},
    {'(', 0x69},
    {')', 0x6A},
    {'*', 0x96},
    {'+', 0x7B},
    {',', 0x43},
    {'-', 0x7C},
    {'.', 0x44},
    {'/', 0x5E},
    {':', 0x46},
    {';', 0x47},
    {'<', 0x71},
    {'=', 0x81},
    {'>', 0x72},
    {'?', 0x48},
    {'@', 0x97},
    {'[', 0x6D},
    {'\\', 0x8F},
    {']', 0x6E},
    {'^', 0x4F},
    {'_', 0x51},
    {'`', 0x65},
    {'{', 0x6F},
    {'|', 0x62},
    {'}', 0x70},
    {'~', 0x50},
    {',', 0x41},
    {'-', 0x5B},
    {'\0', 0x40},
    {0xFF, 0xFF}
};

WallOffset D_8005C074[WALL_OFFSET_COUNT] = {
    {1, 0}, {1, 1}, {2, 0}, {2, 1}, {2, 2}, {3, 0}, {3, 1}, {3, 2},
    {4, 0}, {4, 1}, {3, 3}, {4, 2}, {5, 0}, {4, 3}, {5, 1}, {5, 2},
    {4, 4}, {5, 3}, {6, 0}, {6, 1}, {6, 2}, {5, 4}, {6, 3}, {7, 0},
    {7, 1}, {5, 5}, {6, 4}, {7, 2}, {7, 3}, {6, 5}, {8, 0}, {7, 4},
    {8, 1}, {8, 2}, {6, 6}, {8, 3}, {7, 5}, {8, 4}, {9, 0}, {9, 1},
    {7, 6}, {9, 2}, {8, 5}, {9, 3}, {9, 4}, {7, 7}, {8, 6}, {10, 0},
    {10, 1}, {10, 2}, {9, 5}, {10, 3}, {8, 7}, {10, 4}, {9, 6}, {11, 0},
    {11, 1}, {11, 2}, {10, 5}, {8, 8}, {9, 7}, {11, 3}, {10, 6}, {11, 4},
    {12, 0}, {9, 8}, {12, 1}, {11, 5}, {12, 2}, {10, 7}, {12, 3}, {11, 6},
    {12, 4}, {9, 9}, {10, 8}, {12, 5}, {13, 0}, {13, 1}, {11, 7}, {13, 2},
    {13, 3}, {12, 6}, {10, 9}, {11, 8}, {13, 4}, {12, 7}, {13, 5}, {14, 0},
    {14, 1}, {10, 10}, {14, 2}, {11, 9}, {14, 3}, {13, 6}, {12, 8}, {14, 4},
    {13, 7}, {14, 5}, {11, 10}, {12, 9}, {15, 0}, {15, 1}, {15, 2}, {14, 6},
    {13, 8}, {15, 3}, {15, 4}, {11, 11}, {12, 10}, {14, 7}, {13, 9}, {15, 5},
    {16, 0}, {16, 1}, {14, 8}, {16, 2}, {15, 6}, {16, 3}, {12, 11}, {13, 10},
    {16, 4}, {15, 7}, {14, 9}, {16, 5}, {12, 12}, {15, 8}, {13, 11}, {16, 6},
    {14, 10}, {16, 7}, {15, 9}, {13, 12}, {14, 11}, {16, 8}, {15, 10}, {16, 9},
    {13, 13}, {14, 12}, {15, 11}, {16, 10}, {14, 13}, {15, 12}, {16, 11}, {14, 14},
    {15, 13}, {16, 12}, {15, 14}, {16, 13}, {15, 15}, {16, 14}, {16, 15}, {16, 16}
};

Vector D_8005C1A4 = {0, 0, 0};

u8 *D_800608E0 = NULL;
s32 D_800608E4 = 0;
u32 D_800608E8 = 0;
u8 D_800608EC[6] = {0, 1, 0xFF, 0xFF, 0xFF, 0xFF};
s32 D_800608F4 = 0;
DemoFrame *D_80060A60;
s32 D_80060A68;
s32 D_80060A6C;
s32 D_80060A70;
s32 D_80060A74;
s32 D_80060A78;
s32 D_80060A7C;
s32 D_80060A80;
s32 D_80060A84;
DemoRecording *D_80060A88;
s32 D_80060A8C;
Object *D_80060A90;
s32 D_80060A94;

u8 *func_8001242C(void *source, u8 *buffer, s32 fromDisc, s32 unused);
u32 func_80012634(u32 *data, s32 size);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
void func_800156E0(s32 count);
void func_800160D8(void);
void func_800165F8(DrawBuffer *buffer);
void func_8001660C(DrawBuffer *buffer);
void func_80016CE4(s32 x, s32 y, s32 width, s32 height, s32 red, s32 green, s32 blue);
void func_8001742C(s32 frame);
void func_800176A0(u32 level);
void func_80017834(u32 amount, u32 amountBefore);
void func_80017AD0(void);
void func_80017AE8(void);
s32 func_80017C88(void);
s32 func_80018088(Entry *entry, s32 load, u32 name, s32 textureCount, Texture *textures, s32 pageCount,
                  EntryReference *pages);
void func_80018DA8(Transform *transform);
void func_80018EBC(ZoneHeader *header);
Entry *func_80019090(Texture *texture, EntryReference *pages);
s32 func_8001A5C8(Object *object, s32 program, s32 kind, s32 count, s32 *arguments, s32 isPlaced);
s32 func_8001A844(Object *object, s32 notify);
s32 func_8001AA78(Object *object, s32 unknown);
s32 func_8001D2D4(Object *object, s32 state, s32 count, s32 *arguments);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E42C(Object *object, s32 codePlace, s32 count, s32 *arguments);
s32 func_8001FD58(s32 angle, s32 period, s32 steepness);
s32 func_80020670(Object *object, s32 progress, Vector *position);
void func_80021E94(void);
s32 func_80025C0C(void);
void func_8002FF3C(Object *object, LevelState *state, s32 isNew, s32 mode);
s32 func_80031A54(Vector *a, Vector *b);
void func_80032144(void);
s32 func_80032250(s32 a, s32 b);
s32 func_800322D0(void);
s32 func_80032DF8(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 missing);
s32 func_80032EDC(void *properties, s32 id, s32 position, s32 unknown);
void func_800334D0(Object *object);
void func_80034310(void);
void func_8003A928(void *from, void *to, s32 count);
void func_8003AC44(u32 *ordering, s32 count);
int func_8003AE70(void);
s32 func_8003C2F0(s32 angle); /* sine */
s32 func_8003C364(s32 angle); /* cosine */
s32 func_8003D9DC(u32 value); /* square root */
void func_80048E68(void);
void func_80048E88(void);
s32 func_80048F00(s32 port);
void func_80049234(s32 port, u8 *places);
void func_8004926C(s32 port, s32 mode, s32 isLocked);
void func_800492B4(s32 port, u8 *values, s32 count);
void func_8004A748(ControllerData *first, ControllerData *second);
void func_8004C284(s32 mode);
void func_8004C3F8(s32 level);
void func_8004C568(s32 isOn);
void func_8004C600(s32 mode);
void func_8004C8AC(RECT *rect, void *image);
void func_8004C90C(RECT *rect, void *image);
void func_8004CB98(Fill *fill);
void func_8004CBF4(u32 *ordering);
void func_8004CC64(DRAWENV *drawing);
void func_8004CE30(DISPENV *display);
void func_8004D410(DR_MODE *mode, s32 drawsOnDisplay, s32 dithers, s32 page, RECT *window);
void func_8004F284(Fill *fill);
void func_8004F2D4(POLY_F4 *quad);
void func_8004F2F4(POLY_FT4 *quad);
void func_8004F514(MATRIX *matrix, Vector *position);
void func_8004F704(s32 x, s32 y);
void func_8004F724(s32 distance);
void func_8006EC9C(void);
s32 func_8006F64C(void);
s32 func_8006F780(void);
void func_8006F9B8(void);
s32 func_80071590(u32 flags);
s32 func_800716A0(void);
s32 func_8007170C(void);
s32 func_800717D8(s32 index);
s32 func_80071880(s32 index);
s32 func_800718D0(void);
s32 func_80071930(void);
s32 func_80071974(void);
void func_800719D8(void);
void func_80071ABC(SaveGame *save, s32 clearAll);
s32 func_80071C8C(s32 index);
s32 func_80071D38(s32 index);
s32 func_80071DA8(s32 index);
s32 func_80072094(s32 index);
long ratan2(long y, long x);

static inline void drawShade(POLY_FT4 *quad, s32 frame, s32 x0, s32 y0, s32 x1, s32 y1, s32 x2, s32 y2, s32 x3,
                             s32 y3) {
    quad->r0 = 8;
    quad->g0 = 8;
    quad->b0 = 8;
    quad->tpage = GetTPage(2, 2, 0, 256);
    quad->x0 = x0;
    quad->y0 = y0;
    quad->x1 = x1;
    quad->y1 = y1;
    quad->x2 = x2;
    quad->y2 = y2;
    quad->x3 = x3;
    quad->y3 = y3;
    quad->u0 = 0;
    quad->v0 = 0;
    quad->u1 = 0;
    quad->v1 = 0;
    quad->u2 = 0;
    quad->v2 = 0;
    quad->u3 = 0;
    quad->v3 = 0;
    func_8004F2F4(quad);
    SetSemiTrans(quad, 1);
    AddPrim(LAST_ORDERING(D_80061A78.current), quad);
    if (frame >= 63) {
        D_80068E98.unk364 = -1;
        D_80068E98.unk070 &= ~0x800000;
        D_80068E98.unk208 = 0x120;
    }
}

s32 func_8001549C(void) {
    return D_8005F408;
}

s32 func_800154AC(void) {
    u8 *memory;
    s32 i;

    memory = (u8 *)getScratchAddr(0);
    for (i = 0; i < SCRATCHPAD_SIZE; i++) {
        memory[i] = 0;
    }
    SetVideoMode(0);
    InitGeom();
    if (D_800608A4) {
        ResetCallback();
        CdInit();
        CdSetDebug(1);
    }
    func_800160D8();
    func_80032144();
    D_80061030.unk024 = 0;
    for (i = 0; i < 4; i++) {
        D_80060B90[i] = NAME_NONE;
    }
    for (i = 0; i < TEXTURE_PAGE_COUNT; i++) {
        D_80060D70[i].name = NAME_NONE;
    }
    func_80017AE8();
    func_800156E0(2);
    VSyncCallback(func_80017AD0);
    EnterCriticalSection();
    StopRCnt(RCntCNT2);
    D_80060A8C = OpenEvent(RCntCNT2, EvSpINT, EvMdINTR, func_8003AE70);
    EnableEvent(D_80060A8C);
    SetRCnt(RCntCNT2, 0x1010, RCntMdINTR);
    StartRCnt(RCntCNT2);
    ExitCriticalSection();
    if (D_800608A4) {
        func_800322D0();
    }
    D_80068E98.unk36C = func_8001549C();
    if (D_80068E98.unk36C >= 3) {
        D_80068E98.unk21C = 0x1016;
    } else {
        D_80068E98.unk21C = 0x1000;
    }
    D_80068E98.unk364 = -1;
    return DONE;
}

s32 func_80015658(void) {
    if (D_800608A4) {
        CdControl(CdlStop, NULL, NULL);
        StopCallback();
    }
    func_80017C88();
    func_80048E88();
    VSyncCallback(NULL);
    EnterCriticalSection();
    StopRCnt(RCntCNT2);
    DisableEvent(D_80060A8C);
    CloseEvent(D_80060A8C);
    ExitCriticalSection();
    return DONE;
}

void func_800156E0(s32 count) {
    s32 i;

    D_80068E98.unk164 = 0;
    D_80068E98.unk18C = 0;
    D_80068E98.unk1F0 = 0;
    D_80068E98.unk1F4 = 0;
    D_80068E98.unk224 = 0;
    D_80068E98.unk220 = 0;
    D_80065BC8.count = count;
    for (i = 0; i < count; i++) {
        D_80065BC8.controllers[i].unk34 = 0;
        D_80065BC8.controllers[i].heldBefore = 0;
        D_80065BC8.controllers[i].held = 0;
        D_80065BC8.controllers[i].pressed = 0;
        if (i == 0) {
            func_8004A748(&D_80065BC8.controllers[0].data, &D_80065BC8.controllers[1].data);
            func_80048E68();
        }
        D_80065BC8.controllers[i].unk4C = 0;
        D_80065BC8.controllers[i].unk4D = 0;
        D_80065BC8.controllers[i].unk48 = 1;
    }
}

void func_80015798(void) {
    s32 i;

    for (i = 0; i < D_80065BC8.count; i++) {
        Controller *controller = &D_80065BC8.controllers[i];
        u32 buttons;
        u32 playerButtons;
        u32 mapped;
        u32 number;
        s32 x;
        s32 y;

        controller->unk34 = controller->heldBefore;
        controller->heldBefore = controller->held;
        controller->pressedBefore = controller->pressed;
        if (func_80048F00(PORT(i)) == PAD_STABLE) {
            if (PadInfoMode(PORT(i), 1, 0) != PAD_MODE_ANALOG && controller->unk48 == 1) {
                func_8004926C(PORT(i), 1, 0);
                controller->unk48 = 0;
            }
            func_80049234(PORT(i), D_800608EC);
            controller->unk44 = 2;
        } else {
            controller->unk44 = 0;
        }
        if (controller->data.status == 0) {
            switch (controller->data.type) {
            case TYPE_MOUSE:
                controller->unk48 = 1;
                controller->data.status = 1;
                break;
            case TYPE_ANALOG_STICK:
            case TYPE_ANALOG:
                x = controller->data.stickX;
                y = controller->data.stickY;
                x -= D_80068E98.unk2C0;
                if (x < 0) {
                    x = x * 128 / (D_80068E98.unk2C0 - D_80068E98.unk2C8);
                } else {
                    x = x * 128 / (D_80068E98.unk2D0 - D_80068E98.unk2C0);
                }
                x = LIMIT(x, -128, 127);
                y -= D_80068E98.unk2C4;
                if (y < 0) {
                    y = y * 127 / (D_80068E98.unk2C4 - D_80068E98.unk2CC);
                } else {
                    y = y * 127 / (D_80068E98.unk2D4 - D_80068E98.unk2C4);
                }
                y = LIMIT(y, -128, 127);
                if (D_80065C90.zone && ((ZoneHeader *)D_80065C90.zone->items[0])->settings.flags & 0x200000) {
                    controller->stickAngle = func_8001FD58(ratan2(x, y) & 0xFFF, 0x200, 0x5000);
                } else {
                    controller->stickAngle = ratan2(x, y) & 0xFFF;
                }
                controller->stickDirection = ((0x8FA - controller->stickAngle) & 0xFFF) / 512;
                controller->stickDistance = func_8003D9DC(x * x + y * y) << 8 >> 7;
                if (controller->stickDistance < DEAD_ZONE) {
                    controller->stickDistance = 0;
                    controller->stickDirection = NO_DIRECTION;
                }
                buttons = PRESSED_BUTTONS(controller->data);
                controller->held = buttons & 0xFFFF;
                if (controller->data.type == TYPE_ANALOG_STICK) {
                    mapped = buttons & 0xF961;
                    if (buttons & 2) {
                        mapped |= 4;
                    }
                    if (buttons & 4) {
                        mapped |= 0x80;
                    }
                    if (buttons & 8) {
                        mapped |= 0x10;
                    }
                    if (buttons & 0x10) {
                        mapped |= 8;
                    }
                    if (buttons & 0x80) {
                        mapped |= 2;
                    }
                    controller->held = mapped;
                }
                break;
            default:
                x = y = 0;
                controller->stickDistance = 0;
                controller->stickDirection = NO_DIRECTION;
                controller->held = PRESSED_BUTTONS(controller->data) & 0xFFFF;
                break;
            }
            if (controller->unk44 && i == 0) {
                if (!(D_80068E98.unk0E0 & 2) && !D_8006087C && !D_80068E98.unk204 && D_80068E98.unk0A4 == 0x100) {
                    if (D_80068E98.unk18C) {
                        controller->unk4C = (1 << ((D_80068E98.unk18C - 1) & 31)) & D_80068E98.unk164 ? 255 : 0;
                    } else {
                        controller->unk4C = 0;
                    }
                    if (D_80068E98.unk1F4) {
                        controller->unk4D = D_80068E98.unk1F0;
                    } else if (D_80068E98.unk220) {
                        controller->unk4D = D_80068E98.unk224;
                    } else {
                        controller->unk4D = 0;
                    }
                } else {
                    controller->unk4C = 0;
                    controller->unk4D = 0;
                }
                if (!D_8006087C) {
                    if (D_80068E98.unk18C) {
                        D_80068E98.unk18C--;
                    }
                    if (D_80068E98.unk1F4) {
                        D_80068E98.unk1F4--;
                    }
                    if (D_80068E98.unk220) {
                        D_80068E98.unk220--;
                    }
                }
                func_800492B4(PORT(i), &controller->unk4C, 2);
            }
        } else {
            controller->unk48 = 1;
        }
        if (i == 0) {
            switch (D_80068E98.unk204) {
            case 3:
                controller->held = 0;
                break;
            case 4:
                if (D_80068E98.unk208 == 0 || D_80068E98.unk208 == -1) {
                    Object *object = D_80068E98.unk190;
                    s32 isAtEnd;

                    isAtEnd = D_80060A60 >= &D_80060A88->frames[D_80060A88->frameCount];
                    if (object) {
                        func_8001DB38(NULL, object, 0xE00, 1, &isAtEnd);
                        D_80068E98.unk070 = 0x108;
                        D_80068E98.unk204 = 3;
                    } else {
                        D_80068E98.unk204 = 0;
                    }
                }
                break;
            case 2:
                playerButtons = controller->held;
                controller->stickDirection = NO_DIRECTION;
                controller->stickDistance = 0;
                if (D_80060A60 == D_80060A88->frames) {
                    D_80061A78.shown->unk0018 = D_80060A88->unkC98;
                }
                controller->held = D_80060A60->buttons;
                D_80060A60++;
                if ((playerButtons & 0x9F0 && controller->data.status == 0)
                    || D_80060A60 >= &D_80060A88->frames[D_80060A88->frameCount]) {
                    if (D_80068E98.unk190) {
                        D_80068E98.unk204 = 4;
                        D_80068E98.unk070 &= ~0x900A;
                    } else {
                        D_80068E98.unk204 = 0;
                    }
                }
                break;
            }
        }
        if ((!(D_80068E98.unk084 & 0x10000) && !D_8006087C) || (controller->data.status != 0 && !D_80068E98.unk204)) {
            controller->stickDistance = 0;
            controller->stickDirection = NO_DIRECTION;
            controller->held &= ~0xF0EC;
        }
        if (controller->held & PADLup) {
            controller->held &= ~PADLdown;
        }
        if (controller->held & PADLleft) {
            controller->held &= ~PADLright;
        }
        number = (D_80065BC8.controllers[i].held & 0xF000) >> 12;
        if (number) {
            controller->stickDirection = D_8005BF00[number].number;
            controller->stickAngle = D_8005BF00[number].angle;
            controller->stickDistance = D_8005BF00[number].unk08;
            x = D_8005BF00[number].x;
            y = -D_8005BF00[number].y;
        } else {
            switch (controller->stickDirection) {
            case 0:
                controller->held |= PADLup;
                break;
            case 1:
                controller->held |= PADLup | PADLright;
                break;
            case 2:
                controller->held |= PADLright;
                break;
            case 3:
                controller->held |= PADLright | PADLdown;
                break;
            case 4:
                controller->held |= PADLdown;
                break;
            case 5:
                controller->held |= PADLdown | PADLleft;
                break;
            case 6:
                controller->held |= PADLleft;
                break;
            case 7:
                controller->held |= PADLleft | PADLup;
                break;
            }
        }
        switch (i) {
        case 0:
            D_80068E98.unk250 = controller->stickDistance;
            D_80068E98.unk254 = controller->stickAngle;
            D_80068E98.unk2E4 = x;
            D_80068E98.unk2E8 = -y;
            break;
        case 1:
            D_80068E98.unk300 = x;
            D_80068E98.unk304 = -y;
            D_80068E98.unk25C = controller->held;
            break;
        }
        controller->pressed = controller->held & ~controller->heldBefore & 0xFFFF;
    }
}

void func_80016048(void) {
    DRAWENV drawing;
    Fill fill;

    SetDefDrawEnv(&drawing, 0, 0, VRAM_WIDTH, VRAM_HEIGHT);
    drawing.dfe = 1;
    func_8004CC64(&drawing);
    func_8004F284(&fill);
    fill.length = FILL_LENGTH;
    fill.code = FILL_CODE;
    fill.width = VRAM_WIDTH - 1;
    fill.height = VRAM_HEIGHT - 1;
    fill.red = 0;
    fill.green = 0;
    fill.blue = 0;
    fill.x = 0;
    fill.y = 0;
    func_8004CB98(&fill);
}

void func_800160D8(void) {
    DrawBuffer *buffer;
    s32 i;

    D_80068E98.unk19C = 0;
    func_8004C284(0);
    func_8004C3F8(0);
    func_80016048();
    D_80061A78.count = BUFFER_COUNT;
    for (i = 0; i < D_80061A78.count; i++) {
        buffer = &D_80061A78.buffers[i];
        buffer->unk0000 = i;
        buffer->unk0010 = 0;
        SetDefDispEnv(&buffer->display, i * DRAW_WIDTH, 0, DRAW_WIDTH, 240);
        buffer->display.screen.x = D_80068E98.unk1CC = 0;
        SetDefDrawEnv(&buffer->drawing, i * DRAW_WIDTH, 12, DRAW_WIDTH, 216);
        buffer->drawing.ofs[0] = i * DRAW_WIDTH;
        buffer->drawing.ofs[1] = 12;
        buffer->drawing.dtd = 1;
        buffer->drawing.dfe = 0;
        if (i == 0) {
            D_80061A78.current = buffer;
            D_80061A78.shown = buffer;
        }
        if (i == 1) {
            D_80061A78.drawn = buffer;
        }
        buffer->unk0010 = D_8003AE8C;
        buffer->unk0018 = 34;
    }
    func_8004CE30(&D_80061A78.shown->display);
    func_8004CC64(&D_80061A78.drawn->drawing);
    func_8004C568(1);
}

s32 func_80016234(s32 levelNumber) {
    s32 sectors;
    u32 *checksum;
    u32 sum;
    u8 *start;

    if (levelNumber == 2 || levelNumber == 60) {
    retry:
        if (D_800608A4) {
            func_8001242C(OVERLAY_FILE, (u8 *)D_8006EA78, 1, 0);
            sectors = (OVERLAY_FILE->size + SECTOR_SIZE - 1) / SECTOR_SIZE;
        }
        checksum = &D_8006EA78[sectors * SECTOR_WORDS - 1];
        sum = *checksum;
        *checksum = 0;
        if (func_80012634(D_8006EA78, sectors * SECTOR_SIZE) != sum) {
            printf("fwc %d\n", D_800608F4++);
            goto retry;
        }
        start = &D_80072230;
        if (start < D_800608E0) {
            start = D_800608E0;
        }
        EnterCriticalSection();
        FlushCache();
        InitHeap(start, _ramsize + 0x80000000 - _stacksize - (u32)start);
        ExitCriticalSection();
        D_8005BC98[KIND_VIDO].unk08 = func_8006F64C;
        D_8005BC98[KIND_VIDO].unk18 = func_8006F780;
        func_800716A0();
    } else {
        D_8005BC98[KIND_VIDO].unk08 = NULL;
        D_8005BC98[KIND_VIDO].unk18 = NULL;
        start = &D_8006EA80;
        if (start < D_800608E0) {
            start = D_800608E0;
        }
        EnterCriticalSection();
        InitHeap(start, _ramsize + 0x80000000 - _stacksize - (u32)start);
        ExitCriticalSection();
    }
    return DONE;
}

s32 D_80060900 = 0;
s32 D_80060904 = 0;
MemoryCard *D_80060908 = NULL;
s32 D_8006090C = 1;

s32 func_800163F8(void) {
    DrawBuffer *buffer;
    u8 *chunkMemory;
    s32 i;
    s32 size;

    func_8003AC44(D_80061A78.current->ordering, ORDERING_COUNT);
    func_8003AC44(D_80061A78.drawn->ordering, ORDERING_COUNT);
    chunkMemory = malloc(CHUNK_MEMORY);
    for (i = 0; i < D_80061A78.count; i++) {
        buffer = &D_80061A78.buffers[i];
        buffer->chunkMemory = chunkMemory;
        if (D_80060ABC == 40) {
            D_80068E98.unk070 &= ~2;
        }
        switch (D_80060ABC) {
        case 3:
        case 5:
        case 6:
        case 19:
        case 23:
        case 31:
        case 42:
            size = PRIMITIVE_MEMORY_LARGE;
            break;
        case 2:
            size = PRIMITIVE_MEMORY_MEDIUM;
            break;
        default:
            size = PRIMITIVE_MEMORY_SMALL;
            break;
        }
        buffer->memory = malloc(size);
        if (buffer->memory == NULL) {
            exit(NO_MEMORY);
        }
        func_8001660C(buffer);
    }
    return DONE;
}

s32 func_80016544(void) {
    DrawBuffer *buffer;
    s32 i;

    func_800165F8(D_80061A78.current);
    func_8004C600(0);
    free(D_80061A78.buffers[0].chunkMemory);
    for (i = 0; i < D_80061A78.count; i++) {
        buffer = &D_80061A78.buffers[i];
        free(buffer->memory);
    }
    if (D_80060ABC == 2 || D_80060ABC == 60) {
        func_8007170C();
    }
    return DONE;
}

void func_800165F8(DrawBuffer *buffer) {
    buffer->chunks = NULL;
    buffer->unk209C = 0;
    buffer->freeChunk = buffer->chunkMemory;
}

void func_8001660C(DrawBuffer *buffer) {
    buffer->unk000C = 0;
    buffer->free = buffer->memory;
    func_800165F8(buffer);
}

void func_80016634(s32 isLoading) {
    DrawBuffer *buffer;
    u32 *values;
    s16 *line;
    s32 value;
    u32 upperColor;
    u32 lowerColor;
    s32 horizon;
    s32 tilt;
    s32 kind;

    if (!D_80061A78.current->unk000C) {
        func_8003AC44(D_80061A78.current->ordering, ORDERING_COUNT);
        D_80061A78.current->unk000C = 1;
    }
    if (!D_8006087C && D_80068E98.unk084 & 0x1000) {
        D_80068E98.unk19C++;
    }
    if (D_80068E98.unk208 != 0 && D_8006087C != 1) {
        if (D_80068E98.unk208 > 0) {
            if (!D_8006087C) {
                D_80068E98.unk208 -= D_80068E98.unk20C;
                if (D_80068E98.unk208 < 0) {
                    D_80068E98.unk208 = 0;
                }
            }
            func_800176A0(D_80068E98.unk208);
        } else if (D_80068E98.unk208 >= -2) {
            func_800176A0(FADE_FULL);
            if (!D_8006087C) {
                D_80068E98.unk208 = -1;
            }
        } else {
            if (!D_8006087C) {
                D_80068E98.unk208 += D_80068E98.unk20C;
            }
            func_800176A0(D_80068E98.unk208 + FADE_FULL);
            if (D_80068E98.unk208 == 0 && !(D_80068E98.unk084 & 0x400000)) {
                D_80068E98.unk208 = -2;
            }
        }
    }
    func_80017834(D_80068E98.unk184, D_80060900);
    D_80060900 = D_80068E98.unk184;
    if (!isLoading && D_80068E98.unk084 & 0x2000) {
        kind = SKY_PLAIN;
        upperColor = 0;
        if (D_80065C90.zone) {
            values = func_80032710(D_80065C90.unk0D8, PROPERTY_SKY, D_80065C90.progress, 0, NULL, 0, NULL, 0, NULL);
            if (values) {
                kind = values[0];
                upperColor = values[1];
                if (kind == SKY_SPLIT) {
                    lowerColor = values[2];
                    line = func_80032710(D_80065C90.unk0D8, PROPERTY_HORIZON, D_80065C90.progress, 0, NULL, 3, &value,
                                         0, NULL);
                    horizon = line ? *line : 0;
                }
            }
        }
        if (kind == SKY_SPLIT) {
            tilt = func_8003C2F0(CAMERA->rotation.x) * 170;
            tilt = D_80065C90.unk0C4 * tilt >> 20;
            horizon = tilt + VISIBLE_HEIGHT / 2 - horizon;
            if (D_80068E98.unk184) {
                horizon -= D_80068E98.unk184 * 120 >> 3;
            }
            if (horizon < 0) {
                upperColor = lowerColor;
                kind = SKY_PLAIN;
            } else if (horizon >= VISIBLE_HEIGHT - 1) {
                kind = SKY_PLAIN;
            }
        }
        switch (kind) {
        case SKY_NONE:
            break;
        case SKY_PLAIN:
            func_80016CE4(0, 0, DRAW_WIDTH, VISIBLE_HEIGHT, COLOR_PARTS(upperColor));
            break;
        case SKY_SPLIT:
            func_80016CE4(0, 0, DRAW_WIDTH, horizon + 1, COLOR_PARTS(upperColor));
            func_80016CE4(0, horizon + 1, DRAW_WIDTH, VISIBLE_HEIGHT - 1 - horizon, COLOR_PARTS(lowerColor));
            break;
        }
    }
    if (D_80068E98.unk364 >= 0) {
        func_8001742C(D_80068E98.unk364++);
    }
    if (!isLoading) {
        func_80034310();
    }
    D_80061A78.drawn->unk0014 = D_8003AE8C;
    func_8004C600(0);
    if (!D_80068E98.unk204) {
        D_80068E98.unk10C = D_8003AE8C - D_80061A78.drawn->unk0010;
    } else {
        D_80068E98.unk10C = 17;
    }
    if (!D_80061030.unk024) {
        buffer = D_80061A78.drawn;
        D_80061A78.shown = buffer;
        D_80061A78.drawn = D_80061A78.current;
        D_80061A78.current = buffer;
    }
    if (D_800608E8 - D_80061A78.shown->unk001C < 2) {
        VSync(0);
        if (D_8003AE8C - D_80061A78.shown->unk0010 < 25) {
            VSync(0);
        }
    }
    if (D_80068E98.unk084 & 0x200000) {
        if (!D_80060904) {
            EnterCriticalSection();
            StopRCnt(RCntCNT2);
            ExitCriticalSection();
        }
        D_80060904 = 1;
        func_8006F9B8();
        D_8003AE8C += 34;
    } else {
        if (D_80060904) {
            EnterCriticalSection();
            StartRCnt(RCntCNT2);
            ExitCriticalSection();
        }
        D_80060904 = 0;
    }
    EnterCriticalSection();
    if (D_80068E98.unk204 == 2) {
        D_8003AE8C = D_80060A60->ticks;
    }
    D_80061A78.drawn->unk0010 = D_8003AE8C;
    D_80061A78.drawn->unk001C = D_800608E8;
    ExitCriticalSection();
    D_80061A78.shown->unk0018 = D_80061A78.drawn->unk0010 - D_80061A78.shown->unk0010;
    if (D_80061A78.shown->unk0018 >= 33 && D_80061A78.shown->unk0018 <= 35) {
        D_80061A78.shown->unk0018 = 34;
    }
    D_80061A78.shown->display.screen.x = D_80068E98.unk1CC;
    func_8004CE30(&D_80061A78.shown->display);
    func_8004CC64(&D_80061A78.drawn->drawing);
    if (D_80061030.unk024 > 0) {
        D_80061030.unk024--;
    }
    if (!D_80061030.unk024) {
        if (D_80068E98.unk084 & 0x40000) {
            func_8006EC9C();
        }
        func_8004CBF4(D_80061A78.drawn->ordering);
    }
    func_8001660C(D_80061A78.current);
    D_80068E98.unk084 = D_80068E98.unk070;
}

void func_80016CE4(s32 x, s32 y, s32 width, s32 height, s32 red, s32 green, s32 blue) {
    Fill *fill = allocate(sizeof(Fill));

    fill->length = FILL_LENGTH;
    fill->code = FILL_CODE;
    fill->red = red;
    fill->green = green;
    fill->blue = blue;
    fill->width = width;
    fill->height = height;
    fill->x = D_80061A78.current->drawing.clip.x + x;
    fill->y = D_80061A78.current->drawing.clip.y + y;
    AddPrim(D_80061A78.current->ordering, fill);
}

void func_80016D8C(s32 angle) {
    POLY_FT4 *quad;
    s32 sine;
    s32 cosine;
    s32 acrossX;
    s32 acrossY;
    s32 alongX;
    s32 alongY;

    sine = func_8003C2F0(angle);
    cosine = func_8003C364(angle);
    acrossX = sine * (PICTURE_HALF << 8) >> 20;
    acrossY = cosine * (PICTURE_HALF << 8) >> 20;
    alongY = sine * (PICTURE_HALF << 9) >> 20;
    alongX = cosine * (PICTURE_HALF << 9) >> 20;

    quad = allocate(sizeof(POLY_FT4));
    quad->r0 = 128;
    quad->g0 = 128;
    quad->b0 = 128;
    quad->tpage = GetTPage(2, 0, D_80061A78.drawn->drawing.clip.x, 0);
    quad->x0 = PICTURE_X;
    quad->y0 = PICTURE_Y;
    quad->x1 = PICTURE_X - alongX;
    quad->y1 = PICTURE_Y + alongY;
    quad->x2 = PICTURE_X - acrossX;
    quad->y2 = PICTURE_Y - acrossY;
    quad->x3 = PICTURE_X - alongX - acrossX;
    quad->y3 = PICTURE_Y + alongY - acrossY;
    quad->u0 = 255;
    quad->v0 = 119;
    quad->u1 = 0;
    quad->v1 = 119;
    quad->u2 = 255;
    quad->v2 = 0;
    quad->u3 = 0;
    quad->v3 = 0;
    func_8004F2F4(quad);
    SetSemiTrans(quad, 1);
    AddPrim(LAST_ORDERING(D_80061A78.current), quad);

    quad = allocate(sizeof(POLY_FT4));
    quad->r0 = 128;
    quad->g0 = 128;
    quad->b0 = 128;
    quad->tpage = GetTPage(2, 0, D_80061A78.drawn->drawing.clip.x, 0);
    quad->x0 = PICTURE_X;
    quad->y0 = PICTURE_Y;
    quad->x1 = PICTURE_X - alongX;
    quad->y1 = PICTURE_Y + alongY;
    quad->x2 = PICTURE_X + acrossX;
    quad->y2 = PICTURE_Y + acrossY;
    quad->x3 = PICTURE_X - alongX + acrossX;
    quad->y3 = PICTURE_Y + alongY + acrossY;
    quad->u0 = 255;
    quad->v0 = 120;
    quad->u1 = 0;
    quad->v1 = 120;
    quad->u2 = 255;
    quad->v2 = 239;
    quad->u3 = 0;
    quad->v3 = 239;
    func_8004F2F4(quad);
    SetSemiTrans(quad, 1);
    AddPrim(LAST_ORDERING(D_80061A78.current), quad);

    quad = allocate(sizeof(POLY_FT4));
    quad->r0 = 128;
    quad->g0 = 128;
    quad->b0 = 128;
    quad->tpage = GetTPage(2, 0, D_80061A78.drawn->drawing.clip.x + 256, 0);
    quad->x0 = PICTURE_X;
    quad->y0 = PICTURE_Y;
    quad->x1 = PICTURE_X + alongX;
    quad->y1 = PICTURE_Y - alongY;
    quad->x2 = PICTURE_X - acrossX;
    quad->y2 = PICTURE_Y - acrossY;
    quad->x3 = PICTURE_X + alongX - acrossX;
    quad->y3 = PICTURE_Y - alongY - acrossY;
    quad->u0 = 0;
    quad->v0 = 119;
    quad->u1 = 255;
    quad->v1 = 119;
    quad->u2 = 0;
    quad->v2 = 0;
    quad->u3 = 255;
    quad->v3 = 0;
    func_8004F2F4(quad);
    SetSemiTrans(quad, 1);
    AddPrim(LAST_ORDERING(D_80061A78.current), quad);

    quad = allocate(sizeof(POLY_FT4));
    quad->r0 = 128;
    quad->g0 = 128;
    quad->b0 = 128;
    quad->tpage = GetTPage(2, 0, D_80061A78.drawn->drawing.clip.x + 256, 0);
    quad->x0 = PICTURE_X;
    quad->y0 = PICTURE_Y;
    quad->x1 = PICTURE_X + alongX;
    quad->y1 = PICTURE_Y - alongY;
    quad->x2 = PICTURE_X + acrossX;
    quad->y2 = PICTURE_Y + acrossY;
    quad->x3 = PICTURE_X + alongX + acrossX;
    quad->y3 = PICTURE_Y - alongY + acrossY;
    quad->u0 = 0;
    quad->v0 = 120;
    quad->u1 = 255;
    quad->v1 = 120;
    quad->u2 = 0;
    quad->v2 = 239;
    quad->u3 = 255;
    quad->v3 = 239;
    func_8004F2F4(quad);
    SetSemiTrans(quad, 1);
    AddPrim(LAST_ORDERING(D_80061A78.current), quad);
}

void func_80017204(s32 frame) {
    POLY_FT4 *quad;

    if (frame >= 7 && frame < 30) {
        quad = allocate(sizeof(POLY_FT4));
        drawShade(quad, frame, 256, 60, 384, 120, 128, 120, 256, 180);
    }
    if (frame >= 31) {
        quad = allocate(sizeof(POLY_FT4));
        drawShade(quad, frame, 0, 0, DRAW_WIDTH, 0, 0, DRAW_HEIGHT, DRAW_WIDTH, DRAW_HEIGHT);
    }
}

void func_8001742C(s32 frame) {
    DR_MOVE *move;
    DR_STP *mask;
    POLY_FT4 *quad;
    RECT area;
    RECT rect;
    u16 colors[16] = {0xFFFF, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000,
                      0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000, 0x8000};

    if (frame > 0) {
        func_80016D8C(16);
        func_80017204(frame);
    } else {
        rect.x = 0;
        rect.y = 256;
        rect.w = 16;
        rect.h = 1;
        func_8004C8AC(&rect, colors);
        func_8004C600(0);
        mask = allocate(sizeof(DR_STP));
        setDrawStp(mask, 0);
        AddPrim(LAST_ORDERING(D_80061A78.current), mask);
        quad = allocate(sizeof(POLY_FT4));
        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        quad->tpage = GetTPage(2, 1, 0, 256);
        quad->x0 = 0;
        quad->y0 = 0;
        quad->x1 = DRAW_WIDTH;
        quad->y1 = 0;
        quad->x2 = 0;
        quad->y2 = DRAW_HEIGHT;
        quad->x3 = DRAW_WIDTH;
        quad->y3 = DRAW_HEIGHT;
        quad->u0 = 0;
        quad->v0 = 0;
        quad->u1 = 0;
        quad->v1 = 0;
        quad->u2 = 0;
        quad->v2 = 0;
        quad->u3 = 0;
        quad->v3 = 0;
        func_8004F2F4(quad);
        SetSemiTrans(quad, 1);
        AddPrim(LAST_ORDERING(D_80061A78.current), quad);
        mask = allocate(sizeof(DR_STP));
        setDrawStp(mask, 1);
        AddPrim(LAST_ORDERING(D_80061A78.current), mask);
    }
    move = allocate(sizeof(DR_MOVE));
    area.x = D_80061A78.drawn->drawing.clip.x;
    area.y = 0;
    area.w = DRAW_WIDTH;
    area.h = DRAW_HEIGHT;
    SetDrawMove(move, &area, D_80061A78.current->drawing.clip.x, 0);
    AddPrim(LAST_ORDERING(D_80061A78.current), move);
}

void func_800176A0(u32 level) {
    DR_MODE *mode;
    POLY_F4 *quad;
    u32 *ordering;
    u8 *step;
    s32 start;

    mode = allocate(sizeof(DR_MODE));
    quad = allocate(sizeof(POLY_F4));
    ordering = LAST_ORDERING(D_80061A78.current);
    if (level) {
        while ((*ordering & 0xFFFFFF) != 0xFFFFFF) {
            ordering = (u32 *)(((u32)ordering & 0xFF000000) | (*ordering & 0xFFFFFF));
        }
        step = &D_8005C000[level >> 4];
        start = step[0];
        level = ((step[1] - start) * (level & 0xF) >> 4) + start;
        quad->x0 = 0;
        quad->y0 = -12;
        quad->x1 = 512;
        quad->y1 = -12;
        quad->x2 = 0;
        quad->y2 = 228;
        quad->x3 = 512;
        quad->y3 = 228;
        quad->r0 = level;
        quad->g0 = level;
        quad->b0 = level;
        func_8004F2D4(quad);
        SetSemiTrans(quad, 1);
        AddPrim(ordering, quad);
        func_8004D410(mode, 1, 0, GetTPage(0, D_80068E98.unk084 & 0x800000 ? 1 : 2, 0, 0), NULL);
        AddPrim(ordering, mode);
    }
}

void func_80017834(u32 amount, u32 amountBefore) {
    POLY_F4 *quad;
    u32 x;
    u32 y;
    s32 left;
    s32 right;
    s32 top;
    s32 bottom;
    s32 width;
    s32 height;
    s32 distance;

    quad = allocate(sizeof(POLY_F4));
    width = amount * 25;
    x = amount * 100 / 8;
    y = amount * 60 / 8;
    D_80061A78.drawn->drawing.ofs[0] = D_80061A78.drawn->unk0000 == 1 ? DRAW_WIDTH - x : -x;
    D_80061A78.drawn->drawing.ofs[1] = 12 - y;
    if (amount) {
        if (!amountBefore) {
            x = y = 0;
        } else {
            x = amountBefore * 100 / 8;
            y = amountBefore * 60 / 8;
        }
        right = x + DRAW_WIDTH;
        left = right - width;
        top = y - 12;
        bottom = y + 228;
        quad->x0 = left;
        quad->y0 = top;
        quad->x1 = right;
        quad->y1 = top;
        quad->x2 = left;
        quad->y2 = bottom;
        quad->x3 = right;
        quad->y3 = bottom;
        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        func_8004F2D4(quad);
        AddPrim(LAST_ORDERING(D_80061A78.current), quad);
        height = amount * 15;
        quad = allocate(sizeof(POLY_F4));
        quad->x0 = x;
        quad->y0 = bottom - height;
        quad->x1 = left;
        quad->y1 = bottom - height;
        quad->x2 = x;
        quad->y2 = bottom;
        quad->x3 = left;
        quad->y3 = bottom;
        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        func_8004F2D4(quad);
        AddPrim(LAST_ORDERING(D_80061A78.current), quad);
        width = amount * 9 / 8;
        quad = allocate(sizeof(POLY_F4));
        quad->x0 = x;
        quad->y0 = top;
        quad->x1 = x + width;
        quad->y1 = top;
        quad->x2 = x;
        quad->y2 = bottom;
        quad->x3 = x + width;
        quad->y3 = bottom;
        quad->r0 = 0;
        quad->g0 = 0;
        quad->b0 = 0;
        func_8004F2D4(quad);
        AddPrim(LAST_ORDERING(D_80061A78.current), quad);
    }
    distance = func_80025C0C();
    distance -= distance / 24 * amount;
    if (D_80065C90.unk0C4 != distance) {
        D_80065C90.unk0C4 = distance;
        func_8004F724(distance);
    }
}

void func_80017AC8(void) {
}

void func_80017AD0(void) {
    D_800608E8++;
}

void func_80017AE8(void) {
    EnterCriticalSection();
    D_80060A68 = OpenEvent(SwCARD, EvSpIOE, EvMdNOINTR, NULL);
    D_80060A6C = OpenEvent(SwCARD, EvSpERROR, EvMdNOINTR, NULL);
    D_80060A70 = OpenEvent(SwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
    D_80060A74 = OpenEvent(SwCARD, EvSpNEW, EvMdNOINTR, NULL);
    D_80060A78 = OpenEvent(HwCARD, EvSpIOE, EvMdNOINTR, NULL);
    D_80060A7C = OpenEvent(HwCARD, EvSpERROR, EvMdNOINTR, NULL);
    D_80060A80 = OpenEvent(HwCARD, EvSpTIMOUT, EvMdNOINTR, NULL);
    D_80060A84 = OpenEvent(HwCARD, EvSpNEW, EvMdNOINTR, NULL);
    ExitCriticalSection();
    VSync(5);
    InitCARD(1);
    VSync(5);
    StartCARD();
    VSync(5);
    _bu_init();
    VSync(5);
    EnableEvent(D_80060A68);
    EnableEvent(D_80060A6C);
    EnableEvent(D_80060A70);
    EnableEvent(D_80060A74);
    EnableEvent(D_80060A78);
    EnableEvent(D_80060A7C);
    EnableEvent(D_80060A80);
    EnableEvent(D_80060A84);
}

s32 func_80017C88(void) {
    StopCARD();
    return 0;
}

s32 func_80017CA8(Object *object, s32 command, s32 value) {
    switch (command) {
    case 0:
        break;
    case 2:
        func_80071590(0x80);
        return 1;
    case 3:
        return func_800717D8(value);
    case 5:
        return func_800718D0();
    case 10:
        return func_80071930();
    case 12:
        return func_80071974();
    case 13:
        return func_80071C8C(value);
    case 14:
        return func_80072094(value);
    case 15:
        if (D_80060908) {
            func_80071ABC(&D_80060908->data.saves[value], 0);
            func_800719D8();
            return 0;
        }
        break;
    case 16:
        return func_80071D38(value);
    case 17:
        return func_80071DA8(value);
    case 18:
        return func_80071880(value);
    case 19:
        if ((u32)(value >> 8) < LEVEL_COUNT) {
            Record *record = &D_8006B0E8[value >> 8][value & 0xFF];

            *object->stack++ = record->name[4] | record->name[5] << 8;
            *object->stack++ = record->name[0] | record->name[1] << 8 | record->name[2] << 16 | record->name[3] << 24;
            *object->stack++ = record->time[0] | record->time[1] << 8 | record->time[2] << 16;
        } else {
            *object->stack++ = 0;
            *object->stack++ = 0;
            *object->stack++ = 0;
        }
        return object->stack[-1];
    case 20:
        if ((u32)(value >> 8) < LEVEL_COUNT) {
            Record *record = &D_8006B0E8[value >> 8][value & 0xFF];
            u32 packed;

            packed = *--object->stack;
            record->time[0] = packed;
            record->time[1] = packed >> 8;
            record->time[2] = packed >> 16;
            packed = *--object->stack;
            record->name[0] = packed;
            record->name[1] = packed >> 8;
            record->name[2] = packed >> 16;
            record->name[3] = packed >> 24;
            packed = *--object->stack;
            record->name[4] = packed;
            record->name[5] = packed >> 8;
        } else {
            object->stack -= 3;
        }
        return 0;
    }
    return 1;
}

u8 *func_80017F98(s32 size) {
    u8 *block = D_80061A78.current->free;

    D_80061A78.current->free = block + size;
    return block;
}

Chunk *func_80017FB8(s32 size) {
    Chunk *chunk = (Chunk *)D_80061A78.current->freeChunk;

    D_80061A78.current->freeChunk += size;
    chunk->next = D_80061A78.current->chunks;
    D_80061A78.current->chunks = chunk;
    return chunk;
}

u8 **func_80017FF8(void) {
    return &D_80061A78.current->free;
}

void func_80018008(Entry *entry, s32 load, u32 name) {
    SceneryHeader *header = (SceneryHeader *)entry->items[0];

    func_80018088(entry, load, name, header->textureCount, (Texture *)entry->items[4], header->pageCount,
                  header->pages);
}

void func_80018048(Entry *entry, s32 load, u32 name) {
    ModelHeader *header = (ModelHeader *)entry->items[0];

    func_80018088(entry, load, name, header->textureCount, (Texture *)entry->items[3], header->pageCount,
                  header->pages);
}

s32 func_80018088(Entry *entry, s32 load, u32 name, s32 textureCount, Texture *textures, s32 pageCount,
                  EntryReference *pages) {
    s32 index = -1;
    s32 i;

    if (name != NAME_NONE) {
        for (i = pageCount - 1; i >= 0; i--) {
            if (pages[i].name & 1 ? name == pages[i].name : name == pages[i].place->name) {
                index = i;
                goto found;
            }
        }
        return DONE;
    }
found:
    if (load) {
        for (i = textureCount - 1; i >= 0; i--, textures++) {
            if (index == -1 || index == (TEXTURE_PAGE(textures) % PAGES_OF_ENTRY)) {
                func_80019090(textures, pages);
            }
        }
    } else {
        for (i = textureCount - 1; i >= 0; i--, textures++) {
            if (index == -1 || index == (TEXTURE_PAGE(textures) % PAGES_OF_ENTRY)) {
                textures->page &= ~TEXTURE_LOADED;
            }
        }
    }
    return DONE;
}

s32 func_800181E0(u32 name, s32 load) {
    Level *level = &D_80061030;
    s32 i;
    Entry *entry;

    for (i = level->file->entryCount - 1; i >= 0; i--) {
        entry = (level->file->places + i)->entry;
        if (!((s32)entry & 3)) {
            switch (entry->kind) {
            case KIND_WGEO:
                func_80018008(entry, load, name);
                break;
            case KIND_TGEO:
                func_80018048(entry, load, name);
                break;
            }
        }
    }
    return DONE;
}

void func_800182B4(Entry *entry) {
    func_80018008(entry, 1, NAME_NONE);
}

void func_800182DC(Entry *entry) {
    func_80018008(entry, 0, NAME_NONE);
}

void func_80018304(Entry *entry) {
    func_80018048(entry, 1, NAME_NONE);
}

void func_8001832C(s32 kind, SpriteAnimation *animation, s32 index, RECT *rect) {
    Sprite *sprite;
    Texture *texture;
    s32 depth;
    s32 x;
    s32 y;
    s32 w;
    s32 h;

    switch (animation->kind) {
    case ANIMATION_SPRITE:
        sprite = &animation->sprites[index >> 8];
        break;
    case ANIMATION_SPRITES:
        sprite = &((SpritesAnimation *)animation)->parts[index >> 8].sprite;
        break;
    }
    texture = &sprite->texture;
    func_80019090(texture, &animation->pages);
    depth = TEXTURE_DEPTH(texture);
    switch (kind) {
    case TEXTURE_PALETTE:
        rect->x = (texture->palette & 0x3F) << 4;
        rect->y = texture->palette >> 6 & 0x1FF;
        rect->w = depth == 0 ? 16 : 256;
        rect->h = 1;
        break;
    case TEXTURE_PIXELS:
        x = texture->u0;
        y = texture->v0;
        w = x;
        h = y;
        x = MIN(x, texture->u1);
        y = MIN(y, texture->v1);
        w = MAX(w, texture->u1);
        h = MAX(h, texture->v1);
        x = MIN(x, texture->u2);
        y = MIN(y, texture->v2);
        w = MAX(w, texture->u2);
        h = MAX(h, texture->v2);
        w -= x;
        w++;
        h -= y;
        h++;
        rect->x = (texture->page & 0xF) << 6;
        rect->y = (texture->page << 4 & 0x100) + y;
        switch (depth) {
        case 0:
            rect->x += x / 4;
            rect->w = w / 4;
            break;
        case 1:
            rect->x += x / 2;
            rect->w = w / 2;
            break;
        case 2:
            rect->x += x;
            rect->w = w;
            break;
        }
        rect->h = h;
        break;
    }
}

void func_800185C8(TextItem *item, s32 number, char *text, s32 length, s32 unused) {
    s32 start = 0;
    s32 i;
    char letter;

    number >>= 8;
    for (i = 0; i < number; i++) {
        while (item->text[start]) {
            start++;
        }
        start++;
    }
    for (i = 0; length != 0; i++, length--) {
        if (text[i] == '\0') {
            break;
        }
        letter = text[i];
        if (letter < ' ') {
            letter = ' ';
        }
        if (letter == '{') {
            letter = '(';
        }
        if (letter == '}') {
            letter = ')';
        }
        if (letter == '~') {
            letter = '{';
        }
        if (letter == '%') {
            letter = '}';
        }
        if (letter == '&') {
            letter = '_';
        }
        item->text[start + i] = letter;
    }
    for (; length != 0; i++, length--) {
        item->text[start + i] = ' ';
    }
}

void func_800186D8(s32 direction, RECT *rect, u8 *buffer, void *image, s32 skipsWait) {
    u8 *from;
    u8 *to;
    s32 size;

    if (direction == TO_VRAM) {
        if ((s32)image & (IMAGE_ALIGNMENT - 1)) {
            from = image;
            to = buffer;
            size = rect->w * rect->h * 2;
            while (size--) {
                *to++ = *from++;
            }
            func_8004C8AC(rect, buffer);
            func_8004C600(0);
        } else {
            func_8004C8AC(rect, image);
            if (!skipsWait) {
                func_8004C600(0);
            }
        }
    } else if ((s32)image & (IMAGE_ALIGNMENT - 1)) {
        func_8004C90C(rect, buffer);
        func_8004C600(0);
        from = buffer;
        to = image;
        size = rect->w * rect->h * 2;
        while (size--) {
            *to++ = *from++;
        }
    } else {
        func_8004C90C(rect, image);
        if (!skipsWait) {
            func_8004C600(0);
        }
    }
}

s32 func_80018820(s32 direction, void *header, s32 index, void *palette, void *pixels, s32 skipsWait) {
    RECT rect;
    u8 memory[256 + IMAGE_ALIGNMENT];
    u8 *buffer = (u8 *)(((s32)memory + IMAGE_ALIGNMENT - 1) & -IMAGE_ALIGNMENT);

    if (palette) {
        func_8001832C(TEXTURE_PALETTE, header, index, &rect);
        func_800186D8(direction, &rect, buffer, palette, skipsWait);
    }
    if (pixels) {
        func_8001832C(TEXTURE_PIXELS, header, index, &rect);
        func_800186D8(direction, &rect, buffer, pixels, skipsWait);
    }
    return skipsWait;
}

void func_800188EC(void) {
    D_80065C70.t[0] = D_80065C70.t[1] = D_80065C70.t[2] = 0;
    D_80065C90.unk0C4 = 288;
    func_8004F724(D_80065C90.unk0C4);
    func_8004F704(0, 0);
    func_80018DA8(CAMERA);
    CAMERA->position.x = 0;
    CAMERA->position.y = 0;
    CAMERA->position.z = 0x1F400;
    CAMERA->rotation.x = 0;
    CAMERA->rotation.y = 0;
    CAMERA->rotation.z = 0;
    D_80065C90.unk0A8 = 0;
    D_80068E98.unk110 = 0;
    D_80068E98.unk114 = 0;
}

void func_80018988(MATRIX *result, MATRIX *matrix) {
    result->m[0][0] = matrix->m[0][0];
    result->m[0][1] = matrix->m[0][1];
    result->m[0][2] = matrix->m[0][2];
    result->m[1][0] = -(matrix->m[1][0] * 5) >> 3;
    result->m[1][1] = -(matrix->m[1][1] * 5) >> 3;
    result->m[1][2] = -(matrix->m[1][2] * 5) >> 3;
    result->m[2][0] = -matrix->m[2][0];
    result->m[2][1] = -matrix->m[2][1];
    result->m[2][2] = -matrix->m[2][2];
    result->t[0] = matrix->t[0];
    result->t[1] = matrix->t[1];
    result->t[2] = matrix->t[2];
}

void func_80018A54(void) {
    MATRIX turn;
    Vector position;
    s32 sineZ;
    s32 cosineZ;
    s32 sineX;
    s32 cosineX;
    s32 sineY;
    s32 cosineY;
    s32 shake;
    s32 volume;
    s32 mode;
    Vector *direction;

    func_80021E94();
    sineZ = func_8003C2F0(-CAMERA->rotation.z);
    cosineZ = func_8003C364(-CAMERA->rotation.z);
    D_80065C90.unk000.m[0][0] = cosineZ;
    D_80065C90.unk000.m[0][1] = -sineZ;
    D_80065C90.unk000.m[0][2] = 0;
    D_80065C90.unk000.m[1][0] = sineZ;
    D_80065C90.unk000.m[1][1] = cosineZ;
    D_80065C90.unk000.m[1][2] = 0;
    D_80065C90.unk000.m[2][0] = 0;
    D_80065C90.unk000.m[2][1] = 0;
    D_80065C90.unk000.m[2][2] = ONE;
    sineX = func_8003C2F0(-CAMERA->rotation.x);
    cosineX = func_8003C364(-CAMERA->rotation.x);
    turn.m[0][0] = ONE;
    turn.m[0][1] = 0;
    turn.m[0][2] = 0;
    turn.m[1][0] = 0;
    turn.m[1][1] = cosineX;
    turn.m[1][2] = -sineX;
    turn.m[2][0] = 0;
    turn.m[2][1] = sineX;
    turn.m[2][2] = cosineX;
    MulMatrix(&D_80065C90.unk000, &turn);
    sineY = func_8003C2F0(-CAMERA->rotation.y);
    cosineY = func_8003C364(-CAMERA->rotation.y);
    turn.m[0][0] = cosineY;
    turn.m[0][1] = 0;
    turn.m[0][2] = sineY;
    turn.m[1][0] = 0;
    turn.m[1][1] = ONE;
    turn.m[1][2] = 0;
    turn.m[2][0] = -sineY;
    turn.m[2][1] = 0;
    turn.m[2][2] = cosineY;
    MulMatrix(&D_80065C90.unk000, &turn);
    position.x = CAMERA->position.x >> 8;
    position.y = CAMERA->position.y >> 8;
    position.z = CAMERA->position.z >> 8;
    func_8004F514(&D_80065C90.unk000, &position);
    func_80018988(&D_80065C90.unk020, &D_80065C90.unk000);
    D_80065C90.unk040 = D_80065C90.unk020;
    func_8004F704(D_80068E98.unk110 + 256, D_80068E98.unk114 + (D_80068E98.unk068 >> 8) + 108);
    if (!D_8006087C) {
        shake = D_80068E98.unk068 >> 8;
        if (shake == 0) {
            D_80068E98.unk068 = 0;
        } else {
            D_80068E98.unk068 = (shake > 0 ? -shake + 1 : -shake - 1) << 8;
            if (!D_80068E98.unk220) {
                D_80068E98.unk220 = 1;
                volume = abs(shake) << 5;
                D_80068E98.unk224 = LIMIT(volume, 200, 255);
            }
        }
    }
    D_80068E98.unk0F4.x = CAMERA->position.x;
    D_80068E98.unk0F4.y = CAMERA->position.y;
    D_80068E98.unk0F4.z = CAMERA->position.z;
    D_80068E98.unk100.x = CAMERA->rotation.x;
    D_80068E98.unk100.y = CAMERA->rotation.y;
    D_80068E98.unk100.z = CAMERA->rotation.z;
    mode = func_80032DF8(D_80065C90.path, PATH_MODE, 0, 0, NULL, 2, 0);
    if (mode != 8 && mode != 0x800 && mode != 0x1000) {
        D_80065C90.unk114 = UNK084->rotation.y & 0xFFF;
    }
    D_80068E98.unk09C = D_80065C90.unk114;
    direction = &D_80065C90.unk130;
    direction->x = func_8003C2F0(D_80065C90.unk114) >> 4;
    direction->y = 0;
    direction->z = func_8003C364(D_80065C90.unk114) >> 4;
    func_80018EBC((ZoneHeader *)D_80065C90.zone->items[0]);
}

void func_80018DA8(Transform *transform) {
    transform->rotation.x = 0;
    transform->rotation.y = 0;
    transform->rotation.z = 0;
    transform->position.x = 0;
    transform->position.y = 0;
    transform->position.z = 0;
    transform->scale.x = ONE;
    transform->scale.y = ONE;
    transform->scale.z = ONE;
}

void func_80018DD4(Vector *vector, MATRIX *matrix, Vector *result) {
    result->x = (matrix->m[0][0] * vector->x + matrix->m[0][1] * vector->y + matrix->m[0][2] * vector->z)
        >> FRACTION_BITS;
    result->y = (matrix->m[1][0] * vector->x + matrix->m[1][1] * vector->y + matrix->m[1][2] * vector->z)
        >> FRACTION_BITS;
    result->z = (matrix->m[2][0] * vector->x + matrix->m[2][1] * vector->y + matrix->m[2][2] * vector->z)
        >> FRACTION_BITS;
}

void func_80018EBC(ZoneHeader *header) {
    s32 i;
    s32 visible;
    ZoneScenery *scenery;
    Entry *entry;
    SceneryHeader *model;
    Vector distance;

    visible = func_80032DF8(D_80065C90.path, 0x27F, -1, D_80065C90.unk0E8, NULL, 2, 0);
    D_80065C90.unk144 = visible & 0xFF;
    for (i = 0; i < header->sceneryCount; i++) {
        if ((visible & 0xFF) >> i & 1) {
            scenery = &header->sceneries[i];
            entry = func_800142B4(&scenery->reference, OPEN_AND_WAIT, 0);
            model = (SceneryHeader *)entry->items[0];
            if (model->unk0C == 1) {
                scenery->position.x = model->position.x >> 2;
                scenery->position.y = model->position.y >> 2;
                scenery->position.z = model->position.z >> 2;
            } else {
                distance.x = (model->position.x >> 2) - (CAMERA->position.x >> 10);
                distance.y = (model->position.y >> 2) - (CAMERA->position.y >> 10);
                distance.z = (model->position.z >> 2) - (CAMERA->position.z >> 10);
                scenery->position.x = distance.x;
                scenery->position.y = distance.y;
                scenery->position.z = distance.z;
            }
            scenery->header = model;
            scenery->unk1C = entry->items[1];
            scenery->unk14 = entry->items[2];
            scenery->unk18 = entry->items[3];
            scenery->textures = (Texture *)entry->items[4];
            scenery->unk20 = entry->items[5];
            scenery->unk24 = entry->items[6];
            scenery->pages = model->pages;
        }
    }
}

Entry *func_80019090(Texture *texture, EntryReference *pages) {
    s32 page = TEXTURE_PAGE(texture);
    EntryReference *place;
    u32 id;

    if (!(texture->page & TEXTURE_LOADED) && (place = (EntryReference *)func_8001440C(&pages[page], 0)) != NULL) {
        id = (u32)func_800142B4(place, OPEN_AND_WAIT | OPEN_PLACE, 0);
        texture->page = (texture->page & ~0x1C) | (id & 0x1C) | TEXTURE_LOADED;
        texture->palette = (texture->palette & ~0x6030) | (id >> 4 & 0x6030);
        id &= 0x80;
        texture->v0 = (texture->v0 & 0x7F) | id;
        texture->v1 = (texture->v1 & 0x7F) | id;
        texture->v2 = (texture->v2 & 0x7F) | id;
        texture->v3 = (texture->v3 & 0x7F) | id;
    }
    return pages[page].place->entry;
}

void func_80019180(Sprite *sprite, s32 depth, Entry *page, Box *area, u32 *ordering) {
    s32 value;
    s32 distance;
    s32 start;
    u32 *place;
    u32 texture;
    POLY_FT4 *quad;

    value = PACK_XY(area->min.x, area->max.y);
    set_xy0(value);
    set_z0(0);
    value = PACK_XY(area->max.x, area->max.y);
    set_xy1(value);
    set_z1(0);
    value = PACK_XY(area->min.x, area->min.y);
    set_xy2(value);
    set_z2(0);
    gte_rtpt();
    get_flags(value);
    if (value >= 0) {
        quad = allocate(sizeof(POLY_FT4));
        WORD(quad->r0) = WORD(sprite->color);
        get_sz1(distance);
        get_sz2(value);
        store_sxy2(WORD(quad->x2));
        distance += value;
        get_sz3(value);
        store_sxy1(WORD(quad->x1));
        start = depth + ORDERING_COUNT;
        distance = start - D_80065C90.unk0C4 / 2 - ((u32)(distance + value) >> 5);
        place = &ordering[LIMIT(distance, 0, ORDERING_COUNT - 1)];
        quad->tag = *place | QUAD_LENGTH << 24;
        *place = (u32)quad & ADDRESS_BITS;
        value = PACK_XY(area->max.x, area->min.y);
        store_sxy0(WORD(quad->x0));
        set_xy0(value);
        set_z0(0);
        gte_rtps();
        WORD(quad->u0) = WORD(sprite->texture.u0);
        WORD(quad->u1) = WORD(sprite->texture.u1);
        texture = WORD(sprite->texture.u2);
        HALF(quad->u2) = texture;
        HALF(quad->u3) = texture >> 16;
        store_sxy2(WORD(quad->x3));
    }
}

void func_800192F8(Object *object, Glyph *glyph, s32 depth, Entry *page, Box *area, u32 *ordering, s32 isShaded,
                   s32 isBehind) {
    s32 value;
    s32 distance;
    s32 start;
    u32 *place;
    u32 tag;
    u32 texture;
    POLY_GT4 *quad;

    value = PACK_XY(area->min.x, area->max.y);
    set_xy0(value);
    set_z0(0);
    value = PACK_XY(area->max.x, area->max.y);
    set_xy1(value);
    set_z1(0);
    value = PACK_XY(area->min.x, area->min.y);
    set_xy2(value);
    set_z2(0);
    gte_rtpt();
    get_flags(value);
    if (value >= 0) {
        quad = allocate(sizeof(POLY_GT4));
        if (isShaded) {
            quad->r0 = SHADE(glyph->color.r, object->unk020.colors[0].red);
            quad->g0 = SHADE(glyph->color.g, object->unk020.colors[0].green);
            quad->b0 = SHADE(glyph->color.b, object->unk020.colors[0].blue);
            quad->r1 = SHADE(glyph->color.r, object->unk020.colors[1].red);
            quad->g1 = SHADE(glyph->color.g, object->unk020.colors[1].green);
            quad->b1 = SHADE(glyph->color.b, object->unk020.colors[1].blue);
            quad->r2 = SHADE(glyph->color.r, object->unk020.colors[2].red);
            quad->g2 = SHADE(glyph->color.g, object->unk020.colors[2].green);
            quad->b2 = SHADE(glyph->color.b, object->unk020.colors[2].blue);
            quad->r3 = SHADE(glyph->color.r, object->unk020.colors[3].red);
            quad->g3 = SHADE(glyph->color.g, object->unk020.colors[3].green);
            quad->b3 = SHADE(glyph->color.b, object->unk020.colors[3].blue);
        } else {
            WORD(quad->r3) = WORD(quad->r2) = WORD(quad->r1) = WORD(quad->r0) = WORD(glyph->color);
        }
        get_sz1(distance);
        quad->code = glyph->color.cd | SHADED_QUAD_CODE;
        get_sz2(value);
        store_sxy2(WORD(quad->x2));
        distance += value;
        get_sz3(value);
        store_sxy1(WORD(quad->x1));
        start = depth + ORDERING_COUNT;
        distance = start - D_80065C90.unk0C4 / 2 - ((u32)(distance + value) >> 5);
        place = &ordering[LIMIT(distance, 0, ORDERING_COUNT - 1)];
        tag = *place;
        if (isBehind && (tag & ADDRESS_BITS) != ADDRESS_BITS) {
            place = (u32 *)(((u32)place & ~ADDRESS_BITS) | (tag & ADDRESS_BITS));
            tag = *place;
        }
        quad->tag = tag | SHADED_QUAD_LENGTH << 24;
        *place = ((u32)quad & ADDRESS_BITS) | (tag & ~ADDRESS_BITS);
        value = PACK_XY(area->max.x, area->min.y);
        store_sxy0(WORD(quad->x0));
        set_xy0(value);
        set_z0(0);
        gte_rtps();
        WORD(quad->u0) = WORD(glyph->texture.u0);
        WORD(quad->u1) = WORD(glyph->texture.u1);
        texture = WORD(glyph->texture.u2);
        HALF(quad->u2) = texture;
        HALF(quad->u3) = texture >> 16;
        store_sxy2(WORD(quad->x3));
    }
}

s32 func_80019624(void) {
    return DONE;
}

s32 func_8001962C(Object *object, Object *parent) {
    Object *old = object->parent;
    Object *child;

    if (old) {
        child = FIRST_CHILD(old);
        if (child == object) {
            *FIRST_CHILD_ADDRESS(old) = object->sibling;
        } else {
            while (child == NULL || child->sibling != object) {
                if (child == NULL) {
                    return NOT_A_CHILD;
                }
                child = child->sibling;
            }
            child->sibling = object->sibling;
        }
    }
    object->parent = parent;
    object->sibling = FIRST_CHILD(parent);
    *FIRST_CHILD_ADDRESS(parent) = object;
}

s32 func_8001970C(Object *object, ObjectCallback *callback, void *argument) {
    s32 result = callback(object, argument);
    Object *child;
    Object *next;

    if (result == REMOVE_OBJECT) {
        func_8001A844(object, 0);
        return REMOVE_OBJECT;
    }
    for (child = object->child; child; child = next) {
        if (child->type == OBJECT_FREE) {
            break;
        }
        next = child->sibling;
        func_8001970C(child, callback, argument);
    }
    return result;
}

s32 func_800197B0(Object *object, ObjectCallback *callback, void *argument) {
    Object *child;
    Object *next;

    for (child = object->child; child; child = next) {
        next = child->sibling;
        if (func_800197B0(child, callback, argument) == REMOVE_OBJECT) {
            func_8001A844(object, 0);
        }
    }
    return callback(object, argument);
}

Object *func_80019844(Object *object, ObjectSearch *search, s32 argument) {
    Object *found = NULL;
    Object *child;
    Object *next;

    if (object == NULL) {
        return NULL;
    }
    if (object->type != OBJECT_LIST) {
        found = search(object, argument);
        if (found) {
            return found;
        }
    }
    for (child = FIRST_CHILD(object); child && !found; child = next) {
        next = child->sibling;
        found = func_80019844(child, search, argument);
    }
    return found;
}

s32 func_80019900(Object *object, ObjectCallback *callback, void *argument) {
    Object *child;
    Object *next;

    for (child = FIRST_CHILD(object); child; child = next) {
        next = child->sibling;
        func_8001970C(child, callback, argument);
    }
    return DONE;
}

s32 func_8001997C(Object *object, ObjectCallback *callback, void *argument) {
    Object *child = FIRST_CHILD(object);
    Object *next;

    while (child) {
        next = child->sibling;
        if (func_800197B0(child, callback, argument) == REMOVE_OBJECT && object->type != OBJECT_LIST) {
            func_8001A844(object, 0);
        }
        child = next;
    }
    return DONE;
}

void func_80019A38(ObjectVisit *visit, ObjectCallback *callback, void *argument) {
    s32 i;

    for (i = 0; i < OBJECT_LIST_COUNT; i++) {
        visit(LIST(lists[i]), callback, argument);
    }
}

Object *func_80019AAC(Object *object, s32 id) {
    if (object->id == id) {
        return object;
    }
    return NULL;
}

s32 func_80019ACC(Object *object, NearestSearch *search) {
    Entry *program;
    s32 distance;
    s32 argument;
    u32 state;

    if (object == search->object) {
        return 0;
    }
    if (!(1 << (((ProgramHeader *)object->program->items[0])->unk04 >> 8) & search->programs)) {
        return 0;
    }
    distance = func_80031A54(&object->transform.position, &search->object->transform.position);
    if (distance >= search->distance) {
        return 0;
    }
    if (search->event != 0xFF) {
        program = object->program;
        state = ((u16 *)program->items[3])[search->event >> 8];
        if (state == STATE_NONE) {
            if ((search->event == 0x300 && !(STATUS_C(object) & 2))
                || (search->event == 0xA00 && !(object->stateFlags & 0x200))
                || (search->event == 0x1D00 && !(object->stateFlags & 0x800000))) {
                state = 0xFE;
            } else {
                return 0;
            }
        } else {
            if (!(state & STATE_IS_EVENT) && STATUS_C(object) & ((ProgramState *)program->items[4])[state].stateFlags) {
                return 0;
            }
            if (state & STATE_IS_EVENT && search->event == 0xF00) {
                argument = 0x100;
                object->unk05C = search->object;
                func_8001E42C(object, state, 1, &argument);
                if (!search->object->unk0D8) {
                    return 0;
                }
            }
        }
    } else {
        state = 0xFE;
    }
    if (state != STATE_NONE) {
        search->found = object;
        search->distance = distance;
    }
    return 0;
}

Object *func_80019CC0(Object *object, s32 flags) {
    if (object->stateFlags & flags) {
        return object;
    }
    return NULL;
}

Object *func_80019CE4(Entry *zone, s32 index) {
    ZoneHeader *header;
    void *properties;
    Object *object;
    Object *found;
    Object *below;
    s16 *point;
    s16 *pointBelow;
    s32 *arguments;
    s32 count;
    s32 isPlayer;
    s32 number; /* of list, then result */
    s32 i;

    if (zone) {
        below = NULL;
        isPlayer = 0;
        header = (ZoneHeader *)zone->items[0];
        properties = zone->items[index + header->pathIndex + header->pathItemCount];
        if (OBJECT_PROPERTY(PROPERTY_PROGRAM) == 0
            || (OBJECT_PROPERTY(PROPERTY_ID) > 0 && OBJECT_PROPERTY(PROPERTY_ID) < 5)) {
            isPlayer = 1;
        }
        if (isPlayer && D_80060A90) {
            return NOT_CREATED;
        }
        if (OBJECT_PROPERTY(PROPERTY_PROGRAM) == PROGRAM_BOX) {
            if (D_80068E98.unk380) {
                point = POINTS(properties);
                pointBelow = POINTS(D_80068E98.unk380);
            }
            if (D_80068E98.unk380 && func_80032250(point[0], pointBelow[0]) < 40
                && func_80032250(point[2], pointBelow[2]) < 40 && func_80032250(point[1], pointBelow[1] + 400) < 40) {
                below = D_80068E98.unk378;
            } else {
                D_80068E98.unk37C = BOX_HEIGHT;
                below = NULL;
                D_80068E98.unk378 = NULL;
            }
            D_80068E98.unk380 = properties;
        }
        if (TEST_FLAG(D_8006B688, SPAWN_USED(OBJECT_PROPERTY(PROPERTY_ID)))
            || TEST_FLAG(D_8006B688, SPAWN_GONE(OBJECT_PROPERTY(PROPERTY_ID)))) {
            if (OBJECT_PROPERTY(PROPERTY_PROGRAM) == PROGRAM_BOX) {
                D_80068E98.unk37C += BOX_HEIGHT;
            }
            return NOT_CREATED;
        }
        if (OBJECT_PROPERTY(0x342) & 1) {
            SET_FLAG(D_8006B688, SPAWN_GONE(OBJECT_PROPERTY(PROPERTY_ID)));
            return NOT_CREATED;
        }
        if (isPlayer) {
            object = D_80068E98.unk000;
            D_80060A90 = object;
            number = 6;
        } else {
        retry:
            object = FIRST_CHILD(LIST(freeObjects));
            if (!object) {
                for (i = OBJECT_LIST_COUNT - 1; i >= 0; i--) {
                    found = func_80019844(LIST(lists[i]), func_80019CC0, D_8006087C ? 0x420000 : 0x20000);
                    if (found) {
                        break;
                    }
                }
                if (found) {
                    func_8001AA78(found, 0);
                    goto retry;
                }
                return NO_FREE_OBJECT;
            }
            number = 3;
        }
        func_8001962C(object, LIST(lists[number]));
        object->unk004 = 3;
        object->id = OBJECT_PROPERTY(PROPERTY_ID) << 8;
        memset(&object->unk020, 0, sizeof(object->unk020));
        object->properties = properties;
        object->unk0F8 = func_80032EDC(properties, PROPERTY_POINTS, 0, 2) << 8;
        arguments = func_80032710(properties, PROPERTY_ARGUMENTS, 0, 0, &count, 2, NULL, 0, NULL);
        if (!arguments) {
            count = 0;
        }
        number = func_8001A5C8(object, OBJECT_PROPERTY(PROPERTY_PROGRAM), OBJECT_PROPERTY(PROPERTY_KIND), count,
                               arguments, 1);
        if (IS_ERROR(number)) {
            func_8001962C(object, LIST(freeObjects));
            return (Object *)number;
        }
        SET_FLAG(D_8006B688, SPAWN_USED(OBJECT_PROPERTY(PROPERTY_ID)));
        object->zone = zone;
        func_80020670(object, 0, &object->transform.position);
        if (object == D_80060A90) {
            object->transform.position = D_80061030.unk014->unk2DC[D_80068E98.unk26C].position;
            if (D_80060AC0 == -1) {
                D_80068E98.unk174 = -1;
                func_8002FF3C(object, &D_80065C90.states[0], 1, 0);
            }
        }
        if (((ProgramHeader *)object->program->items[0])->unk04 == 0x300) {
            func_8001962C(object, LIST(lists[4]));
        }
        if (object->unk0B4 >> 16 == PROGRAM_BOX) {
            if (!arguments || !(arguments[1] & 0x80000)) {
                if (below) {
                    object->velocity.x = (s32)below;
                    object->velocity.y = 0;
                    below->velocity.y = (s32)object;
                } else {
                    object->velocity.x = 0;
                    object->velocity.y = 0;
                }
                object->transform.position.y += BOX_HEIGHT - D_80068E98.unk37C;
            }
            D_80068E98.unk378 = object;
        }
        return object;
    }
    return NOT_CREATED;
}

Object *func_8001A42C(Object *parent, s32 program, s32 kind, s32 count, s32 *arguments, s32 isNeeded) {
    Object *object;
    Object *found;
    s32 result;
    s32 i;

    if (program == 0 && kind == 0) {
        object = D_80068E98.unk000;
        D_80060A90 = object;
    } else {
    retry:
        object = FIRST_CHILD(LIST(freeObjects));
        if (!object && isNeeded) {
            for (i = OBJECT_LIST_COUNT - 1; i >= 0; i--) {
                found = func_80019844(LIST(lists[i]), func_80019CC0, D_8006087C ? 0x420000 : 0x20000);
                if (found) {
                    break;
                }
            }
            if (found) {
                func_8001AA78(found, 0);
                goto retry;
            }
        }
    }
    if (!object) {
        return NO_FREE_OBJECT;
    }
    func_8001962C(object, parent);
    object->unk004 = 3;
    result = func_8001A5C8(object, program, kind, count, arguments, 0);
    memset(&object->unk020, 0, sizeof(object->unk020));
    if (IS_ERROR(result)) {
        return (Object *)result;
    }
    return object;
}

s32 func_8001A5C8(Object *object, s32 program, s32 kind, s32 count, s32 *arguments, s32 isPlaced) {
    EntryReference *reference;
    s32 state;

    if (!isPlaced) {
        object->id = 0;
        object->properties = NULL;
        object->unk0F8 = 0;
        object->unk120 = 0;
    } else {
        object->unk120 = func_80032DF8(object->properties, 0x47, 0, 0, NULL, 2, 0);
    }
    object->sound = -2;
    object->unk0F4 = 0;
    object->type = OBJECT_USED;
    object->velocity.x = 0;
    object->velocity.y = 0;
    object->velocity.z = 0;
    object->unk090.x = 0;
    object->unk090.y = 0;
    object->unk090.z = 0;
    object->unk09C.x = 0;
    object->unk09C.y = 0;
    object->unk09C.z = 0;
    object->unk104 = 0;
    object->animationFrame = 0;
    object->unk0D8 = 0;
    object->unk090.y = 0;
    object->statusA = 0;
    object->statusC = 0;
    object->statusB = 0;
    object->unk108 = 0;
    object->unk118 = 0;
    object->landingTime = 0;
    object->unk128 = 0;
    object->unk138 = 0xFFFF;
    if (object->parent->type == OBJECT_USED) {
        object->zone = object->parent->zone;
        object->transform = object->parent->transform;
    } else {
        object->zone = NULL;
        object->transform.rotation.x = 0;
        object->transform.rotation.y = 0;
        object->transform.rotation.z = 0;
        object->transform.scale.x = ONE;
        object->transform.scale.y = ONE;
        object->transform.scale.z = ONE;
    }
    switch (program) {
    case 4:
    case 5:
    case 29:
        object->zone = NULL;
        break;
    }
    if (object->unk004 == 3) {
        reference = &D_80061030.unk014->programs[program];
        if (reference->name != NAME_NONE && program < PROGRAM_COUNT) {
            object->unk010 = object->program = func_800142B4(reference, OPEN_AND_WAIT, 0);
            if (!IS_ERROR(object->program)) {
                object->self = object;
                object->collider = NULL;
                object->creator = NULL;
                object->unk05C = NULL;
                object->unk054 = D_80068E98.unk000;
                object->unk0B4 = program << 16 | kind;
                object->animation = NULL;
                object->onceCode = NULL;
                state = ((u16 *)object->program->items[3])[((ProgramHeader *)object->program->items[0])->eventCount
                                                           + (object->unk0B4 & 0xFFFF)];
                if (state == STATE_NONE) {
                    return -27;
                }
                if (!IS_ERROR(func_8001D2D4(object, state, count, arguments))) {
                    return DONE;
                }
            }
        }
    }
    return -14;
}

s32 func_8001A844(Object *object, s32 notify) {
    Object *child;
    Object *next;
    Object *first;

    if (object && object != D_80060A90) {
        if (notify) {
            func_8001DB38(NULL, object, EVENT_REMOVING, 0, NULL);
        }
        child = object->child;
        while (child) {
            next = child->sibling;
            func_8001A844(child, notify);
            child = next;
        }
        func_800334D0(object);
        CLEAR_FLAG(D_8006B688, SPAWN_USED(object->id >> 8));
        object->type = OBJECT_FREE;
        if (object == D_80060A90) {
            first = FIRST_CHILD(LIST(freeObjects));
            func_8001962C(object, LIST(freeObjects));
            *FIRST_CHILD_ADDRESS(LIST(freeObjects)) = first;
            D_80068E98.unk000->parent = NULL;
            D_80068E98.unk000->child = NULL;
            D_80068E98.unk000->sibling = NULL;
            D_80060A90 = NULL;
        } else {
            func_8001962C(object, LIST(freeObjects));
        }
    }
    return DONE;
}

s32 func_8001A9A8(Object *object, Entry *zone) {
    if (object->id != 0) {
        return DONE;
    }
    if (object->type == OBJECT_FREE || object->zone != zone || object->statusB & 0x1000000
        || object->stateFlags & 0x10000) {
        return DONE;
    }
    func_8001DB38(NULL, object, EVENT_REMOVING, 0, NULL);
    if (object->zone == zone || D_80065C90.unk0D0 == (Entry *)-1) {
        return func_8001A844(object, 0);
    }
    return DONE;
}

s32 func_8001AA78(Object *object, s32 unknown) {
    return func_8001A844(object, 1);
}

void func_8001AA98(Entry *zone) {
    func_80019A38(func_8001997C, (ObjectCallback *)func_8001A9A8, zone);
}

void func_8001AAC8(void) {
    ZoneHeader *header;
    s32 i;

    if (D_80065C90.zone) {
        header = (ZoneHeader *)D_80065C90.zone->items[0];
        for (i = 0; i < header->neighborCount; i++) {
            if (func_8001440C(&header->neighbors[i], 0)) {
                func_8001AA98(func_800142B4(&header->neighbors[i], OPEN_AND_WAIT, 0));
            }
        }
    }
}

void func_8001AB64(void) {
    u32 ticks = D_80061A78.shown->unk0018;

    *getScratchAddr(20) = D_80068E98.unk19C;
    *getScratchAddr(21) = MIN(ticks, 102);
    *getScratchAddr(22) = (u32)&D_80068E98.unk060;
    func_8003A928(D_8005D120, getScratchAddr(24), (D_8005D268 - (u8 *)D_8005D120) / 2);
    *getScratchAddr(23) = (u32)getScratchAddr(24);
}

Object *func_8001ABF8(s32 id) {
    Object *found;
    s32 i = 3;

    while (i < 5) {
        found = func_80019844(LIST(lists[i++]), func_80019AAC, id);
        if (found) {
            break;
        }
    }
    return found;
}

void func_8001AC74(void) {
    s32 i;

    for (i = 0; i < D_80060A94; i++) {
        D_80067A38[i].unk8 = 0x13B;
    }
}

void func_8001ACAC(s32 property, u32 *values, s32 count) {
    s32 i;
    s32 j;

    values += count - 1;
    for (i = count - 1; i >= 0; i--, values--) {
        for (j = 0; j < D_80060A94; j++) {
            if ((D_80067A38[j].value & 0xFFFF00) == (*values & 0xFFFF00)) {
                D_80067A38[j].value = *values;
                D_80067A38[j].unk8 = property;
                break;
            }
        }
        if (j == D_80060A94) {
            D_80067A38[j].value = *values;
            D_80067A38[j].unk8 = property;
            D_80067A38[j].object = NULL;
            D_80060A94++;
        }
    }
}

void func_8001AD68(void *properties, s32 position, s32 direction) {
    s32 count;
    u32 *values;

    values = func_80032710(properties, direction == 2 ? 0x13B : 0x13C, direction == 2 ? position - 0x100 : position + 0x100,
                           0, &count, 1, NULL, 0, NULL);
    if (values && count) {
        func_8001ACAC(0x13B, values, count);
    }
    values = func_80032710(properties, direction == 2 ? 0x13C : 0x13B, position, 0, &count, 1, NULL, 0, NULL);
    if (values && count) {
        func_8001ACAC(0x13C, values, count);
    }
}

void func_8001AE64(Entry *zone, s32 property) {
    Struct80067A38 *row;
    u32 id;
    s32 i;
    s32 j;

    D_80068E98.unk378 = NULL;
    D_80068E98.unk380 = NULL;
    D_80068E98.unk37C = BOX_HEIGHT;
    for (i = D_80060A94 - 1; i >= 0; i--) {
        row = &D_80067A38[i];
        if (property != -1 && property != row->unk8) {
            continue;
        }
        switch (row->unk8) {
        case 0x13C:
            id = row->value & 0xFFFF00;
            if (!TEST_FLAG(D_8006B688, SPAWN_USED(id >> 8)) && (row->value & 0xFF) < 16) {
                row->object = func_80019CE4(
                    func_800142B4(&((ZoneHeader *)zone->items[0])->neighbors[row->value & 0xFF], OPEN_AND_WAIT, 0),
                    row->value >> 24);
                if (IS_ERROR(row->object)) {
                    break;
                }
            }
            if (row->object == NULL) {
                row->object = func_8001ABF8(id);
            }
            row->unk8 = 0;
            continue;
        case 0x13B:
            id = row->value & 0xFFFF00;
            if (TEST_FLAG(D_8006B688, SPAWN_USED(id >> 8)) && (row->object || (row->object = func_8001ABF8(id)))
                && !(row->object->statusB & 0x1000000) && !(row->object->stateFlags & 0x10000)) {
                func_8001A844(row->object, 1);
            }
            break;
        default:
            continue;
        }
        for (j = i + 1; j < D_80060A94; j++) {
            D_80067A38[j - 1] = D_80067A38[j];
        }
        D_80060A94--;
    }
}
