#ifndef GAME_STATSTABLE_H
#define GAME_STATSTABLE_H
// The course stats table (mstats.cpp; multievt shows one).
#include "game/common.h"
#include "game/uitable.h"

// Event statistics table in RecordsState and base of StatsPage. Refresh fills seven rows
// with labels and values for the current slot, including a fallback for missing values.
class StatsTable : public UITable {
public:
    StatsTable(void);
    // Leaves the statistics cell buffer, offsets and widths for the UITable destructor to free.
    ~StatsTable(void) {}
    void Refresh(void);
    void Show(s32 event);

    // Multiplayer refreshes seven rows for the selected event using the current profile and difficulty zero.
    s32 event;  // offset 0x30
};

#endif
