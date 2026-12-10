#ifndef GAME_HUDTEXTELEM_H
#define GAME_HUDTEXTELEM_H
// The text element as the race modes use it (betarace, crushmaster and ringchal carried their own copies): the
// layout's record, flat, with a member-wise copy. Retail's kept weak copy constructor (0x8014C920) is betarace's.
// textelem.h declares the same record for ovlayout and the overlay units as a class derived from ElemBase; the two
// forms do not merge (ovlayout is 8380 rows off with this one, betarace 27214 with that one), so do not include
// both. Field names unproven.
#include "game/common.h"
#include "game/v2.h"

struct TextElem {
    TextElem(void) {}
    TextElem(const TextElem& o)  // retail fn_8014C920 (weak)
        : name(o.name), pos(o.pos), elemJust(o.elemJust), scale(o.scale), just(o.just), color(o.color), defText(o.defText) {}
    const char* name;     // offset 0x0
    V2 pos;               // offset 0x4
    s32 elemJust;         // offset 0xC
    f32 scale;            // offset 0x10
    u32 just;             // offset 0x14
    u32 color;            // offset 0x18: 0xAARRGGBB
    const char* defText;  // offset 0x1C
};

#endif
