#include "pages.h"
#include "psyq.h"

#define FILE_SECTOR_MASK 0x7FFFFF
#define FILE_SIZE_MASK 0x1FFFF
#define PAGES_SECTOR_MASK 0xFFFFFF

#define SPU_SIZE 0x80000
#define SPU_BLOCK 16
#define SOUND_PAGE_SIZE 0xFF90

#define CHECKSUM_START 0x12345678
#define ROTATE(value) ((value) << 3 | (value) >> 29)

#define COMPRESSED_SECTORS(info) ((info) & 0x3F)
#define COMPRESSED_START(info) ((info) >> 6)

#define TEXTURE_ROW_PAGES 4

#define MIN(a, b) ((a) < (b) ? (a) : (b))

typedef struct {
    s32 sector;
    s32 size;
    s32 unk08;
} DiscFile;

typedef struct {
    u8 unk00[0x10];
    struct {
        u8 unk000[0x2E4];
        u8 unk2E4[4];
    } *unk10;
} Struct80065D5C;

typedef struct {
    u8 unk00[0x1C];
    s32 unk1C;
} Struct80061A7C;

extern u32 D_8003AE8C;
extern s32 D_800608E8;
extern s32 D_80060A90;
extern s32 D_80060ABC;
extern s32 D_80060AC0;
extern u32 D_80060B90[SOUND_PAGE_COUNT];
extern s16 D_80060B1C;
extern Struct80065D5C *D_80065D5C;
extern Struct80061A7C *D_80061A7C;
extern s32 D_800691FC;
extern DiscFile D_8006C4D8[];

s32 D_800608A4 = 1;
RECT D_800608B8 = {0, 0, 256, 128};

char *func_80012054(s32 number);
u32 func_800120AC(char *text);
char func_80012224(s32 digit);
char *func_80012288(s32 fileNumber, s32 levelNumber);
s32 func_800122E4(Level *level, s32 kind);
s32 func_80012B00(Page *page);
void func_80012CBC(s32 number);
void func_800132F8(Page *page, s32 number);
s32 func_80013000(s32 wait);
s32 func_8001395C(u32 name);
s32 func_80013A30(s32 index);
s32 func_80013B8C(s32 kind, s32 index);
Page *func_80013C54(s32 number, u32 name, s32 flags, s32 users);
Page *func_80013D04(Page *request, s32 number, u32 name, s32 *count, s32 warn);
void func_80013EFC(Page *page);
void func_80013F74(Page *page);
Page *func_8001418C(Entry *entry);
EntryPlace *func_80014B04(u32 name);
EntryPlace *func_80014B50(u32 name);
void func_80015230(Level *level, s32 top, s32 instrumentSize, s32 pageSize, s32 count);
void func_80015468(Level *level, s32 index);
void func_80016234(s32 levelNumber);
void func_80016634(s32 flag);
void func_800181E0(u32 name, s32 flag);
void func_80033238(void);
void func_80035078(u8 *unknown);
void func_800351EC(void);
void func_8004C8AC(RECT *rect, u8 *image);
void func_800518D4(u8 *data, s32 size);

s32 func_8001235C(Entry *entry) {
    PageHeader *header = (PageHeader *)entry;
    s32 end;

    switch (header->kind) {
    case CONTENT_ENTRIES:
    case CONTENT_SOUND_3:
    case CONTENT_SOUND_4:
    case CONTENT_SOUND_5:
        end = (s32)header->entries[header->entryCount];
        if (end >= 0) {
            return end;
        }
        return end - (s32)header;
    case CONTENT_TEXTURE:
        return PAGE_SIZE;
    case ENTRY_MAGIC:
        end = (s32)entry->items[entry->itemCount];
        if (end >= 0) {
            return end;
        }
        return end - (s32)header;
    }
    return -14;
}

s32 func_800123F4(Entry *entry, s32 index) {
    s32 size;

    if (entry->itemCount == 0) {
        size = 0;
    } else {
        size = entry->items[index + 1] - entry->items[index];
    }
    return size;
}

u8 *func_8001242C(DiscFile *file, u8 *buffer, s32 fromDisc, s32 unused) {
    u8 result[8];
    CdlLOC position;
    s32 size;

    if (D_800608A4 && fromDisc == 1) {
        size = 0;
        if (buffer == NULL) {
            size = ((file->size & FILE_SIZE_MASK) + SECTOR_SIZE - 1) / SECTOR_SIZE * SECTOR_SIZE;
            buffer = malloc(size);
            if (buffer == NULL) {
                return (u8 *)NO_MEMORY;
            }
        }
    retry:
        CdIntToPos(file->sector & FILE_SECTOR_MASK, &position);
        if (!CdControl(CdlSetloc, (u8 *)&position, result)) {
            printf("hrce\n");
            goto retry;
        }
        if (!CdRead(((file->size & FILE_SIZE_MASK) + SECTOR_SIZE - 1) / SECTOR_SIZE, (u32 *)buffer, CdlModeSpeed)
            || func_80013000(1) == READ_FAILED) {
            printf("hde\n");
            goto retry;
        }
        if (size != 0 && size != (file->size & FILE_SIZE_MASK)) {
            buffer = realloc(buffer, file->size & FILE_SIZE_MASK);
        }
        return buffer;
    }
}

