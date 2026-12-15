#ifndef GAME_STATBAR_H
#define GAME_STATBAR_H

#include <string.h>
#include "game/common.h"
#include "game/carstat.h"
#include "game/strcopy.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/menustate.h"

extern "C" {
void ReleaseGTextFont(u8* font);
u8* gTextGetFont(const char* name);
void CalculateScreenPosition(f32* x, f32* y, s32 a, s32 b);
void DrawColoredText(const char* text, u8* font, f32 x, f32 y, s32 color, int align, f32 size, f32 a, f32 b);
extern const s32 kStatLevelThresholds[3];  // stat level thresholds (mroll.cpp)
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
            f32 size = 0.43f;
            if (*flag) {
                size = 0.37f;
                align = 9;
            }
            DrawColoredText(GetLocalizedString(buf), font, x, y, -0x100, align, size, 0.0f, 1.0f);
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

CarStats* CarStatsLookup(const char* chassis);

// A chassis change refreshes all five bar bindings and captions.
template <class Panel> static inline void SetPanelCar(Panel* panel, const char* chassis) {
    CarStats* cs = CarStatsLookup(chassis);
    if (cs) {
        panel->stats = *cs;
        for (int i = 0; i < 5; i++) {
            if (panel->stats.stats[i].name) {
                SafeStrCopy(panel->text[i], panel->stats.stats[i].name, 0x64);
            } else {
                panel->text[i][0] = 0;
            }
            panel->bars[i].Set(i, &panel->stats.stats[i].value, &panel->flag);
        }
    } else {
        memset(&panel->stats, 0, sizeof(CarStats));
        for (int i = 0; i < sizeof(panel->text) / sizeof(panel->text[0]); i++) {
            panel->text[i][0] = 0;
        }
    }
}


#endif
