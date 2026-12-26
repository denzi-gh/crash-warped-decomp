#include "pages.h"

/* Frees all pages. */
void func_80014468(void) {
    Page *page;
    s32 i;

    page = D_80061030.fixed_pages;
    for (i = 0; i < D_80061030.fixed_page_count; page++, i++) {
        if (page->state != PAGE_FREE) {
            func_80013EFC(page);
        }
    }
    page = D_80061030.pages;
    for (i = D_80061030.page_count - 1; i >= 0; page++, i--) {
        if (page->state != PAGE_FREE) {
            func_80013EFC(page);
        }
    }
    page = D_80060D70;
    for (i = 15; i >= 0; page++, i--) {
        if (page->state == PAGE_LOADED || page->state == PAGE_LOADED_2) {
            func_80013EFC(page);
        }
    }
    page = D_80060BB8;
    for (i = 9; i >= 0; page++, i--) {
        if (page->state == PAGE_LOADED || page->state == PAGE_LOADED_2) {
            func_80013EFC(page);
        }
    }
}
