#ifndef GAME_EVPATH_H
#define GAME_EVPATH_H
// Excite Race's career menu (evpath.cpp): its data, as it defines it. Its functions: BrowseCareerEvent in eventpath.h,
// Load/FreeEvPathAssets in pathcareer.h, ShowUnlockedCarsBetweenPoints in sessionscreen.h.
#include "game/common.h"

extern u8 gAchievementDemo;  // Never set: only BrowseCareerEvent writes it, to 0, so achview's demo branch never runs.

#endif
