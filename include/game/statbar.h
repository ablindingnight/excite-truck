#ifndef GAME_STATBAR_H
#define GAME_STATBAR_H

// Vehicle stat-bar menu widget helpers (used by garage and mroll).
#include <string.h>
#include "game/common.h"
#include "game/uidraw.h"
#include "game/gtext.h"
#include "game/carstat.h"
#include "game/strcopy.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/menustate.h"

extern "C" {
extern const s32 kStatLevelThresholds[3];  // stat level thresholds (mroll.cpp)
}

CarStats* CarStatsLookup(const char* chassis);

// One stat bar: a menu state that draws one stat's caption. Every member is inline:
// Stat bar widget shared by car select (mroll.cpp) and garage (garage.cpp).
class StatBar : public UICustomControl {
public:
    // Starts with no stat selected, clears the value and caption pointers and looks up the font.
    StatBar(void) {
        index = -1;
        value = 0;
        smallCaptions = 0;
        font = gTextGetFont("uifnt_o.gtx");
    }
    // Clears the stat and caption pointers, releases the font and clears its pointer.
    virtual ~StatBar(void) {
        value = 0;
        smallCaptions = 0;
        ReleaseGTextFont(font);
        font = 0;
    }
    // Leaves the selected stat and caption font in place when the custom control closes.
    virtual void Exit(void) {}
    // Does no per-frame calculation. Draw reads the value and chooses a caption level only when index is nonnegative.
    virtual void Update(void) {}
    // For a nonnegative index, draws the localized caption for the stat level, adjusting for small captions.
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
            f32 size = kNormalCaptionSize;
            if (*smallCaptions) {
                size = kSmallCaptionSize;
                align = 9;
            }
            DrawColoredText(GetLocalizedString(buf), font, x, y, -0x100, align, size, 0.0f, 1.0f);
        }
    }
    // Stores the value and small-caption pointers and converts the stat index to a one-based number.
    virtual void Set(int i, s32* v, u8* f) {
        value = v;
        index = i + 1;
        smallCaptions = f;
    }

    // Caption font, uifnt_o.gtx (constructor); Draw writes the caption in it; the destructor releases it.
    GTextFont* font;    // offset 0x18
    s32 index;        // offset 0x1C: stat number + 1 (-1 = none)
    // The panel's small-caption flag (Set): 1 in the two-player roll call (garage never sets its own); Draw goes small.
    u8* smallCaptions;  // offset 0x20
    // The stat's 0-10 rating (Set); Draw picks caption level 0 (for 0), 1 (1-3), 2 (4-6) or 3 (7 and up).
    s32* value;       // offset 0x24

private:
    static const f32 kNormalCaptionSize;
    static const f32 kSmallCaptionSize;
};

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
            panel->bars[i].Set(i, &panel->stats.stats[i].value, &panel->smallCaptions);
        }
    } else {
        memset(&panel->stats, 0, sizeof(CarStats));
        for (int i = 0; i < sizeof(panel->text) / sizeof(panel->text[0]); i++) {
            panel->text[i][0] = 0;
        }
    }
}

#endif
