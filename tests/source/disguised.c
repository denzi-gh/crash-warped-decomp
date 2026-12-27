#include "../compiler/common.h"

extern __volatile__ ready; /* volatile, warning */
s32 volatile_keyword(ObjectList *list, s32 count) {
    ready = 1;
    ready = count;
    return ready;
}

#define LEAVE goto out
s32 macro_goto(ObjectList *list, s32 count) {
    if (count) {
        LEAVE; /* goto */
    }
    if (list->type) {
        LEAVE; /* goto */
    }
    list->type = 1;
out:
    return count;
}

s32 names(ObjectList *list, s32 count, s32 in_stack_00000010) { /* name */
    s32 var_ret = count + 1; /* name */
    s32 v10 = var_ret * 2; /* number */
    s32 v12 = v10 * 3; /* number */
    s32 sp = v12 * 4; /* number */
    s32 iRam80060a90 = sp * 5; /* name */
    s32 arg_sp10 = iRam80060a90 * 7; /* name */
    s32 joined_r0x80012345 = arg_sp10 * in_stack_00000010; /* name */
    s32 temp = joined_r0x80012345 * 3; /* number, trick */
    s32 tmp_v0 = temp * 9; /* number, trick */
    s32 newVar = tmp_v0 * 11; /* number, trick */
    s32 s8_1 = newVar * 3; /* number, trick */
    s32 uVar1_ = s8_1 * 5; /* name */

    if (uVar1_) {
        goto block_12; /* goto */
    }
    if (v10) {
        goto loop_3; /* goto */
    }
    if (v12) {
        goto dummy_label_123456; /* goto */
    }
    if (sp) {
        goto caseD_3; /* goto */
    }
    count++;
block_12: /* name */
    count++;
loop_3: /* name */
    count++;
dummy_label_123456: /* name */
    count++;
caseD_3: /* name */
    return count + list->type;
}

#define JOIN_NAME(one, other) one##other
s32 name_pasted(ObjectList *list, s32 count) {
    s32 JOIN_NAME(temp_, v0) = count * list->type; /* name */

    return JOIN_NAME(temp_, v0) + 1;
}

#define JOIN_WORD(one, other) one##other
#define NO_OPERATION JOIN_WORD(as, m)("")
s32 asm_pasted(ObjectList *list, s32 count) {
    JOIN_WORD(as, m)(""); /* assembly */
    NO_OPERATION; /* assembly */
    list->type = count;
    return count;
}

s32 label_value(ObjectList *list, s32 count) {
    void *place = &&out; /* extension */

    list->first = place;
out:
    return count;
}

s32 warning_always(ObjectList *list, s32 count) {
    return always_update(count) + list->type; /* prototype, warning */
}

void *alloca(u32 size);
s32 uses_alloca(ObjectList *list, s32 count) {
    alloca(8); /* extension */
    return func_8003C2F0(count) + list->type;
}

#define KEPT_WORD volatile
s32 macro_volatile_word(ObjectList *list, s32 count) {
    list->type = *(KEPT_WORD *)&count; /* volatile, warning */
    return count;
}

#define KEPT_TOTAL volatile
s32 macro_volatile_behind(ObjectList *list, s32 count) {
    s32 KEPT_TOTAL total = count; /* volatile */

    list->type = total;
    return total;
}

#define KEPT_FLAG volatile
static KEPT_FLAG prepared; /* volatile, warning */
s32 macro_volatile_static(ObjectList *list, s32 count) {
    prepared = count;
    return list->type;
}

#define FAST register
s32 macro_register_word(ObjectList *list, s32 count) {
    FAST s32 total = count; /* register */
    return list->type + total;
}

#define WAIT(name) volatile s32 name
s32 macro_wait_function(ObjectList *list, s32 count) {
    WAIT(total); /* volatile */
    WAIT(other); /* volatile */

    total = count;
    other = count;
    return list->type + total + other;
}

typedef s32 volatile Waiting; /* volatile */
typedef Waiting Slow; /* volatile */
s32 typedef_macro_volatile(ObjectList *list, s32 count) {
    Slow total = count; /* volatile */
    return list->type + total;
}

