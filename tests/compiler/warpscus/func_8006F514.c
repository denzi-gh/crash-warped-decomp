#include "../common.h"

typedef struct {
    s32 unk_00[3];
    s32 is_removed;
    s32 unk_10[5];
    s32 uses_pages;
    s32 unk_28[9];
    s32 name;
} Picture;

extern Picture *D_80072214;

void func_80013B00(s32 page, s32 is_used);
s32 func_8001440C(s32 *name, s32 count);
void func_8006F59C(Picture *picture);

void func_8006F514(Picture *picture) {
    if (picture->is_removed != 1) {
        func_8001440C(&picture->name, 1);
        if (picture->uses_pages) {
            func_80013B00(8, 0);
            func_80013B00(9, 0);
            func_80013B00(12, 0);
            func_80013B00(13, 0);
            D_80072214 = NULL;
        }
        func_8006F59C(picture);
    }
}
