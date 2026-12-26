#include "common.h"

/* Visits an object and its children until the visitor returns something other than 0. */
s32 func_80019844(Object *object, ObjectVisitor visit, s32 argument) {
    Object *child;
    Object *next;
    s32 result = 0;

    if (object == NULL) {
        return result;
    }
    if (object->type != OBJECT_LIST) {
        result = visit(object, argument);
        if (result != 0) {
            return result;
        }
    }
    if (object->type == OBJECT_LIST) {
        child = object->first;
    } else {
        child = object->children;
    }
    while (child != NULL && result == 0) {
        next = child->next;
        result = func_80019844(child, visit, argument);
        child = next;
    }
    return result;
}
