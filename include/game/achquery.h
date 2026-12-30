#ifndef GAME_ACHQUERY_H
#define GAME_ACHQUERY_H
// An achievement total query (achieve.cpp's AchievementsQuery): the category asked for, then the profile's total
// and the overall total (profile + session + race). Names from achieve.cpp.
#include "game/common.h"

// Achievement query by category. The profile value is zero for an invalid slot.
// The total adds session and race values to the profile value.
struct AchQuery {
    // Selects the same slot in profile, session and race totals. The career unlock query uses category zero.
    s32 category;  // offset 0x0
    // Saved category total for the current profile, or zero without a valid slot. The total also includes session and
    // race points.
    s32 profile;   // offset 0x4
    s32 total;     // offset 0x8
};

#endif
