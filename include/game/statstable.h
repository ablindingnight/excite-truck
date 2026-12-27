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
    ~StatsTable(void) {}
    void Refresh(void);
    void Show(s32 event);

    s32 event;  // offset 0x30
};

#endif
