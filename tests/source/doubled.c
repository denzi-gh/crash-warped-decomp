#include "../compiler/common.h"
#include "include/access.h"

s32 freed_twice(ObjectList *list, s32 count) {
    if (!IS_FULL(list)) {
        list->type = 1;
        list->first = NULL;
        return 5;
    }
    if (count == 3 || count == 7) {
        if (IS_FULL(list)) { /* superfluous */
            func_8003C364(count);
        }
        list->type = 1; /* double */
        list->first = NULL;
        return 5;
    }
    return count;
}

s32 one_condition(ObjectList *list, s32 count) {
    if (!IS_FULL(list) || count == 3 || count == 7) {
        if (IS_FULL(list)) {
            func_8003C364(count);
        }
        list->type = 1;
        list->first = NULL;
        return 5;
    }
    return count;
}

void doubled_without_result(ObjectList *list, s32 count) {
    if (count == 3) {
        func_8003C364(count);
        list->type = count;
        return;
    }
    if (count > 9) {
        func_8003C2F0(count);
        func_8003C364(count); /* double */
        list->type    =    count;
        return;
    }
    list->first = NULL;
}

s32 doubled_in_cases(ObjectList *list, s32 count) {
    switch (count) {
    case 3:
        func_8003C364(count);
        list->type = 7;
        return 1;
    case 4:
        list->first = NULL;
        break;
    case 9:
        func_8003C364(count); /* double */
        list->type = 7;
        return 1;
    default:
        func_8003C364(count); /* double */
        list->type = 7;
        return 1;
    }
    return count;
}

s32 doubled_at_the_end(ObjectList *list, s32 count) {
    if (count > 9) {
        for (; count > 9; count--) {
            func_8003C364(count);
        }
        list->first = NULL;
        return count;
    }
    list->type = count;
    for (; count > 9; count--) { /* double, trick */
        func_8003C364(count);
    }
    list->first = NULL;
    return count;
}

s32 short_exits(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 0;
        return 1;
    }
    if (count == 9) {
        func_8003C364(count);
        list->type = 0;
        return 1;
    }
    list->first = NULL;
    list->type = 0;
    return 0;
}

s32 other_order(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 7;
        func_8003C364(count);
        return 1;
    }
    func_8003C364(count);
    list->type = 7;
    return 1; /* trick */
}

typedef struct {
    ObjectList *data;
    u16 state;
    u16 users;
} Loaded;
extern s32 *D_80061A6C;
s32 loaded_twice(Loaded *page) {
    if (!IS_USED(page)) {
        page->state = 1;
        page->users = 0;
        return 5;
    }
    if (page->data->type == 1 || page->data->type == 3 || page->data->type == 4) {
        if (IS_USED(page)) { /* trick */
            D_80061A6C[page->users] = -18;
        }
        page->state = 1; /* double */
        page->users = 0;
        return 5;
    }
    func_8003C364(page->users);
    return 3;
}

void left_away(ObjectList *list, s32 count) {
    if (count == 3) {
        func_8003C364(count);
        list->type = count;
        list->first = NULL;
        return;
    }
    func_8003C2F0(count);
    func_8003C364(count); /* double */
    list->type = count;
    list->first = NULL;
}

void ends_continue(ObjectList *list, s32 count) {
    for (; count > 0; count--) {
        if (list[count].type == 3) {
            func_8003C364(count);
            list->type = 7;
            list->first = NULL;
            continue;
        }
        if (list[count].type == 9) {
            func_8003C364(count); /* double */
            list->type = 7;
            list->first = NULL;
            continue;
        }
        func_8003C2F0(count);
    }
}

void ends_break(ObjectList *list, s32 count) {
    switch (count) {
    case 3:
        func_8003C364(count);
        list->type = 7;
        list->first = NULL;
        break;
    case 5:
        func_8003C2F0(count);
        break;
    case 9:
        func_8003C364(count); /* double */
        list->type = 7;
        list->first = NULL;
        break;
    }
}

s32 ends_goto(ObjectList *list, s32 count) {
    if (count == 3) {
        func_8003C364(count);
        list->type = 7;
        list->first = NULL;
        goto out; /* goto */
    }
    if (count > 9) {
        func_8003C364(count); /* double */
        list->type = 7;
        list->first = NULL;
        goto out; /* goto */
    }
    count = func_8003C2F0(1);
out:
    return count;
}

s32 one_big_statement(ObjectList *list, s32 count) {
    if (count == 3) {
        if (list->type != 7) {
            func_8003C364(count);
            list->type = 7;
            list->first = NULL;
            func_8003C2F0(count);
        }
        return 1;
    }
    if (count > 9) {
        if (list->type != 7) { /* double */
            func_8003C364(count);
            list->type = 7;
            list->first = NULL;
            func_8003C2F0(count);
        }
        return 1;
    }
    return 2;
}

