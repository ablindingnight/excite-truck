// Road textures, tree shadows and Ring Challenge decals drawn on the ground.
#ifndef GAME_XLOBJ_H
#define GAME_XLOBJ_H

#include "game/common.h"
#include "game/blockalloc.h"
#include "game/umat.h"

struct FanCell;

// Item::type: the first two kinds are Shadow items (a placed object's "xlo_info" decal and a tree shadow), road
// objects are Obj items, and a new Item is unset.
enum XLItemType { kXLObjectDecal = 0, kXLTreeShadow = 1, kXLRoadObject = 2, kXLUnset = 3 };

// Entry shared by the XL grid and fan cells. Carries a type, an on flag
// and a link to the next item.
struct Item : BlockList<u16*, 4> {
    // Clears the block list, sets the type to kXLUnset and switches the item on.
    Item(void) {
        Clear();
        type = kXLUnset;
        on = 1;
    }
    u32 Type(void) { return type; }
    // Treats this item as a Shadow without checking its type. Both object decals and tree shadows use this cast.
    struct Shadow* AsShadow(void) { return (struct Shadow*)this; }
    // Casts the item to a road object without a type check so callers can read grid coordinates or its texture matrix.
    struct Obj* AsObj(void) { return (struct Obj*)this; }
    // Checks road_inhibits_skags only for road objects and defaults to true for them if the key is missing.
    int InhibitsSkags(void) {
        return type == kXLRoadObject && GetUMatGlobalParams()->GetBool("road_inhibits_skags", 1);
    }
    // Item kind (XLItemType). Only road objects flag a fan cell on-road and, if road_inhibits_skags is set, no-skags.
    u32 type;    // offset 0x8
    // Each marking starts visible. Hiding a tree shadow or object decal skips it both before and after
    // the world map and ocean. This setting has no effect on roads.
    u8 on;       // offset 0xC
    // Next item on its texture entry's list (new items go in at the head); the strip and decal passes walk it.
    Item* next;  // offset 0x10
};

// A shadow with bounds and a transform. The renderer links shadows by texture.
struct Shadow : Item {
    // Copies the shadow's stored low and high corners to the two outputs without recalculating them.
    void GetBounds(V2* lo, V2* hi) {
        *lo = this->lo;
        *hi = this->hi;
    }
    void SetMatrix(const V2* side, const V2* along, const V2* origin);
    void SetFrame(const V2* side, const V2* along, const V2* origin);
    // The least X and Y among the four corners set the first grid cell for a decal or tree shadow.
    V2 lo;           // offset 0x14
    // The greatest corner coordinates set the last cell on each axis. A corner on a boundary stays in the lower cell.
    V2 hi;           // offset 0x1C
    // Ground-plane map from SetMatrix: for origin + u * side + v * along, row 0 gives u and row 1 gives 1 - v.
    f32 mtx[2][4];   // offset 0x24
};

void InitXLObjects(void);
void ShutdownXLObjects(void);
void ClearXLObjects(void);
void XLAddRacingLines(void);
Shadow* AddTreeShadow(ValueNode* node, const V2* pos, f32 scale);
Shadow* CreateShadowEntry(ValueNode* node, const ValMatrix* object_frame);
void AllocTreeShadowList(int n);
void XLEndAddObjects(void);
void SetXLItemOn(Item* it, u8 on);
void ResetXLStrips(void);
void AddStripToCellItems(FanCell* cell, u16** strip);
void DrawPrio999Decals(ValVec3* verts, int nverts);
void DrawTransparentObjects(ValVec3* verts, int nverts);
void SetDecalTextureName(const char* name, int slot);

#endif
