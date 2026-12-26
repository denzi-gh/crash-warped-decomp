#include "pages.h"

#define ENTRY_KIND_2 2
#define ENTRY_KIND_3 3

void func_80018008(Entry *entry, s32 argument, s32 name);
void func_80018048(Entry *entry, s32 argument, s32 name);

/* Goes through all loaded entries of two kinds. */
s32 func_800181E0(s32 name, s32 argument) {
    Level *level = &D_80061030;
    s32 i;

    for (i = level->file->entry_count - 1; i >= 0; i--) {
        Entry *entry = (level->file->entries + i)->entry;

        if (((u32)entry & 3) == 0) {
            switch (entry->kind) {
            case ENTRY_KIND_3:
                func_80018008(entry, argument, name);
                break;
            case ENTRY_KIND_2:
                func_80018048(entry, argument, name);
                break;
            }
        }
    }
    return RESULT_OK;
}