s32 other_spelling(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 7;
        list->first = NULL;
        return 5;
    }
    if (count > 9) {
        list->type = 7; /* double */
        list->first = NULL;
        return (5);
    }
    return 3;
}

s32 labelled(ObjectList *list, s32 count) {
    if (count == 3) {
        func_8003C364(count);
        list->type = 7;
        list->first = NULL;
        return 5;
    }
    if (count > 9) {
        goto end; /* goto */
    }
    func_8003C2F0(count);
    func_8003C364(count); /* double */
    list->type = 7;
    list->first = NULL;
end:
    return 5; /* trick */
}

s32 three_cases(ObjectList *list, s32 count) {
    switch (count) {
    case 1:
        list->type = 7;
        break;
    case 2:
        func_8003C364(1);
        return 1;
    case 3:
        list->first = NULL;
        break;
    case 4:
        func_8003C364(1);
        return 1;
    }
    return 0;
}

s32 only_returns(ObjectList *list, s32 count) {
    switch (count) {
    case 1:
        func_8003C364(1);
        return 0;
    case 2:
        list->type = 7;
        return 1;
    case 3:
        func_8003C364(2);
        return 0;
    case 4:
        list->type = 7;
        return 1;
    }
    return 0;
}

s32 error_exits(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 0;
        return -1;
    }
    if (func_8003C364(count) < 0) {
        list->type = 0;
        return -1;
    }
    return 0;
}

#define LOG(text) ((void)0)
s32 with_log(ObjectList *list, s32 count) {
    if (count == 3) {
        LOG("a");
        list->type = 0;
        return 1;
    }
    if (count == 7) {
        LOG("a");
        list->type = 0;
        return 1;
    }
    return count;
}

s32 two_loops(ObjectList *list, s32 count) {
    s32 i;

    for (i = 0; i < 8; i++) {
        func_8003C364(i);
        list[i].type = 0;
    }
    for (i = 20; i < count; i++) {
        func_8003C364(i);
        list[i].type = 0;
    }
    return count;
}

s32 same_macro(ObjectList *list, s32 count) {
    if (!IS_FULL(list)) {
        return 1;
    }
    if (IS_FULL(list)) { /* superfluous */
        func_8003C364(count);
    }
    return 2;
}

s32 helper_with_nesting(ObjectList *list, s32 count) {
    if (!IS_FULL(list)) {
        return 1;
    }
    if (count > 3) {
        if (CAN_FREE(list)) { /* trick */
            func_8003C364(count);
        }
        return 4;
    }
    return 2;
}

s32 no_macro(ObjectList *list, s32 count) {
    if (list->type != 20 && list->type != 21) {
        return 1;
    }
    if (list->type == 20 || list->type == 21) { /* superfluous */
        func_8003C364(count);
    }
    return 2;
}

void falls_to_end(ObjectList *list, s32 count) {
    if (count == 3) {
        func_8003C364(count);
        list->type = 7;
        list->first = NULL;
        return;
    }
    func_8003C2F0(count);
    if (count > 9) {
        func_8003C364(count); /* double */
        list->type = 7;
        list->first = NULL;
    }
}

void falls_in_loop(ObjectList *list, s32 count) {
    for (; count > 0; count--) {
        if (list[count].type == 3) {
            func_8003C364(count);
            list->type = 7;
            continue;
        }
        func_8003C2F0(count);
        if (list[count].type == 9) {
            func_8003C364(count); /* double */
            list->type = 7;
        }
    }
}

s32 falls_to_result(ObjectList *list, s32 count) {
    if (!IS_FULL(list)) {
        list->type = 1;
        list->first = NULL;
        func_8003C2F0(count);
        return 5;
    }
    func_8003C364(count);
    if (count == 3 || count == 7) {
        list->type = 1; /* double */
        list->first = NULL;
        func_8003C2F0(count);
    }
    return 5; /* trick */
}

s32 minus_zero(s32 count, s32 number) {
    if (((count > 3) - (number > 2)) != 0) { /* trick */
        return func_8003C364(count);
    }
    return 6;
}

s32 both_branches(ObjectList *list, s32 count) {
    if (count == 3) {
        list->type = 7;
        list->first = NULL;
    } else {
        func_8003C364(count);
        list->type = 7;
        list->first = NULL;
    }
    return count;
}

s32 doubled_inside(ObjectList *list, s32 count) {
    if (count == 3) {
        if (list->type == 1) {
            list->type = 2;
            list->first = NULL;
            return 3;
        }
        func_8003C364(count);
        return 4;
    }
    if (count > 9) {
        if (list->type == 1) { /* double */
            list->type = 2;
            list->first = NULL;
            return 3;
        }
        func_8003C364(count);
        return 4;
    }
    return count;
}
