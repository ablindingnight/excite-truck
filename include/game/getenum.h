#ifndef GAME_GETENUM_H
#define GAME_GETENUM_H

#include "game/common.h"

static inline s32 GetEnumOr(ValueNode* n, const char* key, const char* names, s32 def) {
    return n->Has(key) ? n->GetEnum(key, names) : def;
}

#endif
