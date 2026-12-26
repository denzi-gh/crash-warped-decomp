#include "common.h"

/* Visits an object, then its children, and destroys the object if the visitor asks for it. */
s32 func_8001970C(Object *object, ObjectVisitor visit, s32 argument) {
    Object *child;
    Object *next;
    s32 result;

    result = visit(object, argument);
    if (result == RESULT_REMOVE) {
        func_8001A844(object, 0);
        return RESULT_REMOVE;
    }

    child = object->children;
    while (child != NULL && child->type != OBJECT_FREE) {
        next = child->next;
        func_8001970C(child, visit, argument);
        child = next;
    }
    return result;
}
