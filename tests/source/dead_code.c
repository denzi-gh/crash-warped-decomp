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

extern volatile u32 D_8003AE8C; /* volatile */
extern Vector D_8005A000;

s32 copy_of_fields(Vector *from) {
    Vector spare; /* dead */

    spare.x = from->x << 8;
    spare.y = from->y << 8;
    spare.z = from->z << 8;
    return func_8003C2F0(from->x);
}

s32 copy_of_all(Vector *from) {
    Vector spare = *from; /* dead */

    return func_8003C2F0(from->x);
}

s32 copy_of_global(s32 count) {
    Vector spare; /* dead */

    spare = D_8005A000;
    return func_8003C2F0(count);
}

s32 copy_in_table(Vector *from) {
    s32 spare[2]; /* dead */

    spare[0] = from->x;
    spare[1] = from->y;
    return func_8003C2F0(from->x);
}

s32 copy_of_two(Vector *from) {
    Vector spare; /* unused */

    spare.x = from->x;
    spare.y = from->y;
    return func_8003C2F0(from->x);
}

s32 copy_with_constant(Vector *from) {
    Vector spare; /* unused */

    spare.x = from->x;
    spare.y = from->y;
    spare.z = 0;
    return func_8003C2F0(from->x);
}

s32 copy_of_variables(s32 x, s32 y, s32 z) {
    Vector spare; /* unused */

    spare.x = x;
    spare.y = y;
    spare.z = z;
    return func_8003C2F0(x);
}

s32 copy_of_itself(Vector *from) {
    Vector spare; /* unused */

    spare.x = from->x;
    spare.y = from->y + spare.x;
    spare.z = from->z;
    return func_8003C2F0(from->x);
}

s32 copy_of_one(Vector *from) {
    s32 spare = from->x; /* unused */

    return func_8003C2F0(from->x);
}

s32 copy_with_sum(Vector *from) {
    Vector spare = *from; /* unused */

    spare.x += from->y;
    return func_8003C2F0(from->x);
}

s32 copy_of_time(s32 count) {
    u32 time = D_8003AE8C; /* unread */

    return func_8003C2F0(count);
}

s32 copy_of_own_volatile(s32 count) {
    volatile s32 spare = count; /* unused, volatile */
    s32 other = spare; /* unused */

    return func_8003C2F0(count);
}

s32 copy_in_parameter(Vector *from, Vector spare) { /* unused */
    spare = *from;
    return func_8003C2F0(from->x);
}

s32 copy_of_own(Vector *from) {
    Vector own;
    Vector spare; /* unused */

    own.x = from->x;
    own.y = from->y;
    own.z = from->z;
    spare = own;
    return func_8003C2F0(own.x + own.y + own.z);
}

s32 address_of_time(s32 count) {
    volatile u32 *spare = &D_8003AE8C; /* unused, volatile */

    return func_8003C2F0(count);
}

s32 copy_of_addresses(s32 count) {
    Vector *spare[2]; /* unused */

    spare[0] = &D_8005A000;
    spare[1] = &D_8005A000;
    return func_8003C2F0(count);
}

extern s32 D_8005A010[4];

s32 copy_of_tables(s32 count) {
    s32 *spare[2]; /* unused */

    spare[0] = D_8005A010;
    spare[1] = D_8005A010;
    return func_8003C2F0(count);
}

typedef struct {
    volatile u32 *count; /* volatile */
} Timer;

s32 copy_of_place(Timer *timer) {
    volatile u32 *spare = timer->count; /* unused, volatile */

    return func_8003C2F0(*timer->count);
}

s32 copy_in_loop(Vector *from, s32 count) {
    s32 total = 0;

    while (count) { /* once */
        Vector spare = *from; /* dead */

        total += from->y;
        count = 0;
    }
    return total;
}

s32 copy_beside_address(Vector *from, s32 count) { /* address */
    Vector spare = *from; /* dead */
    s32 high = 0x8006;
    s32 *place = (s32 *)(high << 16); /* pointer */

    return *place + count;
}

