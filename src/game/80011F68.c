#include "common.h"

#define NAME_LENGTH 5
#define DIGIT_COUNT 64
#define DIGIT_BITS 6
#define DIGIT_MASK 0x3F
#define BLANK_DIGIT 0x3E

/* names from D_8005BC98 */
enum {
    KIND_NONE,
    KIND_SVTX,
    KIND_TGEO,
    KIND_WGEO,
    KIND_SLST,
    KIND_TPAG,
    KIND_LDAT,
    KIND_ZDAT,
    KIND_CPAT,
    KIND_BINF,
    KIND_OPAT,
    KIND_GOOL,
    KIND_ADIO,
    KIND_MIDI,
    KIND_INST,
    KIND_VCOL,
    KIND_LINK,
    KIND_RAWD,
    KIND_IPAL,
    KIND_PBAK,
    KIND_SDIO,
    KIND_VIDO
};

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

typedef struct {
    u8 unk00[0x18];
    void (*transformTriangle)(void);
    void (*transformQuad)(void);
    void (*writeTriangle)(void);
    void (*writeQuad)(void);
} Struct800676B0;

extern s32 D_80060878;
extern Struct800676B0 D_800676B0;

int sprintf(char *buffer, const char *format, ...);

char D_8005BC58[DIGIT_COUNT] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_!";
char D_80060B70[16];
char D_80060B80[16];

void func_80041648(void);
void func_80041768(void);
void func_800418CC(void);
void func_80041A3C(void);

void func_80011F68(void) {
    if (!D_80060878) {
        D_800676B0.transformTriangle = func_80041648;
        D_800676B0.transformQuad = func_800418CC;
        D_800676B0.writeTriangle = func_80041768;
        D_800676B0.writeQuad = func_80041A3C;
    }
}

void func_80011FB8(void) {
}

void func_80011FC0(void) {
}

void func_80011FC8(void) {
}

char *func_80011FD0(u32 name) {
    s32 i;

    if (name & 1) {
        D_80060B70[NAME_LENGTH] = '\0';
        name >>= 1;
        for (i = NAME_LENGTH - 1; i >= 0; i--) {
            D_80060B70[i] = D_8005BC58[name & DIGIT_MASK];
            name >>= DIGIT_BITS;
        }
    } else {
        sprintf(D_80060B70, "[%X]", name);
    }
    return D_80060B70;
}

char *func_80012054(s32 pageId) {
    if (pageId & 1) {
        sprintf(D_80060B80, "p%d", pageId >> 1);
    } else {
        sprintf(D_80060B80, "[%X]", pageId);
    }
    return D_80060B80;
}

u32 func_800120AC(char *text) {
    u32 name = 0;
    s32 count;
    s32 digit;
    char *candidate;
    char letter;

    for (count = NAME_LENGTH; count != 0; count--) {
        letter = *text++;
        if (letter == '\0') {
            while (count--) {
                name <<= DIGIT_BITS;
                name |= BLANK_DIGIT;
            }
            break;
        }
        digit = 0;
        candidate = D_8005BC58;
        while (1) {
            if (digit == DIGIT_COUNT) {
                digit = BLANK_DIGIT;
                break;
            }
            if (*candidate++ == letter) {
                break;
            }
            digit++;
        }
        name <<= DIGIT_BITS;
        name |= digit;
    }
    name <<= 1;
    name |= 1;
    return name;
}

s32 func_80012144(u32 name) {
    switch (D_8005BC58[name >> 1 & DIGIT_MASK]) {
    case 'V':
        return KIND_SVTX;
    case 'S':
        return KIND_SLST;
    case 'G':
        return KIND_TGEO;
    case 'W':
        return KIND_WGEO;
    case 'T':
        return KIND_TPAG;
    case 'L':
        return KIND_LDAT;
    case 'Z':
        return KIND_ZDAT;
    case 'C':
        return KIND_GOOL;
    case 'A':
        return KIND_ADIO;
    case 'O':
        return KIND_SDIO;
    case 'M':
        return KIND_MIDI;
    case 'I':
        return KIND_LINK;
    case 'N':
        return KIND_INST;
    case 'R':
        return KIND_RAWD;
    case 'U':
        return KIND_IPAL;
    case 'B':
        return KIND_PBAK;
    case 'D':
        return KIND_VIDO;
    case 'X':
        return KIND_VCOL;
    default:
        return KIND_NONE;
    }
}

char func_80012224(s32 digit) {
    return D_8005BC58[digit];
}

s32 func_8001223C(char letter) {
    s32 digit;

    for (digit = DIGIT_COUNT - 1; digit >= 0; digit--) {
        if (D_8005BC58[digit] == letter) {
            return digit;
        }
    }
    if (letter == '-') {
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