s32 func_80012588(PageHeader *header) {
    s32 count = header->entryCount;
    Entry **entries = header->entries;
    Entry *entry;
    u8 **items;
    s32 i;
    s32 j;

    if (header->kind == CONTENT_TEXTURE) {
        return (s32)SUCCESS;
    }
    if (header->magic != PAGE_MAGIC) {
        return BAD_MAGIC;
    }
    for (i = count - 1; i >= 0; i--) {
        entry = (Entry *)((u8 *)header + (s32)entries[i]);
        entries[i] = entry;
        items = entry->items;
        for (j = entry->itemCount; j >= 0; j--) {
            items[j] = (u8 *)entry + (s32)items[j];
        }
    }
    entries[count] = (Entry *)((u8 *)header + (s32)entries[count]);
    return (s32)SUCCESS;
}

u32 func_80012634(u32 *data, s32 size) {
    u32 checksum = CHECKSUM_START;
    u32 word;
    s32 i;

    for (i = 0; i < size / 4; i++) {
        word = *data++;
        checksum += word & 0xFF;
        checksum = ROTATE(checksum);
        checksum += word >> 8 & 0xFF;
        checksum = ROTATE(checksum);
        checksum += word >> 16 & 0xFF;
        checksum = ROTATE(checksum);
        checksum += word >> 24;
        checksum = ROTATE(checksum);
    }
    return checksum;
}

s32 func_800126D0(s32 index) {
    Page *page = &D_80061030.pages[index];
    Page *texture;
    Page *sound;
    PageHeader *header;
    EntryPlace *place;
    Entry *entry;
    u8 *item;
    s32 i;

    if (D_80061030.unkA2C == page) {
        D_80061030.unkA2C = NULL;
    }
    page->state = STATE_UNAVAILABLE;
    switch (((PageHeader *)page->data)->kind) {
    case CONTENT_ENTRIES:
    case CONTENT_SOUND_5:
        header = (PageHeader *)page->data;
        place = D_80061030.buckets[BUCKET(header->entries[0]->name)];
        for (i = 0; i < header->entryCount; i++) {
            entry = header->entries[i];
            while (place->name != entry->name) {
                place++;
            }
            place->entry = entry;
            page->users++;
            if (D_8005BC98[entry->kind].loaded) {
                D_8005BC98[entry->kind].loaded(entry);
            }
            page->users--;
            header = (PageHeader *)page->data;
        }
        break;
    case CONTENT_TEXTURE:
        i = func_8001395C(page->name);
        if (i == NO_FREE_PAGE) {
            func_80012B00(page);
            return 30;
        }
        texture = &D_80060D70[i];
        D_800608B8.x = i % TEXTURE_ROW_PAGES * 256;
        D_800608B8.y = i / TEXTURE_ROW_PAGES * 128;
        func_8004C8AC(&D_800608B8, page->data);
        texture->state = STATE_LOADED;
        texture->name = ((PageHeader *)page->data)->unk04;
        texture->number = page->number;
        texture->place = func_80014B04(texture->name);
        texture->users = page->users;
        texture->temporaryUsers = page->temporaryUsers;
        texture->place->entry = (Entry *)texture->unk1C;
        page->state = STATE_FREE;
        page->users = 0;
        D_80061030.pagesByNumber[page->number >> 1] = texture;
        func_800181E0(((PageHeader *)page->data)->unk04, 1);
        return i << 1;
    case CONTENT_SOUND_3:
    case CONTENT_SOUND_4:
        header = (PageHeader *)page->data;
        place = D_80061030.buckets[BUCKET(header->entries[0]->name)];
        sound = page->unk24;
        for (i = 0; i < header->entryCount; i++) {
            entry = header->entries[i];
            item = entry->items[0];
            while (place->name != entry->name) {
                place++;
            }
            if (i == 0) {
                if (((PageHeader *)page->data)->kind == CONTENT_SOUND_4) {
                    D_80060B90[sound->index] = place->name;
                } else {
                    D_80060B90[sound->index] = NAME_NONE;
                }
            }
            place->entry = SOUND_ID(item - page->data + sound->unk1C);
            if (D_8005BC98[entry->kind].loaded) {
                D_8005BC98[entry->kind].loaded(entry);
            }
            header = (PageHeader *)page->data;
        }
        sound->state = STATE_LOADED;
        page->state = STATE_FREE;
        page->users = 0;
        D_80061030.pagesByNumber[page->number >> 1] = sound;
        return sound->unk1C;
    }
    page->state = STATE_LOADED;
    return (s32)page->data;
}

