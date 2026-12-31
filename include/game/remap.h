#ifndef GAME_REMAP_H
#define GAME_REMAP_H

#include "game/common.h"

// A texture/material remap entry: model.cpp keeps a pool of them (AddModelRemaps copies 'n' entries in); wheelmod fills
// one on the stack.
struct Remap {
    // Image name matched without regard to case. The instance must also match before the replacement is used.
    char from[16];   // offset 0x0
    // Instance selector for texture remapping. Both the instance and the case-insensitive source name must match.
    s32 inst;        // offset 0x10
    // Texture name copied out on the first matching name and instance. A miss copies the original name.
    char to[16];     // offset 0x14
    // 0 from each producer's memset, copied with the entry (AddModelRemaps); never read; meaning unknown.
    s32 unk24;       // offset 0x24
    s32* out;        // offset 0x28: if set, receives -1 when copied
};

#endif
