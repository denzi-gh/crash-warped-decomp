#include "common.h"
#include "graphics.h"
#include "memory_card.h"
#include "objects.h"
#include "pages.h"
#include "psyq.h"
#include "timer.h"
#include "video.h"

#define CHECKSUM_START 0x12345678

#define GAME_CODE "BASCUS-94244"
#define GAME_CODE_LENGTH 12
#define TITLE_COLUMNS 32
#define TRIES 3
#define WRITE_COUNT 1

#define VIDEO_COUNT 4
#define VIDEO_SIZE (64 * 64 + VIDEO_COLORS * sizeof(u16))
#define VIDEO_COLORS 256
#define VIDEO_ALIGNMENT 16
#define ALIGN(size) (((size) + VIDEO_ALIGNMENT - 1) & -VIDEO_ALIGNMENT)

#define IMAGE_CHANGED 0x100
#define PALETTE_CHANGED 0x200

#define WINDOW_SIZE 0x1000
#define MASK_BITS 8

#define CODED_LETTER_COUNT 38

#define STACK_START 0x801FFF00

#define TIME(record) ((record)->time[0] + ((record)->time[1] << 8) + ((record)->time[2] << 16))

enum {
    ITEM_HEADER,
    ITEM_PALETTE,
    ITEM_FRAME
};

enum {
    PACKING_NONE = 1,
    PACKING_RUNS = 2,
    PACKING_WINDOW = 3
};

/* two highest bits: kind */
typedef struct {
    u8 control;
    u8 widthHigh;
    u8 widthLow;
    u8 depth; /* and height */
    u8 heightLow;
} VideoHeader;

typedef struct {
    u8 control;
    u8 unk01[3];
    u8 colors[1];
} VideoPalette;

typedef struct {
    u8 control;
    u8 image[1];
} VideoFrame;

typedef struct {
    u8 control;
    u8 maskControl;
    u8 maskOffsetHigh;
    u8 maskOffsetLow;
    u8 pixels[1];
} MaskedFrame;

typedef struct {
    u8 window[WINDOW_SIZE];
    u8 pixels[0x1000];
    u8 mask[0x200];
    u32 converted[0x800];
} VideoBuffers;

typedef struct {
    s32 count;
    Video *videos;
    u8 *memory;
    u32 freeSize;
    u8 *free;
    u8 *pixels;
    u8 *mask;
    u8 *window;
    u32 *converted;
    Video *current;
} VideoMemory;

typedef struct {
    char magic[2];
    u8 type;
    u8 blockCount;
    u8 title[TITLE_LENGTH];
    u8 unk44[0x1C];
    u16 palette[16];
} CardHeader;

typedef struct {
    s32 *file;
    s32 block;
    s32 *isCreated;
    s32 *isWritten;
    char *path;
} CardAccess;

typedef struct {
    u8 letter;
    u8 code;
} CodedLetter;

extern MemoryCard *D_80060908;
extern s32 D_8006090C;
extern char D_8005C014[PLAYER_NAME_LENGTH];
extern s32 D_80060ABC;
extern CodedLetter D_8005C028[CODED_LETTER_COUNT];
extern s32 D_80060A68;
extern s32 D_80060A6C;
extern s32 D_80060A70;
extern s32 D_80060A74;
extern s32 D_80060A78;
extern s32 D_80060A7C;
extern s32 D_80060A80;
extern s32 D_80060A84;

u32 D_800721E8 = -1;
s32 D_800721EC = -1;
VideoMemory D_800721F0 = {0};
s32 D_80072218 = 0;
s32 D_8007221C = 0;
s32 D_80072220 = 0;

s32 func_8006ECF4(Video *video, s32 position);
s32 func_8006EDCC(Video *video);
s32 func_8006EE04(Video *video, s32 count);
s32 func_8006EED0(Video *video, u8 *item);
u8 *func_8006F038(u8 *source, u8 *destination, s32 packing, s32 *size, s32 inPlace, u8 *window);
void func_8006F118(u8 *source, u8 *mask, u8 *destination, s32 count, s32 inColumns, s32 width, s32 height);
Video *func_8006F3C4(s32 width, s32 height, s32 depth, s32 isFullScreen);
void func_8006F59C(Video *video);
s32 func_8006F7E0(u8 *source, u8 *destination);
s32 func_8006F8A8(u8 *source, u8 *destination, u8 *window);
void func_8006FAE0(void);
s32 func_8006FC20(void);
void func_8006FCAC(void);
void func_8006FFF0(void);
void func_8007060C(CardHeader *header);
void func_80070760(u8 *text, s32 length);
void func_800708C0(s32 state);
void func_80070E80(void);
void func_80070EFC(void);
void func_80070F04(void);
s32 func_80070F0C(s32 limit);
s32 func_80070F28(void);
s32 func_80070F50(void);
void func_8007101C(void);
s32 func_80071074(void);
s32 func_8007110C(void);
void func_8007113C(void);
s32 func_80071194(char *device, DIRENTRY *directory);
void func_8007121C(DIRENTRY *directory, s32 count);
void func_8007134C(void);
s32 func_800713DC(char *name);
void func_80071408(s32 *file);
void func_80071470(char *text);
s32 func_800714AC(void);
s32 func_80071500(u32 flags);
void func_8007152C(void);
s32 func_80071564(u32 flags);
s32 func_80071590(u32 flags);
s32 func_800715B4(s32 state);
s32 func_80071630(void);
u32 func_80071648(void);
void func_80071660(u32 flags);
s32 func_80071758(s32 channel);
s32 func_80071880(s32 index);
void func_800719D8(void);
void func_80071A64(void);
void func_80071ABC(SaveGame *save, s32 clearAll);
void func_80071B5C(void);
s32 func_80071BD0(void);
void func_80071C54(u32 *data, u32 count, u32 value, s32 flag);
u32 func_80071C5C(u32 *data, u32 count);
void func_80071E14(void);

void func_80013B00(s32 index, s32 reserve);
Entry *func_800142B4(EntryReference *reference, s32 flags, s32 users);
s32 func_8001440C(EntryReference *reference, s32 users);
s32 func_80015110(Level *level);
s32 func_80015658(void);
void func_800185C8(TextItem *item, s32 number, char *text, s32 length, s32 unused);
s32 func_80018820(s32 direction, void *header, s32 index, void *palette, void *pixels, s32 skipsWait);
s32 func_80032160(s32 limit);
void func_8003A928(void *source, void *destination, s32 count);
DIRENTRY *func_80048CA8(char *path, DIRENTRY *entry);
s32 func_80048CC8(char *path);
void func_8004C600(s32 mode);
void func_8004C8AC(RECT *rect, void *image);
void func_8004C96C(RECT *rect, s32 x, s32 y);

