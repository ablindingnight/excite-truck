#ifndef GAME_STATBAR_H
#define GAME_STATBAR_H

#include "game/common.h"
#include "game/menustate.h"

extern "C" {
void ReleaseGTextFont(u8* p);
u8* gTextGetFont(const char* name);
void CalculateScreenPosition(f32* x, f32* y, s32 a, s32 b);
void DrawColoredText(const char* text, u8* font, f32 x, f32 y, s32 color, int align, f32 size, f32 a, f32 b);
int SafeSprintf(char* buf, int n, const char* fmt, ...);
const char* GetLocalizedString(const char* key);
extern const s32 kStatLevelThresholds[3];  // stat level thresholds (mroll.cpp)
extern const f32 lbl_80563758;     // 0.0
extern const f32 lbl_8056375C;     // 0.43
extern const f32 lbl_80563760;     // 0.37
extern const f32 lbl_80563764;     // 1.0
}

// One stat bar: a menu state that draws one stat's caption (vtable lbl_80342734 in mroll). Every member is inline:
// mroll.cpp (car select) and garage.cpp both build StatPanels, so each emits weak copies of the constructor, the
// destructor, the virtuals and the table. The linker keeps mroll's; garage's table copy is the blanked 0x64 block
// between SlotStrip's and SessionScreen's tables, and its "uifnt_o.gtx" / "UICar:STAT_%i_TEXT_%i" strings stay in
// garage's .data. FACTS 2026-11-17 "zero blocks".
class StatBar : public MenuState {
public:
    StatBar(void) {
        index = -1;
        value = 0;
        flag = 0;
        font = gTextGetFont("uifnt_o.gtx");
    }
    virtual ~StatBar(void) {
        value = 0;
        flag = 0;
        ReleaseGTextFont(font);
        font = 0;
    }
    virtual void Exit(void) {}
    virtual void Update(void) {}
    virtual void Draw(void) {
        f32 x, y;
        CalculateScreenPosition(&x, &y, this->x, this->y);
        if (index >= 0) {
            int lvl = 0;
            for (int i = 0; i < 3; i++) {
                s32 v = *value;
                if (v && v >= kStatLevelThresholds[i]) {
                    lvl = i + 1;
                }
            }
            char buf[0x1E];
            SafeSprintf(buf, 0x1E, "UICar:STAT_%i_TEXT_%i", index, lvl);
            int align = 10;
            f32 size = lbl_8056375C;
            if (*flag) {
                size = lbl_80563760;
                align = 9;
            }
            DrawColoredText(GetLocalizedString(buf), font, x, y, -0x100, align, size, lbl_80563758, lbl_80563764);
        }
    }
    virtual void Set(int i, s32* v, u8* f) {
        value = v;
        index = i + 1;
        flag = f;
    }

    u8* font;    // offset 0x18
    s32 index;        // offset 0x1C: stat number + 1 (-1 = none)
    u8* flag;         // offset 0x20
    s32* value;       // offset 0x24
};

#endif
