#include "../compiler/common.h"

#define DEBUG 0
#define ROUNDS 1
#define ALWAYS if (1)
#define TRUE 1
void report(s32 count);
s32 forever_with_return(ObjectList *list, s32 count) {
    while (1) { /* once */
        s32 total = count * 3;

        list->type = total;
        return total + count;
    }
}

s32 loop_with_null(ObjectList *list, s32 count) {
    while (list != NULL) { /* once */
        list->type = count;
        break;
    }
    return count;
}

s32 loop_with_option(ObjectList *list, s32 count) {
    while (list) { /* once */
        list->type = count;
        if (DEBUG) { /* option */
            report(count);
        }
        break;
    }
    return count;
}

s32 loop_in_loop(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < 4; i++) {
        while (list[i].type == 5) { /* once */
            list[i].type = i;
            count++;
            break;
        }
    }
    return count;
}

s32 loop_with_switch(ObjectList *list, s32 count) {
    while (count) { /* once */
        switch (list->type) {
        case 1:
            return 5;
        case 2:
            count = 3;
            break;
        default:
            goto out; /* goto */
        }
        list->type = count;
        break;
    }
out:
    return count;
}

s32 loop_that_goes_on(ObjectList *list, s32 count) {
    while (count) {
        switch (list->type) {
        case 1:
            count--;
            continue;
        case 2:
            goto next; /* goto */
        }
        break;
next:
        list++;
    }
    return count;
}

s32 dead_loop(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < 4; i++) { /* trick */
        if (DEBUG) { /* option */
            report(i);
        }
    }
    list->type = count;
    return func_8003C2F0(count) + count;
}

s32 inside_one_round(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < ROUNDS; i++) { /* option */
        if (count) { /* trick */
            list[i].type = count;
        } else {
            list[i].type = count;
        }
    }
    return count;
}

s32 behind_a_switch(ObjectList *list, s32 count) {
    if (DEBUG && list) { /* option */
        report(count);
    }
    if (!DEBUG) { /* option */
        list->type = count - count; /* superfluous */
    } else {
        report(3);
    }
    return count;
}

s32 condition_in_a_macro(ObjectList *list, s32 count) {
    ALWAYS { /* condition */
        list->type = count;
    }
    return count;
}

#define WHEN(test) if (test)
#define SELECT(test, one, other) ((test) ? (one) : (other))
s32 condition_as_argument(ObjectList *list, s32 count) {
    WHEN(1) { /* condition */
        list->type = count;
    }
    return SELECT(TRUE, count, list->type);
}

void hidden_offset(Object *object, void *place) {
    void *any = object;
    char *bytes = any;
    void *middle = bytes + 0x14; /* offset */
    s32 *word = middle; /* offset */

    *word = 5;
}

s32 hidden_cast(Object *object) {
    void *any = object;
    Vector *vector = any; /* pointer */

    return vector->z;
}

s32 words_as_pointers(void **object) {
    return (s32)object[5]; /* index */
}

typedef struct { /* unknown */
    s32 words[20];
} Raw;
s32 struct_of_words(Raw *raw) {
    return raw->words[5];
}

s32 number_as_address(Object *object) {
    s32 place = (s32)object + 0x14;

    return *(s32 *)place; /* offset */
}

typedef void Failure(s32 code);
volatile Failure fail; /* volatile */
volatile void stop(s32 code); /* volatile */
typedef s32 Pure(s32 count);
extern const Pure calculate; /* const */
extern const s32 limit; /* const */
extern s32 *const place; /* const */
typedef struct {
    const s32 type; /* const */
} Fixed;
s32 functions(Fixed *fixed, s32 count) {
    if (count == 0) {
        fail(5);
    }
    if (count == 1) {
        stop(5);
    }
    return calculate(count) + limit + fixed->type + *place;
}

typedef struct {
    s32 used, words[16];
} Large;
s32 stack_in_parts(s32 count) {
    s32 total[1][8]; /* rest */
    Large large; /* rest */

    total[0][0] = func_8003C2F0(count);
    large.used = func_8003C364(count);
    large.words[0] = total[0][0];
    return large.used + large.words[0];
}

s32 stack_with_a_loop(s32 count) {
    s32 totals[2][8]; /* rest */
    s32 i;

    for (i = 0; i < 8; i++) {
        totals[1][i] = func_8003C2F0(i);
    }
    return totals[1][count];
}

void take(Vector *vector), take_one(s32 *number);
s32 stack_by_address(s32 count) {
    Vector whole, part; /* rest */

    take(&whole);
    take_one(&part.y);
    return whole.x + part.y;
}

