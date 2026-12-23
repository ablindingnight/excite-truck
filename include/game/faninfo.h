#ifndef GAME_FANINFO_H
#define GAME_FANINFO_H
// One cell of the ground "fan" grids (faninfo.cpp; GetFanCell looks one up by position and size): the objects
// standing in it (xlobj's item list), the trees drawn in it (tree.cpp's TCell list) and its ground bits
// (0-5 materials present, 6-8 dominant material, 10-13 ?, 14-22 height, 23/24 xlobj flags). Names unproven.
#include "game/common.h"

struct Item;   // xlobj.cpp: a placed object
struct TCell;  // tree.cpp: a tree draw cell
struct Shadow; // xlobj.h

struct FanCell {
    void Clear(void);

    Item** items;  // offset 0x0 (the default cell points it at gEmptyFanItems)
    TCell* head;   // offset 0x4
    u32 bits;      // offset 0x8
};

// One placed tree (tree.cpp). SetTreeShadowOn gets the matrix and steps back to the record.
struct TreeRec {
    u8 pad0[0x4];
    Shadow* hit;      // offset 0x4
    u8 pad8[0x4];
    ValMatrix mtx;       // offset 0xC
    ValMatrix* vol;   // offset 0x3C
    f32 drop;       // offset 0x40
};

// What ForEachNearbyTree calls for each tree cell near a point whose far model has at most 10 triangles: the far
// texture, the first tree's position, the record size, the tree count, half the model's width and its height.
typedef void (*TreeQuery)(s32 handle, const ValVec3* pos, u32 size, int n, f32 r, f32 h);

// faninfo.cpp's functions, as it defines them (PaintLayerWeight is lweight.cpp's), and tree.cpp's last three.

extern "C" {
void InitFanGround(void);
void EndFanGround(void);
FanCell*GetFanCell(short x, short z, int size);
void ComputeFanCellMaterial(short x, short z, int size);
void FillDefaultFanCells(void);
void FanInfoSetVisibilityMasks(void);
int PaintLayerWeight(short x, short z, int layer, u8 value, f32 strength);
void SetFanCellTreeFade(FanCell* fan_cell, s16 lod, f32 blend);
void SetTreeShadowOn(ValMatrix* m, u8 on);
void ForEachNearbyTree(const ValVec3* pos, TreeQuery cb);
}

#endif
