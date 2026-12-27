#include "card.h"

/* .rodata at 0x8006EB04 */

typedef struct File {
    char name[20];
    s32 attributes;
    s32 size;
    struct File *next;
    s32 head;
    char system[4];
} File;

char *func_80048080(char *to, const char *from); /* strcat */
char *func_800480B0(char *to, const char *from); /* strcpy */
File *func_80048CA8(char *pattern, File *file); /* firstfile */
File *func_80048CB8(File *file); /* nextfile */

/* Lists files on a card */
s32 func_80071194(char *device, File *file) {
    char pattern[128];
    s32 count;

    func_800480B0(pattern, device);
    func_80048080(pattern, "*");
    count = 0;
    if (file == func_80048CA8(pattern, file)) {
        do {
            count++;
            file++;
        } while (count < 16 && file == func_80048CB8(file));
    }
    return count;
}
