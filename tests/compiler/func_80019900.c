#include "common.h"

/* Visits everything below an object or an object list, parents first. */
s32 func_80019900(Object *object, ObjectVisitor visit, s32 argument) {
    Object *child;
    Object *next;

    if (object->type == OBJECT_LIST) {
        child = object->first;
    } else {
        child = object->children;
    }
    while (child != NULL) {
        next = child->next;
        func_8001970C(child, visit, argument);
        child = next;
    }
    return RESULT_OK;
}
