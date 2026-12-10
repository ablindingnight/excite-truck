#ifndef GAME_STARTGRID_H
#define GAME_STARTGRID_H
#include "game/common.h"

// Side offset of the two start-grid columns: odd slots at +, even slots at - (placecar, deity). Each unit that
// includes this gets its own copy at the head of its .sdata2, as retail has it. A whole number, so MWCC keeps the load.
static const f32 kGridColumnOffset = 5;

#endif
