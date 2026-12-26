#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define PAGE_FREE 1
#define PAGE_LOADED 20
#define PAGE_LOADED_2 21

/* A page of memory that a part of the level file is loaded to. */
typedef struct {
    /* 0x00 */ s32 unk_00;
    /* 0x04 */ s16 state;
    /* 0x06 */ s16 kind;
    /* 0x08 */ u8 unk_08[7];
    /* 0x0F */ s8 users;
    /* 0x10 */ u8 unk_10[0x1C];
} Page;

typedef struct {
    /* 0x0 */ s32 magic;
    /* 0x4 */ s32 name;
    /* 0x8 */ s32 kind;
} Entry;

/* Where an entry is: its address once it is loaded, otherwise an odd page number. */
typedef struct {
    /* 0x0 */ Entry *entry;
    /* 0x4 */ s32 name;
} EntryPlace;

typedef struct {
    /* 0x000 */ u8 unk_000[0x404];
    /* 0x404 */ s32 entry_count;
    /* 0x408 */ u8 unk_408[0x118];
    /* 0x520 */ EntryPlace entries[1];
} LevelFile;

typedef struct {
    /* 0x000 */ u8 unk_000[0x18];
    /* 0x018 */ LevelFile *file;
    /* 0x01C */ u8 unk_01C[0xC];
    /* 0x028 */ s32 page_count;
    /* 0x02C */ Page pages[21];
    /* 0x3C8 */ s32 fixed_page_count;
    /* 0x3CC */ Page fixed_pages[1];
} Level;

typedef struct {
    /* 0x00 */ u8 unk_00[0x14];
    /* 0x14 */ Page **pages;
} PageTables;

extern Page D_80060BB8[10];
extern Page D_80060D70[16];
extern Level D_80061030;
extern PageTables D_80061A58;

s32 func_800122A0(EntryPlace *place);
void func_80012CBC(s32 page);
void func_80013E64(Page *page);
void func_80013ECC(Page *page);
void func_80013EFC(Page *page);
Page *func_80013FA8(s32 page, s32 priority, s32 flags, s32 kind);

#endif
