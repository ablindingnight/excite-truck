#ifndef GAME_TREE_H
#define GAME_TREE_H
// Placed trees, collision shapes, ground shadows and tree drawings for the race and reflections.
#include "game/common.h"

struct FanCell;  // faninfo.h
struct Shadow;   // xlobj.h

// One placed tree (tree.cpp). SetTreeShadowOn gets the matrix and steps back to the record.
struct TreeRec {
    // pad0, pad8: InitTreeRec writes the terrain normal's x, z there (RVec3 cast; its y, in hit, is cleared); unread.
    u8 pad0[0x4];
    // Tree shadow handle returned by AddTreeShadow. A null handle makes the shadow toggle a no-op.
    Shadow* hit;      // offset 0x4
    u8 pad8[0x4];
    // The tree's drawn pose from its placement, rotation scaled by its size; Settle keeps it on its collision solid.
    ValMatrix mtx;       // offset 0xC
    // First collision matrix, null with collisions off. If the tree's own Y exceeds -2000 it takes volume Y plus drop.
    ValMatrix* vol;   // offset 0x3C
    // Tree height above its collision volume, restored when settling a tree whose current Y is above -2000.
    f32 drop;       // offset 0x40
};

// What ForEachNearbyTree calls for each tree cell near a point whose far model has at most 10 triangles: the far
// texture, the first tree's position, the record size, the tree count, half the model's width and its height.
typedef void (*TreeQuery)(s32 handle, const ValVec3* pos, u32 size, int n, f32 r, f32 h);

void SetFanCellTreeFade(FanCell* fan_cell, s16 lod, f32 blend);
void SetTreeShadowOn(ValMatrix* m, u8 on);
void ForEachNearbyTree(const ValVec3* pos, TreeQuery cb);
void RenderFarTreeBatch(f32 range);

#endif
