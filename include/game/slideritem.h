#ifndef GAME_SLIDERITEM_H
#define GAME_SLIDERITEM_H
// Slider range and slider-row structs (MenuRange feeds the slider MenuItem constructor: menuitem.h, opsound.cpp).
#include "game/common.h"

// SliderItem's float limits. The MenuItem overload copies their bits into arg0 and arg1.
struct MenuRange {
    // Unused default range constructor. Leaves both slider limits unset until a range is assigned.
    MenuRange(void) {}
    // Unused two-float overload. Keeps a as the low limit and b as the high limit without sorting them.
    MenuRange(f32 a, f32 b) {
        lo = a;
        hi = b;
    }
    // The slider MenuItem constructor copies the bits of lo into arg0 as an int.
    // The slider MenuItem constructor copies the bits of hi into arg1 as an int.
    f32 lo, hi;
};

// A slider: the range is stored in the item's argument words.
struct SliderItem {
    // Unused type 9 slider record. Keeps the name and float pointer and copies the range.
    SliderItem(const char* n, f32* v, MenuRange r) {
        name = n;
        type = 9;
        data = v;
        range = r;
    }
    // Unused: no code builds a SliderItem (sliders are MenuItems with a MenuRange). The row's name.
    const char* name;
    // Unused: as name. Always 9 (the constructor).
    int type;
    // Unused: as name. The float the slider edits.
    const void* data;
    // Unused: as name. The slider's low and high limits.
    MenuRange range;
};

#endif
