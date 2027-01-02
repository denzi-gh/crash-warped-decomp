#include "graphics.h"
#include "level.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"

#define ONE 0x1000
#define FRACTION_BITS 12

#define FILL_LENGTH 3
#define FILL_CODE 2

#define CHUNK_MEMORY 0x1A40

#define NO_MODEL ((Entry *)-14)
#define NOT_NEARER -28

#define SCALE_SHIFT(object) (ABS((object)->transform.scale.x) / 27279)
#define IS_ENTRY_ADDRESS(pointer) (((u32)(pointer) & 0xFF800003) == 0x80000000)
#define PACK_VECTOR(x, y) ((y) << 16 | ((x) & 0xFFFF))
#define PACK_COLOR(color) ((color).red << 20 | (color).green << 12 | (color).blue << 4)
#define SET_COLOR(request, colors)                         \
    if ((colors)->unk06) {                                 \
        (request).color = PACK_COLOR((colors)->colors[3]); \
        (request).flags = (colors)->unk06;                 \
    } else {                                               \
        (request).flags = 0;                               \
    }

#define TURNED(row, first, second, third) (((first) * (row).x + (second) * (row).y + (third) * (row).z) >> 18)
#define TURN(object, first, second, third)                                \
    {                                                                     \
        s32 turnedX = TURNED((object)->unk090, first, second, third);     \
        s32 turnedY = TURNED((object)->unk09C, first, second, third);     \
        s32 turnedZ = TURNED((object)->velocity, first, second, third);   \
                                                                          \
        first = turnedX;                                                  \
        second = turnedY;                                                 \
        third = turnedZ;                                                  \
    }

#define NORMALIZE(first, second, third, length)                                 \
    {                                                                           \
        length = (first) * (first) + (second) * (second) + (third) * (third);   \
        if (length == 0) {                                                      \
            first = 0;                                                          \
            second = 0;                                                         \
            third = 0;                                                          \
        } else {                                                                \
            length = func_8003D9DC(length);                                     \
            first = ((first) << FRACTION_BITS) / length;                        \
            second = ((second) << FRACTION_BITS) / length;                      \
            third = ((third) << FRACTION_BITS) / length;                        \
        }                                                                       \
    }

typedef struct {
    s32 unk00;
    EntryReference pages;
    Glyph glyphs[1];
} Font;

typedef struct {
    u32 tag;
    u32 code[15];
} DR_ENV;

typedef struct {
    Vector unk00;
    s32 unk0C;
    s32 unk10;
    s32 unk14;
    s32 unk18;
} ObjectUnk134;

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
    DrawRequest request;
    Sprite *sprite;
    s32 shift;
} SpriteRequest;

typedef struct {
    DrawRequest request;
    SpritesAnimation *animation;
    s32 shift;
    s32 frame;
} SpritesRequest;

extern Object *D_80060A90;
extern s32 D_8006AEB8;
extern RECT D_8006AEC8[2];

s32 func_8001440C(EntryReference *reference, s32 users);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
void func_8001832C(s32 kind, SpriteAnimation *animation, s32 index, RECT *rect);
Entry *func_80019090(Texture *texture, EntryReference *pages);
void func_800192F8(Object *object, Glyph *glyph, s32 depth, Entry *page, Box *area, u32 *ordering, s32 isShaded,
                   s32 isBehind);
s32 func_8001DB38(Object *sender, Object *receiver, s32 event, s32 count, s32 *arguments);
s32 func_8003191C(Box *a, Box *b);
s32 func_80031A54(Vector *a, Vector *b);
s32 func_8003C2F0(s32 angle);
s32 func_8003C364(s32 angle);
s32 func_8003C3D0(Vector *position, Transform *camera, s32 unknown, s32 shift, MATRIX *matrix, s32 distance,
                  s32 unknown2, s32 unknown3);
s32 func_8003D9DC(u32 value); /* square root */
void func_8003F3AC(ModelRequest *request, DrawBuffer *buffer, Struct800676B0 *unknown);
void func_8004D464(DR_ENV *primitive, DRAWENV *drawing);
void func_8004F6E4(s32 *x, s32 *y);
void func_8004F704(s32 x, s32 y);
void func_8004F724(s32 distance);
int atoi(const char *text);