s32 func_80012B00(Page *page) {
    PageHeader *header;
    EntryPlace *place;
    Entry *entry;
    s32 number;
    u32 i;

    if (D_80061030.unkA2C == page) {
        D_80061030.unkA2C = NULL;
    }
    if (!IS_LOADED(page)) {
        page->state = STATE_FREE;
        page->users = 0;
        page->temporaryUsers = 0;
        return (s32)SUCCESS;
    }
    header = (PageHeader *)page->data;
    if (header->kind == CONTENT_TEXTURE || header->kind == CONTENT_SOUND_3 || header->kind == CONTENT_SOUND_4) {
        if (IS_LOADED(page)) {
            D_80061030.pagesByNumber[page->number >> 1] = NOT_OPEN;
        }
        page->state = STATE_FREE;
        page->users = 0;
        page->temporaryUsers = 0;
        return (s32)SUCCESS;
    }
    place = D_80061030.buckets[BUCKET(header->entries[0]->name)];
    number = page->number;
    for (i = 0; i < ((PageHeader *)page->data)->entryCount; i++) {
        entry = ((PageHeader *)page->data)->entries[i];
        while (place->name != entry->name) {
            place++;
        }
        if (D_8005BC98[entry->kind].unloaded) {
            D_8005BC98[entry->kind].unloaded(entry);
        }
        place->entry = (Entry *)number;
    }
    func_80013F74(page);
    return (s32)SUCCESS;
}

void func_80012CBC(s32 number) {
    s32 count;
    s32 best;
    s32 bestNumber;
    s32 pageNumber;
    s32 i;
    Page *page;

    if (D_80061030.waitingCount == 0) {
        return;
    }
    if (D_80061030.unkA2C == NULL) {
        best = -1;
        page = D_80061030.requests;
        for (i = 0; i < D_80061030.requestCount; i++, page++) {
            if (page->state == STATE_WAITING) {
                pageNumber = page->number;
                if ((number == -1 && (best == -1 || pageNumber < bestNumber)) || pageNumber == number) {
                    bestNumber = pageNumber;
                    best = i;
                    if (bestNumber == number) {
                        break;
                    }
                }
            }
        }
        if (best != -1) {
            count = 1;
            if (D_800608A4) {
                pageNumber = bestNumber;
                while ((pageNumber >> 1) < D_80061030.file->pageCount - 1) {
                    pageNumber = ((pageNumber >> 1) + 1) << 1 | 1;
                    page = D_80061030.pagesByNumber[pageNumber >> 1];
                    if (IS_ERROR(page) || page->kind != PAGE_REQUEST) {
                        break;
                    }
                    count++;
                }
            }
            func_80013D04(&D_80061030.requests[best], D_80061030.requests[best].number, NAME_NONE, &count, number != -1);
        }
    }
    for (i = 0; i < D_80061030.pageCount; i++) {
        func_800132F8(&D_80061030.pages[i], number);
    }
}

void func_80012EAC(void) {
    D_80061030.unkA40 = 1;
    while (D_80061030.waitingCount != 0 || D_800691FC >= 0) {
        if (D_80065D5C && D_80060B1C != -1) {
            func_80035078(D_80065D5C->unk10->unk2E4);
        }
        func_80012CBC(-1);
        if (D_800691FC >= 0 && D_800608E8 != D_80061A7C->unk1C) {
            func_80016634(1);
        }
    }
}

void func_80012F7C(s32 index) {
    CdlLOC position;

    if (D_800608A4 && D_80061030.unkA2C == NULL && CdSync(1, NULL) == 0) {
        CdIntToPos(D_8006C4D8[index].sector & FILE_SECTOR_MASK, &position);
        CdControlF(CdlSeekL, (u8 *)&position);
    }
}

s32 func_80013000(s32 wait) {
    s32 result = CdReadSync(!wait, NULL);

    if (result < 0) {
        return READ_FAILED;
    }
    if (result != 0) {
        return 0;
    }
    result = CdDataSync(!wait);
    if (result < 0) {
        return READ_FAILED;
    }
    return result == 0;
}

s32 func_80013050(Page *page, s32 count) {
    CdlLOC position;
    s32 sectors;
    u8 *buffer;
    s32 sector;
    s32 status;
    s32 number = page->number;

    if (page->unk0A) {
        sectors = count * PAGE_SECTORS - page->unk08;
        buffer = page->data + page->unk08 * SECTOR_SIZE;
        sector = D_80061030.sector + COMPRESSED_START(D_80061030.file->unk420[number >> 1]);
    } else {
        sectors = count * PAGE_SECTORS;
        buffer = page->data;
        sector = D_80061030.sector + D_80061030.file->unk418 + (number >> 1) * PAGE_SECTORS;
    }
retry:
    CdIntToPos(sector, &position);
    if (!CdControlF(CdlSetloc, (u8 *)&position)) {
        goto retry;
    }
    status = CdSync(1, NULL);
    if ((status == 0 ? CdSync(0, NULL) : status) == CdlDiskError) {
        goto retry;
    }
    if (!CdRead(sectors, (u32 *)buffer, CdlModeSpeed)) {
        goto retry;
    }
    return (s32)SUCCESS;
}

