#include "common.h"

/* .sdata at 0x80060894 */

#define NAME_LENGTH 5

extern char D_80060B70[16];
extern char D_8005BC58[64]; /* the letters of a packed name */

int func_80048120(char *buffer, const char *format, ...);

/* The name of an entry: five packed letters, or a number if the lowest bit is not set. */
char *func_80011FD0(u32 id) {
    s32 i;

    if (id & 1) {
        D_80060B70[NAME_LENGTH] = '\0';
        id >>= 1;
        for (i = NAME_LENGTH - 1; i >= 0; i--) {
            D_80060B70[i] = D_8005BC58[id & 0x3F];
            id >>= 6;
        }
    } else {
        func_80048120(D_80060B70, "[%X]", id);
    }
    return D_80060B70;
}
