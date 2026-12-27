#include "pages.h"

#define WAIT_UNTIL_LOADED 1

/* Opens a page */
s32 func_80014024(s32 number, s32 flags, s32 count, s32 name) {
    Page *page = func_80013FA8(number, name, flags, count);

    if ((s32)page == RESULT_OK) {
        return 1;
    }
    if ((flags & WAIT_UNTIL_LOADED) && !(page->state == PAGE_LOADED || page->state == PAGE_LOADED_2)) {
        func_80012CBC(number);
        return func_80014024(number, flags, 0, name);
    }
    return page->users;
}