void (*D_8005C1B0[16])(ObjectBody *body, Vector *rotation, Vector *scale, u8 *model) = {
    NULL,
    NULL,
    D_8003E754,
    D_8003F044,
    D_8003D470,
    D_8003D470,
    D_8003D470,
    D_8003D470,
    D_8003F044,
    D_8003F044,
    D_8003F044,
    D_8003D470,
    D_8003D470,
    func_80040C20,
    func_80040C20,
    D_8003F044
};

DrawFunction *D_8005C1F0[16] = {
    NULL,
    NULL,
    D_8003D030,
    func_8003D054,
    func_8003D078,
    D_8003D09C,
    D_8003E67C,
    D_8003D0C0,
    D_8003CFA8,
    D_8003CFFC,
    func_8003CE70,
    D_8003D3AC,
    D_8003EBE0,
    D_8003E67C,
    D_8003D3AC,
    D_8003EC34
};

DrawFunction *D_8005C230[8] = {
    D_8003E078,
    D_8003D0E4,
    D_8003E078,
    D_8003E040,
    D_8003E040,
    D_8003FC40,
    D_8003E078,
    D_8003E078
};

DrawFunction *D_8005C250[8] = {
    D_80040AB8,
    D_8003FA9C,
    D_8003EA9C,
    D_8003DA9C,
    D_8003E8C8,
    D_8003FC18,
    D_80040A9C,
    func_8003CB24
};

DrawFunction *D_8005C270[34] = {
    NULL,
    NULL,
    D_8003E3AC,
    D_8003E3AC,
    D_8003D524,
    D_8003D524,
    D_8003FC50,
    D_8003F2FC,
    D_8003FC50,
    D_8003F2FC,
    D_8003E6D0,
    D_8003D788,
    D_8003E6D0,
    D_8003D788,
    D_8003D954,
    D_8003D80C,
    D_8003D954,
    D_8003D80C,
    D_8003F36C,
    D_8003D748,
    D_8003F36C,
    D_8003D748,
    D_80040BBC,
    D_8003E39C,
    D_80040BBC,
    D_8003E39C,
    D_8003DA2C,
    D_8003D8F8,
    D_8003DA2C,
    D_8003D8F8,
    D_8003D32C,
    D_8003D36C,
    D_8003D32C,
    D_8003D36C
};

DrawFunction *D_8005C2F8[34] = {
    D_8003F518,
    D_8003F518,
    D_8003F518,
    D_8003E370,
    D_8003F518,
    D_8003E370,
    D_8003F518,
    D_8003F518,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370,
    D_8003FA80,
    D_8003FA80,
    D_8003E370,
    D_8003E370
};

s32 D_80060920 = 0;
ModelRequest *D_80060A98;
ModelRequest *D_80060A9C;

s32 func_8001B524(Object *object, Frame **first, Frame **second);

static inline void scale_box(Object *object, Box *box, Vector *scale) {
    object->body->box.min.x = (box->min.x >> 8) * scale->x >> 4;
    object->body->box.min.y = (box->min.y >> 8) * scale->y >> 4;
    object->body->box.min.z = (box->min.z >> 8) * scale->z >> 4;
    object->body->box.max.x = (box->max.x >> 8) * scale->x >> 4;
    object->body->box.max.y = (box->max.y >> 8) * scale->y >> 4;
    object->body->box.max.z = (box->max.z >> 8) * scale->z >> 4;
}

