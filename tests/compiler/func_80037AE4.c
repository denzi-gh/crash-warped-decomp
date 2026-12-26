#include "common.h"

/* .rodata at 0x80010868 */

typedef struct {
    /* 0x00 */ u8 unk_00[0xBC];
    /* 0xBC */ s32 *stack;
    /* 0xC0 */ u8 unk_C0[0x14];
    /* 0xD4 */ s32 result;
} Interpreter;

s32 *func_80035538(Interpreter *interpreter, s32 operand, s32 argument);
s32 func_800142B4(s32 *page, s32 open, s32 count);
s32 func_8001440C(s32 *page, s32 close);
s32 func_800145A0(s32 *page);
s32 func_800148F8(s32 *pages, s32 count);

/* An instruction that opens, closes or counts data pages. */
void func_80037AE4(Interpreter *interpreter, u32 instruction) {
    s32 operation = *func_80035538(interpreter, (instruction >> 12) & 0xFFF, 0);
    s32 *page = func_80035538(interpreter, instruction & 0xFFF, 0);
    s32 count;
    s32 result;

    switch (operation) {
    case 1:
        interpreter->result = func_800142B4(page, 0, 1);
        break;
    case 6:
        interpreter->result = func_800142B4(page, 1, 1);
        break;
    case 2:
        interpreter->result = func_8001440C(page, 1);
        break;
    case 3:
        *interpreter->stack++ = func_8001440C(page, 0);
        break;
    case 4:
        *interpreter->stack++ = func_800145A0(page);
        break;
    case 5:
        count = *page;
        result = func_800148F8(&interpreter->stack[-count], count);
        interpreter->stack -= count;
        *interpreter->stack++ = result;
        break;
    }
}
