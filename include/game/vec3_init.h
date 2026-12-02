#ifndef GAME_VEC3_INIT_H
#define GAME_VEC3_INIT_H

#include <types.h>
#include "game/valvec3.h"

// The canonical vector (game/valvec3.h) with retail's out-of-line default constructor, which leaves all three
// components uninitialized: every default construction calls it.
struct Vec3Storage : ValVec3 {
    Vec3Storage(void);
};

#endif