void func_8001B0BC(Object *object, Vector *scale) {
    ModelAnimation *animation = object->animation;
    EntryReference *reference;
    Entry *model;
    Frame *frame;
    Box box;
    s32 scaleX;

    object->body->pose.model = NULL;
    if (!animation) {
        return;
    }
    if (animation->kind != ANIMATION_TEXT) {
        reference = animation->kind == ANIMATION_MODEL ? &animation->frames : &((SpriteAnimation *)animation)->pages;
        if (!IS_ENTRY_ADDRESS(reference)) {
            return;
        }
        model = func_800142B4(reference, OPEN_AND_WAIT, 0);
        object->body->pose.model = model;
        if (IS_ERROR(model)) {
            object->body->pose.model = NULL;
            return;
        }
    }
    if (((ModelAnimation *)object->animation)->kind == ANIMATION_MODEL) {
        object->body->pose.frameNumber =
            func_8001B524(object, &object->body->pose.frames[0], &object->body->pose.frames[1]);
        frame = object->body->pose.frames[0];
        object->body->pose.model = func_800142B4(&animation->model, OPEN_AND_WAIT, 0);
        if (object == D_80060A90) {
            scaleX = scale->x;
            if (scaleX < 0) {
                scale->x = -scaleX;
            }
            box.min.x = frame->boxes[0].position.x + frame->boxes[0].box.min.x;
            box.min.y = frame->boxes[0].position.y + frame->boxes[0].box.min.y;
            box.min.z = frame->boxes[0].position.z + frame->boxes[0].box.min.z;
            box.max.x = frame->boxes[0].position.x + frame->boxes[0].box.max.x;
            box.max.y = frame->boxes[0].position.y + frame->boxes[0].box.max.y;
            box.max.z = frame->boxes[0].position.z + frame->boxes[0].box.max.z;
            scale_box(object, &box, scale);
            scale->x = scaleX;
        }
    } else {
        object->body->pose.model = NO_MODEL;
    }
}

s32 func_8001B328(Object *object, Box *box, Object *other, Box *otherBox) {
    Object *collider = object->collider;
    Box inner;
    Box otherInner;

    if (collider && collider != other) {
        if (other->stateFlags & 0x200) {
            other->collider = object;
            return NOT_NEARER;
        }
        if (func_80031A54(&object->transform.position, &collider->transform.position)
                <= func_80031A54(&object->transform.position, &other->transform.position)
            && !(collider->stateFlags & 0x200)) {
            return NOT_NEARER;
        }
    }
    object->collider = other;
    other->collider = object;
    if (box && otherBox) {
        if (object->unk128) {
            inner.min.x = box->min.x + object->unk128;
            inner.min.y = box->min.y;
            inner.min.z = box->min.z + object->unk128;
            inner.max.x = box->max.x - object->unk128;
            inner.max.y = box->max.y;
            inner.max.z = box->max.z - object->unk128;
            if (func_8003191C(&inner, otherBox)) {
                object->statusA |= 0x1000;
            }
        }
        if (other->unk128) {
            otherInner.min.x = otherBox->min.x + other->unk128;
            otherInner.min.y = otherBox->min.y;
            otherInner.min.z = otherBox->min.z + other->unk128;
            otherInner.max.x = otherBox->max.x - other->unk128;
            otherInner.max.y = otherBox->max.y;
            otherInner.max.z = otherBox->max.z - other->unk128;
            if (func_8003191C(&otherInner, box)) {
                other->statusA |= 0x1000;
            }
        }
    }
    return DONE;
}

s32 func_8001B524(Object *object, Frame **first, Frame **second) {
    ModelAnimation *animation = object->animation;
    Entry *entry = func_800142B4(&animation->frames, OPEN_AND_WAIT, 0);
    s32 isHalved = animation->flags & 1;
    s32 frame = object->animationFrame >> 8;
    s32 index;

    if (!second) {
        *first = (Frame *)entry->items[isHalved ? frame / 2 : frame];
        return frame;
    }
    if (!isHalved) {
        *second = *first = (Frame *)entry->items[frame];
    } else if (frame & 1 && frame + 1 < animation->frameCount) {
        index = frame / 2;
        *first = (Frame *)entry->items[index++];
        *second = (Frame *)entry->items[index];
    } else {
        index = (frame + 1) / 2;
        *second = *first = (Frame *)entry->items[index];
    }
    return frame;
}