void func_8006EB2C(Video *video) {
    RECT rect;
    s32 width;
    s32 height;
    s32 pixelCount;
    s32 end;
    s32 position;
    s32 i;
    u16 *palette;
    u32 *source;
    u32 *destination;
    u32 pixels;

    func_80013B00(8, 1);
    func_80013B00(9, 1);
    func_80013B00(12, 1);
    func_80013B00(13, 1);
    width = video->width;
    height = video->height;
    pixelCount = width * height;
    rect.x = 0;
    rect.y = 256;
    rect.w = width;
    rect.h = height;
    end = video->end;
    palette = video->palette;
    for (position = 0; position < end; position += 0x100) {
        func_8006ECF4(video, position);
        source = (u32 *)video->image;
        destination = video->converted;
        for (i = pixelCount >> 2; i > 0; i--) {
            pixels = *source++;
            *destination++ = palette[pixels >> 8 & 0xFF] << 16 | palette[pixels & 0xFF];
            *destination++ = palette[pixels >> 24] << 16 | palette[pixels >> 16 & 0xFF];
        }
        func_8004C8AC(&rect, video->converted);
        func_8004C600(0);
        rect.y += height;
    }
}

void func_8006EC9C(void) {
    RECT rect;

    if (D_800721F0.current != NULL) {
        rect.x = 0;
        rect.y = 264;
        rect.w = D_800721F0.current->width;
        rect.h = 240;
        func_8004C96C(&rect, D_80061A78.drawn->drawing.clip.x, 0);
    }
}

s32 func_8006ECF4(Video *video, s32 position) {
    s32 changes = 0;
    s32 current = video->position >> 8;
    s32 target;
    s32 count;

    if (current < 0) {
        changes = func_8006EDCC(video);
        current = video->position >> 8;
    }
    target = position >> 8;
    if (target < 0) {
        target = 0;
    }
    if (target >= video->end >> 8) {
        target = (video->end >> 8) - 1;
        position = (video->end >> 8 << 8) - 1;
    }
    count = target - current;
    if (count < 0) {
        changes |= func_8006EDCC(video);
        current = video->position >> 8;
        count = target - current;
    }
    if (count != 0) {
        changes |= func_8006EE04(video, count);
    }
    video->position = position;
    return changes;
}

s32 func_8006EDCC(Video *video) {
    s32 changes;

    video->position = -0x100;
    video->nextItem = 0;
    changes = func_8006EE04(video, 1);
    video->position = 0;
    return changes;
}

s32 func_8006EE04(Video *video, s32 count) {
    s32 changes = 0;
    s32 itemCount = video->entry->itemCount;
    u8 *item;

    while (count > 0 && video->nextItem < itemCount) {
        item = video->entry->items[video->nextItem++];
        changes |= func_8006EED0(video, item);
        if (item[0] >> 6 == ITEM_FRAME) {
            count--;
            video->position += 0x100;
        }
    }
    return changes;
}

s32 func_8006EED0(Video *video, u8 *item) {
    MaskedFrame *frame = (MaskedFrame *)item;
    s32 changes = 0;
    s32 frameKind;
    s32 packing;
    s32 size;
    u8 *mask;
    u8 *pixels;

    switch (item[0] >> 6) {
    case ITEM_PALETTE:
        func_8006F038(((VideoPalette *)item)->colors, (u8 *)video->palette, item[0] & 7, NULL, 0, video->window);
        changes = PALETTE_CHANGED;
        break;
    case ITEM_FRAME:
        frameKind = (item[0] & 0x38) >> 3;
        packing = item[0] & 7;
        switch (frameKind) {
        case 0:
            if (packing != 0) {
                func_8006F038(((VideoFrame *)item)->image, video->image, packing, NULL, 0, video->window);
                changes = IMAGE_CHANGED;
            }
            break;
        case 1:
            mask = func_8006F038(item + (frame->maskOffsetHigh << 8 | frame->maskOffsetLow), video->mask, frame->maskControl & 7, NULL, 1, video->window);
            pixels = func_8006F038(frame->pixels, video->pixels, packing, &size, 1, video->window);
            func_8006F118(pixels, mask, video->image, size, frame->maskControl & 8, video->width, video->height);
            changes = IMAGE_CHANGED;
            break;
        }
        break;
    }
    return changes;
}

u8 *func_8006F038(u8 *source, u8 *destination, s32 packing, s32 *size, s32 inPlace, u8 *window) {
    s32 length;

    switch (packing) {
    case PACKING_NONE:
        length = source[0] << 8 | source[1];
        source += 2;
        if (inPlace) {
            destination = source;
        } else {
            memcpy(destination, source, length);
        }
        break;
    case PACKING_RUNS:
        length = func_8006F7E0(source, destination);
        break;
    case PACKING_WINDOW:
        length = func_8006F8A8(source, destination, window);
        break;
    default:
        length = 0;
        break;
    }
    if (size != NULL) {
        *size = length;
    }
    return destination;
}

void func_8006F118(u8 *source, u8 *mask, u8 *destination, s32 count, s32 inColumns, s32 width, s32 height) {
    s32 x;
    s32 y;
    u8 *column;
    u8 bits;
    u8 bit;

    if (count <= 0) {
        return;
    }
    if (inColumns) {
        width = (width >> 3) - 1;
        for (y = height - 1; y >= 0; y--) {
            column = mask++;
            for (x = width; x >= 0; x--) {
                bits = *column;
                if (bits != 0) {
                    for (bit = 0x80; bit != 0; bit >>= 1) {
                        if (bits & bit) {
                            *destination = *source++;
                            if (--count == 0) {
                                return;
                            }
                        }
                        destination++;
                    }
                } else {
                    destination += MASK_BITS;
                }
                column += height;
            }
        }
    } else {
        while (1) {
            bits = *mask++;
            if (bits == 0) {
                destination += MASK_BITS;
            } else {
                for (bit = 0x80; bit != 0; bit >>= 1) {
                    if (bit & bits) {
                        *destination = *source++;
                        if (--count == 0) {
                            return;
                        }
                    }
                    destination++;
                }
            }
        }
    }
}

void func_8006F21C(Video *video, void *header, s32 index, s32 changes) {
    u8 *image = NULL;
    u16 *palette = NULL;

    if (changes & IMAGE_CHANGED) {
        image = video->image;
    }
    if (changes & PALETTE_CHANGED) {
        palette = video->palette;
    }
    if (palette != NULL || image != NULL) {
        func_80018820(1, header, index, palette, image, 1);
    }
}

