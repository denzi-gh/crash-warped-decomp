#include "../compiler/common.h"

s32 stack_sizeof(s32 count) {
    s32 spare[4]; /* unused */

    return func_8003C2F0(count) + sizeof(spare) - 16; /* superfluous */
}

s32 stack_pairs(s32 count) {
    s32 spare[2]; /* unused */

    spare[0] = count;
    spare[1] = spare[0];
    return func_8003C2F0(count);
}

s32 stack_chain(s32 count) {
    s32 spare[2]; /* unused */

    spare[0] = spare[1] = 0;
    return func_8003C2F0(count);
}

s32 stack_pointer(s32 count) {
    s32 spare[4];
    s32 *end = spare + 4; /* trick */

    if (end == spare) { /* superfluous */
        count = 1;
    }
    return func_8003C2F0(count);
}

s32 stack_too_big(s32 count) {
    s32 values[8]; /* rest, trick */

    values[0] = func_8003C2F0(count);
    values[1] = func_8003C364(count);
    return values[0] + values[1];
}

s32 stack_in_dead_block(s32 count) {
    Vector spare; /* rest */

    if (sizeof(count) == 2) { /* condition */
        spare.x = count;
        count = spare.x;
    }
    return func_8003C2F0(count);
}

s32 mutual(s32 count) {
    s32 one[1]; /* unused */
    s32 two[1]; /* unused */

    one[0] = two[0] = count;
    two[0] = one[0];
    return func_8003C2F0(count);
}

s32 mutual_scalars(s32 count) {
    s32 one = count + 1; /* unused */
    s32 two = one; /* unused */

    one = two;
    return func_8003C2F0(count);
}

s32 own_cast(s32 count, s32 total) {
    count = (s32)count; /* effect */
    total = (s32)(total); /* effect */
    return count + total;
}

s32 and_self(s32 count, s32 total) {
    count &= count; /* superfluous */
    total |= total; /* superfluous */
    return count + total;
}

s32 plus_minus(s32 count, s32 total) {
    count++; /* superfluous */
    count--;
    total += 4; /* superfluous */
    total -= 4;
    return count + total;
}

s32 plus_minus_expr(s32 count, s32 total) {
    count = count + 1 - 1; /* superfluous */
    total = (total ^ 5) ^ 5; /* superfluous */
    return count + total;
}

s32 conditional_same(ObjectList *list, s32 count) {
    list->type = count ? 5 : 5; /* superfluous */
    return count > 3 ? count : count; /* superfluous */
}

s32 if_same_value(ObjectList *list, s32 count) {
    if (count == 5) { /* superfluous */
        count = 5;
    }
    list->type = count;
    return count;
}

s32 else_same_other_text(ObjectList *list, s32 count) {
    if (count) { /* trick */
        list->type = 1;
    } else {
        list->type = 0x1;
    }
    return func_8003C2F0(count);
}

s32 empty_switch(ObjectList *list, s32 count) {
    switch (list->type) { /* superfluous */
    case 1:
        break;
    case 2:
        break;
    case 3:
        break;
    }
    return count;
}

s32 dead_after_loop(ObjectList *list, s32 count) {
    Vector spare; /* rest */

    for (;;) {
        if (func_8003C2F0(count)) {
            return 1;
        }
    }
    spare.x = count; /* superfluous */
    list->type = spare.x; /* superfluous */
    return spare.x; /* superfluous */
}

s32 dead_after_if_else(ObjectList *list, s32 count) {
    if (count) {
        return 1;
    } else {
        return 2;
    }
    list->type = count; /* superfluous */
    return 3; /* superfluous */
}

s32 temporaries(ObjectList *list, s32 count) {
    s32 amount;
    s32 kind;

    kind = list->type;
    amount = kind + count;
    list->type = amount;
    return amount;
}

s32 constant_twice(ObjectList *list, s32 count) {
    s32 one;

    one = 0x12345;
    list->type = one;
    func_8003C2F0(count);
    one = 0x12345; /* superfluous */
    return one + count;
}

s32 constant_in_parameter(ObjectList *list, s32 count) {
    count = 0x12345;
    list->type = count;
    func_8003C2F0(count);
    return count;
}

s32 constant_nested(ObjectList *list, s32 count) {
    s32 one;

    if (count) {
        one = 0x12345;
        list->type = one;
        func_8003C2F0(count);
        list->type = one;
    }
    return count;
}

s32 copy_of_changed(ObjectList *list, s32 count) {
    s32 same;

    count++;
    same = count;
    list->type = same;
    return func_8003C2F0(count) + same;
}

#define STEP 4
s32 constant_from_macro(ObjectList *list, s32 count) {
    s32 offset = STEP;

    list->type = count + offset;
    return count;
}

