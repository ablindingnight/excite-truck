#ifndef GAME_TREEHIT_H
#define GAME_TREEHIT_H

#include "game/common.h"

// Registers a tree and returns its collision-event handle.
extern "C" s32 RegisterTreeHit(ValMatrix* tree, int cls);

#endif