s32 func_80013158(Page *page, s32 number) {
    s32 last;

    if (number == -1) {
        return 1;
    }
    number >>= 1;
    last = page->unk24->number >> 1;
    if (number <= last && number > last - page->unk1C) {
        return 1;
    }
    return 0;
}

s32 func_800131B0(Page *page) {
    page->state = STATE_WAITING;
    page->unk1C = 1;
    page->unk24 = page;
    return READ_FAILED;
}

Page *func_800131CC(Page *page) {
    s32 state = page->state;
    s32 count = page->unk1C;
    s32 savings = 0;
    s32 compressed;
    Page *last;
    s32 i;

    if (state == STATE_READING || state == STATE_READING_PART) {
        page->state = STATE_READ;
        func_80012588((PageHeader *)page->data);
        return NULL;
    }
    compressed = 0;
    for (i = 0; i < count; i++) {
        if (state == STATE_WAITING) {
            page->unk0A = compressed;
            if (compressed) {
                savings += PAGE_SECTORS - COMPRESSED_SECTORS(D_80061030.file->unk420[page->number >> 1]);
                page->unk08 = savings;
            }
            if (page->state == state) {
                page->state = STATE_READING;
            } else {
                page->state = STATE_READING_PART;
                if (compressed) {
                    page->unk10 = (u16 *)(page->data
                        + (COMPRESSED_SECTORS(D_80061030.file->unk420[page->number >> 1]) + page->unk08) * SECTOR_SIZE);
                } else {
                    page->unk10 = (u16 *)page[1].data;
                }
                *page->unk10 = READ_MARKER;
            }
        }
        last = page--;
    }
    return last;
}

void func_800132F8(Page *page, s32 number) {
    PageHeader *header;
    Page *first;
    Page *sound;
    s32 result;
    s32 wantedIndex;
    s32 index;
    u32 i;

again:
    switch (page->state) {
    case STATE_READING_PART:
        if (*page->unk10 == READ_MARKER) {
            break;
        }
        if ((s32)func_800131CC(page) == READ_FAILED) {
            printf("ERROR: frame retry slave %s\n", func_80012054(page->number));
            goto again;
        }
        goto read;
    case STATE_WAITING:
        if (D_80061030.unkA2C != NULL) {
            break;
        }
        if (number != -1 && !func_80013158(page, number)) {
            break;
        }
        D_80061030.unkA38 = page->number;
        if (D_800608A4) {
            if (CdSync(1, NULL) != CdlComplete && number == -1) {
                break;
            }
            first = func_800131CC(page);
            D_80061030.unkA2C = page;
        retry:
            if (IS_ERROR(func_80013050(first, page->unk1C))) {
                goto retry;
            }
            page = first;
            goto again;
        }
    case STATE_READING:
        if (D_800608A4 && D_80061030.unkA2C == page) {
            result = func_80013000(0);
            if (result == 1) {
                if ((s32)func_800131CC(page) == READ_FAILED) {
                    printf("ERROR: frame retry loading %s\n", func_80012054(page->number));
                    D_80061030.unkA2C = NULL;
                    goto again;
                }
                D_80061030.unkA2C = NULL;
            } else {
                if (result == READ_FAILED) {
                    printf("de l\n");
                    D_80061030.unkA2C = NULL;
                    func_800131B0(page);
                    goto again;
                }
                break;
            }
        } else {
            func_80013F74(page);
            D_80061030.unkA2C = NULL;
            D_80061030.waitingCount--;
            break;
        }
    case STATE_READ:
    read:
        switch (((PageHeader *)page->data)->kind) {
        case CONTENT_SOUND_3:
        case CONTENT_SOUND_4:
            page->state = STATE_SOUND_WAITING;
            break;
        default:
            func_800126D0(page->index);
            D_80061030.waitingCount--;
            return;
        }
    case STATE_SOUND_WAITING:
        if (D_80061030.unkA34 != NULL) {
            break;
        }
        if (!SpuIsTransferCompleted(SPU_TRANSFER_PEEK)) {
            break;
        }
        header = (PageHeader *)page->data;
        wantedIndex = -1;
        if (header->kind == CONTENT_SOUND_4) {
            wantedIndex = ((SoundHeader *)header->entries[0]->items[0])->unk00;
        }
        index = func_80013B8C(header->kind, wantedIndex);
        if (index == NO_FREE_PAGE) {
            if (((PageHeader *)page->data)->kind == CONTENT_SOUND_5) {
                break;
            }
            func_80013F74(page);
            D_80061030.waitingCount--;
            break;
        }
        sound = &D_80060BB8[index];
        page->state = STATE_SOUND_SENDING;
        page->unk24 = sound;
        D_80061030.unkA34 = page;
        sound->state = STATE_SOUND_SENDING;
        sound->number = page->number;
        sound->name = page->name;
        sound->users = 0;
        sound->temporaryUsers = 0;
        SpuSetTransferStartAddr(sound->unk1C);
        header = (PageHeader *)page->data;
        switch (header->kind) {
        case CONTENT_SOUND_4:
            func_800518D4(header->entries[0]->items[1], ((SoundHeader *)header->entries[0]->items[0])->size);
            break;
        case CONTENT_SOUND_5:
            for (i = 0; i < header->entryCount; i++) {
                if (header->entries[i]->name == page->name) {
                    func_800518D4(((PageHeader *)page->data)->entries[i]->items[0], func_800123F4(header->entries[i], 0));
                    break;
                }
            }
            break;
        case CONTENT_SOUND_3:
            func_800518D4((u8 *)header, PAGE_SIZE);
            break;
        }
    case STATE_SOUND_SENDING:
        if (D_80061030.unkA34 != page) {
            break;
        }
        if (!SpuIsTransferCompleted(SPU_TRANSFER_PEEK)) {
            break;
        }
        if (((PageHeader *)page->data)->kind == CONTENT_SOUND_5) {
            page->state = STATE_LOADED;
            page->unk24->state = STATE_LOADED;
        } else {
            func_800126D0(page->index);
        }
        D_80061030.waitingCount--;
        D_80061030.unkA34 = NULL;
        break;
    case STATE_TO_FREE:
        page->state = STATE_FREE;
        page->users = 0;
        break;
    }
}