s32 array_of_variables(ObjectList *list, s32 count) {
    s32 values[3]; /* trick */

    values[0] = list->type + count;
    values[1] = list[1].type * count;
    values[2] = values[0] - values[1];
    func_8003C2F0(values[2]);
    return values[0] * values[1] + values[2];
}

s32 index_detours(ObjectList *list, s32 count) {
    s32 i, total = (&count)[0] + *(&count + 0); /* superfluous */

    for (i = 1; i < count + 1; i++) {
        total += (list + 1)[i - 2].type + i[list].type; /* superfluous */
    }
    return total;
}

void sums(ObjectList *list, s32 count, s32 total) {
    list[0].type = -(-count - total);
    list[1].type = ~(~count + total); /* trick */
    list[2].type = (count ^ total) + ((count & total) << 1); /* trick */
    list[3].type = count + total + list->type - total; /* superfluous */
    list[4].type = (count + 8) + (total - 8); /* superfluous */
    list[5].type = count ^ list->type ^ count; /* superfluous */
}

s32 truths(ObjectList *list, s32 count) {
    if ((count > 5) * (list->type == 3)) { /* truth */
        list->type = 5;
    }
    if ((count == list->type) == 1) { /* truth */
        list->type = 7;
    }
    if (((count & 3) == list->type) & (count < 7)) { /* truth */
        list->type = 7;
    }
    if (list - D_80068EA0 == 0) { /* trick */
        return 5;
    }
    return count;
}

s32 empty_cases(ObjectList *list, s32 count) {
    switch (count) {
    case 0:
        return 3;
    case 1:
        return 9;
    case 2:
        return 4;
    case 3:
        return list->type;
    case 4: /* trick */
        break;
    }
    return 0;
}

s32 cases_with_default(ObjectList *list, s32 count) {
    switch (count) {
    case 1:
        list->type = 5;
        break;
    case 2:
        list->type = 7;
        break;
    case 3: /* trick */
    case 5:
    default:
        list->type = 9;
        break;
    }
    return count;
}

s32 same_end(ObjectList *list, s32 count) {
    if (count) {
        list->type = func_8003C2F0(count);
        list[1].type = func_8003C364(count) + list[2].type * 5;
    } else {
        list->type = 7;
        list[1].type = func_8003C364(count) + list[2].type * 5;
    }
    return count;
}

s32 extra(); /* prototype */
s32 extra_arguments(ObjectList *list, s32 count) {
    return extra(list, count, count, 0) + extra(); /* prototype */
}

s32 constant_for_two(ObjectList *list, s32 count) {
    s32 value;

    value = 0x12345; /* constant */
    list->type = value;
    func_8003C2F0(value);
    list->type = value;
    value = count * 3;
    return value + list->type;
}

#define FORCE(name) (*(volatile s32 *)&(name))
#define SUM(one, other) (-(-(one) - (other)))
s32 in_macros(ObjectList *list, s32 count) {
    list->type = FORCE(count); /* volatile */
    return SUM(count, list->type);
}

extern s32 single[]; /* size */
s32 without_size(s32 count) {
    single[0] += count;
    return single[0];
}

s32 data_80060a90(s32 var_1c, s32 reg3) { /* name, number */
    s32 tempA = var_1c * 3; /* number */
    s32 ret_v0 = tempA * reg3; /* number */
    s32 val1 = ret_v0 * 5; /* number */

    return val1;
}

typedef struct { /* unknown */
    s32 field_0x1c;
    s32 field5_0x2c; /* name */
    s32 m_30;
    s32 _44;
} Fields;
s32 fields(Fields *fields) {
    return fields->m_30;
}

s32 never(ObjectList *list, s32 count) {
    while (0) { /* condition */
        list->type = 5;
    }
    return count;
}

void dead_side(s32 count, s32 total) {
    count, func_8003C2F0(total); /* comma, effect, warning */
    func_8003C2F0(total), count; /* comma, effect */
}

s32 constant_pointer(Object *object) {
    s32 *const words = (s32 *)object;

    words[5] = 7; /* offset */
    return ((s32 *const)object)[7]; /* offset */
}

s32 before_the_start(void) {
    return (D_80068EA0 - 1)->type; /* offset */
}

s32 far_apart(ObjectList *list, s32 count) {
    count += 5; /* superfluous */
    list[0].type = 1;
    list[1].type = 3;
    list[2].type = 7;
    count -= 5;
    return count;
}

s32 reversed_stack(s32 count) {
    s32 values[4]; /* rest, trick */

    1[values] = func_8003C2F0(count); /* superfluous */
    return 1[values] + count; /* superfluous */
}

s32 jump_to_address(s32 count) {
    void *place = count ? &&one : &&other; /* extension */

    goto *place; /* extension */
one:
    return 5;
other:
    return count;
}

