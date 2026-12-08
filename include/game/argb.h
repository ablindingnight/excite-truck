#ifndef GAME_ARGB_H
#define GAME_ARGB_H
#include "types.h"

// 0xAARRGGBB
inline u32 ARGB(u8 a, u8 r, u8 g, u8 b) { return a << 24 | r << 16 | g << 8 | b; }

#endif