void func_8001B630(Object *object, DrawSettings *settings) {
    ModelAnimation *animation = object->animation;

    if (!animation) {
        return;
    }
    switch (animation->kind) {
    case ANIMATION_SPRITE:
    case ANIMATION_SPRITES: {
        s32 mode;

        settings->shift = SCALE_SHIFT(object);
        mode = object->unk120 & 0xFF;
        settings->unk00 = D_8005C1F0[mode];
        if (!settings->unk00) {
            mode = UNK1A20->unk380;
            settings->unk00 = D_8005C1F0[mode];
        }
        D_8005C1B0[mode](object->body, &object->transform.rotation, &object->transform.scale, NULL);
        break;
    }
    case ANIMATION_MODEL: {
        s32 mode;

        mode = object->unk120 & 0xFF;
        settings->unk00 = D_8005C1F0[mode];
        if (!settings->unk00) {
            mode = UNK1A20->unk384;
            settings->unk00 = D_8005C1F0[mode];
        }
        D_8005C1B0[mode](object->body, &object->transform.rotation, &object->transform.scale,
                         object->body->pose.model->items[0]);
        break;
    }
    }
}

static inline void *allocate_request(s32 size) {
    Chunk *chunk = (Chunk *)D_80061A78.current->freeChunk;

    D_80061A78.current->freeChunk += size;
    chunk->next = D_80061A78.current->chunks;
    D_80061A78.current->chunks = chunk;
    return chunk;
}

