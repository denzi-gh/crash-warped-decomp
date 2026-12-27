#include "card.h"

typedef struct {
    u8 unk_000[0x1D8];
    s32 *card_data;
} Game;

extern s32 D_8006090C; /* card was new before */
extern Game D_80068E98;

void *func_800115D0(s32 count, s32 size); /* calloc */
void func_8001152C(void *memory); /* free */
s32 func_80071660(s32 flags);
void func_80071A64(void);

s32 func_800716A0(void) {
    D_80060908 = func_800115D0(1, sizeof(Card));
    D_80068E98.card_data = D_80060908->unk_06F4;
    if (D_8006090C) {
        func_80071564(CARD_IS_NEW);
    } else {
        func_80071590(CARD_IS_NEW);
    }
    func_80071660(4);
    func_80071A64();
    return 0;
}

s32 func_8007170C(void) {
    D_8006090C = (func_80071648() & CARD_IS_NEW) != 0;
    if (D_80060908 != NULL) {
        func_8001152C(D_80060908);
        D_80060908 = NULL;
    }
    return 0;
}