Video *func_8006F280(EntryReference *reference) {
    Entry *entry;
    VideoHeader *header;
    u8 *item;
    s32 itemCount;
    s32 frameCount;
    s32 i;
    s32 kind;
    s32 isFullScreen;
    Video *video;

    entry = func_800142B4(reference, 1, 1);
    header = NULL;
    frameCount = 0;
    itemCount = entry->itemCount;
    for (i = 0; i < itemCount; i++) {
        item = entry->items[i];
        kind = item[0] >> 6;
        if (kind == ITEM_HEADER) {
            header = (VideoHeader *)item;
        } else if (kind == ITEM_FRAME) {
            frameCount++;
        }
    }
    if (header != NULL && frameCount != 0) {
        isFullScreen = header->control & 1;
        video = func_8006F3C4(header->widthHigh << 8 | header->widthLow, (header->depth & 0x1F) << 8 | header->heightLow,
                              (header->depth & 0xE0) >> 3, isFullScreen);
        if (video != NULL) {
            video->position = -0x100;
            video->nextItem = 0;
            video->end = frameCount << 8;
            video->reference = *reference;
            video->entry = entry;
            if (isFullScreen) {
                D_800721F0.current = video;
                func_8006EB2C(video);
            }
            return video;
        }
    }
    return NULL;
}

Video *func_8006F3C4(s32 width, s32 height, s32 depth, s32 isFullScreen) {
    s32 stride;
    s32 imageSize;
    s32 paletteSize;
    s32 i;
    u32 size;
    Video *video;

    switch (depth) {
    case 4:
        stride = width >> 1;
        paletteSize = 16 * sizeof(u16);
        break;
    default:
        stride = width;
        paletteSize = VIDEO_COLORS * sizeof(u16);
        break;
    case 16:
        stride = width * 2;
        paletteSize = 0;
        break;
    case 24:
        stride = width * 3;
        paletteSize = 0;
        break;
    }
    imageSize = height * stride;
    video = D_800721F0.videos;
    for (i = 0; ; i++, video++) {
        if (i >= D_800721F0.count) {
            return NULL;
        }
        if (!video->isUsed) {
            break;
        }
    }
    size = ALIGN(imageSize) + ALIGN(paletteSize);
    if (size > D_800721F0.freeSize) {
        return NULL;
    }
    video->isUsed = 1;
    video->size = size;
    video->image = D_800721F0.free;
    video->palette = (u16 *)(video->image + ALIGN(imageSize));
    D_800721F0.free += size;
    D_800721F0.freeSize -= size;
    video->pixels = D_800721F0.pixels;
    video->mask = D_800721F0.mask;
    video->window = D_800721F0.window;
    video->converted = D_800721F0.converted;
    video->width = width;
    video->height = height;
    video->depth = depth;
    video->isFullScreen = isFullScreen;
    video->stride = stride;
    video->imageSize = imageSize;
    video->paletteSize = paletteSize;
    return video;
}

void func_8006F514(Video *video) {
    if (video->isClosed != 1) {
        func_8001440C(&video->reference, 1);
        if (video->isFullScreen) {
            func_80013B00(8, 0);
            func_80013B00(9, 0);
            func_80013B00(12, 0);
            func_80013B00(13, 0);
            D_800721F0.current = NULL;
        }
        func_8006F59C(video);
    }
}

void func_8006F59C(Video *video) {
    s32 i;

    if (video->isUsed) {
        video->isClosed = 1;
        for (i = D_800721F0.count - 1, video = &D_800721F0.videos[i]; i >= 0; i--, video--) {
            if (video->isUsed == 1) {
                if (video->isClosed != 1) {
                    break;
                }
                video->isUsed = 0;
                video->isClosed = 0;
                D_800721F0.free -= video->size;
                D_800721F0.freeSize += video->size;
            }
        }
    }
}

s32 func_8006F64C(void) {
    Video *videos;
    VideoBuffers *buffers;
    u8 *memory;
    s32 i;
    u32 size;
    u32 offset;

    D_800721F0.count = 0;
    D_800721F0.memory = NULL;
    D_800721F0.videos = NULL;
    D_800721F0.current = NULL;
    if (D_80060ABC == 2 || D_80060ABC == 60) {
        D_800721F0.count = VIDEO_COUNT;
        videos = malloc(VIDEO_COUNT * sizeof(Video));
        D_800721F0.videos = videos;
        if (videos != NULL) {
            for (i = 0; i < D_800721F0.count; i++) {
                videos[i].isUsed = 0;
                videos[i].isClosed = 0;
            }
            size = D_800721F0.count * VIDEO_SIZE + sizeof(VideoBuffers) + VIDEO_ALIGNMENT;
            memory = malloc(size);
            D_800721F0.memory = memory;
            if (memory != NULL) {
                offset = (u32)memory & (VIDEO_ALIGNMENT - 1);
                if (offset != 0) {
                    offset = VIDEO_ALIGNMENT - offset;
                }
                D_800721F0.free = memory + offset;
                D_800721F0.freeSize = size - offset;
                buffers = (VideoBuffers *)D_800721F0.free;
                D_800721F0.window = buffers->window;
                D_800721F0.pixels = buffers->pixels;
                D_800721F0.mask = buffers->mask;
                D_800721F0.converted = buffers->converted;
                D_800721F0.free += sizeof(VideoBuffers);
                D_800721F0.freeSize -= sizeof(VideoBuffers);
            } else {
                return NO_MEMORY;
            }
        } else {
            return NO_MEMORY;
        }
    }
    return (s32)SUCCESS;
}

s32 func_8006F780(void) {
    D_800721F0.count = 0;
    if (D_800721F0.memory != NULL) {
        free(D_800721F0.memory);
        D_800721F0.memory = NULL;
    }
    if (D_800721F0.videos != NULL) {
        free(D_800721F0.videos);
        D_800721F0.videos = NULL;
    }
    return (s32)SUCCESS;
}

s32 func_8006F7E0(u8 *source, u8 *destination) {
    u8 *start = destination;
    s32 control;
    u32 count;
    u8 value;
    u8 high;
    u8 low;

    while (1) {
        value = *source++;
        control = (s8)value;
        if (control >= 0) {
            if (control > 0) {
                count = control + 1;
            } else {
                high = *source++;
                low = *source++;
                count = high << 8 | low;
                if (count == 0) {
                    return destination - start;
                }
            }
            value = *source++;
            while (count--) {
                *destination++ = value;
            }
        } else {
            if (control != -128) {
                count = -control;
            } else {
                high = *source++;
                low = *source++;
                count = high << 8 | low;
            }
            while (count--) {
                *destination++ = *source++;
            }
        }
    }
}