void func_8001B7A0(Object *object, DrawSettings *settings) {
    ModelAnimation *animation = object->animation;
    s32 frame = object->animationFrame >> 8;
    s32 i;

    if (D_80061A78.current->freeChunk - D_80061A78.current->chunkMemory + 2 * sizeof(ModelRequest) > CHUNK_MEMORY
        && object != D_80060A90) {
        return;
    }
    switch (animation->kind) {
    case ANIMATION_SPRITE: {
        SpriteAnimation *sprite = (SpriteAnimation *)animation;
        s32 shift = settings->shift;
        SpriteRequest *request;
        ObjectUnk020 *colors;
        s32 mode;
        s32 ownMode;

        func_80019090(&sprite->sprites[frame].texture, &sprite->pages);
        request = allocate_request(sizeof(SpriteRequest));
        colors = &object->unk020;
        mode = object->unk120 & 0xFF;
        ownMode = object->unk120 >> 8 & 0xFF;
        if (!ownMode) {
            if (mode == 6 || mode == 13) {
                mode = 4;
            } else {
                mode = UNK1A20->unk37C;
            }
        } else {
            mode = ownMode;
        }
        request->request.body = object->body;
        request->request.unk04 = settings->unk00;
        request->request.unk08 = D_8005C2F8[mode];
        request->request.unk0C = D_8005C270[mode];
        request->request.object = object;
        request->sprite = &sprite->sprites[frame];
        SET_COLOR(request->request, colors);
        request->shift = shift;
        break;
    }
    case ANIMATION_SPRITES: {
        SpritesAnimation *sprites = (SpritesAnimation *)animation;
        s32 shift = settings->shift;
        SpritePart *part = &sprites->parts[frame * sprites->partCount];
        SpritesRequest *request;
        ObjectUnk020 *colors;

        for (i = 0; i < sprites->partCount; part++, i++) {
            func_80019090(&part->sprite.texture, &sprites->pages);
        }
        request = allocate_request(sizeof(SpritesRequest));
        colors = &object->unk020;
        request->request.body = object->body;
        request->request.unk04 = settings->unk00;
        request->request.unk08 = D_8005C2F8[2];
        request->request.unk0C = D_8005C270[2];
        request->request.object = object;
        request->animation = sprites;
        SET_COLOR(request->request, colors);
        request->shift = shift;
        request->frame = frame;
        break;
    }
    case ANIMATION_TEXT: {
        TextRequest *next = D_80061A78.current->unk209C;

        D_80061A78.current->unk209C = (TextRequest *)D_80061A78.current->freeChunk;
        D_80061A78.current->freeChunk += sizeof(TextRequest);
        D_80061A78.current->unk209C->next = next;
        D_80061A78.current->unk209C->object = object;
        break;
    }
    case ANIMATION_MODEL: {
        Frame *first = object->body->pose.frames[0];
        Frame *second = object->body->pose.frames[1];
        ModelRequest *request = allocate_request(sizeof(ModelRequest));
        Entry *model;
        ObjectUnk020 *colors = &object->unk020;
        s32 mode;
        s32 lighting;
        s32 lightX;
        s32 lightY;
        s32 lightZ;
        s32 halfX;
        s32 halfY;
        s32 halfZ;
        s32 length;
        u32 flags;

        model = object->body->pose.model;
        mode = object->unk120 >> 8 & 0xFF;
        request->request.body = object->body;
        request->request.unk04 = settings->unk00;
        request->unk50 = object->unk09C.y;
        request->request.object = object;
        if (object->statusB & 0x100000) {
            request->request.unk18 = object->unk0E4;
        } else {
            request->request.unk18 = D_80068E98.unk19C;
        }
        request->unk24 = object->statusB & 0x40000 ? D_8003E034 : D_8003DEF4;
        if (!mode) {
            mode = UNK1A20->unk36C;
        }
        lighting = object->unk120 >> 16 & 0xFF;
        request->unk28 = D_8005C230[lighting];
        request->unk2C = D_8005C250[lighting];
        switch (lighting) {
        case 6:
            request->unk4C = object->memory[0];
            break;
        case 3:
        case 4:
            lightX = object->unk020.colors[1].red;
            lightY = object->unk020.colors[1].green;
            lightZ = object->unk020.colors[1].blue;
            mode = 6;
            if (lighting == 4) {
                TURN(object, lightX, lightY, lightZ);
            }
            request->unk50 = PACK_VECTOR(lightX, lightY);
            request->unk54 = lightZ;
            if ((object->unk120 & 0xFF) == 10 || (object->unk120 & 0xFF) == 15) {
                halfX = (CAMERA->position.x - object->transform.position.x) >> 8;
                halfY = (CAMERA->position.y - object->transform.position.y) >> 8;
                halfZ = (CAMERA->position.z - object->transform.position.z) >> 8;
                NORMALIZE(halfX, halfY, halfZ, length);
            } else {
                halfX = -0xB50;
                halfY = 0;
                halfZ = 0xB50;
            }
            if (lighting == 4) {
                TURN(object, halfX, halfY, halfZ);
            }
            halfX += lightX;
            halfY += lightY;
            halfY += lightZ;
            NORMALIZE(halfX, halfY, halfZ, length);
            request->unk58 = PACK_VECTOR(halfX, halfY);
            request->unk5C = halfZ;
            break;
        }
        request->unk48 = object->unk118;
        switch (mode) {
        case 14:
        case 30:
            if (!(UNK1A20->unk378 & 0x1000)
                || ((object == D_80060A90 || object->unk0B4 == 0x3001E)
                    && !(UNK1A20->unk378 & 0x2000000))) {
                mode = 6;
                break;
            }
            if (object == D_80060A90
                && object->transform.position.y - (UNK1A20->unk034 >> 4) > 0x64000) {
                mode = 6;
                break;
            }
        case 10:
        case 18:
        case 22:
            if (object->statusB & 0x80000000) {
                ObjectUnk134 *unknown = (ObjectUnk134 *)object->unk134;

                request->unk54 = unknown->unk00.x << 4;
                request->unk58 = unknown->unk00.y;
                request->unk5C = unknown->unk00.z;
                request->unk48 = object->unk118 + unknown->unk14;
                request->unk4C = object->unk118 + unknown->unk18;
                request->unk64 = unknown->unk0C;
                request->unk68 = unknown->unk10;
            } else {
                request->unk54 = UNK1A20->unk034;
                request->unk48 = object->unk118 + UNK1A20->unk370;
                request->unk4C = object->unk118 + UNK1A20->unk374;
                request->unk58 = UNK1A20->unk038;
                request->unk5C = UNK1A20->unk03C;
                request->unk64 = 0;
                request->unk68 = 0;
            }
            break;
        case 26:
            request->unk68 = (s32)&D_8006AEB8;
            request->unk64 = 0;
            break;
        }
        if (first == second) {
            request->request.unk08 = D_8005C2F8[mode];
            request->request.unk0C = D_8005C270[mode];
            request->frames[0] = first;
            request->request.flags = 0x40000000;
        } else {
            request->request.unk08 = D_8005C2F8[mode + 1];
            request->request.unk0C = D_8005C270[mode + 1];
            request->frames[0] = first;
            request->frames[1] = second;
            request->request.flags = 0x60000000;
        }
        if (object->unk0B4 >> 16 == 0x38) {
            request->request.flags |= 0x10000000;
        }
        if (object->statusB & 0x10000000) {
            if (D_80068E98.unk22C && object == D_80068E98.unk22C->parent) {
                D_80060A98 = request;
            }
            if (D_80068E98.unk348 && object == D_80068E98.unk348->parent) {
                D_80060A9C = request;
            }
        }
        request->unk38 = model->items[1];
        request->unk3C = model->items[2];
        request->unk40 = model->items[3];
        request->unk44 = model->items[4];
        request->unk6C = model->items[0];
        if (model->itemCount < 6) {
            request->unk60 = NULL;
        } else {
            request->unk60 = model->items[5];
        }
        if (colors->unk06) {
            request->request.color = PACK_COLOR(colors->colors[3]);
            request->request.flags |= colors->unk06;
        }
        flags = request->request.flags;
        if (object->transform.scale.x < 0) {
            flags |= 0x80000000;
        }
        request->request.flags = flags;
        break;
    }
    }
}

