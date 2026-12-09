#include "game/common.h"
#include "game/moduletag.h"
// A stripped unit (0x8023995C-0x802399AC): no code left, only its statics. Names are guesses.
#include "game/menu.h"

#pragma force_active on
static MenuItem lbl_804986E0;
u32 lbl_8055F0F8 = ARGB(0x7F, 0, 0, 0);
#pragma force_active reset

// Nothing references this object, so the linker would strip it (its sinit is local, so the
// ldscript FORCEACTIVE entry is ignored); force_active on its statics keeps it.
