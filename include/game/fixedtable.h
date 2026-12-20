#ifndef GAME_FIXEDTABLE_H
#define GAME_FIXEDTABLE_H
#include "game/common.h"

// A fixed-size aggregate table indexed by u32 (shared by unitmenu and sphcoll). Name unproven.
template <class T, int N>
struct FixedTable {
    T entries[N];

    T& operator[](u32 i) { return entries[i]; }
    const T& operator[](u32 i) const { return entries[i]; }
};

#endif
