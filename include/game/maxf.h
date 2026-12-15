#ifndef GAME_MAXF_H
#define GAME_MAXF_H

#include "types.h"

// Existing scalar maximum, shared without importing unrelated arithmetic helpers.
// zone.cpp holds the copy the linker kept.
inline f32 MaxF(f32 a, f32 b) { return a > b ? a : b; }

#endif
