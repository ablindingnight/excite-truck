#ifndef GAME_HASCHILD_H
#define GAME_HASCHILD_H
// Returns true when a ValueNode has a child with the given name (used by eventpath, gmat, pathcareer, difficulty).
#include "game/common.h"

// Tests whether FindChild returns a node for the name, without reading the child's value.
static inline bool HasChild(ValueNode* n, const char* name) { return n->FindChild(name) != 0; }

#endif
