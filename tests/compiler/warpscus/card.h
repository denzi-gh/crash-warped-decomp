#ifndef CARD_H
#define CARD_H

#include "../common.h"

#define CARD_IS_NEW 0x10

typedef struct {
    s32 state;
    s32 flags;
    s32 unk_0008[2];
    s32 end;
    s32 time;
    u8 unk_0018[0x6DC];
    s32 unk_06F4[0x5A0];
} Card;

extern Card *D_80060908;

s32 func_80071564(s32 flags);
s32 func_80071590(s32 flags);
s32 func_80071648(void);

#endif
