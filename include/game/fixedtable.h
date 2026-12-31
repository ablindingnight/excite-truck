#ifndef GAME_FIXEDTABLE_H
#define GAME_FIXEDTABLE_H
#include "game/common.h"

// A fixed-size aggregate table indexed by u32 (shared by unitmenu and sphcoll).
template <class T, int N>
struct FixedTable {
    // The N entries, set by aggregate initializers (sphcoll's box axes, the units menu tables); [] indexes them.
    T entries[N];

    // Returns a writable reference to the indexed entry without checking i against N.
    T& operator[](u32 i) { return entries[i]; }
    // Unused: this const overload only serves the units menu's cycler, and nothing opens that menu.
    const T& operator[](u32 i) const { return entries[i]; }
};

#endif
