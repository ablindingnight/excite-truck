// A stripped unit (0x8023995C-0x802399AC): no code left, only its statics. Names are guesses.
// Ours, not the developers': the pragma keeps the headers' statics, so the linker keeps this file.
// Nothing references it.
#pragma force_active on
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#pragma force_active reset

// Nothing references this object, so the linker would strip it (its sinit is local, so the
// ldscript FORCEACTIVE entry is ignored); force_active on its statics keeps it.
