#include "common.h"

/* .rodata at 0x80010250 */

#define PORT(i) ((i) * 0x10)
#define PAD_STATE_STABLE 6
#define PAD_INFO_CURRENT_ID 1
#define PAD_ID_DUAL_SHOCK 7

#define PAD_TYPE_MOUSE 0x12
#define PAD_TYPE_JOYSTICK 0x53
#define PAD_TYPE_ANALOG 0x73

#define PAD_UP 0x1000
#define PAD_RIGHT 0x2000
#define PAD_DOWN 0x4000
#define PAD_LEFT 0x8000

#define DIRECTION_NONE 8

#define SWAP_BYTES(x) ((((x) & 0xFF) << 8) | ((x) >> 8))
#define CLAMP(x, low, high) ((x) < (high) ? ((x) < (low) ? (low) : (x)) : (high))

typedef struct {
    /* 0x00 */ s8 status; /* 0: the controller answered */
    /* 0x01 */ s8 type;
    /* 0x02 */ u16 buttons;
    /* 0x04 */ u8 right_x;
    /* 0x05 */ u8 right_y;
    /* 0x06 */ u8 left_x;
    /* 0x07 */ u8 left_y;
    /* 0x08 */ u8 unk_08[0x1C];
    /* 0x24 */ u32 pressed;
    /* 0x28 */ u32 held;
    /* 0x2C */ u32 previous_held;
    /* 0x30 */ u32 previous_pressed;
    /* 0x34 */ u32 older_held;
    /* 0x38 */ s32 stick_angle;
    /* 0x3C */ s32 stick_length;
    /* 0x40 */ s32 direction;
    /* 0x44 */ s32 can_vibrate;
    /* 0x48 */ s32 needs_analog_mode;
    /* 0x4C */ u8 motors[2];
} Pad;

typedef struct {
    /* 0x00 */ s32 count;
    /* 0x04 */ Pad pads[2];
} Pads;

/* What the direction buttons stand for as a stick. */
typedef struct {
    /* 0x0 */ s32 direction;
    /* 0x4 */ s32 angle;
    /* 0x8 */ s32 length;
    /* 0xC */ s8 x;
    /* 0xD */ s8 y;
} DirectionButtons;

typedef struct {
    /* 0x0 */ s32 unk_0;
    /* 0x4 */ u32 held;
} DemoInput;

typedef struct {
    /* 0x000 */ s32 count;
    /* 0x004 */ u8 unk_004[0xC94];
    /* 0xC98 */ s32 random_seed;
    /* 0xC9C */ DemoInput inputs[1];
} Demo;

enum { DEMO_NONE, DEMO_1, DEMO_PLAYING, DEMO_LEAVING, DEMO_FINISHED };

typedef struct {
    /* 0x000 */ u8 unk_000[0x70];
    /* 0x070 */ s32 display_flags;
    /* 0x074 */ u8 unk_074[0x10];
    /* 0x084 */ s32 unk_084;
    /* 0x088 */ u8 unk_088[0x1C];
    /* 0x0A4 */ s32 brightness;
    /* 0x0A8 */ u8 unk_0A8[0x38];
    /* 0x0E0 */ s32 options;
    /* 0x0E4 */ u8 unk_0E4[0x80];
    /* 0x164 */ s32 frame;
    /* 0x168 */ u8 unk_168[0x24];
    /* 0x18C */ s32 small_motor_time;
    /* 0x190 */ s32 title_object;
    /* 0x194 */ u8 unk_194[0x5C];
    /* 0x1F0 */ u8 big_motor_speed;
    /* 0x1F4 */ s32 big_motor_time;
    /* 0x1F8 */ u8 unk_1F8[0xC];
    /* 0x204 */ u32 demo_state;
    /* 0x208 */ s32 unk_208;
    /* 0x20C */ u8 unk_20C[0x14];
    /* 0x220 */ s32 big_motor_time_2;
    /* 0x224 */ u8 big_motor_speed_2;
    /* 0x228 */ u8 unk_228[0x28];
    /* 0x250 */ s32 stick_length;
    /* 0x254 */ s32 stick_angle;
    /* 0x258 */ s32 unk_258;
    /* 0x25C */ s32 second_held;
    /* 0x260 */ u8 unk_260[0x60];
    /* 0x2C0 */ s32 stick_center_x;
    /* 0x2C4 */ s32 stick_center_y;
    /* 0x2C8 */ s32 stick_min_x;
    /* 0x2CC */ s32 stick_min_y;
    /* 0x2D0 */ s32 stick_max_x;
    /* 0x2D4 */ s32 stick_max_y;
    /* 0x2D8 */ u8 unk_2D8[0xC];
    /* 0x2E4 */ s32 stick_x;
    /* 0x2E8 */ s32 stick_y;
    /* 0x2EC */ u8 unk_2EC[0x14];
    /* 0x300 */ s32 second_stick_x;
    /* 0x304 */ s32 second_stick_y;
} Game;

typedef struct {
    /* 0x000 */ u8 unk_000[0x2DC];
    /* 0x2DC */ s32 flags;
} ZoneHeader;

