#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"

#define EVENT_REMOVING 0x1A00

#define STATE_NONE 0xFF
#define STATE_IS_EVENT 0x8000

#define ONE 0x1000
#define FRACTION_BITS 12

#define VRAM_WIDTH 1024
#define VRAM_HEIGHT 512

#define FILL_LENGTH 3
#define FILL_CODE 2

#define TO_VRAM 1
#define IMAGE_ALIGNMENT 16
#define TEXTURE_PIXELS 1
#define TEXTURE_PALETTE 2

#define CHUNK_MEMORY 0x1A40
#define PRIMITIVE_MEMORY_SMALL 0x16400
#define PRIMITIVE_MEMORY_MEDIUM 0x18000
#define PRIMITIVE_MEMORY_LARGE 0x1E400

#define TEXTURE_LOADED 0x200
#define PAGES_OF_ENTRY 8
#define TEXTURE_PAGE(texture) ((texture)->page >> 10)

typedef struct {
    s32 count;
    struct {
        u8 data[36];
        s32 unk24;
        s32 unk28;
        s32 unk2C;
        s32 unk30;
        s32 unk34;
        u8 unk38[0x10];
        s32 unk48;
        u8 unk4C;
        u8 unk4D;
    } controllers[2];
} Struct80065BC8;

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
    u8 u0;
    u8 v0;
    u16 palette;
    u8 u1;
    u8 v1;
    u16 page;
    u8 u2;
    u8 v2;
    u8 u3;
    u8 v3;
} Texture;

/* first item of KIND_TGEO */
typedef struct {
    u8 unk00[0xC];
    EntryReference pages[PAGES_OF_ENTRY];
    u8 unk2C[8];
    s32 textureCount;
    u8 unk38[8];
    s32 pageCount;
} ModelHeader;

/* first item of KIND_WGEO */
typedef struct {
    u8 unk00[0x1C];
    s32 textureCount;
    u8 unk20[8];
    s32 pageCount;
    EntryReference pages[PAGES_OF_ENTRY];
} SceneryHeader;

typedef struct {
    u32 value;
    Object *object;
    s32 unk8;
} Struct80067A38;

typedef struct {
    u32 programs;
    Object *object;
    Object *found;
    s32 distance;
    s32 event;
} NearestSearch;

/* fifth item of KIND_GOOL */
typedef struct {
    u32 blocked;
    u8 unk04[0xC];
} ProgramState;

extern u8 D_8005F408;
extern s32 D_8006087C;
extern s32 D_800608A4;
extern s32 D_80060ABC;
extern Struct80065BC8 D_80065BC8;
extern MATRIX D_80065C70;
extern Struct80067A38 D_80067A38[86];

s32 D_800608E8 = 0;
s32 D_80060A8C;
Object *D_80060A90;
s32 D_80060A94;

Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
void func_800165F8(DrawBuffer *buffer);
void func_8001660C(DrawBuffer *buffer);
s32 func_80017C88(void);
s32 func_80018088(Entry *entry, s32 load, u32 name, s32 textureCount, Texture *textures, s32 pageCount,
                   EntryReference *pages);
void func_8001832C(s32 kind, void *header, s32 index, RECT *rect);
void func_80018DA8(Transform *transform);
Entry *func_80019090(Texture *texture, EntryReference *pages);
s32 func_8001A5C8(Object *object, s32 program, s32 kind, s32 count, s32 *arguments, s32 unknown);
s32 func_8001A844(Object *object, s32 notify);
s32 func_8001AA78(Object *object, s32 unknown);
void func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8001E42C(Object *object, s32 state, s32 count, s32 *arguments);
s32 func_80031A54(Vector *a, Vector *b);
u32 *func_80032710(void *properties, s32 id, s32 position, s32 unknown, s32 *count, s32 unknown2, s32 *unknown3,
                   s32 unknown4, Property **property);
void func_800334D0(Object *object);
void func_8003AC44(u32 *ordering, s32 count);
void func_80048E68(void);
void func_80048E88(void);
void func_8004A748(u8 *first, u8 *second);
void func_8004C600(s32 mode);
void func_8004C8AC(RECT *rect, void *image);
void func_8004C90C(RECT *rect, void *image);
void func_8004CB98(Fill *fill);
void func_8004CC64(DRAWENV *drawing);
void func_8004F284(Fill *fill);
void func_8004F704(s32 x, s32 y);
void func_8004F724(s32 distance);
s32 func_8007170C(void);

s32 func_8001549C(void) {
    return D_8005F408;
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
        D_80065BC8.controllers[i].unk2C = 0;
        D_80065BC8.controllers[i].unk28 = 0;
        D_80065BC8.controllers[i].unk24 = 0;
        if (i == 0) {
            func_8004A748(D_80065BC8.controllers[0].data, D_80065BC8.controllers[1].data);
            func_80048E68();
        }
        D_80065BC8.controllers[i].unk4C = 0;
        D_80065BC8.controllers[i].unk4D = 0;
        D_80065BC8.controllers[i].unk48 = 1;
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
    s32 i;

    func_800165F8(D_80061A78.current);
    func_8004C600(0);
    free(D_80061A78.buffers[0].chunkMemory);
    for (i = 0; i < D_80061A78.count; i++) {
        free(D_80061A78.buffers[i].memory);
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

void func_80016CE4(s32 x, s32 y, s32 width, s32 height, s32 red, s32 green, s32 blue) {
    Fill *fill = (Fill *)D_80061A78.current->free;

    D_80061A78.current->free += sizeof(Fill);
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

void func_80017AC8(void) {
}

void func_80017AD0(void) {
    D_800608E8++;
}

s32 func_80017C88(void) {
    StopCARD();
    return 0;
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
                break;
            }
        }
        if (i < 0) {
            return DONE;
        }
    }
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
        entry = level->file->places[i].entry;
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
        letter = text[i];
        if (letter == '\0') {
            break;
        }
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
    Transform *transform;

    D_80065C70.t[0] = D_80065C70.t[1] = D_80065C70.t[2] = 0;
    D_80065C90.unk0C4 = 288;
    func_8004F724(D_80065C90.unk0C4);
    func_8004F704(0, 0);
    transform = &D_80065C90.transform;
    func_80018DA8(transform);
    transform->position.x = 0;
    transform->position.y = 0;
    transform->position.z = 0x1F400;
    transform->rotation.x = 0;
    transform->rotation.y = 0;
    transform->rotation.z = 0;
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
    u32 status;
    u32 blocked;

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
            status = object->statusC;
            if ((search->event == 0x300 && !(object->unk108 >= 2 && object->unk108 <= 4) && !(status & 2))
                || (search->event == 0xA00 && !(object->stateFlags & 0x200))
                || (search->event == 0x1D00 && !(object->stateFlags & 0x800000))) {
                state = 0xFE;
            } else {
                return 0;
            }
        } else {
            if (!(state & STATE_IS_EVENT)) {
                blocked = ((ProgramState *)program->items[4])[state].blocked;
                status = object->statusC;
                if (blocked & (object->unk108 >= 2 && object->unk108 <= 4 ? status | 0x402 : status)) {
                    return 0;
                }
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
                    func_8001AA78(found, 0);
                    goto retry;
                }
            }
        }
    }
    if (object) {
        func_8001962C(object, parent);
        object->unk004 = 3;
        result = func_8001A5C8(object, program, kind, count, arguments, 0);
        memset(&object->colors, 0, sizeof(object->colors));
        if (IS_ERROR(result)) {
            return (Object *)result;
        }
        return object;
    }
    return NO_FREE_OBJECT;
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
        D_8006B688[object->id >> 8] &= ~1;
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
