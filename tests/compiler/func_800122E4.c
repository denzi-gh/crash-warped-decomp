#include "pages.h"

/* Counts the entries of a level that are on a page. */
s32 func_800122E4(Level *level, s32 page) {
    LevelFile *file = level->file;
    EntryPlace *place = file->entries;
    s32 count = 0;
    s32 i;

    for (i = file->entry_count - 1; i >= 0; i--, place++) {
        if (func_800122A0(place) == page) {
            count++;
        }
    }
    return count;
}
