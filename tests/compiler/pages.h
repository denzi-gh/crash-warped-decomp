#ifndef PAGES_H
#define PAGES_H

#include "common.h"

#define PAGE_FREE 1
#define PAGE_LOADED 20
#define PAGE_LOADED_2 21

typedef struct {
    s32 unk_00;
    s16 state;
    s16 kind;
    u8 unk_08[7];
    s8 users;
    u8 unk_10[0x1C];
} Page;

typedef struct {
    s32 magic;
    s32 name;
    s32 kind;
} Entry;

/* Odd until loaded: page number */
typedef struct {
    Entry *entry;
    s32 name;
} EntryPlace;

typedef struct {
    u8 unk_000[0x404];
    s32 entry_count;
    u8 unk_408[0x118];
    EntryPlace entries[1];
} LevelFile;

typedef struct {
    u8 unk_000[0x18];
    LevelFile *file;
    u8 unk_01C[0xC];
    s32 page_count;
    Page pages[21];
    s32 fixed_page_count;
    Page fixed_pages[1];
} Level;

typedef struct {
    u8 unk_00[0x14];
    Page **pages;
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