typedef struct {
    /* 0x00 */ u8 unk_00[0x10];
    /* 0x10 */ ZoneHeader *header;
} Zone;

typedef struct {
    /* 0x00 */ u8 unk_00[0xCC];
    /* 0xCC */ Zone *zone;
} Camera;

typedef struct {
    /* 0x00 */ u8 unk_00[0x18];
    /* 0x18 */ s32 random_seed;
} System;

typedef struct {
    /* 0x00 */ u8 unk_00[0x24];
    /* 0x24 */ System *system;
} PageTables;

extern Pads D_80065BC8;
extern Game D_80068E98;
extern PageTables D_80061A58;
extern Camera D_80065C90;
extern s32 D_8006087C;                      /* paused */
extern DirectionButtons D_8005BF00[16];
extern u8 D_800608EC[6];                    /* which motor each byte of the motor data belongs to */
static Demo *D_80060A88;                    /* the demo that is running */
static DemoInput *D_80060A60;               /* its next input */

s32 func_80048F00(s32 port);                                 /* PadGetState */
s32 func_80048FC0(s32 port, s32 term, s32 offset);           /* PadInfoMode */
s32 func_8004926C(s32 port, s32 offset, s32 lock);           /* PadSetMainMode */
s32 func_80049234(s32 port, u8 *align);                      /* PadSetActAlign */
void func_800492B4(s32 port, u8 *data, s32 length);          /* PadSetAct */
s32 func_8003D9DC(s32 x);                                    /* SquareRoot0 */
s32 func_8001FD58(s32 angle, s32 step, s32 speed);
s32 func_8001DB38(s32 sender, s32 receiver, s32 event, s32 count, s32 *arguments);

