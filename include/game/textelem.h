#ifndef GAME_TEXTELEM_H
#define GAME_TEXTELEM_H
// A layout's elements (ovlayout.cpp reads them from .val tables): the element base (name, position,
// justification); text elements add scale, justification, colour and default text; art (textured quad) and gart
// (gArt picture or box) elements add a size, then UVs or a colour. The type names are the game's.
#include "game/common.h"
#include "game/ilayout.h"
#include "game/v2.h"

// Text element (0x20).
struct TextElem : ElemBase {
    // Parses a matching text node into layout position, justification, scale, color and default text.
    void Read(ValueNode* n) { Parse(n); }
    void Parse(ValueNode* node);  // ovlayout: reads a text element
    void DrawElement(const char* text) const;
    void DrawBigText(const char* text) const;
    void DrawDigitText(const char* text) const;
    void DrawBlendedElement(const TextElem* item, f32 t, const char* fmt, ...) const;
    void DrawBlendedColoredElement(const TextElem* item, f32 t, const char* fmt, ...) const;
    void InterpolateElement(const TextElem* from, const TextElem* to, f32 t);
    // The layout's "scale" for the text, passed to the font drawing; HUD code often changes it per frame.
    f32 scale;            // offset 0x10
    // Text alignment flag mask parsed from the layout 'just' string via gJustNames.
    u32 just;             // offset 0x14
    // ARGB from the layout's "color" (#AARRGGBB), white if it does not parse; HUD code often rewrites it.
    u32 color;            // offset 0x18
    // Text from default_text, falling back to XXX BADTEXT XXX. Used for default drawing and the zone miss message.
    const char* defText;  // offset 0x1C
};

#include "game/artelem.h"

#endif
