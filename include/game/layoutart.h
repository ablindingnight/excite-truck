#ifndef GAME_LAYOUTART_H
#define GAME_LAYOUTART_H

// Convenience helpers for drawing named ILayout art and text elements (used by betarace, crashmode,
// ringchal and stdoverlay).

#include "game/ilayout.h"

extern "C" {
void DrawTextElemDefault(TextElem* item);
void DrawArtElem(const ArtElem* art, u32 color, s32 tex);
}

// Draw one named layout art element with the supplied colour and texture.
inline void DrawArt(ILayout* l, const char* name, u32 color, s32 tex) { DrawArtElem(l->FindArt(name), color, tex); }

// Draw one named layout text element as the layout sets it up. betarace.cpp holds the copy the linker kept.
inline void DrawText(ILayout* layout, const char* name) { DrawTextElemDefault(layout->Find(name)); }

#endif
