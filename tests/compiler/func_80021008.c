#include "common.h"

typedef struct {
    u8 unk_0[8];
    u16 id;
} Level;

typedef struct {
    u8 unk_00[0x14];
    Level *level;
} LevelState;

#define SLOT_END 0
#define SLOT_FREE 1

extern LevelState D_80061030;
extern u16 D_8006AEE8[];

/* Removes an entity */
void func_80021008(s32 id) {
    u16 *slot = D_8006AEE8;

    id = (id >> 8) | (D_80061030.level->id << 9);
    while (*slot != SLOT_END) {
        if (*slot == (u16)id) {
            if (slot[1] != SLOT_END) {
                *slot = SLOT_FREE;
            } else {
                *slot = SLOT_END;
            }
            return;
        }
        slot++;
    }
}
