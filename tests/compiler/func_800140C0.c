#include "pages.h"

/* Closes a page as often as asked, or completely with a negative count. */
s32 func_800140C0(s32 name, s32 count) {
    Page *page = D_80061A58.pages[name >> 1];
    s32 i;

    if ((s32)page >= -254) {
        return 0;
    }
    if ((s32)page == RESULT_OK || page->kind == 3 || page->kind == 5) {
        return 1;
    }
    if (count < 0) {
        func_80013ECC(page);
    } else {
        for (i = 0; i < count; i++) {
            func_80013E64(page);
        }
    }
    return page->users + 1;
}