typedef struct {
    volatile s32 word; /* volatile */
} Box;
s32 struct_volatile(ObjectList *list, s32 count) {
    Box box;

    box.word = count;
    ((Box *)list)->word = count; /* pointer */
    return list->type + box.word;
}

#define LEAVE_IF(test, place) if (test) goto place
s32 goto_macro_argument(ObjectList *list, s32 count) {
    if (count == 9) { /* trick */
        goto out; /* goto */
    }
    LEAVE_IF(count, out); /* goto */
    LEAVE_IF(count > 1, out); /* goto, superfluous */
    list->type = 1;
    LEAVE_IF(list->type, out); /* goto, superfluous */
    list->type = 2; /* superfluous */
out:
    return count;
}

s32 volatile_void(ObjectList *list, s32 count) {
    s32 *place = &count; /* unused */

    *place; /* effect */
    (void)*place; /* void */
    return count;
}

void touch(void *place);
s32 barrier_by_address(ObjectList *list, s32 count) {
    s32 total = count * 3;
    s32 *place = &total; /* constant */

    *place = *place + 1;
    list->type = total;
    return total;
}

s32 explained_register(ObjectList *list, s32 count) {
    register s32 i; /* register */

    for (i = 0; i < count; i++) {
        list[i].type = i;
    }
    return count;
}

extern volatile s32 ticks; /* volatile */
static volatile s32 *clock = &ticks; /* volatile */
s32 table[2] = { (s32)4, (s32)5 };
s32 file_scope(void) {
    return *clock + table[0];
}

#define STEP_TWICE(list, count) (list)->type = (s32)(count); (list)->type = (s32)(count)
#define NARROWED(amount) ((s32)(amount))
s32 macro_parts(ObjectList *list, s32 count) {
    STEP_TWICE(list, count); /* superfluous */
    return NARROWED(count);
}

#define NOTHING() ((void)0)
#define SKIP do {} while (0)
s32 semicolon_macro(ObjectList *list, s32 count) {
    NOTHING();
    SKIP; /* once */
    list->type = count;
    return count;
}

typedef union Both Both;
struct Item { union { s32 whole; s16 half[2]; } u; }; /* union */
s32 union_forward(struct Item *item) {
    return item->u.half[1];
}

typedef struct { /* unknown */
    u8 unk_00[0x40];
    s16 unk_40[4];
    s32 unk_48[10];
    s32 unk_70;
    s32 unk_74;
    s32 unk_78;
    s32 position;
} Actor;
typedef struct { /* unknown */
    s32 f0, f4, f8, fC, f10, f14;
} Plain;
typedef struct {
    s32 a, b, c, d, e, f;
} Letters;
typedef struct { /* unknown */
    s32 field_00;
    s32 field0C;
    s32 unknown1;
    s32 unused;
    s32 word5;
} NumberedWords;
s32 unknown_arrays(Actor *actor, Plain *plain, Letters *letters, NumberedWords *words) {
    return actor->position + plain->f14 + letters->f + words->word5;
}

s32 register_names(ObjectList *list, s32 count) {
    s32 reg_v0 = count * 3; /* number */
    s32 s16_tmp = reg_v0 * 5; /* number */
    s32 var1 = s16_tmp * 7; /* number */
    s32 var_1 = var1 * 7; /* number */
    s32 local1 = var_1 * 7; /* number */
    s32 stack_10 = local1 * 9; /* number */
    s32 r4 = stack_10 * 3; /* number */
    s32 tmp = r4 * 5; /* number */
    s32 x1 = tmp * 3;
    return x1 + list->type;
}

s32 static_global_goto(ObjectList *list, s32 count) {
    if (count == 3) goto out; /* goto */
    if (count == 4) goto out; /* goto */
    list->type = 1; if (count == 5) goto out; if (count == 7) goto out; /* goto */
    list->type = 3;
out:
    return count;
}

#define TWICE(place, amount) do { place = (s32)(amount); place = (s32)(amount); } while (0)
s32 macro_twice_same(ObjectList *list, s32 count) {
    TWICE(list->type, count); /* superfluous */
    return count;
}
