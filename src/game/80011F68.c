#include "common.h"

#define DIGIT_COUNT 64

typedef struct {
    s32 unk00;
    s32 unk04;
    s32 kind;
} Entry;

typedef struct {
    Entry *entry; /* pointer only if aligned */
    u32 name;
} EntryPlace;

typedef struct {
    u8 unk000[0x404];
    s32 entryCount;
    u8 unk408[0x118];
    EntryPlace entries[1];
} LevelFile;

typedef struct {
    u8 unk00[0x18];
    LevelFile *file;
} Level;

int sprintf(char *buffer, const char *format, ...);

char D_8005BC58[DIGIT_COUNT] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_!";
char D_80060B80[16];

s32 func_80012144(u32 name);

char *func_80012054(s32 pageId) {
    if (pageId & 1) {
        sprintf(D_80060B80, "p%d", pageId >> 1);
    } else {
        sprintf(D_80060B80, "[%X]", pageId);
    }
    return D_80060B80;
}

char func_80012224(s32 value) {
    return D_8005BC58[value];
}

s32 func_8001223C(char digit) {
    s32 value;

    for (value = DIGIT_COUNT - 1; value >= 0; value--) {
        if (D_8005BC58[value] == digit) {
            return value;
        }
    }
    if (digit == '-') {
        return 99;
    }
    return -14;
}

char *func_80012288(s32 fileNumber, s32 levelNumber) {
    return "";
}

char *func_80012294(void) {
    return "";
}

s32 func_800122A0(EntryPlace *place) {
    s32 kind;

    if ((s32)place->entry & 3) {
        kind = func_80012144(place->name);
    } else {
        kind = place->entry->kind;
    }
    return kind;
}

s32 func_800122E4(Level *level, s32 kind) {
    LevelFile *file = level->file;
    EntryPlace *place = file->entries;
    s32 count = 0;
    s32 i;

    for (i = file->entryCount - 1; i >= 0; i--, place++) {
        if (func_800122A0(place) == kind) {
            count++;
        }
    }
    return count;
}
