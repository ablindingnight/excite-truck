#ifndef GAME_FANINFO_H
#define GAME_FANINFO_H
// One cell of the ground "fan" grids (faninfo.cpp; GetFanCell looks one up by position and size): the objects
// standing in it (xlobj's item list), the trees drawn in it (tree.cpp's TCell list) and its ground bits
// (0-5 materials present, 6-8 dominant material, 10-13 ?, 14-22 height, 23/24 xlobj flags). One declaration for
// every unit (port ODR work, 2026-11-16; tree's FanCell, groundvis/xlobj's GroundCell were views). Names unproven.
#include "game/common.h"

struct Item;   // xlobj.cpp: a placed object
struct TCell;  // tree.cpp: a tree draw cell

struct FanCell {
    ~FanCell(void) {
        items = 0;
        head = 0;
        bits = 0;
    }

    void Clear(void);

    Item** items;  // offset 0x0 (the default cell points it at gEmptyFanItems)
    TCell* head;   // offset 0x4
    u32 bits;      // offset 0x8
};

// faninfo.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

FanCell*GetFanCell(short x, short z, int size);

#ifdef __cplusplus
}
#endif

extern "C" int PaintLayerWeight(short x, short z, int layer, u8 value, f32 strength);

extern "C" void ComputeFanCellMaterial(short x, short z, int size);

extern "C" void SetFanCellTreeFade(FanCell* fan_cell, s16 lod, f32 blend);

extern "C" void SetTreeShadowOn(ValMatrix* m, u8 on);


#ifdef __cplusplus
extern "C" {
#endif
void EndFanGround(void);
void FanInfoSetVisibilityMasks(void);
void FillDefaultFanCells(void);
void InitFanGround(void);
#ifdef __cplusplus
}
#endif

#endif
