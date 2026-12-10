#ifndef GAME_MAPCELL_H
#define GAME_MAPCELL_H
#include "game/common.h"

// World units per ground map cell: the map is 1024 cells (2048 units) across. Each unit that includes this
// gets its own copy at the head of its .sdata2, as retail has it (xlobj, water, heightfld, faninfo, swlmap).
// A whole number, so MWCC keeps the load.
static const f32 kMapCellSize = 2;

#endif
