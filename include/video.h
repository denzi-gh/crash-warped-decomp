#ifndef VIDEO_H
#define VIDEO_H

#include "pages.h"

typedef struct {
    s32 position;
    s32 end;
    s32 isUsed;
    s32 isClosed;
    u32 size;
    s32 nextItem;
    s32 width;
    s32 height;
    s32 depth;
    s32 isFullScreen;
    s32 stride;
    s32 imageSize;
    s32 paletteSize;
    u8 *image;
    u16 *palette;
    u8 *pixels;
    u8 *mask;
    u8 *window;
    u32 *converted;
    EntryReference reference;
    Entry *entry;
} Video;

#endif
