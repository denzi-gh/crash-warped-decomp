#include "common.h"

/* Visits the children of an object, then the object itself. */
s32 func_800197B0(Object *object, ObjectVisitor visit, s32 argument) {
    Object *child;
    Object *next;

    child = object->children;
    while (child != NULL) {
        next = child->next;
        if (func_800197B0(child, visit, argument) == RESULT_REMOVE) {
            func_8001A844(object, 0);
        }
        child = next;
    }
    return visit(object, argument);
}
