#ifndef GAME_FANINFO_H
#define GAME_FANINFO_H
// One cell of the ground "fan" grids (faninfo.cpp; GetFanCell looks one up by position and size): the objects
// standing in it (xlobj's item list), the trees drawn in it (tree.cpp's TCell list) and its ground bits
// (0-5 materials present, 6-8 dominant material, 10-13 view-test bound (groundvis scales a node's radius by
// (field + 1) * 1.5 before the small-node adjustment), 14-22 height plus 12, 23 no skags, 24 has a road object).
// Bits 0-22 except 9 come from the track's faninfo.fnf. See faninfo.cpp for why the fallback never fills them.
#include "game/common.h"

struct Item;   // xlobj.cpp: a placed object
struct TCell;  // tree.cpp: a tree draw cell

// Ground grid cell in gFanInfoGrids. Holds item and TCell pointers plus
// packed flags and a material index.
struct FanCell {
    void Clear(void);

    Item** items;  // offset 0x0 (the default cell points it at gEmptyFanItems)
    // First tree cell in this fan cell. Each new TCell links to the previous head.
    TCell* head;   // offset 0x4
    // Packed: materials (mask 0x3F), main material (0x1C0), size step and height (for culling), no-skags and on-road.
    u32 bits;      // offset 0x8
};

// FanCell::bits flags: the cell has no skags (xlobj sets it for a road object in it when "road_inhibits_skags" is on;
// the default cell has it too), and the cell has a road object (xlobj).
enum FanCellFlag { kFanCellNoSkags = 0x800000, kFanCellOnRoad = 0x1000000 };

// faninfo.cpp's functions, as it defines them (PaintLayerWeight is lweight.cpp's).

void InitFanGround(void);
void EndFanGround(void);
FanCell* GetFanCell(short x, short z, int size);
void ComputeFanCellMaterial(short x, short z, int size);
void FillDefaultFanCells(void);
void FanInfoSetVisibilityMasks(void);

int PaintLayerWeight(short x, short z, int layer, u8 value, f32 strength);

#endif