s32 func_800137AC(s32 *count, s32 warn) {
    s32 best = -1;
    s32 bestCount;
    u32 bestSum;
    u32 sum;
    s32 i;
    s32 j;
    Page *page;

    for (i = 0; i < D_80061030.pageCount; i++) {
        sum = 0;
        for (j = 0; j < MIN(*count, D_80061030.pageCount - i); j++) {
            page = &D_80061030.pages[i + j];
            if (page->state != STATE_FREE) {
                if (!IS_LOADED(page) || page->users > 0) {
                    break;
                }
                sum += 1 + page->unk28;
            }
            if (best == -1 || bestCount < j + 1 || (bestCount == j + 1 && sum < bestSum)) {
                best = i;
                bestCount = j + 1;
                bestSum = sum;
            }
        }
    }
    if (best != -1) {
        for (j = best; j < best + bestCount; j++) {
            func_80012B00(&D_80061030.pages[j]);
        }
        *count = bestCount;
        return best;
    }
    *count = 0;
    if (warn) {
        printf("!mem\n");
    }
    return -1;
}

s32 func_8001395C(u32 name) {
    Page *page;
    s32 i;

    for (i = TEXTURE_PAGE_COUNT - 1; i >= 0; i--) {
        page = &D_80060D70[i];
        if (page->state == STATE_FREE) {
            return i;
        }
    }
    for (i = TEXTURE_PAGE_COUNT - 1; i >= 0; i--) {
        page = &D_80060D70[i];
        if (page->state == STATE_LEFT_OVER) {
            return i;
        }
    }
    for (i = TEXTURE_PAGE_COUNT - 1; i >= 0; i--) {
        page = &D_80060D70[i];
        if (IS_LOADED(page) && page->users == 0) {
            func_80013A30(i);
            return i;
        }
    }
    return NO_FREE_PAGE;
}

s32 func_80013A30(s32 index) {
    switch (D_80060D70[index].state) {
    case STATE_LOADED:
        func_800181E0(D_80060D70[index].name, 0);
        D_80060D70[index].place->entry = (Entry *)D_80060D70[index].number;
        D_80061030.pagesByNumber[D_80060D70[index].number >> 1] = NOT_OPEN;
    case STATE_LEFT_OVER:
        D_80060D70[index].state = STATE_FREE;
    }
    return -14;
}

void func_80013B00(s32 index, s32 reserve) {
    if (reserve) {
        func_80013A30(index);
        D_80060D70[index].state = STATE_UNAVAILABLE;
    } else if (D_80060D70[index].state == STATE_UNAVAILABLE) {
        D_80060D70[index].state = STATE_FREE;
    }
}

s32 func_80013B8C(s32 kind, s32 index) {
    s32 i;

    for (i = SOUND_PAGE_COUNT - 1; i >= 0; i--) {
        if (D_80060BB8[i].state == STATE_FREE && D_80060BB8[i].kind == kind
            && (index == -1 || index == D_80060BB8[i].index)) {
            return i;
        }
    }
    if (kind == PAGE_SOUND_5) {
        for (i = SOUND_PAGE_COUNT - 1; i >= 0; i--) {
            if (IS_LOADED(&D_80060BB8[i]) && D_80060BB8[i].kind == kind && D_80060BB8[i].users == 0) {
                return i;
            }
        }
    }
    return NO_FREE_PAGE;
}

