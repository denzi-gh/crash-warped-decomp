#include "pages.h"

void func_80012CBC(s32 number);
Page *func_80013C54(s32 number, u32 name, s32 flags, s32 users);
void func_80013F74(Page *page);
EntryPlace *func_80014B04(u32 name);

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

Page *func_8001418C(Entry *entry) {
    Page *page;
    s32 index;
    s32 i;

    if (IS_ID(entry)) {
        if (IS_TEXTURE_ID(entry)) {
            for (i = TEXTURE_PAGE_COUNT - 1; i >= 0; i--) {
                page = &D_80060D70[i];
                if (IS_LOADED(page) && (s32)entry == page->unk1C) {
                    return page;
                }
            }
        }
        return NULL;
    }
    index = ((u8 *)entry - D_80061030.pages[0].data) / PAGE_SIZE;
    if (index >= 0 && index < D_80061030.pageCount) {
        return &D_80061030.pages[index];
    }
    return NULL;
}

u8 *func_80014268(Entry *entry) {
    Page *page = func_8001418C(entry);

    if (page && page->kind == PAGE_MEMORY) {
        return page->data;
    }
    return NULL;
}

Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users) {
    EntryPlace *place;
    Page *page;

    if (flags & OPEN_PLACE) {
        place = (EntryPlace *)reference;
    } else {
        if (reference->name == NAME_NONE) {
            return NOT_FOUND;
        }
        if (reference->name & 1) {
            place = reference->place = func_80014B04(reference->name);
        } else {
            place = reference->place;
        }
    }
    if (!IS_PAGE_NUMBER(place->entry)) {
        if (users != 0) {
            page = func_8001418C(place->entry);
            if (page) {
                func_80014024(page->number, flags, users, place->name);
            }
        }
        return place->entry;
    }
    func_80014024((s32)place->entry, flags, users, place->name);
    if (!IS_PAGE_NUMBER(place->entry)) {
        return place->entry;
    }
    return NULL;
}

s32 func_8001439C(EntryPlace *place, s32 users) {
    Page *page;

    if (!IS_PAGE_NUMBER(place->entry)) {
        if (users == 0) {
            return (s32)place;
        }
        page = func_8001418C(place->entry);
        if (page) {
            return func_800140C0(page->number, users);
        }
        return 1;
    }
    if (users == 0) {
        return 0;
    }
    return func_800140C0((s32)place->entry, users);
}

s32 func_8001440C(EntryReference *reference, s32 users) {
    EntryPlace *place;

    if (reference->name & 1) {
        place = reference->place = func_80014B04(reference->name);
    } else {
        place = reference->place;
    }
    return func_8001439C(place, users);
}

s32 func_800145A0(void) {
    s32 count = D_80061030.pageCount;
    Page *page = D_80061030.requests;
    s32 i;

    for (i = D_80061030.requestCount - 1; i >= 0; i--, page++) {
        if (page->state != STATE_FREE && page->users != 0) {
            count--;
        }
    }
    page = D_80061030.pages;
    for (i = 0; i < D_80061030.pageCount; i++, page++) {
        if (page->state != STATE_FREE && page->users != 0) {
            count--;
        }
    }
    return count;
}

EntryPlace *func_80014B04(u32 name) {
    EntryPlace *place = D_80061030.buckets[BUCKET(name)];

    while (place->name != name) {
        place++;
    }
    return place;
}

EntryPlace *func_80014B50(u32 name) {
    EntryPlace *place = D_80061030.buckets[BUCKET(name)];

    while (place->name != name) {
        place++;
        if (place - D_80061030.places >= D_80061030.file->entryCount) {
            return NOT_FOUND;
        }
    }
    return place;
}
