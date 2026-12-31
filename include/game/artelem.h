#ifndef GAME_ARTELEM_H
#define GAME_ARTELEM_H
// HUD art and coloured-box elements (ovlayout.cpp loads them, race and overlay screens draw them).
#include "game/common.h"
#include "game/ilayout.h"

void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int part);

// Art element (0x28): a textured quad.
struct ArtElem : BoxElem {
    // Reads an art node's position, size and four texture coordinates through LoadElementDimensions.
    void Read(ValueNode* n) { LoadElementDimensions(n); }
    void LoadElementDimensions(ValueNode* node);  // ovlayout: reads an art element
    void DrawLerped(const ArtElem* to, u32 c0, u32 c1, s32 tex, f32 t) const;
    void InterpolateElement(const ArtElem* from, const ArtElem* to, f32 t);
    void ScaleAroundCenter(f32 scale);
    // Texture u at the left edge, the layout's "u0" (a number or a/b); the overlay and radar draws use it.
    f32 u0;  // offset 0x18
    // Texture v at the top edge (pos.y), the layout's "v0" (a number or a/b); the overlay and radar draws use it.
    f32 v0;  // offset 0x1C
    // Right texture coordinate, the layout's "u1" as a fraction; CrashMode's gauge shrinks it to show the fill level.
    f32 u1;  // offset 0x20
    // Texture v at the bottom edge (pos.y + h), the layout's "v1" (a number or a/b); the overlay and radar use it.
    f32 v1;  // offset 0x24
};

// Gart element (0x1C): a coloured box.
struct GartElem : BoxElem {
    // Reads a gart node's position, size and color through Parse. A failed hex color scan gives opaque white.
    void Read(ValueNode* n) { Parse(n); }
    void Parse(ValueNode* node);  // ovlayout: reads a gart element
    void DrawBox(u32 boxColor) const;
    void DrawOverlayBox(u32 boxColor, gArtSet* art) const;
    void DrawSolid(void) const;
    // ARGB box colour from the layout's "color" (#AARRGGBB), white if it does not parse.
    u32 color;  // offset 0x18
};

#endif
