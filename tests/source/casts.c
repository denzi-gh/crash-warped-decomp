#include "../compiler/common.h"

s32 cast_in_brackets(ObjectList *list, s32 count) {
    list->type = (s32)(count + 1); /* superfluous */
    return (s32)(count); /* superfluous */
}

s32 cast_without_brackets(ObjectList *list, s32 count) {
    list->type = (s32)count + 1; /* superfluous */
    return (s32)count; /* superfluous */
}

s32 many_casts_brackets(ObjectList *list, s32 count) {
    list->type = (u8)(s16)(u8)(s16)(count); /* casts, trick */
    return (s32)(u8)(s16)(count); /* casts */
}

s32 do_while_cast_zero(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while ((s32)(0));
    if ((s32)(1)) { /* condition */
        list->type++;
    }
    return count + (s32)(0); /* superfluous */
}

s32 unused_with_cast(ObjectList *list, s32 count) {
    s32 dead[4]; /* unused */

    dead[0] = (s32)(count);
    return count;
}

s32 minus_cast(ObjectList *list, s32 count) {
    list->type = (s32)-count; /* superfluous */
    return (s32)*&list->type + (s32)+count; /* trick */
}

#define KEEP(name) (*(volatile s32 *)&(name))
s32 volatile_in_macro_cast(ObjectList *list, s32 count) {
    KEEP(count) = KEEP(count); /* effect, volatile */
    KEEP(list->type) = KEEP(count) + KEEP(count); /* casts, volatile */
    return KEEP(count); /* volatile */
}

#define AS(type, amount) ((type)(amount))
#define NARROW(amount) (u8)(s16)(u8)(s16)amount
s32 macro_many_casts(ObjectList *list, s32 count) {
    list->type = AS(u8, AS(s16, AS(u8, AS(s16, count)))); /* casts, trick */
    return NARROW(count); /* casts, trick */
}

#define SAME(amount) amount
s32 macro_param_effect(ObjectList *list, s32 count) {
    count = count ^ SAME(0); /* superfluous */
    count = SAME(count); /* effect */
    return count;
}

s32 unused_scalar_with_cast(ObjectList *list, s32 count) {
    s32 dead; /* unused */

    dead = (s32)(count);
    return list->type;
}

s32 unused_without_cast(ObjectList *list, s32 count) {
    s32 dead; /* unused */

    dead = (s32)count;
    return list->type;
}

s32 own_cast_brackets(ObjectList *list, s32 count) {
    count = (s32)(count); /* effect */
    return list->type + count;
}

s32 overwritten_cast(ObjectList *list, s32 count) {
    list->type = (s32)(count); /* superfluous */
    list->type = (s32)(count); /* superfluous */
    return count;
}

s32 plus_zero_cast(ObjectList *list, s32 count) {
    list->type = count + (s32)(0); /* superfluous */
    list->first = (Object *)((s32)(list->first) * (s32)(1)); /* casts, pointer, superfluous */
    return count;
}

s32 same_code_cast(ObjectList *list, s32 count) {
    if (count == (s32)(count)) { /* superfluous */
        list->type = count - (s32)(count); /* superfluous */
    }
    return count;
}
