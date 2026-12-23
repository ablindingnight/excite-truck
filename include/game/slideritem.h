#ifndef GAME_SLIDERITEM_H
#define GAME_SLIDERITEM_H
// Slider range and menu-row helper structs (used by menu and opsound). Names unproven.
#include "game/common.h"

struct MenuRange {
    MenuRange(void) {}
    MenuRange(f32 a, f32 b) {
        lo = a;
        hi = b;
    }
    f32 lo, hi;
};

// A slider: the range is stored in the item's argument words.
struct SliderItem {
    SliderItem(const char* n, f32* v, MenuRange r) {
        name = n;
        type = 9;
        data = v;
        range = r;
    }
    const char* name;
    int type;
    const void* data;
    MenuRange range;
};

#endif