s32 copy_behind_end(Vector *from) {
    Vector spare; /* unused */

    return func_8003C2F0(from->x);
    spare = *from;
}

typedef struct {
    u32 low : 8;
    u32 high : 24;
} Packed;

s32 copy_in_register(Packed *from) {
    Packed spare = *from; /* unused */

    return func_8003C2F0(from->low);
}

s32 copy_somewhere(Vector *from, s32 count) {
    s32 spare[4]; /* unused */

    spare[count] = from->x;
    return func_8003C2F0(from->x);
}

typedef union { /* union */
    s32 small;
    s32 space[4];
} Either;

s32 copy_in_union(Vector *from) {
    Either spare; /* unused */

    spare.small = from->x;
    return func_8003C2F0(from->x);
}

s32 copy_in_steps(Vector *from) {
    s32 spare[4]; /* unused */
    s32 i;

    for (i = 0; i < 2; i++) { /* trick */
        spare[i] = from->x;
    }
    return func_8003C2F0(from->x);
}

s32 copy_in_list(Vector *from) {
    Vector spare = {from->x, 5, 6}; /* unused */

    return func_8003C2F0(from->x);
}

s32 copy_of_first(Vector *from) {
    s32 spare[4] = {from->x}; /* unused */

    return func_8003C2F0(from->x);
}

s32 time_in_struct(s32 count) {
    Vector spare; /* unused */

    spare.x = D_8003AE8C;
    return func_8003C2F0(count);
}

s32 time_in_table(s32 count) {
    u32 spare[2] = {D_8003AE8C}; /* unused */

    return func_8003C2F0(count);
}

s32 copy_of_nothing(Vector *from) {
    Vector spare; /* unused */

    spare.x = from->x * 0 + 5;
    spare.y = from->y & 0;
    spare.z = from->z ^ from->z;
    return func_8003C2F0(from->x);
}

s32 copy_of_argument(s32 x, s32 y) {
    s32 spare[2]; /* unused */

    spare[0] = *&x;
    spare[1] = *&y;
    return func_8003C2F0(x);
}

s32 copy_twice(Vector *from) {
    s32 spare[2]; /* unused */

    spare[0] = from->x;
    spare[0] = from->y;
    return func_8003C2F0(from->x);
}

typedef struct {
    Vector position;
    s32 sizes[2];
} Space;

s32 copy_of_nested(Space *from) {
    Space spare; /* dead */

    spare.position = from->position;
    spare.sizes[0] = from->sizes[0];
    spare.sizes[1] = from->sizes[1];
    return func_8003C2F0(from->sizes[0]);
}

s32 copy_on_top(Vector *from) {
    s32 spare[2]; /* unused */

    spare[0] += from->x;
    spare[1] += from->y;
    return func_8003C2F0(from->x);
}

s32 copy_behind_table(Vector *from) {
    s32 spare[2]; /* unused */

    spare[0] = from->x;
    spare[1] = from->y;
    spare[7] = from->z; /* offset */
    return func_8003C2F0(from->x);
}

s32 copy_with_shift(Vector *from, s32 shift) {
    s32 spare[2]; /* unused */

    spare[0] = from->x << shift;
    spare[1] = from->y << shift;
    return func_8003C2F0(from->x);
}

s32 whole_copy_twice(Vector *from) {
    Vector spare; /* unused */

    spare = *from;
    spare = from[1];
    return func_8003C2F0(from->x);
}

typedef struct {
    s32 value;
} One;

extern One D_8005B010[8];
extern s32 D_8005B030[8];

s32 copy_that_steers(One *from, s32 count) {
    s32 offset = count * 4;
    s32 total = from[count].value;
    One spare = D_8005B010[offset]; /* unused */

    if (total > offset) {
        total = D_8005B010[count].value + D_8005A000.z;
        from[1].value = offset;
    }
    return total * count;
}

