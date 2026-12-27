#include "../compiler/common.h"

typedef struct {
    s32 type;
    s16 position[4];
} Item;

void func_80010000(void);

s32 offsets(Object *object, u8 *bytes, s32 *offset) {
    s32 *words = (s32 *)object;
    s32 result;

    result = *(s32 *)((u8 *)object + 0x14); /* offset */
    result += *(s32 *)((s32)object + 0x14); /* offset */
    result += *(s32 *)(0x14 + (s32)object); /* offset */
    result += *(s32 *)(bytes + 4); /* offset */
    result += *(s32 *)((u8 *)object + *offset * 4 + 8); /* offset */
    result += ((Item *)((u8 *)object - 4))->type; /* offset */
    result += ((s32 *)object)[5]; /* offset */
    result += ((s32 *)object)[*offset]; /* pointer */
    result += *(s32 *)(bytes + *offset); /* pointer */
    result += words[5]; /* offset */
    result += *(words + 5); /* offset */
    result += *(s32 *)&object->unk_08[4]; /* offset */
    result += *(s16 *)offset; /* pointer */
    result += ((s32 (*)(s32))func_80010000)(result); /* pointer */
    return result;
}

s32 fixed(void) {
    s32 result;

    result = *(s32 *)0x80060A90; /* address */
    result += *(s32 *)(0x80060000 + 0xA90); /* address */
    result += *(s32 *)((0x8006 << 16) | 0xA90); /* address */
    result += *(s32 *)0xA0060A90; /* address */
    result += *(s32 *)-0x7FF9F570; /* address */
    result += func_8003C2F0(0x80061234); /* hardware */
    result += *(s32 *)0x60A90; /* address */
    result += *(s32 *)0x1F800000; /* hardware */
    return result;
}
