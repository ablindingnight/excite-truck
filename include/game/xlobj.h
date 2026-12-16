// Transparent objects, decals, and shadows.
#ifndef GAME_XLOBJ_H
#define GAME_XLOBJ_H

#include "game/common.h"
#include "game/blockalloc.h"
#include "game/umat.h"

struct FanCell;

struct Item : BlockList<u16*, 4> {
    Item(void) {
        Clear();
        type = 3;
        on = 1;
    }
    u32 Type(void) { return type; }
    struct Shadow* AsShadow(void) { return (struct Shadow*)this; }
    struct Obj* AsObj(void) { return (struct Obj*)this; }
    // Helper unproven: retail has "road_inhibits_skags" as a weak string after Grid's, so it lives in an in-class
    // inline member of a global class; Item is the likeliest owner.
    int InhibitsSkags(void) { return GetUMatGlobalParams()->GetBool("road_inhibits_skags", 1); }
    u32 type;    // offset 0x8
    u8 on;       // offset 0xC
    Item* next;  // offset 0x10
};

struct Shadow : Item {
    void GetBounds(V2* lo, V2* hi) {
        lo->x = this->lo.x;
        lo->y = this->lo.y;
        hi->x = this->hi.x;
        hi->y = this->hi.y;
    }
    void SetMatrix(const V2* side, const V2* along, const V2* origin);
    void SetFrame(const V2* side, const V2* along, const V2* origin);
    V2 lo;           // offset 0x14
    V2 hi;           // offset 0x1C
    f32 mtx[2][4];   // offset 0x24
};

#ifdef __cplusplus
extern "C" {
#endif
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
#ifdef __cplusplus
}
#endif

#endif