s32 func_8006F8A8(u8 *source, u8 *destination, u8 *window) {
    u8 *start = destination;
    u8 *data;
    s32 offset;
    s32 position;
    s32 from;
    u16 count;
    u8 flags;
    u8 flag;
    u8 value;
    u8 high;
    u8 low;

    offset = *source++;
    value = *source++;
    offset = offset << 24 | value << 16;
    value = *source++;
    offset |= value << 8;
    value = *source++;
    offset |= value;
    data = source + offset;
    position = 1;
    while (1) {
        flags = *source++;
        for (flag = 0x80; flag != 0; flag >>= 1) {
            if (flags & flag) {
                value = *data++;
                *destination++ = value;
                window[position] = value;
                position = (position + 1) & (WINDOW_SIZE - 1);
            } else {
                high = *data++;
                low = *data++;
                count = (high >> 4) + 2;
                from = low | (high & 0xF) << 8;
                if (from == 0) {
                    return destination - start;
                }
                while (count--) {
                    value = window[from];
                    from = (from + 1) & (WINDOW_SIZE - 1);
                    *destination++ = value;
                    window[position] = value;
                    position = (position + 1) & (WINDOW_SIZE - 1);
                }
            }
        }
    }
}

void func_8006F9B8(void) {
    if (D_800721E8 != func_80071648()) {
        D_800721E8 = func_80071648();
        func_80070EFC();
    }
    if (D_800721EC != func_80071630()) {
        D_800721EC = func_80071630();
        func_80070F04();
    }
    switch (func_80071630()) {
    case CARD_STATE_IDLE:
        func_8006FAE0();
        break;
    case CARD_STATE_LOAD:
        func_8006FCAC();
        break;
    case CARD_STATE_READ:
        func_8006FFF0();
        break;
    case CARD_STATE_DELETE:
    case CARD_STATE_CREATE:
    case CARD_STATE_WRITE:
        func_800708C0(func_80071630());
        break;
    case CARD_STATE_FORMAT:
        func_80070E80();
        break;
    case CARD_STATE_CHECK:
        func_8006FC20();
        break;
    }
    D_80068E98.unk14C = func_80071648();
    D_80068E98.unk154 = D_80060908->usedBlocks;
}

void func_8006FAE0(void) {
    if (D_80060908->isWaiting) {
        if (!_card_info(0)) {
            return;
        }
        D_80060908->isWaiting = 0;
    }
    switch (func_80070F50()) {
    case EVENT_ERROR:
        func_800715B4(CARD_STATE_IDLE);
        func_80071564(CARD_FAILED);
        break;
    case EVENT_DONE:
        if (!(func_80071648() & CARD_MISSING)) {
            func_800715B4(CARD_STATE_IDLE);
            break;
        }
    case EVENT_NEW_CARD:
        func_8007113C();
        _card_clear(0);
        if (func_8007110C() == EVENT_DONE) {
            func_80071590(CARD_FAILED | CARD_MISSING);
            func_80071564(CARD_UNFORMATTED | CARD_CHANGED);
            func_800715B4(CARD_STATE_CHECK);
            func_80070F0C(150);
            func_80071500(0);
            break;
        }
    case EVENT_TIMEOUT:
        func_800715B4(CARD_STATE_IDLE);
        func_80071564(CARD_MISSING);
        func_80071590(CARD_UNFORMATTED);
        func_80071500(0);
        break;
    }
}

s32 func_8006FC20(void) {
    D_80060908->isWaiting = 0;
    if (func_80071758(0) == 1) {
        func_80071590(CARD_FAILED | CARD_UNFORMATTED);
        func_800715B4(CARD_STATE_IDLE);
        func_800714AC();
        return 1;
    }
    if (func_80070F28()) {
        func_80071500(0);
        func_80071590(CARD_FAILED | CARD_MISSING);
        func_80071564(CARD_UNFORMATTED);
        func_800715B4(CARD_STATE_IDLE);
        return 1;
    }
    return 0;
}

void func_8006FCAC(void) {
    s32 count;

    if (D_80060908->isWaiting) {
        func_8007101C();
        if (!_card_load(0)) {
            return;
        }
        D_80060908->isWaiting = 0;
    }
    switch (func_80070F50()) {
    case EVENT_DONE:
        count = func_80071194("bu00:", D_80060908->directory);
        func_8007121C(D_80060908->directory, count);
        if (count > 0 || ++D_80060908->retries > 10) {
            func_80071590(CARD_FAILED);
            func_8007152C();
            func_800719D8();
            func_800715B4(CARD_STATE_READ);
            func_80070F0C(32);
            D_80060908->usedBlocks = 0;
            D_80060908->fileCount = count;
            D_80060908->fileIndex = 0;
        } else {
            func_800715B4(CARD_STATE_LOAD);
        }
        break;
    case EVENT_TIMEOUT:
        if (func_80070F28()) {
            func_80071500(CARD_FAILED);
            func_800715B4(CARD_STATE_IDLE);
        } else {
            func_800715B4(CARD_STATE_LOAD);
        }
        break;
    case EVENT_ERROR:
        if (!func_80070F28()) {
            func_800715B4(CARD_STATE_LOAD);
            break;
        }
    case EVENT_NEW_CARD:
        func_80071500(CARD_FAILED);
        func_800715B4(CARD_STATE_IDLE);
        break;
    }
}

s32 func_8006FE28(s32 count, s32 limit, void (*callback)(CardAccess *access), CardAccess *access) {
    if (count >= limit) {
        callback(access);
        return 1;
    }
    return 0;
}

void func_8006FE5C(CardAccess *access) {
    if (func_80070F28()) {
        D_80060908->usedBlocks = 0;
        func_80071564(CARD_FAILED);
        func_800715B4(CARD_STATE_IDLE);
        if (D_80060908->blocks[access->block].isOurs) {
            func_80071564(CARD_DAMAGED);
            func_80071A64();
            func_800719D8();
        }
    }
    func_80071408(access->file);
}

void func_8006FF00(CardAccess *access) {
    s32 result;
    s32 i;

    if (*access->isWritten) {
        *access->isWritten = 0;
        func_80071BD0();
    }
    if (func_80070F28()) {
        func_80071564(CARD_FAILED);
        func_800715B4(CARD_STATE_IDLE);
    }
    func_80071408(access->file);
    if (*access->isCreated) {
        VSync(60);
        for (i = 0; i < 9; i++) {
            result = func_80048CC8(access->path);
            VSync(20);
            if (result == 1) {
                break;
            }
        }
        if (i < 3) {
            *access->isCreated = 0;
        }
    }
}

