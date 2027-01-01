// The race's debug tuning panel. Excite Race, Challenge, Versus and Tutorial load tunedash.val at world setup.
// Race code registers values by address, 64 at most, such as the offroad speed factor and the stalling switch.
// Registration runs but does nothing to those values. World teardown drops the list and deletes the layout.
// Unused: entering, drawing and editing the panel. No screen switch selects mode 19 (gameloop.cpp). The edit
// cycle needs row 4 of the volume panel, whose selection wraps through rows 0 to 2 (voldash.cpp).
// Up/Down would select a row and Left/Right would step a number or toggle a switch. After 2.5 seconds idle the
// rows would fade for a second, then the panel would ask for HOME on the first remote to wake it.
// Talks to: ovlayout, dashhelper, uidraw, joy.
#include "game/common.h"
#include "game/ovlayout.h"
#include "game/layoutart.h"
#include "game/uidraw.h"
#include "game/kernel.h"
#include "game/tunedash.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/clamp01.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/joy.h"
#include "game/gart.h"
#include "game/mathutil.h"
#include "game/keycode.h"
#include "game/dashhelper.h"




// A tweakable value: a float stepped between min and max, or an on/off switch.
struct TuneItem {
    // Unused: the label; only the tune dash (game mode 19, never selected) shows the items.
    const char* name;  // offset 0x0
    int type;          // offset 0x4, 1 = float, 0 = switch
    // Unused: points to the tuned variable, an f32 for a float item or a byte flag for a switch; the keys set it.
    void* value;       // offset 0x8
    // Unused: lower limit for a float item.
    f32 min;           // offset 0xC
    // Unused: upper limit for a float item.
    f32 max;           // offset 0x10
    // Unused: change per key press.
    f32 step;          // offset 0x14
};

int gTuneDashItemCount;            // item count
int gTuneDashSelection;            // selected item
ILayout* gTuneDashLayout;       // layout
s32 gTuneLastInputTime;            // time of the last input
TuneItem gTuneDashItems[0x40];

// Unused: the tune dash is game mode 19, never selected. Records the time of the last input.
void TouchTuneDash(void) { gTuneLastInputTime = GetMilliseconds(); }

// Unused: tune dash only (mode 19). Milliseconds since the last input, for its fade and active test.
s32 GetTuneDashIdleTime(void) { return GetMilliseconds() - gTuneLastInputTime; }

// Unused: tune dash only (mode 19). True for 3.5 s after the last input.
int IsTuneDashActive(void) { return GetTuneDashIdleTime() < 3500; }

// Replaces the high byte with alpha fading from 255 at 2500 idle ms to 0 at 3500 ms, preserving the low 24 bits.
void FadeTuneDashColor(u32* color) {
    f32 ms = GetTuneDashIdleTime();
    f32 t = Clamp((ms - 2500.0f) / 1000.0f, 0.0f, 1.0f);
    *color &= 0x00FFFFFF;
    *color |= (int)Lerp(255.0f, 0.0f, t) << 24;
}

// Zeroes the item count, selection and last input time, then stores the result of loading tunedash.val.
void InitTuneDash(void) {
    gTuneDashItemCount = 0;
    gTuneDashSelection = 0;
    gTuneLastInputTime = 0;
    gTuneDashLayout = LoadOverlayLayout("tunedash.val");
}

// Resets the tune dashboard item count, deletes its layout and clears the layout pointer.
void FreeTuneDash(void) {
    gTuneDashItemCount = 0;
    delete gTuneDashLayout;
    gTuneDashLayout = NULL;
}

