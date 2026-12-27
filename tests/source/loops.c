#include "../compiler/common.h"

#define FALSE 0
s32 do_while_macro_zero(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (FALSE);
    return count + 1;
}

s32 do_while_null(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (NULL);
    return count + 1;
}

enum { NEVER, ALWAYS };
s32 do_while_enum(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (NEVER);
    return count + 1;
}

#define STOP break
s32 do_break_in_macro(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
        STOP;
    } while (count);
    return count + 1;
}

s32 do_sizeof(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (sizeof(s32) != 4);
    return count + 1;
}

#define BLOCK(first, second) do { first; second; } while (0)
s32 macro_wraps_code(ObjectList *list, s32 count) {
    BLOCK(list->type = count, count++); /* once */
    return count;
}

s32 while_counter(ObjectList *list, s32 count) {
    s32 i = 0; /* trick */

    while (i < 1) { /* once */
        list->type = count;
        i++;
    }
    return count + 1;
}

s32 for_i_plus_1(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < 1; i = i + 1) { /* once */
        list->type = count;
    }
    return count + 1;
}

s32 for_reversed(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; 1 > i; i++) { /* once */
        list->type = count;
    }
    return count + 1;
}

s32 for_not(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; !i; i++) { /* once */
        list->type = count;
    }
    return count + 1;
}

s32 for_start_outside(ObjectList *list, s32 count) {
    s32 i = 0; /* trick */

    for (; i < 1; i++) { /* once */
        list->type = count;
    }
    return count + 1;
}

s32 for_comma_start(ObjectList *list, s32 count) {
    s32 i;
    s32 total;

    for (i = 0, total = 0; i < 1; i++) { /* once */
        total += count;
        list->type = count;
    }
    return total + 1;
}

s32 do_assignment_condition(ObjectList *list, s32 count) {
    s32 i;

    do { /* once */
        list->type = count;
    } while ((i = 0));
    return count + 1 + i; /* superfluous */
}

s32 if_assignment(ObjectList *list, s32 count) {
    s32 total;

    if ((total = 1)) { /* superfluous */
        list->type = count;
    }
    return count + total;
}

s32 if_sizeof(ObjectList *list, s32 count) {
    if (sizeof(s32) == 4) { /* condition */
        list->type = count;
    }
    return count + 1;
}

s32 while_both_jump(ObjectList *list, s32 count) {
    while (1) { /* once */
        list->type = count;
        if (count) {
            break;
        } else {
            break;
        }
    }
    return count + 1;
}

s32 while_both_jump_text(ObjectList *list, s32 count) {
    while (1) { /* once */
        list->type = count;
        if (count) {
            count++;
            break;
        } else {
            count--;
            break;
        }
    }
    return count + 1;
}

s32 loop_with_dead_continue(ObjectList *list, s32 count) {
    while (1) { /* once */
        list->type = count;
        if (count & 1 & 2) {
            continue;
        }
        break;
    }
    return count + 1;
}

s32 for_pointer(ObjectList *list, s32 count) {
    ObjectList *place;

    for (place = list; place < list + 1; place++) { /* once */
        place->type = count;
    }
    return count + 1;
}

s32 if_and_masks(ObjectList *list, s32 count) {
    if (count & 1 & 2) { /* superfluous */
        list->type = count;
    }
    return count + 1;
}

s32 string_condition(ObjectList *list, s32 count) {
    if ("x") { /* condition */
        list->type = count;
    }
    return count + 1;
}

s32 do_not_string(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (!"x");
    return count + 1;
}

s32 while_flag(ObjectList *list, s32 count) {
    s32 again = 1;

    while (again) { /* once */
        list->type = count;
        again = 0;
    }
    return count + 1;
}

s32 switch_true(ObjectList *list, s32 count) {
    switch (sizeof(s32)) { /* condition, switch */
    case 4:
        list->type = count;
        break;
    default:
        break;
    }
    return count + 1;
}

s32 do_sizeof_pointer(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (sizeof(void *) == 8);
    do { /* once */
        list->type += count;
    } while (count & 0x100 & 0xFF);
    return count;
}

static const s32 zero = 0;
s32 static_const_fold(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (zero);
    return count + zero; /* superfluous */
}

s32 wrapped_in_true_loop(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < 2; i++) { /* once */
        if (i == 0) {
            list->type = count;
        }
    }
    return count;
}

s32 loop_via_do_variable(ObjectList *list, s32 count) {
    s32 again;

    do { /* once */
        again = 0;
        list->type = count;
    } while (again);
    return count;
}

s32 number_suffix(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (0.0);
    do { /* once */
        list->type += count;
    } while (L'\0');
    return count;
}

#define LEAVE_LOOP(name, amount) name = amount; break
s32 break_macro(ObjectList *list, s32 count) {
    s32 total = count * 3; /* superfluous */

    do { /* once */
        list->type = count;
        LEAVE_LOOP(total, 5);
    } while (count);
    return total;
}

#define WRAP_BEGIN do
#define WRAP_END while (0)
s32 header_loop(ObjectList *list, s32 count) {
    WRAP_BEGIN { /* once */
        list->type = count;
    } WRAP_END;
    return count;
}

#define NEVER 0
s32 condition_macro_false(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
        if (count == 5) {
            break;
        }
        list->type++;
    } while (NEVER);
    return count;
}

#define RESULT_OK_TEXT (RESULT_OK + 255)
s32 do_enum_like(ObjectList *list, s32 count) {
    do { /* once */
        list->type = count;
    } while (RESULT_OK_TEXT);
    return count;
}

void only_counted(s32 count) {
    s32 spare = 0; /* unused */

    for (; count > 0; spare++) {
        count = func_8003C2F0(count);
    }
}

s32 block_in_header(s32 count) {
    s32 i;

    for (i = ({ s32 one = 5; one + count; }); i < 9; i++) { /* effect, extension, unused */
        func_8003C2F0(i);
    }
    return i;
}
