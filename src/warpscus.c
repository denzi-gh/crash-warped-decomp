#include "common.h"
#include "psyq.h"
#include "timer.h"

#define CHECKSUM_START 0x12345678

#define GAME_CODE_LENGTH 12

typedef struct {
    s32 unk00;
    u32 flags;
    s32 unk08;
    s32 unk0C;
    s32 unk10;
    s32 unk14;
    s32 unk18;
} Struct80060908;

typedef struct {
    s32 unk00;
    u8 unk04[0x10];
    s32 unk14;
} Struct8006EDCC;

extern Struct80060908 *D_80060908;
extern u32 D_80068FE4;

s32 func_8006EE04(Struct8006EDCC *unknown, s32 value);
s32 func_80070F50(void);
s32 func_80071074(void);
s32 func_80071564(u32 flags);

s32 func_8006EDCC(Struct8006EDCC *unknown) {
    s32 result;

    unknown->unk00 = -0x100;
    unknown->unk14 = 0;
    result = func_8006EE04(unknown, 1);
    unknown->unk00 = 0;
    return result;
}

s32 func_8006FE28(s32 count, s32 limit, void (*callback)(void *data), void *data) {
    if (count >= limit) {
        callback(data);
        return 1;
    }
    return 0;
}

void func_80070EF4(void) {
}

void func_80070EFC(void) {
}

void func_80070F04(void) {
}

s32 func_80070F0C(s32 limit) {
    D_80060908->unk14 = 0;
    D_80060908->unk10 = limit;
    return 0;
}

s32 func_80070F28(void) {
    return D_80060908->unk14++ >= D_80060908->unk10;
}

void func_80070FEC(void) {
    while (func_80070F50() == -1) {
    }
}

s32 func_8007110C(void) {
    s32 result;

    while ((result = func_80071074()) == -1) {
    }
    return result;
}

s32 func_800713DC(char *name) {
    return strncmp("BASCUS-94244", name, GAME_CODE_LENGTH) == 0;
}

void func_80071408(s32 *file) {
    if (*file >= 0) {
        close(*file);
    }
    *file = -1;
}

void func_80071448(u32 ticks) {
    u32 start = D_8003AE8C;

    while (start - D_8003AE8C < ticks) {
    }
}

void func_80071470(char *text) {
    while (*text != '\0') {
        if (*text >= 'a' && *text <= 'z') {
            *text -= 'a' - 'A';
        }
        text++;
    }
}

s32 func_80071500(u32 flags) {
    D_80060908->unk08 = 0;
    D_80060908->unk14 = 0;
    func_80071564(flags);
    return 0;
}

s32 func_80071564(u32 flags) {
    D_80060908->flags |= flags;
    D_80068FE4 = D_80060908->flags;
    return 0;
}

s32 func_80071590(u32 flags) {
    D_80060908->flags &= ~flags;
    return 0;
}

s32 func_800715B4(s32 value) {
    D_80060908->unk00 = value;
    if (value < 0) {
        func_80071564(1);
    } else {
        if (value < 2 || value == 4) {
            D_80060908->unk18 = 1;
        }
        if (D_80060908->unk00 == 0) {
            func_80071590(1);
        } else {
            func_80071564(1);
        }
    }
    return 0;
}

s32 func_80071630(void) {
    return D_80060908->unk00;
}

u32 func_80071648(void) {
    return D_80060908->flags;
}

void func_80071660(u32 flags) {
    func_80071500(0);
    func_800715B4(0);
    func_80071590(0xDF);
    func_80071564(flags);
}

void func_80071C54(u32 *data, u32 count, u32 value, s32 flag) {
}

u32 func_80071C5C(u32 *data, u32 count) {
    u32 sum = CHECKSUM_START;

    while (count--) {
        sum += *data++;
    }
    return sum;
}
