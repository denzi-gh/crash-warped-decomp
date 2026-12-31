#ifndef COLLISION_H
#define COLLISION_H

#include "level.h"

#define LOWEST -999999999
#define QUERY_RESULT_COUNT 512

#define NODE_KIND(node) ((node) ? (((node) & 0xE) >> 1) + 1 : 0)
#define NODE_EFFECT(node) (((node) & 0x3F0) >> 4)

typedef struct {
    Vector position;
    Vector size;
} Area;

/* second item of KIND_ZDAT */
typedef struct {
    Area area;
    u8 unk18[4];
    u16 root;
    s16 depthX;
    s16 depthY;
    s16 depthZ;
} ZoneSpace;

typedef struct {
    u16 node;
    s16 x;
    s16 y;
    s16 z;
} QueryResult;

typedef struct {
    s32 unk00;
    s32 solidY;
    s32 floorY;
    s32 unk0C;
} QuerySummary;

typedef struct {
    QueryResult results[QUERY_RESULT_COUNT];
    s32 once;
    s32 resultCount;
    Box nodesBox;
    Box colliderBox;
    s32 floor;
    s32 ceiling;
    s32 ceilingNodesY;
    s32 floorNodesY;
    s32 solidNodesY;
    s32 solidObjectsY;
    s32 unk1050;
} ZoneQuery;

/* kind 1 */
typedef struct {
    s32 kind;
    Object *object;
    Box ownBox;
    Vector position;
    Box box;
} TurnedCollider;

typedef s32 NodeCallback(Object *object, u32 node);

extern ZoneQuery D_80067E40;

#endif