Page *func_80013C54(s32 number, u32 name, s32 flags, s32 users) {
    Page *request;
    s32 i;

    for (i = 0; i < D_80061030.requestCount; i++) {
        request = &D_80061030.requests[i];
        if (request->state == STATE_FREE) {
            request->state = STATE_WAITING;
            request->number = number;
            request->users = users;
            if (flags & OPEN_TEMPORARILY) {
                request->temporaryUsers = users;
            } else {
                request->temporaryUsers = 0;
            }
            request->name = name;
            request->unk28 = D_8003AE8C;
            D_80061030.pagesByNumber[number >> 1] = request;
            D_80061030.waitingCount++;
            return request;
        }
    }
    return NULL;
}

Page *func_80013D04(Page *request, s32 number, u32 name, s32 *count, s32 warn) {
    Page *last;
    Page *page;
    s32 first;
    s32 start;
    s32 i;

    start = func_800137AC(count, warn);
    if (start == -1) {
        return (Page *)NO_FREE_PAGE;
    }
    page = &D_80061030.pages[start + *count - 1];
    if (request != NULL) {
        last = page;
        first = request->number >> 1;
        for (i = *count - 1; i >= 0; i--) {
            page = &D_80061030.pages[start + i];
            request = D_80061030.pagesByNumber[first + i];
            page->number = request->number;
            if (name != NAME_NONE) {
                page->name = name;
            } else {
                page->name = request->name;
            }
            request->state = STATE_FREE;
            page->users = request->users;
            request->users = 0;
            page->temporaryUsers = request->temporaryUsers;
            page->unk28 = request->unk28;
            page->unk24 = last;
            page->unk1C = *count;
            page->state = i == *count - 1 ? STATE_WAITING : STATE_WAITING_PART;
            D_80061030.pagesByNumber[page->number >> 1] = page;
        }
        return last;
    }
    return page;
}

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

