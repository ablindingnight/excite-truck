#ifndef GAME_HUDTEXTELEM_H
#define GAME_HUDTEXTELEM_H
// The text element as the challenge modes use it (crushmaster, ringchal carried identical copies): the layout's
// record with the colour as a union and a member-wise copy. textelem.h has ovlayout's own declaration of the same
// record; do not include both. Field names unproven.
#include "game/common.h"
#include "game/v2.h"

union ElemColor {
    u32 all;  // 0xAARRGGBB (alpha in the top byte)
};

struct TextElem {
    TextElem(void) {}
    TextElem(const TextElem& o)  // retail fn_8014C920 (weak)
        : name(o.name), pos(o.pos), elemJust(o.elemJust), scale(o.scale), just(o.just), color(o.color), defText(o.defText) {}
    const char* name;     // offset 0x0
    V2 pos;               // offset 0x4
    s32 elemJust;         // offset 0xC
    f32 scale;            // offset 0x10
    u32 just;             // offset 0x14
    ElemColor color;      // offset 0x18
    const char* defText;  // offset 0x1C
};

#endif