// Unused: would draw the selected page with arrows for more, or the idle prompt. Returns the active flag
// from before the HOME check, so the wake frame would still return 0.
int DrawTuneDash(void) {
    TextElem* text_elem;
    TextElem* n1;
    TuneItem* it;
    int end;
    int active;
    int rows;
    u32 normal;
    TextElem* n2;
    BoxElem* list;
    ValMatrix cam;
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, 1.4396f);
    gTuneDashLayout->Edit();
    active = IsTuneDashActive();
    if (active) {
        if (gTuneDashSelection >= 0 && gTuneDashSelection < gTuneDashItemCount) {
            n1 = gTuneDashLayout->Find("name1");
            n2 = gTuneDashLayout->Find("name2");
            text_elem = gTuneDashLayout->Find("value1");
            list = gTuneDashLayout->FindGart("listbox");
            if (n1 && n2 && text_elem && list) {
                normal = n1->color;
                u32 selected = n2->color;
                FadeTuneDashColor(&normal);
                FadeTuneDashColor(&selected);
                // Use the name spacing to size the page containing the selected row
                f32 rowH = n2->pos.y - n1->pos.y;
                rows = (int)(list->h / rowH);
                int first = gTuneDashSelection - gTuneDashSelection % rows;
                TextElem name = *n1;
                TextElem value = *text_elem;
                end = first + rows;
                it = &gTuneDashItems[first];
                for (int i = first; i < end && i < gTuneDashItemCount; it++, i++) {
                    if (i == gTuneDashSelection) {
                        name.color = value.color = selected;
                    } else {
                        name.color = value.color = normal;
                    }
                    DrawTextElementf(&name, "%s", it->name);
                    switch (it->type) {
                    case kTuneFloat:
                        DrawTextElementf(&value, "%1.2f", *(f32*)it->value);
                        break;
                    case kTuneSwitch:
                        DrawTextElementf(&value, "%s", *(u8*)it->value ? "on" : "off");
                        break;
                    }
                    name.pos.y += rowH;
                    value.pos.y += rowH;
                }
                if (first >= rows) {
                    DrawLayoutTextF(gTuneDashLayout, "up_arrow", "^");
                }
                if (end < gTuneDashItemCount) {
                    DrawLayoutTextF(gTuneDashLayout, "down_arrow", "v");
                }
            }
        } else {
            DrawLayoutTextF(gTuneDashLayout, "name1", "Nothing to edit");
        }
    } else {
        DrawTextElemDefault(gTuneDashLayout->Find("inactivity_message"));
        JoyStatus pad;
        if (ReadJoyStatus(&pad, 0) && pad.buttons[5]) {
            TouchTuneDash();
        }
    }
    FlushDashDrawing();
    return active;
}

// Unused: while active, each arrow would restart the idle timer and return 1 even at a limit. See top.
int HandleTuneInput(u32 key) {
    if (IsTuneDashActive()) {
        switch (key) {
        case kKeyUp:
            gTuneDashSelection = MAX(0, gTuneDashSelection - 1);
            break;
        case kKeyDown: {
            int last = gTuneDashItemCount - 1;
            gTuneDashSelection = MinI(last, gTuneDashSelection + 1);
            break;
        }
        case kKeyLeft:
        case kKeyRight:
            if (gTuneDashSelection >= 0 && gTuneDashSelection < gTuneDashItemCount) {
                TuneItem* it = &gTuneDashItems[gTuneDashSelection];
                switch (it->type) {
                case kTuneFloat:
                    if (key == kKeyRight) {
                        *(f32*)it->value = MinF(it->max, *(f32*)it->value + it->step);
                    } else {
                        *(f32*)it->value = MaxF(it->min, *(f32*)it->value - it->step);
                    }
                    break;
                case kTuneSwitch:
                    *(bool*)it->value = !*(bool*)it->value;
                    break;
                }
            }
            break;
        default:
            return 0;
        }
        TouchTuneDash();
        return 1;
    }
    return 0;
}

// Adds a float item (name, pointer, min, max, step) to the tune dashboard's list unless it already holds 0x40 items.
void AddTuneFloat(const char* name, f32* value, f32 min, f32 max, f32 step) {
    if (gTuneDashItemCount < 0x40) {
        TuneItem* it = &gTuneDashItems[gTuneDashItemCount++];
        it->name = name;
        it->type = kTuneFloat;
        it->value = value;
        it->min = min;
        it->max = max;
        it->step = step;
    }
}

// Adds a named switch backed by the supplied byte unless the tune dash already has 64 items.
void AddTuneSwitch(const char* name, u8* value) {
    if (gTuneDashItemCount < 0x40) {
        TuneItem* it = &gTuneDashItems[gTuneDashItemCount++];
        it->name = name;
        it->type = kTuneSwitch;
        it->value = value;
    }
}

// Unused: mode 19's enter hook, and nothing selects mode 19. Starts the idle timer.
void EnterTuneDash(void) { TouchTuneDash(); }