s32 func_8001C3F8(Object *object, char *text, s32 left, Font *font, Entry *page, s32 shift, u32 *ordering) {
    Box area;
    char size[8];
    char distance[8];
    s32 right = 0;
    s32 isShaded = 1;
    s32 width = 400;
    s32 height = 400;
    s32 y = 0;
    s32 i;
    char digit;
    char letter;
    Glyph *glyph;

    area.min.x = left;
    while (*text) {
    nextLetter:
        if (*text == '~') {
        nextCode:
            text++;
            switch (*text++) {
            case 'c':
                isShaded = *text++ == '1';
                if (*text == '~') {
                    goto nextCode;
                }
                break;
            case 'p':
                if (object->stack[-(*text++ - '0' + 2)] == 1) {
                    text++;
                }
                if (!*text) {
                    goto end;
                }
                if (*text == '~') {
                    goto nextCode;
                }
                break;
            case 's': {
                char direction = *text++;

                i = 0;
                while ((digit = *text++) != '~') {
                    size[i++] = digit;
                }
                size[i] = 0;
                if (direction == 'x') {
                    width = atoi(size);
                } else {
                    height = atoi(size);
                }
                if (*text == '~') {
                    goto nextCode;
                }
                break;
            }
            case 'x':
            case 'y': {
                char direction = text[-1];

                i = 0;
                while ((digit = *text++) != '~') {
                    distance[i++] = digit;
                }
                distance[i] = 0;
                if (direction == 'x') {
                    area.min.x += atoi(distance);
                } else {
                    y += atoi(distance);
                }
                if (*text == '~') {
                    goto nextCode;
                }
                break;
            }
            case 'l':
                if (!*text) {
                    goto end;
                }
                y -= font->glyphs[0].height << shift;
                goto nextLetter;
            case '%':
            case 'n':
                if (!*text) {
                    goto end;
                }
                y -= font->glyphs[0].height << shift;
                area.min.x = left;
                goto nextLetter;
            }
        }
        letter = *text;
        if (letter == '\n') {
            y -= font->glyphs[0].height << shift;
            area.min.x = left;
        } else if (letter == '&') {
            break;
        } else {
            glyph = &font->glyphs[letter - ' '];
            area.max.x = area.min.x + (width << shift);
            area.max.y = y + (glyph->height << shift);
            area.min.y = area.max.y - (height << shift);
            if (right < area.max.x) {
                right = area.max.x;
            }
            if (ordering && WORD(glyph->color)) {
                func_80019090(&glyph->texture, &font->pages);
                func_800192F8(object, glyph, object->unk118, page, &area, ordering, isShaded, 0);
            }
            area.min.x += (glyph->width << shift) * width / 400;
        }
        text++;
    }
end:
    return right;
}

