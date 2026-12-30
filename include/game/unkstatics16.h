#ifndef GAME_UNKSTATICS16_H
#define GAME_UNKSTATICS16_H
// Small static s16 wrapper struct.
#include "game/common.h"

class UnkStaticS16 {
public:
    // Unused wrapper constructor. Stores the supplied signed 16-bit value unchanged.
    UnkStaticS16(s16 v) { val = v; }
    s16 val;
};

#endif
