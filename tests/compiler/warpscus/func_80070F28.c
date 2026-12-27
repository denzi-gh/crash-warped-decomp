#include "card.h"

/* Counts up to the end */
s32 func_80070F28(void) {
    s32 is_over = D_80060908->time >= D_80060908->end;

    D_80060908->time++;
    return is_over;
}
