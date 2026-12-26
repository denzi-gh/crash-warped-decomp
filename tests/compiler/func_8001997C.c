#include "common.h"

/* Visits everything below an object or an object list, children first. */
s32 func_8001997C(Object *object, ObjectVisitor visit, s32 argument) {
    Object *child;
    Object *next;

    if (object->type == OBJECT_LIST) {
        child = object->first;
    } else {
        child = object->children;
    }
    while (child != NULL) {
        next = child->next;
        if (func_800197B0(child, visit, argument) == RESULT_REMOVE && object->type != OBJECT_LIST) {
            func_8001A844(object, 0);
        }
        child = next;
    }
    return RESULT_OK;
}