typedef struct { /* unknown */
    s32 type;
    s32 unk_04, unk_08, unk_0C;
} HardlyKnown;
s32 hardly_known(HardlyKnown *object) {
    return object->type;
}

s32 numbers_at_the_end(s32 count) {
    *(volatile s32 *)0x1F801810 = count; /* hardware, volatile */
    *(s32 *)0x80760A90 = count; /* address */
    return func_8003C2F0(0x801FFF00); /* hardware */
}

s32 field_of_nothing(void) {
    return (s32)&((Object *)0)->next; /* pointer */
}

s32 unsigned_distance(u32 count, u32 total) {
    return count - total > 0; /* trick */
}

s32 around_an_endless_loop(ObjectList *list, s32 count) {
    while (count) { /* once */
        while (1) {
            count = func_8003C2F0(count);
            if (count == list->type) {
                return 5;
            }
        }
    }
    return 3;
}

s32 around_a_full_switch(ObjectList *list, s32 count) {
    while (count) { /* once */
        switch (list->type) {
        case 1:
            return 5;
        case 2:
            return count;
        default:
            return 7;
        }
    }
    return 3;
}

s32 loop_behind_a_label(ObjectList *list, s32 count) {
    while (count) {
        if (list->type == 5) {
            goto next; /* goto */
        }
        count = func_8003C2F0(count);
        break;
next:
        list++;
    }
    return count;
}

s32 row_with_a_gap(s32 *words, s32 count) {
    s32 total = 0;

    while (count--) {
        total += words[0] * words[1]; /* index */
        words += 5; /* index */
    }
    return total;
}

s32 guest_of_a_mask(s32 count, s32 total, s32 mask, s32 half) {
    return count ^ mask ^ total ^ half ^ mask; /* trick */
}

s32 array_of_places(ObjectList *list, s32 count) {
    s32 *places[3]; /* trick */

    places[0] = &list[0].type;
    places[1] = &list[1].type;
    places[2] = &list[2].type;
    *places[0] = count;
    *places[1] = count;
    return *places[2];
}

s32 array_beside(ObjectList *list, s32 count) {
    s32 *first, *places[2], i; /* trick */

    places[0] = &list->type;
    places[1] = &list[1].type;
    first = places[1];
    for (i = 0; i < count; i++) {
        *places[0] += func_8003C2F0(*first);
    }
    return *places[1];
}

s32 array_with_values(ObjectList *list, s32 count) {
    s32 numbers[2] = {5}; /* trick */

    list->type = numbers[0];
    list[1].type = numbers[1];
    return count;
}

s32 too_few_values(Object *object, s32 count) {
    s32 values[3] = {*(s32 *)((u8 *)object + 0x14)}; /* offset */

    return values[count];
}

s32 with_attribute(ObjectList *list, s32 count) __attribute__((unused)); /* extension */
s32 with_attribute(ObjectList *list, s32 count) {
    list->type = count + 1 - 1; /* superfluous */
    return count;
}

#define CLEAR(object, amount) do { (object).type = amount; (object).first = NULL; } while (0)
s32 macro_loop(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < count; i++) {
        s32 total = i * 3;

        CLEAR(list[i], total); /* trick */
        func_8003C2F0(count);
    }
    return count;
}

s32 reads_hardware(volatile s32 *status, s32 count) { /* volatile */
    if (*status) { /* trick */
        return count; /* trick */
    }
    return count; /* trick */
}

typedef s32 Three[3];
s32 array_with_a_type_name(ObjectList *list, s32 count) {
    Three values; /* trick */

    values[0] = list->type + count;
    values[1] = list[1].type * count;
    values[2] = values[0] - values[1];
    func_8003C2F0(values[2]);
    return values[0] * values[1] + values[2];
}
s32 values_with_a_type_name(ObjectList *list, s32 count) {
    Three values = {5}; /* trick, rest */

    list->type = values[0];
    list[1].type = values[2];
    return count;
}

s32 there_and_back(ObjectList *list, s32 count) {
    s32 range = list->type + 5; /* superfluous */
    s32 other;

    range -= 5;
    other = count ^ 3; /* superfluous */
    list[1].type = range;
    other ^= 3;
    return other * range;
}

s32 added_too_much(ObjectList *list, s32 count) {
    s32 total = list->type;

    total += count * 7 + 5; /* trick */
    total -= 5;
    return total;
}

s32 stored_before_another(ObjectList *list, s32 count) {
    s32 first = count, range = (list->type + 5), other = func_8003C2F0(count); /* superfluous */

    range -= 5;
    return range * other * first;
}

s32 other_order_of_operands(ObjectList *list, s32 count) {
    s32 range;

    range = 5 + list->type; /* superfluous */
    range = range - 5;
    return range * count;
}