s32 constant_plain(ObjectList *list, s32 count) {
    s32 offset = 4;

    list->type = count + offset;
    return count;
}

s32 not_not(ObjectList *list, s32 count) {
    list->type = !!(count == 3); /* superfluous */
    list->first = 0 ? NULL : list->first; /* condition */
    return count - 0 * count; /* superfluous */
}

s32 minus_zero_minus(ObjectList *list, s32 count) {
    list->type = 0 - (0 - count); /* superfluous */
    return count + (count - count); /* superfluous */
}

s32 shift_pair(ObjectList *list, s32 count) {
    list->type = (count * 4) / 4;
    return count << 16 >> 16;
}

s32 divide_self(ObjectList *list, s32 count) {
    list->type /= 1; /* superfluous */
    count %= 1; /* superfluous */
    count ^= count; /* superfluous */
    list->type -= list->type;
    return count;
}

s32 label_only(ObjectList *list, s32 count) {
    if (count) { /* superfluous */
        goto next; /* goto */
    }
next:
    list->type = count;
    return count;
}

s32 unused_parameter_hides(ObjectList *list, s32 count) {
    if (count == 5) { /* superfluous */
        count = 5;
    }
    return list->type;
}

s32 same_without_parameter(ObjectList *list, s32 count) {
    s32 total = list->type;

    if (total == 5) { /* superfluous */
        total = 5;
    }
    return total + count;
}

s32 label_hides(ObjectList *list, s32 count) {
    if (count) { /* superfluous */
        goto next; /* goto */
    }
next:
    return list->type;
}

s32 switch_dead(ObjectList *list, s32 count) {
    switch (count) { /* superfluous, switch */
    case 1:
        list->type = 5;
        break;
    default:
        list->type = 5;
        break;
    }
    return count;
}

s32 return_twice(ObjectList *list, s32 count) {
    if (count) { /* trick */
        return list->type;
    }
    return list->type;
}

s32 else_dead(ObjectList *list, s32 count) {
    if (count) {
        list->type = 5;
    } else {
        count = 0; /* superfluous */
    }
    return func_8003C2F0(count);
}

typedef struct {
    s32 used;
    s32 rest[7];
} Frame;
s32 stack_struct_partly(ObjectList *list, s32 count) {
    Frame frame; /* rest */

    frame.used = func_8003C2F0(count);
    return frame.used + list->type;
}

s32 stack_union_padding(ObjectList *list, s32 count) {
    s32 spare[2]; /* rest, trick */

    if (count) {
        spare[0] = count;
        list->type = spare[0];
    }
    return func_8003C2F0(count);
}

s32 long_expression_dots(ObjectList *list, s32 count) {
    s32 total = count + list->type;
    s32 *all = &total; /* constant */

    return all[0];
}

s32 void_zero_ternary(ObjectList *list, s32 count) {
    count ? (void)0 : (void)0; /* effect */
    list->type = count;
    return count;
}

s32 one_as_condition_text(ObjectList *list, s32 count) {
    if (count == 1 || count != 1) { /* superfluous */
        list->type = count;
    }
    if (count > 5 && count < 3) { /* superfluous */
        list->type = 0;
    }
    return count;
}

s32 pointer_never_null(ObjectList *list, s32 count) {
    s32 total = count;

    total++;
    if (&total) { /* trick */
        list->type = count;
    }
    if (&list->type) {
        list->type = 5;
    }
    return total;
}

s32 one_case(ObjectList *list, s32 count) {
    switch (count) { /* switch */
    case 5:
        list->type = 5;
    default:;
    }
    return count;
}

s32 if_zero_text(ObjectList *list, s32 count) {
    if (count != count + 1) { /* trick */
        list->type = 5;
    }
    if (count * 2 == count + count) { /* superfluous */
        list->type++;
    }
    return count;
}

s32 block_in_if(ObjectList *list, s32 count) {
    if (list->type) {
        s32 total = count;

        list->type = total + count; /* trick */
    }
    if (1 == 1 && count) { list->type = 3; } /* condition */
    return count;
}

s32 needed_copy(ObjectList *list, s32 count) {
    s32 same = count; /* copy */

    while (same > list->type) {
        list++;
    }
    return same + count;
}

s32 detour(ObjectList *list, s32 count) {
    list->first = &*list->first->next; /* superfluous */
    return *&count + *&list->type; /* superfluous */
}

s32 static_counter(s32 count) {
    static s32 calls = 3;

    calls += count * 1; /* superfluous */
    return calls;
}

s32 below_zero(u32 amount) {
    if (amount < 0) { /* superfluous, warning */
        return 5;
    }
    return amount;
}

s32 nothing_at_all(s32 count) {
    (void)0; /* effect */
    return count * 3;
}
