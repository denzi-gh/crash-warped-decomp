#include "../compiler/common.h"

typedef union { /* union */
    s32 whole;
    s16 half[2];
} Both;

typedef volatile s32 Waiting; /* volatile */

extern volatile s32 ready; /* volatile */
extern Waiting done; /* volatile */

s32 func_80010000(); /* prototype */

s32 styled(s32 count, Object *object) {
    register s32 total = 0; /* register, superfluous */
    s32 half;

    total = (half = count) + 1; /* assignment */
    count = 3, total++; /* comma */
    { /* block */
        total += half;
    }
    switch (count) { /* superfluous, switch */
    case 1:
        total++;
    }
    total += (s16)count + (u8)total + (s8)half; /* casts */
    func_8003C2F0(half = 3); /* assignment */
    return total;
}

s32 old_style(count) /* prototype */
s32 count;
{
    return count;
}

without_types(count) { /* warning */
    return count;
}

extern __inline__ s32 inlined(s32 count) { /* extension */
    return count * 3;
}

s32 range(s32 count) {
    switch (count) {
    case 1 ... 5: /* extension */
        return inlined(count);
    case 7:
        return 4;
    }
    return 0;
}

#if 0 /* branch */
s32 left_out(void) {
    return 0;
}
#endif

#ifdef NON_MATCHING /* branch */
#define FACTOR 2
#else /* branch */
#define FACTOR 3
#endif

#/* branch */\
if 0
#/* branch */el\
se
#endif

%:if 0 /* branch */
%:endif

s32 factor(void) {
    return FACTOR;
}

/* This comment has far too many words */ /* comment */
/* comment */ /* two
lines */