void func_8001C824(Object *object, void *animation, s32 number, u32 *ordering, s32 alignment) {
    char line[200];
    char *text;
    char *end;
    Font *font;
    Entry *page;
    s32 shift = SCALE_SHIFT(object);
    s32 left;
    s32 i;

    if (func_8003C3D0(&object->transform.position, CAMERA, (object->unk120 & 0xFF) == 6 || (object->unk120 & 0xFF) == 7,
                      shift, &D_80065C90.unk020, D_80065C90.unk0C4, 0x3C00, !(object->statusB & 0x40000))) {
        TextAnimation *item = animation;
        s32 *data;

        text = item->text;
        for (i = 0; i < number; text++) {
            if (!*text) {
                i++;
            }
        }
        data = (s32 *)object->program->items[5];
        font = (Font *)(data + ((u32)object->unk108 >> 8 ? (u32)object->unk108 >> 8 : item->font));
        page = func_800142B4(&font->pages, OPEN_AND_WAIT, 0);
        sprintf(line, text, object->stack[-2], object->stack[-3], object->stack[-4], object->stack[-5]);
        text = line;
        for (end = text; *end; end++) {
        }
        if (end != text) {
            end--;
            while (end != text && *end == ' ') {
                end--;
            }
            end[1] = 0;
        }
        if (alignment > 0) {
            left = 0;
        } else {
            left = func_8001C3F8(object, text, 0, font, page, shift, NULL);
            if (!alignment) {
                left = -left / 2;
            } else {
                left = -left;
            }
        }
        func_8001C3F8(object, text, left, font, page, shift, ordering);
    }
}

void func_8001CA60(Object *object, s32 unknown) {
    object->unk020.unk04 = 0;
}

s32 func_8001CA68(Object *object, s32 unknown) {
    ObjectUnk020 *colors = &object->unk020;
    ModelAnimation *animation;
    s32 flags;
    s32 cycle;

    switch (object->unk108) {
    case 1:
        break;
    case 6:
        if (D_80068E98.frameCount - object->unk10C >= 16) {
            object->unk108 = 0;
            object->statusB |= 0x80;
        }
        break;
    case 7:
        if (D_80068E98.frameCount - object->unk10C >= 16 || object->statusA & 1) {
            object->unk108 = 0;
            object->statusB |= 0x80;
        }
        break;
    case 4:
        if (D_80068E98.frameCount - object->unk10C > 60) {
            object->unk108 = 0;
        }
        break;
    case 3:
        if (object->unk108 == 3 && D_80068E98.frameCount - object->unk10C > 450) {
            object->unk108 = 0;
        } else if (object->unk108 == 4 && object->collider
                   && ((ProgramHeader *)object->collider->program->items[0])->unk04 == 0x300) {
            s32 argument = 0;

            func_8001DB38(object, object->collider, 0xA00, 1, &argument);
        }
    case 5:
        if (object->unk108 == 5
            && (D_80068E98.frameCount - object->unk10C > 600 || object->stateFlags & 0x2000000)) {
            object->unk108 = 0;
        }
    case 2:
        cycle = (D_80068E98.unk19C % 4) * 1024;
        colors->colors[2].red = 60;
        colors->colors[2].green = 60;
        colors->colors[2].blue = 60;
        colors->unk04 = cycle;
        break;
    default:
        func_8001CA60(object, 1);
        break;
    }
    animation = object->animation;
    if (animation && animation->kind != ANIMATION_TEXT) {
        colors->unk06 = colors->unk02;
        colors->colors[3] = colors->colors[1];
        flags = colors->unk00;
        if (flags) {
            colors->unk06 = flags;
            colors->colors[3] = colors->colors[0];
        }
        flags = colors->unk04;
        if (flags) {
            colors->unk06 = flags;
            colors->colors[3] = colors->colors[2];
        }
    }
    return DONE;
}

