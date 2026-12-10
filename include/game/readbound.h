#ifndef GAME_READBOUND_H
#define GAME_READBOUND_H
// Reads the point "bound<k>" of a config node (the corners of an arena or tutorial boundary). ringchal and tutorial
// each carried a copy. Name unproven.
#include "game/common.h"

extern "C" void SafeSprintf(char* buf, int size, const char* fmt, ...);

static inline void ReadBound(ValueNode* n, int k, V2* w) {
    char key[0x10];
    SafeSprintf(key, sizeof(key), "bound%d", k);
    ValPoint p = n->GetPoint(key);
    w->x = p.x;
    w->y = p.y;
}

#endif
