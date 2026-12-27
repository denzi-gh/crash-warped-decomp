#include "../compiler/common.h"

s32 assembled(s32 amount) {
    register s32 result asm("$2"); /* assembly, register */

    __asm__ volatile("nop"); /* assembly */
    asm(""); /* assembly */
    __asm("" : "=r"(result) : "r"(amount)); /* assembly */
    return result;
}

s32 built_in(s32 amount) {
    s32 twice = ({ amount * 2; }); /* effect, extension */

    return __builtin_abs(twice); /* extension */
}
