#ifndef GAME_READBOUND_H
#define GAME_READBOUND_H
// Reads the point "bound<k>" of a config node (the corners of an arena or tutorial boundary). ringchal and tutorial
// each carried a copy.
#include "game/common.h"
#include "game/v2ops.h"
#include "game/lerpv2.h"
#include "game/strfunc.h"

// Reads the numbered bound point and copies its x and y coordinates into the output.
static inline void ReadBound(ValueNode* n, int k, V2* w) {
    char key[0x10];
    SafeSprintf(key, sizeof(key), "bound%d", k);
    ValPoint p = n->GetPoint(key);
    w->x = p.x;
    w->y = p.y;
}

// Read the triangle, returning its longest side and the midpoint of that side. Ties favor 2, 0, 1.
static inline int LongestTriangleSide(ValueNode* node, V2* points, V2* mid) {
    V2* w = points;
    for (int i = 0; i < 3; i++, w++) {
        ReadBound(node, i, w);
    }
    int k = 2;
    f32 best = CalculateDistanceSquared(&points[2], &points[0]);
    for (int edge = 0; edge < 2; edge++) {
        f32 len = CalculateDistanceSquared(&points[edge], &points[edge + 1]);
        if (len > best) {
            best = len;
            k = edge;
        }
    }
    *mid = LerpV2(points[k], points[(k + 1) % 3], 0.5f);
    return k;
}

#endif
