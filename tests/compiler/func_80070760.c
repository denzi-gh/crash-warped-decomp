#include "common.h"

/* Two byte characters of the memory card browser (Shift JIS). */
#define WIDE_SPACE 0x8140
#define WIDE_SYMBOLS 0x8100
#define WIDE_LOWER (0x8281 - 'a')
#define WIDE_UPPER (0x8260 - 'A')
#define WIDE_DIGIT (0x824F - '0')

#define SYMBOLS_END 0xFF

typedef struct {
    /* 0x0 */ u8 ascii;
    /* 0x1 */ u8 wide; /* second byte of the wide character */
} Symbol;

extern Symbol D_8005C028[16];

char *func_800480B0(char *to, const char *from); /* strcpy */

/* Turns a title into wide characters, in place. The title is filled up with spaces. */
void func_80070760(char *title, s32 length) {
    char ascii[64];
    u8 *from;
    u16 *to;
    s32 letter;
    s32 ended = 0;
    s32 i;

    func_800480B0(ascii, title);
    to = (u16 *)title;
    from = (u8 *)ascii;
    for (i = 0; i < length; i++) {
        letter = *from;
        if (ended) {
            *to = WIDE_SPACE;
        } else if (letter >= 'a' && letter <= 'z') {
            *to = letter + WIDE_LOWER;
        } else if ((letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9')) {
            *to = letter + WIDE_UPPER;
        } else {
            s32 symbol;

            *to = WIDE_SPACE;
            for (symbol = 0; D_8005C028[symbol].ascii != SYMBOLS_END; symbol++) {
                if (D_8005C028[symbol].ascii == (u8)letter) {
                    *to = D_8005C028[symbol].wide | WIDE_SYMBOLS;
                    break;
                }
            }
            if (letter == '\0') {
                ended = 1;
                *to = 0;
            }
        }
        from++;
        to++;
    }

    from = (u8 *)title;
    for (i = 0; i < length; i++) {
        letter = from[0];
        from[0] = from[1];
        from[1] = letter;
        from += 2;
    }
}
