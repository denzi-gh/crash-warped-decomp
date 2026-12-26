#include "pages.h"

#define WAIT_UNTIL_LOADED 1

/* Opens a page and returns how often it is in use. */
s32 func_80014024(s32 name, s32 flags, s32 kind, s32 priority) {
    Page *page = func_80013FA8(name, priority, flags, kind);

    if ((s32)page == RESULT_OK) {
        return 1;
    }
    if ((flags & WAIT_UNTIL_LOADED) && !(page->state == PAGE_LOADED || page->state == PAGE_LOADED_2)) {
        func_80012CBC(name);
        return func_80014024(name, flags, 0, priority);
    }
    return page->users;
}
