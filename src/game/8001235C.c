#include "pages.h"

void func_80012CBC(s32 number);
Page *func_80013C54(s32 number, u32 name, s32 flags, s32 users);
void func_80013F74(Page *page);

void func_80013E64(Page *page) {
    if (page->users > 0) {
        page->users--;
        if (page->users <= 0 && page->kind == PAGE_REQUEST) {
            func_80013F74(page);
            D_80061030.waitingCount--;
        }
    }
}

void func_80013ECC(Page *page) {
    if (page->temporaryUsers != 0) {
        page->temporaryUsers--;
        func_80013E64(page);
    }
}

void func_80013EFC(Page *page) {
    if (page->temporaryUsers != 0) {
        page->users -= page->temporaryUsers;
        page->temporaryUsers = 0;
        if (page->users <= 0 && page->kind == PAGE_REQUEST) {
            func_80013F74(page);
            D_80061030.waitingCount--;
        }
    }
}

void func_80013F74(Page *page) {
    page->state = STATE_FREE;
    page->users = 0;
    page->temporaryUsers = 0;
    D_80061030.pagesByNumber[page->number >> 1] = NOT_OPEN;
}

Page *func_80013FA8(s32 number, u32 name, s32 flags, s32 users) {
    Page *page = D_80061030.pagesByNumber[number >> 1];

    if (page != NOT_OPEN) {
        if (page != SUCCESS) {
            if (flags & OPEN_TEMPORARILY) {
                page->temporaryUsers += users;
            }
            page->users += users;
            page->name = name;
        }
        return page;
    }
    return func_80013C54(number, name, flags, users);
}

s32 func_80014024(s32 number, s32 flags, s32 users, u32 name) {
    Page *page = func_80013FA8(number, name, flags, users);

    if (page == SUCCESS) {
        return 1;
    }
    if (flags & OPEN_AND_WAIT && !IS_LOADED(page)) {
        func_80012CBC(number);
        return func_80014024(number, flags, 0, name);
    }
    return page->users;
}

s32 func_800140C0(s32 number, s32 users) {
    Page *page = D_80061030.pagesByNumber[number >> 1];
    s32 i;

    if (IS_ERROR(page)) {
        return 0;
    }
    if (page == SUCCESS || page->kind == PAGE_SOUND_3 || page->kind == PAGE_SOUND_5) {
        return 1;
    }
    if (users < 0) {
        func_80013ECC(page);
    } else {
        for (i = 0; i < users; i++) {
            func_80013E64(page);
        }
    }
    return page->users + 1;
}