/* Reads both controllers, plays the demo and runs the motors. */
void func_80015798(void) {
    s32 i;
    s32 x;
    s32 y;

    for (i = 0; i < D_80065BC8.count; i++) {
        Pad *pad = &D_80065BC8.pads[i];
        s32 digital;

        pad->older_held = pad->previous_held;
        pad->previous_held = pad->held;
        pad->previous_pressed = pad->pressed;

        if (func_80048F00(PORT(i)) == PAD_STATE_STABLE) {
            if (func_80048FC0(PORT(i), PAD_INFO_CURRENT_ID, 0) != PAD_ID_DUAL_SHOCK && pad->needs_analog_mode == 1) {
                func_8004926C(PORT(i), 1, 0);
                pad->needs_analog_mode = 0;
            }
            func_80049234(PORT(i), D_800608EC);
            pad->can_vibrate = 2;
        } else {
            pad->can_vibrate = 0;
        }

        if (pad->status == 0) {
            switch (pad->type) {
            case PAD_TYPE_MOUSE:
                pad->needs_analog_mode = 1;
                pad->status = 1;
                break;
            case PAD_TYPE_JOYSTICK:
            case PAD_TYPE_ANALOG: {
                s32 buttons;

                x = pad->left_x;
                y = pad->left_y;
                x -= D_80068E98.stick_center_x;
                if (x < 0) {
                    x = x * 128 / (D_80068E98.stick_center_x - D_80068E98.stick_min_x);
                } else {
                    x = x * 128 / (D_80068E98.stick_max_x - D_80068E98.stick_center_x);
                }
                x = CLAMP(x, -128, 127);
                y -= D_80068E98.stick_center_y;
                if (y < 0) {
                    y = y * 127 / (D_80068E98.stick_center_y - D_80068E98.stick_min_y);
                } else {
                    y = y * 127 / (D_80068E98.stick_max_y - D_80068E98.stick_center_y);
                }
                y = CLAMP(y, -128, 127);
                if (D_80065C90.zone && (D_80065C90.zone->header->flags & 0x200000)) {
                    pad->stick_angle = func_8001FD58(func_8004F794(x, y) & 0xFFF, 0x200, 0x5000);
                } else {
                    pad->stick_angle = func_8004F794(x, y) & 0xFFF;
                }
                pad->direction = ((0x8FA - pad->stick_angle) & 0xFFF) / 0x200;
                pad->stick_length = (func_8003D9DC(x * x + y * y) << 8) >> 7;
                if (pad->stick_length < 0x66) {
                    pad->stick_length = 0;
                    pad->direction = DIRECTION_NONE;
                }
                buttons = ~SWAP_BYTES(pad->buttons);
                pad->held = buttons & 0xFFFF;
                if (pad->type == PAD_TYPE_JOYSTICK) {
                    s32 held = buttons & 0xF961;
                    if (buttons & 2) {
                        held |= 4;
                    }
                    if (buttons & 4) {
                        held |= 0x80;
                    }
                    if (buttons & 8) {
                        held |= 0x10;
                    }
                    if (buttons & 0x10) {
                        held |= 8;
                    }
                    if (buttons & 0x80) {
                        held |= 2;
                    }
                    pad->held = held;
                }
                break;
            }
            default:
                x = y = 0;
                pad->stick_length = 0;
                pad->direction = DIRECTION_NONE;
                pad->held = ~SWAP_BYTES(pad->buttons) & 0xFFFF;
                break;
            }

            if (pad->can_vibrate && i == 0) {
                if (!(D_80068E98.options & 2) && !D_8006087C && !D_80068E98.demo_state && D_80068E98.brightness == 0x100) {
                    if (D_80068E98.small_motor_time) {
                        pad->motors[0] = (1 << ((D_80068E98.small_motor_time - 1) & 0x1F)) & D_80068E98.frame ? 255 : 0;
                    } else {
                        pad->motors[0] = 0;
                    }
                    if (D_80068E98.big_motor_time) {
                        pad->motors[1] = D_80068E98.big_motor_speed;
                    } else if (D_80068E98.big_motor_time_2) {
                        pad->motors[1] = D_80068E98.big_motor_speed_2;
                    } else {
                        pad->motors[1] = 0;
                    }
                } else {
                    pad->motors[0] = 0;
                    pad->motors[1] = 0;
                }
                if (!D_8006087C) {
                    if (D_80068E98.small_motor_time) {
                        D_80068E98.small_motor_time--;
                    }
                    if (D_80068E98.big_motor_time) {
                        D_80068E98.big_motor_time--;
                    }
                    if (D_80068E98.big_motor_time_2) {
                        D_80068E98.big_motor_time_2--;
                    }
                }
                func_800492B4(PORT(i), pad->motors, 2);
            }
        } else {
            pad->needs_analog_mode = 1;
        }

        if (i == 0) {
            switch (D_80068E98.demo_state) {
            case DEMO_LEAVING:
                pad->held = 0;
                break;
            case DEMO_FINISHED:
                if (D_80068E98.unk_208 == -1 || D_80068E98.unk_208 == 0) {
                    s32 at_end = D_80060A60 >= &D_80060A88->inputs[D_80060A88->count];
                    s32 title = D_80068E98.title_object;

                    if (title) {
                        func_8001DB38(0, title, 0xE00, 1, &at_end);
                        D_80068E98.display_flags = 0x108;
                        D_80068E98.demo_state = DEMO_LEAVING;
                    } else {
                        D_80068E98.demo_state = DEMO_NONE;
                    }
                }
                break;
            case DEMO_PLAYING: {
                s32 held;

                pad->direction = DIRECTION_NONE;
                pad->stick_length = 0;
                held = pad->held;
                if (D_80060A60 == D_80060A88->inputs) {
                    D_80061A58.system->random_seed = D_80060A88->random_seed;
                }
                pad->held = D_80060A60->held;
                D_80060A60++;
                if (((held & 0x9F0) && pad->status == 0) || D_80060A60 >= &D_80060A88->inputs[D_80060A88->count]) {
                    if (D_80068E98.title_object) {
                        D_80068E98.demo_state = DEMO_FINISHED;
                        D_80068E98.display_flags &= ~0x900A;
                    } else {
                        D_80068E98.demo_state = DEMO_NONE;
                    }
                }
                break;
            }
            }
        }

        if ((!(D_80068E98.unk_084 & 0x10000) && !D_8006087C) || (pad->status != 0 && !D_80068E98.demo_state)) {
            pad->stick_length = 0;
            pad->direction = DIRECTION_NONE;
            pad->held &= ~0xF0EC;
        }
        if (pad->held & PAD_UP) {
            pad->held &= ~PAD_DOWN;
        }
        if (pad->held & PAD_LEFT) {
            pad->held &= ~PAD_RIGHT;
        }

        digital = (D_80065BC8.pads[i].held & 0xF000) >> 12;
        if (digital) {
            pad->direction = D_8005BF00[digital].direction;
            pad->stick_angle = D_8005BF00[digital].angle;
            pad->stick_length = D_8005BF00[digital].length;
            x = D_8005BF00[digital].x;
            y = -D_8005BF00[digital].y;
        } else {
            switch (pad->direction) {
            case 0:
                pad->held |= PAD_UP;
                break;
            case 1:
                pad->held |= PAD_UP | PAD_RIGHT;
                break;
            case 2:
                pad->held |= PAD_RIGHT;
                break;
            case 3:
                pad->held |= PAD_RIGHT | PAD_DOWN;
                break;
            case 4:
                pad->held |= PAD_DOWN;
                break;
            case 5:
                pad->held |= PAD_DOWN | PAD_LEFT;
                break;
            case 6:
                pad->held |= PAD_LEFT;
                break;
            case 7:
                pad->held |= PAD_LEFT | PAD_UP;
                break;
            }
        }

        switch (i) {
        case 0:
            D_80068E98.stick_length = pad->stick_length;
            D_80068E98.stick_angle = pad->stick_angle;
            D_80068E98.stick_x = x;
            D_80068E98.stick_y = -y;
            break;
        case 1:
            D_80068E98.second_stick_x = x;
            D_80068E98.second_stick_y = -y;
            D_80068E98.second_held = pad->held;
            break;
        }
        pad->pressed = pad->held & ~pad->previous_held & 0xFFFF;
    }
}
