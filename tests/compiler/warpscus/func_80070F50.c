#include "card.h"

#define CARD_WAITING (-1)
#define CARD_DONE 0
#define CARD_ERROR 1
#define CARD_TIMEOUT 2
#define CARD_NEW 3

/* Memory card events */
extern s32 D_80060A68; /* done */
extern s32 D_80060A6C; /* error */
extern s32 D_80060A70; /* timeout */
extern s32 D_80060A74; /* new card */

s32 func_80032160(s32 range); /* random number */
s32 func_80048C08(s32 event); /* TestEvent */

/* Asks for the last event */
s32 func_80070F50(void) {
    func_80032160(999);
    if (func_80048C08(D_80060A68) == 1) {
        return CARD_DONE;
    }
    if (func_80048C08(D_80060A6C) == 1) {
        return CARD_ERROR;
    }
    if (func_80048C08(D_80060A70) == 1) {
        return CARD_TIMEOUT;
    }
    if (func_80048C08(D_80060A74) == 1) {
        func_80071564(CARD_IS_NEW);
        return CARD_NEW;
    }
    return CARD_WAITING;
}
