#include "common.h"

extern void *D_80060AA8;
extern void *D_80060AB8;

void func_8001152C(void *memory);

/* Frees the memory of the shadows and mirrors. */
s32 func_8002A9DC(void) {
    func_8001152C(D_80060AB8);
    func_8001152C(D_80060AA8);
    return RESULT_OK;
}
