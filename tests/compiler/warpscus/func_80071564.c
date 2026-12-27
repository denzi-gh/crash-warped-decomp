#include "card.h"

typedef struct {
    u8 unk_000[0x14C];
    s32 card_flags;
} Game;

extern Game D_80068E98;

s32 func_80071564(s32 flags) {
    D_80060908->flags |= flags;
    D_80068E98.card_flags = D_80060908->flags;
    return 0;
}

s32 func_80071590(s32 flags) {
    D_80060908->flags &= ~flags;
    return 0;
}
