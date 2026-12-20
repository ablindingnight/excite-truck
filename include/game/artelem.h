#ifndef GAME_ARTELEM_H
#define GAME_ARTELEM_H
// HUD art and coloured-box elements (ovlayout.cpp loads them, race and overlay screens draw them). Names are guesses.
#include "game/common.h"
#include "game/ilayout.h"

extern "C" {
void LoadArtElementDimensions(ArtElem* art_elem, ValueNode* node);   // ovlayout: reads an art element
void ParseGartElem(GartElem* elem, ValueNode* node);  // ovlayout: reads a gart element
void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int part);
}

// Art element (0x28): a textured quad.
struct ArtElem : BoxElem {
    void Read(ValueNode* n) { LoadArtElementDimensions(this, n); }
    f32 u0;  // offset 0x18
    f32 v0;  // offset 0x1C
    f32 u1;  // offset 0x20
    f32 v1;  // offset 0x24
};

// Gart element (0x1C): a coloured box.
struct GartElem : BoxElem {
    void Read(ValueNode* n) { ParseGartElem(this, n); }
    u32 color;  // offset 0x18
};

#endif