void func_8001CD28(Object *object, Object *unknown, s32 index) {
    func_8001832C(1, object->animation, 0, &D_8006AEC8[index]);
    D_80060920 |= 1 << index;
}

void func_8001CD80(Object *camera, Object *object, ModelRequest *request, s32 index) {
    Fill *fill;
    DR_ENV *own;
    DR_ENV *old;
    RECT *rect = &D_8006AEC8[index];
    DRAWENV drawing;
    MATRIX view;
    MATRIX turn;
    s32 offsetX;
    s32 offsetY;
    s16 sine;
    s16 cosine;
    u32 status;

    fill = allocate(sizeof(Fill));
    own = allocate(sizeof(DR_ENV));
    old = allocate(sizeof(DR_ENV));
    if (!request || !camera || !camera->animation || !object || !object->animation
        || ((ModelAnimation *)object->animation)->kind != ANIMATION_MODEL || camera->statusB & 0x100) {
        return;
    }
    if (!(D_80060920 >> index & 1)) {
        func_8001CD28(camera, object, index);
    }
    func_8004D464(old, &D_80061A78.current->drawing);
    AddPrim(D_80061A78.current->ordering, old);
    sine = func_8003C2F0(0x400);
    cosine = func_8003C364(0x400);
    view.m[0][0] = ONE;
    view.m[0][1] = 0;
    view.m[0][2] = 0;
    view.m[1][0] = 0;
    view.m[1][1] = cosine;
    view.m[1][2] = -sine;
    view.m[2][0] = 0;
    view.m[2][1] = sine;
    view.m[2][2] = cosine;
    sine = func_8003C2F0(-camera->transform.rotation.y);
    cosine = func_8003C364(-camera->transform.rotation.y);
    turn.m[0][0] = cosine;
    turn.m[0][1] = 0;
    turn.m[0][2] = sine;
    turn.m[1][0] = 0;
    turn.m[1][1] = ONE;
    turn.m[1][2] = 0;
    turn.m[2][0] = -sine;
    turn.m[2][1] = 0;
    turn.m[2][2] = cosine;
    MulMatrix(&view, &turn);
    view.t[0] = camera->transform.position.x >> 8;
    if (object->stateFlags & 0x10) {
        view.t[1] = (camera->transform.position.y - 0x258000) >> 8;
    } else {
        view.t[1] = (camera->transform.position.y - 0x1A9000) >> 8;
    }
    view.t[2] = camera->transform.position.z >> 8;
    func_8004F6E4(&offsetX, &offsetY);
    func_8004F704(rect->w / 2, rect->h / 2);
    func_8004F724(491);
    UNK1A20->unk00C = &view;
    status = object->statusA;
    request->request.chunk.next = NULL;
    request->unk28 = D_8005C230[5];
    request->unk2C = D_8005C250[5];
    if (request->request.flags & 0x20000000) {
        request->request.unk08 = D_8005C2F8[7];
        request->request.unk0C = D_8005C270[7];
    } else {
        request->request.unk08 = D_8005C2F8[6];
        request->request.unk0C = D_8005C270[6];
    }
    request->request.flags |= 0x10000000;
    func_8003F3AC(request, D_80061A78.current, UNK1A20);
    func_8004F724(D_80065C90.unk0C4);
    func_8004F704(offsetX, offsetY);
    object->statusA = status;
    fill->length = FILL_LENGTH;
    fill->code = FILL_CODE;
    fill->red = 0;
    fill->green = 0;
    fill->blue = 0;
    fill->width = rect->w;
    fill->height = rect->h;
    fill->x = rect->x;
    fill->y = rect->y;
    AddPrim(D_80061A78.current->ordering, fill);
    SetDefDrawEnv(&drawing, rect->x, rect->y, rect->w, rect->h);
    drawing.dfe = 0;
    func_8004D464(own, &drawing);
    AddPrim(D_80061A78.current->ordering, own);
}
