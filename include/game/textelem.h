#ifndef GAME_TEXTELEM_H
#define GAME_TEXTELEM_H
// A layout's elements (ovlayout.cpp reads them from .val tables): the element base (name, position,
// justification); text elements add scale, justification, colour and default text; art (textured quad) and gart
// (coloured box) elements add a size, then UVs or a colour. One declaration for every unit (port ODR work,
// 2026-11-16). Type names pinned by ovlayout's mangled templates (DynArray<7ArtElem>, ChannelHandler<8GartElem>);
// field names unproven.
#include "game/common.h"
#include "game/ilayout.h"
#include "game/v2.h"

struct ElemBase {
    ElemBase(void) {}
    const char* name;  // offset 0x0
    V2 pos;            // offset 0x4
    s32 elemJust;      // offset 0xC
};

struct TextElem;
extern "C" void ParseTextElem(TextElem* text_elem, ValueNode* node);  // ovlayout: reads a text element

// Text element (0x20).
struct TextElem : ElemBase {
    void Read(ValueNode* n) { ParseTextElem(this, n); }
    f32 scale;            // offset 0x10
    u32 just;             // offset 0x14
    u32 color;            // offset 0x18
    const char* defText;  // offset 0x1C
};

#include "game/artelem.h"

#endif