void func_80014468(void) {
    Page *page;
    s32 i;

    page = D_80061030.requests;
    for (i = 0; i < D_80061030.requestCount; page++, i++) {
        if (page->state != STATE_FREE) {
            func_80013EFC(page);
        }
    }
    page = D_80061030.pages;
    for (i = D_80061030.pageCount - 1; i >= 0; page++, i--) {
        if (page->state != STATE_FREE) {
            func_80013EFC(page);
        }
    }
    page = D_80060D70;
    for (i = TEXTURE_PAGE_COUNT - 1; i >= 0; page++, i--) {
        if (IS_LOADED(page)) {
            func_80013EFC(page);
        }
    }
    page = D_80060BB8;
    for (i = SOUND_PAGE_COUNT - 1; i >= 0; page++, i--) {
        if (IS_LOADED(page)) {
            func_80013EFC(page);
        }
    }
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

void func_80014650(u32 *used) {
    Page *page;
    s32 index;
    s32 i;

    for (i = 0; i < 8; i++) {
        used[i] = 0;
    }
    page = D_80061030.requests;
    for (i = D_80061030.requestCount - 1; i >= 0; page++, i--) {
        if (page->state != STATE_FREE && page->users != 0) {
            index = page->number >> 1;
            used[index / 32] |= 1 << (index % 32);
        }
    }
    page = D_80061030.pages;
    for (i = D_80061030.pageCount - 1; i >= 0; page++, i--) {
        if (page->state != STATE_FREE && page->users != 0) {
            index = page->number >> 1;
            used[index / 32] |= 1 << (index % 32);
        }
    }
}

void func_80014788(u32 *used) {
    Page *page;
    s32 index;
    s32 i;

    page = D_80061030.requests;
    for (i = D_80061030.requestCount - 1; i >= 0; page++, i--) {
        if (page->state != STATE_FREE && page->users != 0) {
            index = page->number >> 1;
            if (!(used[index / 32] & 1 << (index % 32))) {
                func_80013EFC(page);
            }
        }
    }
    page = D_80061030.pages;
    for (i = D_80061030.pageCount - 1; i >= 0; page++, i--) {
        if (page->state != STATE_FREE && page->users != 0) {
            index = page->number >> 1;
            if (!(used[index / 32] & 1 << (index % 32))) {
                func_80013EFC(page);
            }
        }
    }
}

s32 func_800148F8(EntryReference **references, s32 count) {
    s32 numbers[40];
    s32 known = 0;
    s32 missing = 0;
    EntryPlace *place;
    Page *page;
    s32 i;
    s32 j;

    for (i = count - 1; i >= 0; i--) {
        if (references[i]->name & 1) {
            place = references[i]->place = func_80014B04(references[i]->name);
        } else {
            place = references[i]->place;
        }
        if (!IS_PAGE_NUMBER(place->entry)) {
            page = func_8001418C(place->entry);
            if (page == NULL || page->kind == PAGE_TEXTURE) {
                continue;
            }
            if (page->state != STATE_FREE && page->users != 0) {
                continue;
            }
            for (j = 0; j < known; j++) {
                if (page->number == numbers[j]) {
                    break;
                }
            }
            if (j == known) {
                missing++;
                numbers[known++] = page->number;
            }
        } else {
            page = D_80061030.pagesByNumber[(s32)place->entry >> 1];
            if (page == NOT_OPEN) {
                for (j = 0; j < known; j++) {
                    if ((s32)place->entry == numbers[j]) {
                        break;
                    }
                }
                if (j == known) {
                    missing++;
                    numbers[known++] = (s32)place->entry;
                }
            } else if (page != SUCCESS && page->kind < PAGE_TEXTURE && page->users == 0) {
                for (j = 0; j < known; j++) {
                    if (page->number == numbers[j]) {
                        break;
                    }
                }
                if (j == known) {
                    missing++;
                    numbers[known++] = page->number;
                }
            }
        }
    }
    return missing;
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

s32 func_80014BC8(Level *level, s32 levelNumber) {
    char name[0x100];
    EntryPlace *place;
    s32 allocated;
    s32 count;
    s32 pageSize;
    s32 instrumentSize;
    s32 position;
    s32 clut;
    s32 column;
    s32 row;
    s32 i;

    if (level->unk000 != 0) {
        return (s32)SUCCESS;
    }
    D_80060AC0 = -1;
    D_80060A90 = 0;
    D_80060ABC = levelNumber;
    level->unk000 = 1;
    level->unkA2C = NULL;
    level->waitingCount = 0;
    level->unkA34 = NULL;
    level->unk004 = levelNumber;
    level->unkA38 = 0;
    level->unkA40 = 1;
    func_80016234(levelNumber);
    strcpy(name, func_80012288(0, levelNumber));
    if (D_800608A4) {
        level->file = (LevelFile *)func_8001242C(&D_8006C4D8[levelNumber], NULL, 1, 0);
    } else {
        level->file = (LevelFile *)func_8001242C((DiscFile *)name, NULL, 0, 0);
    }
    level->unk010 = level->file->unk408;
    level->buckets = level->file->buckets;
    level->places = level->file->places;
    level->unk014 = (LevelFileEnd *)&level->file->places[level->file->entryCount];
    level->file = realloc(level->file, sizeof(LevelFile) - sizeof(EntryPlace) + level->file->entryCount * sizeof(EntryPlace)
        + sizeof(LevelFileEnd) + (level->unk014->unk00 - 1) * sizeof(level->unk014->unk2DC[0]));
    for (i = BUCKET_COUNT - 1; i >= 0; i--) {
        level->buckets[i] = &level->places[(s32)level->buckets[i]];
    }
    strcpy(name, func_80012288(1, levelNumber));
    if (D_800608A4) {
        D_80061030.sector = D_8006C4D8[levelNumber].unk08 & PAGES_SECTOR_MASK;
    }
    level->pagesByNumber = malloc(level->file->pageCount * sizeof(Page *));
    for (i = 0; i < level->file->pageCount; i++) {
        level->pagesByNumber[i] = NOT_OPEN;
    }
    for (i = 0; i < KIND_COUNT; i++) {
        if (D_8005BC98[i].unk08 != NULL) {
            D_8005BC98[i].unk08();
        }
    }
    level->pageCount = PAGE_COUNT;
    for (i = PAGE_COUNT; i >= 0; i--) {
        level->pages[0].data = malloc(i * PAGE_SIZE);
        if (level->pages[0].data != NULL) {
            break;
        }
    }
    level->pageCount = i;
    allocated = 0;
    for (i = 0; i < level->pageCount; i++) {
        allocated++;
        level->pages[i].kind = PAGE_MEMORY;
        level->pages[i].data = level->pages[0].data + i * PAGE_SIZE;
        level->pages[i].index = i;
        level->pages[i].users = 0;
        level->pages[i].state = STATE_FREE;
    }
    level->requestCount = REQUEST_COUNT;
    for (i = 0; i < level->requestCount; i++) {
        level->requests[i].state = STATE_FREE;
        level->requests[i].kind = PAGE_REQUEST;
        level->requests[i].data = NULL;
        level->requests[i].users = 0;
    }
    printf("%d p l%c\n", allocated, func_80012224(levelNumber));
    for (i = 0; i < TEXTURE_PAGE_COUNT; i++) {
        D_80060D70[i].kind = PAGE_TEXTURE;
        column = i % TEXTURE_ROW_PAGES;
        row = i / TEXTURE_ROW_PAGES;
        position = column << 2;
        if (i >= 8) {
            position |= 0x10;
        }
        clut = column << 8 | row << 17;
        D_80060D70[i].unk1C = (row & 1 ? clut | 0x80 : clut) | position | 0x80000002;
        if (i < 8) {
            D_80060D70[i].state = STATE_UNAVAILABLE;
        } else if (IS_LOADED(&D_80060D70[i])) {
            place = func_80014B50(D_80060D70[i].name);
            if (!IS_ERROR(place) && D_80060D70[i].name != func_800120AC("Cr30T")) {
                D_80060D70[i].state = STATE_LOADED;
                D_80060D70[i].number = (s32)place->entry;
                D_80060D70[i].place = place;
                D_80060D70[i].users = 0;
                D_80060D70[i].temporaryUsers = 0;
                D_80061030.pagesByNumber[D_80060D70[i].number >> 1] = &D_80060D70[i];
                place->entry = (Entry *)D_80060D70[i].unk1C;
            } else {
                D_80060D70[i].state = STATE_LEFT_OVER;
                D_80060D70[i].users = 0;
                D_80060D70[i].temporaryUsers = 0;
            }
        } else {
            D_80060D70[i].state = STATE_FREE;
        }
    }
    pageSize = PAGE_SIZE;
    count = -1;
    instrumentSize = func_800122E4(level, KIND_INST) * SOUND_PAGE_SIZE - 0x1110;
    switch (levelNumber) {
    case 41:
    case 42:
    case 58:
    case 59:
        pageSize = PAGE_SIZE;
        count = 2;
        break;
    case 40:
        pageSize = PAGE_SIZE;
        count = 3;
        break;
    case 60:
        count = 1;
        break;
    case 3:
    case 4:
    case 5:
    case 7:
        pageSize = PAGE_SIZE / 2;
        count = 2;
        break;
    }
    func_80015230(level, 0, instrumentSize, pageSize, count);
    for (i = 0; i < KIND_COUNT; i++) {
        if (D_8005BC98[i].unk0C != NULL) {
            D_8005BC98[i].unk0C();
        }
    }
    return (s32)SUCCESS;
}

s32 func_80015110(Level *level) {
    s32 i;

    if (level->unk000 != 1) {
        return (s32)SUCCESS;
    }
    if (D_800608A4 && D_80061030.unkA2C != NULL) {
        func_80013000(1);
    }
    if (D_80061030.unkA34 != NULL) {
        SpuIsTransferCompleted(SPU_TRANSFER_WAIT);
    }
    func_800351EC();
    func_80033238();
    for (i = 0; i < KIND_COUNT; i++) {
        if (D_8005BC98[i].unk18 != NULL) {
            D_8005BC98[i].unk18();
        }
    }
    for (i = 0; i < level->pageCount; i++) {
        func_80015468(level, i);
    }
    free(level->pages[0].data);
    free(level->pagesByNumber);
    free(level->file);
    level->unk000 = 0;
    return (s32)SUCCESS;
}

void func_80015230(Level *level, s32 top, s32 instrumentSize, s32 pageSize, s32 count) {
    s32 address = SPU_SIZE - top;
    s32 instrumentPages = (instrumentSize + SOUND_PAGE_SIZE - 1) / SOUND_PAGE_SIZE;
    s32 start;
    s32 i;

    for (i = instrumentPages - 1; i >= 0; i--) {
        D_80060BB8[i].index = i;
        D_80060BB8[i].state = STATE_FREE;
        D_80060BB8[i].kind = PAGE_SOUND_4;
        if (i == instrumentPages - 1) {
            address -= (instrumentSize % SOUND_PAGE_SIZE + SPU_BLOCK - 1) / SPU_BLOCK * SPU_BLOCK;
        } else {
            address -= SOUND_PAGE_SIZE;
        }
        D_80060BB8[i].unk1C = address;
    }
    D_80061030.unkA30 = address;
    start = address;
    for (i = instrumentPages; i < instrumentPages + (count < 0 ? -count : count); i++) {
        D_80060BB8[i].index = i;
        D_80060BB8[i].state = STATE_FREE;
        D_80060BB8[i].kind = PAGE_SOUND_5;
        D_80060BB8[i].name = NAME_NONE;
        address -= pageSize;
        D_80060BB8[i].unk1C = address;
    }
    if (count < 0) {
        address = start;
    }
    for (; i < SOUND_PAGE_COUNT; i++) {
        D_80060BB8[i].index = i;
        D_80060BB8[i].kind = PAGE_SOUND_3;
        if (address - PAGE_SIZE < 0x1010) {
            D_80060BB8[i].state = STATE_UNAVAILABLE;
        } else {
            address -= PAGE_SIZE;
            D_80060BB8[i].state = STATE_FREE;
            D_80060BB8[i].unk1C = address;
        }
    }
}

Page *func_80015414(u32 name) {
    Page *page;
    s32 i;

    page = D_80060BB8;
    for (i = SOUND_PAGE_COUNT - 1; i >= 0; page++, i--) {
        if (page->kind == PAGE_SOUND_5 && page->name == name) {
            return page;
        }
    }
    return NULL;
}

void func_80015468(Level *level, s32 index) {
    if (level->pages[index].state != 0) {
        level->pages[index].state = 0;
    }
}