void func_8006FFF0(void) {
    char path[64];
    u8 icons[CARD_ICON_COUNT][CARD_FRAME_SIZE];
    CardHeader header;
    CardAccess access;
    s32 file = -1;
    s32 isDamaged = 0;
    s32 block = D_80060908->usedBlocks;
    s32 fileIndex;
    s32 blockCount;
    s32 tries;
    s32 i;
    u8 *frame;

    access.file = &file;
    access.block = block;
    if (D_80060908->fileIndex >= D_80060908->fileCount) {
        func_80071590(CARD_FAILED);
        func_8007134C();
        func_800715B4(CARD_STATE_IDLE);
        return;
    }
    fileIndex = D_80060908->fileIndex;
    sprintf(path, "%s%s", "bu00:", D_80060908->directory[fileIndex].name);
    if (fileIndex == D_80060908->fileCount - 1 && func_800713DC(D_80060908->directory[fileIndex].name)) {
        D_80060908->blocks[block].isOurs = 1;
    } else {
        D_80060908->blocks[block].isOurs = 0;
    }
    for (tries = 0; tries < TRIES; tries++) {
        file = open(path, O_RDONLY);
        if (file >= 0) {
            break;
        }
    }
    if (func_8006FE28(tries, TRIES, func_8006FE5C, &access)) {
        return;
    }
    for (tries = 0; tries < TRIES; tries++) {
        if (read(file, &header, CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
            break;
        }
    }
    if (func_8006FE28(tries, TRIES, func_8006FE5C, &access)) {
        return;
    }
    D_80060908->blocks[block].iconCount = header.type - 0x10;
    if (D_80060908->blocks[block].iconCount < 1 || D_80060908->blocks[block].iconCount > CARD_ICON_COUNT) {
        if (D_80060908->blocks[block].iconCount == -13 && strcmp("BESCES-00000DONGLE", D_80060908->directory[fileIndex].name) == 0) {
            D_80068E98.unk1DC = 42;
        }
        isDamaged = 1;
        D_80060908->blocks[block].iconCount = 1;
        if (D_80060908->blocks[block].isOurs && D_80060908->ticks < D_80060908->limit) {
            func_8006FE5C(&access);
            return;
        }
    }
    blockCount = isDamaged ? 1 : header.blockCount;
    D_80060908->blocks[block].directoryIndex = fileIndex;
    if (!isDamaged) {
        D_80060908->blocks[block].title[0] = '\0';
        if (header.title[0] >= 0x80) {
            func_8007060C(&header);
        }
        header.title[TITLE_COLUMNS - 1] = '\0';
        strcpy(D_80060908->blocks[block].title, (char *)header.title);
    } else {
        strcpy(D_80060908->blocks[block].title, "Damaged slot");
    }
    func_80071470(D_80060908->blocks[block].title);
    if (D_80060908->blocks[block].isOurs && !isDamaged) {
        for (i = 0; i < D_80060908->blocks[block].iconCount; i++) {
            for (tries = 0; tries < TRIES; tries++) {
                if (read(file, icons[i], CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
                    break;
                }
            }
            if (func_8006FE28(tries, TRIES, func_8006FE5C, &access)) {
                return;
            }
        }
    }
    if (D_80060908->blocks[block].isOurs && !isDamaged) {
        frame = D_80060908->data.frames[0];
        for (i = 0; i < SAVE_FRAMES; i++, frame += CARD_FRAME_SIZE) {
            for (tries = 0; tries < TRIES; tries++) {
                if (read(file, frame, CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
                    break;
                }
            }
            if (func_8006FE28(tries, TRIES, func_8006FE5C, &access)) {
                return;
            }
        }
        if (func_80071BD0()) {
            isDamaged = 1;
            if (D_80060908->ticks < D_80060908->limit) {
                func_8006FE5C(&access);
                return;
            }
        } else {
            func_800719D8();
        }
    }
    func_80071408(&file);
    if (isDamaged) {
        if (D_80060908->blocks[block].isOurs) {
            func_80071564(CARD_DAMAGED);
            func_80071A64();
            func_800719D8();
        }
    } else {
        for (i = 1; i < blockCount; i++) {
            D_80060908->blocks[block + i] = D_80060908->blocks[block];
        }
    }
    D_80060908->fileIndex++;
    D_80060908->usedBlocks += blockCount;
}

void func_8007060C(CardHeader *header) {
    u8 *source = header->title;
    u8 *destination = header->title;
    s32 i;
    s32 j;
    u8 first;
    u8 second;
    u8 letter;

    for (i = 0; i < TITLE_LENGTH; i += 2) {
        first = source[0];
        second = source[1];
        if (first <= 0x80) {
            letter = first;
            source--;
        } else if (first == 0xA0) {
            letter = ' ';
            source--;
        } else if (first == 0x81) {
            letter = '.';
            for (j = 0; D_8005C028[j].letter != 0xFF; j++) {
                if (D_8005C028[j].code == second) {
                    letter = D_8005C028[j].letter;
                    break;
                }
            }
        } else if (first == 0x82) {
            letter = '?';
            if ((second >= 0x60 && second < 0x7A) || (second >= 0x4F && second < 0x59)) {
                letter = second - 0x1F;
            }
            if (second >= 0x81 && second < 0x9B) {
                letter = second - 0x20;
            }
        } else if (first >= 0xA1 && first < 0xE0) {
            letter = '?';
            source--;
        } else {
            letter = '?';
        }
        if (letter != 0 && (letter < ' ' || letter > '~')) {
            letter = ' ';
        }
        *destination++ = letter;
        if (letter == 0) {
            break;
        }
        source += 2;
    }
}

void func_80070760(u8 *text, s32 length) {
    char letters[TITLE_LENGTH];
    char *source;
    u16 *destination;
    s32 isFinished = 0;
    s32 i;
    s32 j;
    u8 letter;

    strcpy(letters, (char *)text);
    destination = (u16 *)text;
    source = letters;
    for (i = 0; i < length; i++) {
        letter = *source;
        if (isFinished) {
            *destination = 0x8140;
        } else if (letter >= 'a' && letter <= 'z') {
            *destination = letter - 'a' + 0x8281;
        } else if ((letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9')) {
            *destination = letter - 'A' + 0x8260;
        } else {
            *destination = 0x8140;
            for (j = 0; D_8005C028[j].letter != 0xFF; j++) {
                if (D_8005C028[j].letter == letter) {
                    *destination = 0x8100 | D_8005C028[j].code;
                    break;
                }
            }
            if (letter == '\0') {
                isFinished = 1;
                *destination = 0;
            }
        }
        source++;
        destination++;
    }
    source = (char *)text;
    for (i = 0; i < length; i++) {
        letter = source[0];
        source[0] = source[1];
        source[1] = letter;
        source += 2;
    }
}

void func_800708C0(s32 state) {
    CardAccess access;
    char path[64];
    u8 icons[CARD_ICON_COUNT][CARD_FRAME_SIZE];
    CardHeader header;
    s32 file = -1;
    CardBlock *block;
    s32 number;
    s32 result;
    s32 i;
    s32 j;
    s32 k;
    u8 *frame;

    if (D_80060908->usedBlocks > 0 && D_80060908->selectedBlock < D_80060908->usedBlocks) {
        block = &D_80060908->blocks[D_80060908->selectedBlock];
    } else {
        block = NULL;
    }
    if (state == CARD_STATE_DELETE) {
        D_80072220 = 0;
        D_80072218 = 0;
        D_8007221C = 0;
    }
    access.file = &file;
    access.isCreated = &D_80072218;
    access.path = path;
    access.isWritten = &D_8007221C;
    if (block != NULL && !block->isOurs) {
        sprintf(path, "%s%s", "bu00:", D_80060908->directory[block->directoryIndex].name);
        if (state == CARD_STATE_DELETE) {
            VSync(20);
            for (i = 0; i < TRIES; i++) {
                result = func_80048CC8(path);
                VSync(20);
                if (result == 1) {
                    break;
                }
            }
            if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
                return;
            }
            func_800715B4(CARD_STATE_CREATE);
            return;
        }
    } else if (state == CARD_STATE_DELETE) {
        func_800715B4(CARD_STATE_CREATE);
        state = CARD_STATE_CREATE;
    }
    if (block != NULL && block->isOurs) {
        sprintf(path, "%s%s", "bu00:", D_80060908->directory[block->directoryIndex].name);
    } else {
        i = D_80060908->fileCount - 1;
        number = 0;
        if (i >= 0 && func_800713DC(D_80060908->directory[i].name)) {
            char *name = D_80060908->directory[i].name;

            number = (name[12] - '0') * 10 + name[13] - '0' + 1;
        }
        if (number > 99) {
            number = 99;
        }
        sprintf(path, "%s%s%02d%06d", "bu00:", GAME_CODE, number, D_80072220);
    }
    if (block == NULL || !block->isOurs) {
        if (state == CARD_STATE_CREATE) {
            VSync(20);
            for (i = 0; i < TRIES; i++) {
                file = open(path, O_CREAT | 1 << 16);
                if (file >= 0) {
                    break;
                }
            }
            if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
                return;
            }
            func_80071408(&file);
            D_80072218 = 1;
            func_800715B4(CARD_STATE_WRITE);
            return;
        }
    } else if (state == CARD_STATE_CREATE) {
        func_800715B4(CARD_STATE_WRITE);
    }
    for (i = 0; i < TRIES; i++) {
        file = open(path, O_WRONLY);
        if (file >= 0) {
            break;
        }
    }
    if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
        return;
    }
    for (i = 0; i < CARD_FRAME_SIZE; i++) {
        ((u8 *)&header)[i] = 0;
    }
    header.magic[0] = 'S';
    header.magic[1] = 'C';
    header.type = 0x13;
    header.blockCount = 1;
    sprintf((char *)header.title, "Crash Bandicoot 3");
    func_80070760(header.title, TITLE_COLUMNS);
    func_80018820(2, D_80068E98.unk1A4, 0, header.palette, icons[0], 0);
    func_80018820(2, D_80068E98.unk1A4, 0, NULL, icons[1], 0);
    func_80018820(2, D_80068E98.unk1A4, 0x100, NULL, icons[2], 0);
    for (i = 0; i < TRIES; i++) {
        if (write(file, &header, CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
            break;
        }
    }
    if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
        return;
    }
    for (j = 0; j < CARD_ICON_COUNT; j++) {
        for (i = 0; i < TRIES; i++) {
            if (write(file, icons[j], CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
                break;
            }
        }
        if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
            return;
        }
    }
    func_80071B5C();
    D_8007221C = 1;
    for (j = 0; j < WRITE_COUNT; j++) {
        frame = D_80060908->data.frames[0];
        for (k = 0; k < SAVE_FRAMES; k++, frame += CARD_FRAME_SIZE) {
            for (i = 0; i < TRIES; i++) {
                if (write(file, frame, CARD_FRAME_SIZE) == CARD_FRAME_SIZE) {
                    break;
                }
            }
            if (func_8006FE28(i, TRIES, func_8006FF00, &access)) {
                return;
            }
        }
    }
    func_80071BD0();
    D_8007221C = 0;
    func_80071408(&file);
    func_80071590(CARD_FAILED);
    func_800715B4(CARD_STATE_IDLE);
    func_800714AC();
    func_80071590(CARD_CHANGED);
}

void func_80070E80(void) {
    s32 start;
    s32 end;
    s32 result;

    start = D_8003AE8C;
    result = format("bu00:");
    end = D_8003AE8C;
    if (result == 1) {
        func_80071590(CARD_FAILED);
        func_80071564(CARD_MISSING);
        func_800715B4(CARD_STATE_IDLE);
    } else if (func_80070F28()) {
        func_80071564(CARD_FAILED);
        func_800715B4(CARD_STATE_IDLE);
    }
}

void func_80070EF4(void) {
}

void func_80070EFC(void) {
}

void func_80070F04(void) {
}

s32 func_80070F0C(s32 limit) {
    D_80060908->ticks = 0;
    D_80060908->limit = limit;
    return 0;
}

s32 func_80070F28(void) {
    s32 isOver = D_80060908->ticks >= D_80060908->limit;

    D_80060908->ticks++;
    return isOver;
}

s32 func_80070F50(void) {
    func_80032160(999);
    if (TestEvent(D_80060A68) == 1) {
        return EVENT_DONE;
    }
    if (TestEvent(D_80060A6C) == 1) {
        return EVENT_ERROR;
    }
    if (TestEvent(D_80060A70) == 1) {
        return EVENT_TIMEOUT;
    }
    if (TestEvent(D_80060A74) == 1) {
        func_80071564(CARD_CHANGED);
        return EVENT_NEW_CARD;
    }
    return NO_EVENT;
}

void func_80070FEC(void) {
    while (func_80070F50() == NO_EVENT) {
    }
}

void func_8007101C(void) {
    TestEvent(D_80060A68);
    TestEvent(D_80060A6C);
    TestEvent(D_80060A70);
    TestEvent(D_80060A74);
}

s32 func_80071074(void) {
    func_80032160(999);
    if (TestEvent(D_80060A78) == 1) {
        return EVENT_DONE;
    }
    if (TestEvent(D_80060A7C) == 1) {
        return EVENT_ERROR;
    }
    if (TestEvent(D_80060A80) == 1) {
        return EVENT_TIMEOUT;
    }
    if (TestEvent(D_80060A84) == 1) {
        return EVENT_NEW_CARD;
    }
    return NO_EVENT;
}

s32 func_8007110C(void) {
    s32 result;

    while ((result = func_80071074()) == NO_EVENT) {
    }
    return result;
}

void func_8007113C(void) {
    TestEvent(D_80060A78);
    TestEvent(D_80060A7C);
    TestEvent(D_80060A80);
    TestEvent(D_80060A84);
}

s32 func_80071194(char *device, DIRENTRY *directory) {
    char path[128];
    s32 count;

    strcpy(path, device);
    strcat(path, "*");
    count = 0;
    if (directory == func_80048CA8(path, directory)) {
        do {
            count++;
            directory++;
        } while (count < 16 && directory == nextfile(directory));
    }
    return count;
}

void func_8007121C(DIRENTRY *directory, s32 count) {
    DIRENTRY swapped;
    s32 i;
    s32 j;
    s32 isOurs;
    s32 isOtherOurs;
    char *name;

    for (i = 0; i < count; i++) {
        name = directory[i].name;
        isOurs = func_800713DC(name);
        for (j = i + 1; j < count; j++) {
            isOtherOurs = func_800713DC(directory[j].name);
            if (isOurs && (!isOtherOurs || strcmp(name, directory[j].name) > 0)) {
                func_8003A928(&directory[i], &swapped, sizeof(DIRENTRY) / 2);
                func_8003A928(&directory[j], &directory[i], sizeof(DIRENTRY) / 2);
                func_8003A928(&swapped, &directory[j], sizeof(DIRENTRY) / 2);
                i--;
                break;
            }
        }
    }
}

void func_8007134C(void) {
    s32 fileCount;
    s32 i;

    if (D_80060908->usedBlocks >= CARD_BLOCK_COUNT) {
        fileCount = D_80060908->fileCount;
        for (i = 0; i < fileCount; i++) {
            if (func_800713DC(D_80060908->directory[i].name)) {
                return;
            }
        }
        func_80071564(CARD_FULL);
    }
}

s32 func_800713DC(char *name) {
    return strncmp(GAME_CODE, name, GAME_CODE_LENGTH) == 0;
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

s32 func_800714AC(void) {
    if (func_80071648() & (CARD_BUSY | CARD_MISSING | CARD_UNFORMATTED)) {
        return 1;
    }
    func_80071A64();
    func_800715B4(CARD_STATE_LOAD);
    func_80070F0C(64);
    D_80060908->retries = 0;
    return 0;
}

s32 func_80071500(u32 flags) {
    D_80060908->usedBlocks = 0;
    D_80060908->ticks = 0;
    func_80071564(flags);
    return 0;
}

void func_8007152C(void) {
    s32 i;

    for (i = 0; i < CARD_BLOCK_COUNT; i++) {
        if (D_80060908 != NULL) {
            D_80060908->blocks[i].title[0] = '\0';
        }
    }
}

s32 func_80071564(u32 flags) {
    D_80060908->flags |= flags;
    D_80068E98.unk14C = D_80060908->flags;
    return 0;
}

s32 func_80071590(u32 flags) {
    D_80060908->flags &= ~flags;
    return 0;
}

s32 func_800715B4(s32 state) {
    D_80060908->state = state;
    if (state < 0) {
        func_80071564(CARD_BUSY);
    } else {
        if (state <= CARD_STATE_LOAD || state == CARD_STATE_CHECK) {
            D_80060908->isWaiting = 1;
        }
        if (D_80060908->state == CARD_STATE_IDLE) {
            func_80071590(CARD_BUSY);
        } else {
            func_80071564(CARD_BUSY);
        }
    }
    return 0;
}

s32 func_80071630(void) {
    return D_80060908->state;
}

u32 func_80071648(void) {
    return D_80060908->flags;
}

void func_80071660(u32 flags) {
    func_80071500(0);
    func_800715B4(CARD_STATE_IDLE);
    func_80071590(0xDF);
    func_80071564(flags);
}

s32 func_800716A0(void) {
    D_80060908 = calloc(1, sizeof(MemoryCard));
    D_80068E98.saves = D_80060908->data.saves;
    if (D_8006090C) {
        func_80071564(CARD_CHANGED);
    } else {
        func_80071590(CARD_CHANGED);
    }
    func_80071660(CARD_MISSING);
    func_80071A64();
    return 0;
}

s32 func_8007170C(void) {
    D_8006090C = (func_80071648() & CARD_CHANGED) != 0;
    if (D_80060908 != NULL) {
        free(D_80060908);
        D_80060908 = NULL;
    }
    return 0;
}

s32 func_80071758(s32 channel) {
    u8 frame[CARD_FRAME_SIZE];

    bzero(frame, CARD_FRAME_SIZE);
    func_8007113C();
    _new_card();
    _card_read(channel, 0, frame);
    if (func_8007110C() != EVENT_DONE) {
        return -1;
    }
    if (frame[0] == 'M' && frame[1] == 'C') {
        return 1;
    }
    return 0;
}

s32 func_800717D8(s32 index) {
    s32 i;

    if (func_80071648() & (CARD_BUSY | CARD_MISSING | CARD_UNFORMATTED)) {
        func_80071564(CARD_FAILED);
        return 1;
    }
    i = 0;
    while (1) {
        if (D_80060908->blocks[i].isOurs) {
            break;
        }
        i++;
        if (i >= D_80060908->usedBlocks) {
            i = D_80060908->usedBlocks;
            break;
        }
    }
    func_800715B4(CARD_STATE_DELETE);
    func_80070F0C(32);
    D_80060908->selectedBlock = i;
    return 0;
}

s32 func_80071880(s32 index) {
    SaveGame *save = &D_80060908->data.saves[index];

    return strcmp(D_8005C014, save->name) == 0;
}

s32 func_800718D0(void) {
    if (func_80071630() != CARD_STATE_IDLE && func_80071630() != CARD_STATE_CHECK) {
        func_80071564(CARD_FAILED);
        return 1;
    }
    func_800715B4(CARD_STATE_FORMAT);
    func_80070F0C(6);
    return 0;
}

s32 func_80071930(void) {
    if (D_80060908 == NULL) {
        return 1;
    }
    func_80071660((func_80071648() & CARD_CHANGED) | CARD_MISSING);
    return 0;
}

s32 func_80071974(void) {
    u8 frame[CARD_FRAME_SIZE];

    bzero(frame, CARD_FRAME_SIZE);
    frame[0] = frame[1] = 0xFF;
    func_8007113C();
    _new_card();
    _card_write(0, 0, frame);
    if (func_8007110C() != EVENT_DONE) {
        return -1;
    }
    return 0;
}

void func_800719D8(void) {
    s32 i;

    if (D_80068E98.unk1A0 != 0) {
        for (i = 0; i < SAVE_COUNT; i++) {
            func_800185C8(D_80068E98.unk1A0, i << 8, D_80060908->data.saves[i].name, 40, 1);
        }
    }
}

void func_80071A64(void) {
    s32 i;

    for (i = 0; i < SAVE_COUNT; i++) {
        func_80071ABC(&D_80060908->data.saves[i], 1);
    }
}

void func_80071ABC(SaveGame *save, s32 clearAll) {
    s32 *word;

    if (clearAll) {
        memset(save, 0, sizeof(SaveGame));
    } else {
        for (word = (s32 *)save; word < (s32 *)save->records; word++) {
            *word = 0;
        }
    }
    save->version = SAVE_VERSION;
    save->isEmpty = 1;
    strcpy(save->name, "EMPTY");
    save->unk20 = 99;
    save->unk2C = 5;
    save->unk70 = 255;
    save->unk74 = 255;
}

void func_80071B5C(void) {
    SaveGame *saves = D_80060908->data.saves;
    s32 key;

    saves->version = SAVE_VERSION;
    key = func_80032160(999999);
    saves->key = key;
    saves->checksum = 0;
    saves->checksum = func_80071C5C((u32 *)saves, sizeof(D_80060908->data.saves) / sizeof(u32));
    func_80071C54((u32 *)saves, sizeof(D_80060908->data.saves) / sizeof(u32), key, 1);
}

s32 func_80071BD0(void) {
    SaveGame *saves = D_80060908->data.saves;
    u32 checksum;
    s32 result;

    func_80071C54((u32 *)saves, sizeof(D_80060908->data.saves) / sizeof(u32), saves->key, 0);
    checksum = saves->checksum;
    saves->checksum = 0;
    if (checksum != func_80071C5C((u32 *)saves, sizeof(D_80060908->data.saves) / sizeof(u32))) {
        result = 1;
    } else if (saves->version != SAVE_VERSION) {
        result = 2;
    } else {
        return 0;
    }
    func_80071A64();
    return result;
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

s32 func_80071C8C(s32 index) {
    SaveGame *save;
    s32 *value;
    s32 i;
    s32 j;

    if (D_80060908 == NULL) {
        return 1;
    }
    save = &D_80060908->data.saves[index];
    save->isEmpty = 0;
    value = save->unk78;
    for (i = 0; i < 64; i++) {
        for (j = 0; j < 2; j++) {
            *value++ = D_8006C2D8[i][j];
        }
    }
    func_80071E14();
    func_800719D8();
    return 0;
}

s32 func_80071D38(s32 index) {
    SaveGame *save;

    if (D_80060908 == NULL) {
        return 1;
    }
    save = &D_80060908->data.saves[index];
    strcpy(D_8005C014, save->name);
    D_80068E98.unk0BC = D_8005C014;
    return 0;
}

s32 func_80071DA8(s32 index) {
    if (D_80060908 == NULL) {
        return 1;
    }
    strcpy(D_80060908->data.saves[index].name, D_8005C014);
    func_800719D8();
    return 0;
}

void func_80071E14(void) {
    LevelRecords *current;
    LevelRecords *saved;
    s32 time;
    s32 savedTime;
    s32 place;
    s32 i;
    s32 j;
    s32 k;
    Record *record;

    for (i = 0; i < LEVEL_COUNT; i++) {
        current = &D_8006B0E8[i];
        if (i < SAVE_LEVEL_COUNT) {
            saved = &D_80060908->data.saves[0].records[i];
        } else {
            saved = &D_80060908->data.saves[1].records[i - SAVE_LEVEL_COUNT];
        }
        saved->unk1B = current->unk1B;
        for (j = 0; j < 3; j++) {
            time = TIME(&current->best[j]);
            if (time != 0) {
                place = -1;
                for (k = 0; k < 3; k++) {
                    savedTime = TIME(&saved->best[k]);
                    if (time < savedTime || savedTime == 0) {
                        place = k;
                        break;
                    }
                    if (time == savedTime && current->best[j].name[0] == saved->best[k].name[0] && current->best[j].name[1] == saved->best[k].name[1]
                        && current->best[j].name[2] == saved->best[k].name[2] && current->best[j].name[3] == saved->best[k].name[3]
                        && current->best[j].name[4] == saved->best[k].name[4] && current->best[j].name[5] == saved->best[k].name[5]) {
                        break;
                    }
                }
                if (place != -1) {
                    for (k = 2, record = &saved->best[2]; k > place; k--, record--) {
                        record[0] = record[-1];
                    }
                    saved->best[place] = current->best[j];
                }
            }
        }
        for (j = 0; j < 3; j++) {
            current->best[j] = saved->best[j];
        }
    }
}

s32 func_80072094(s32 index) {
    SaveGame *save;
    s32 *value;
    s32 isSame;
    s32 i;
    s32 j;

    if (D_80060908 == NULL) {
        return 1;
    }
    save = &D_80060908->data.saves[index];
    if (D_80068E98.unk2DC && D_80068E98.unk2DC == save->unk28 && func_80071880(index)) {
        isSame = 1;
    } else {
        isSame = 0;
    }
    if (!isSame) {
        value = save->unk78;
        for (i = 0; i < 64; i++) {
            for (j = 0; j < 2; j++) {
                D_8006C2D8[i][j] = *value++;
            }
        }
    }
    strcpy(D_8005C014, save->name);
    D_80068E98.unk0BC = D_8005C014;
    func_80071E14();
    return 0;
}

void func_80072194(void) {
    func_80015110(&D_80061030);
    func_80015658();
    _96_remove();
    _96_init();
    LoadExec("cdrom:\\DRAGON\\SPYRO.EXE;1", STACK_START, 0);
}