s32 table_that_steers(One *from, s32 count) {
    s32 offset = count * 4;
    s32 total = from[count].value;
    s32 spare[1]; /* unused */

    spare[0] = D_8005B030[offset];
    if (total > offset) {
        total = D_8005B030[count] + D_8005A000.z;
        from[1].value = offset;
    }
    return total * count;
}

s32 copy_without_store(One *from, s32 count) {
    One spare = from[1]; /* unused */

    from[2].value = count;
    if (from[1].value > 5) {
        from[3].value = from[1].value;
    }
    return from[1].value;
}

s32 copy_behind_condition(Object *from, s32 count) {
    Object spare; /* unused */

    return func_8003C2F0(from->type);
    if (count) { /* superfluous */
        spare = *from;
    }
} /* warning */

typedef struct {
    s32 first;
    s32 second;
} Two;

s32 copies_in_branches(Vector *from, s32 count) {
    Vector spare; /* unused */

    if (count) { /* trick */
        spare = *from;
    } else {
        spare = from[1];
    }
    return func_8003C2F0(from->x);
}

s32 copy_with_hidden_part(Two *from) {
    Two spare; /* unused */

    spare.first = from->first;
    return func_8003C2F0(from->first);
    spare.second = from->second;
}

s32 copy_with_two_shifts(Vector *from) {
    s32 spare[2]; /* unused */

    spare[0] = from->x << 16 << 16;
    spare[1] = from->y << 16 << 16;
    return func_8003C2F0(from->x);
}

s32 copy_with_own_index(Vector *from) {
    s32 spare[2]; /* unused */

    spare[0] = from->x;
    spare[1] = from[spare[0]].y;
    return func_8003C2F0(from->x);
}

s32 copy_with_own_field(Two *from) {
    Two spare; /* unused */

    spare.first = from->first;
    spare.second = from[spare.first].second;
    return func_8003C2F0(from->first);
}

s32 copy_in_saved_register(One *from, s32 count) {
    s32 total;
    s32 offset = count * 4;
    One spare = D_8005B010[count]; /* unused */

    total = func_8003C2F0(count);
    total += func_8003C2F0(offset);
    D_8005B010[count].value = total;
    total = func_8003C2F0(total);
    return total + D_8005B010[count].value;
}

s32 table_in_saved_register(One *from, s32 count) {
    s32 total;
    s32 offset = count * 4;
    s32 spare[1]; /* unused */

    spare[0] = D_8005B010[count].value;
    total = func_8003C2F0(count);
    total += func_8003C2F0(offset);
    D_8005B010[count].value = total;
    total = func_8003C2F0(total);
    return total + D_8005B010[count].value;
}

typedef struct {
    u8 red, green, blue, code;
} Color;

s32 copy_of_color(Color *from) {
    Color spare; /* dead */

    spare.red = from->red;
    spare.green = from->green;
    spare.blue = from->blue;
    spare.code = from->code;
    return func_8003C2F0(from->red);
}

s32 copy_with_brackets(Two *from) {
    Two spare; /* dead */

    spare.first = (from)->first;
    spare.second = ((from))->second;
    return func_8003C2F0(from->first);
}

s32 copy_of_unnamed(Two *from) {
    struct { /* unused */
        s32 first;
        s32 second;
    } spare;

    spare.first = from->first;
    spare.second = from->second;
    return func_8003C2F0(from->first);
}

s32 copy_with_own_type(Vector *from) {
    struct Local {
        s32 x, y;
    };
    struct Local spare; /* unused */

    spare.x = from->x;
    spare.y = from->y;
    return func_8003C2F0(from->x);
}

struct Same {
    s32 x, y;
};

s32 copy_with_type_twice(One *from, s32 count) {
    struct Same {
        s32 value;
    };
    s32 total;
    s32 offset = count * 4;
    struct Same spare; /* unused */

    spare.value = D_8005B010[count].value;
    total = func_8003C2F0(count);
    total += func_8003C2F0(offset);
    D_8005B010[count].value = total;
    total = func_8003C2F0(total);
    return total + D_8005B010[count].value;
}
