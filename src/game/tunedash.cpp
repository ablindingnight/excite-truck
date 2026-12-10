// Tune dashboard (0x80204330-0x80204AA4): a debug list of tweakable floats and switches drawn with
// tunedash.val, edited with the arrow keys and faded out after a few seconds without input. Names
// are guesses apart from the file names, element names and messages.
// Talks to: ovlayout, dashhelper, uidraw, joy.
#include "game/common.h"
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

extern "C" {
s32 GetMilliseconds(void);  // milliseconds
ILayout* LoadOverlayLayout(const char* name);
void DrawTextElemDefault(TextElem* e);
void DrawTextElementf(TextElem* e, const char* fmt, ...);
void DrawLayoutTextF(ILayout* l, const char* name, const char* fmt, ...);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
int ReadJoyStatus(JoyStatus* pad, int chan);
void FlushDashDrawing(void);
}



// A tweakable value: a float stepped between min and max, or an on/off switch.
struct TuneItem {
    const char* name;  // offset 0x0
    int type;          // offset 0x4, 1 = float, 0 = switch
    void* value;       // offset 0x8
    f32 min;           // offset 0xC
    f32 max;           // offset 0x10
    f32 step;          // offset 0x14
};

int gTuneDashItemCount;            // item count
int gTuneDashSelection;            // selected item
ILayout* gTuneDashLayout;       // layout
s32 gTuneLastInputTime;            // time of the last input
TuneItem gTuneDashItems[0x40];

extern "C" {

void TouchTuneDash(void) { gTuneLastInputTime = GetMilliseconds(); }

s32 GetTuneDashIdleTime(void) { return GetMilliseconds() - gTuneLastInputTime; }

int IsTuneDashActive(void) { return GetTuneDashIdleTime() < 3500; }

void FadeTuneDashColor(u32* color) {
    f32 ms = (f32)GetTuneDashIdleTime();
    f32 t = Clamp01((ms - 2500.0f) / 1000.0f);
    *color &= 0x00FFFFFF;
    *color |= (int)Lerp(255.0f, 0.0f, t) << 24;
}

void InitTuneDash(void) {
    gTuneDashItemCount = 0;
    gTuneDashSelection = 0;
    gTuneLastInputTime = 0;
    gTuneDashLayout = LoadOverlayLayout("tunedash.val");
}

void FreeTuneDash(void) {
    gTuneDashItemCount = 0;
    delete gTuneDashLayout;
    gTuneDashLayout = NULL;
}

int DrawTuneDash(void) {
    TextElem* v1;
    TextElem* n1;
    TuneItem* it;
    int end;
    int active;
    int rows;
    u32 normal;
    TextElem* n2;
    BoxElem* list;
    PlainValMatrix cam;
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, 1.4396f);
    gTuneDashLayout->Edit();
    active = IsTuneDashActive();
    if (active) {
        if (gTuneDashSelection >= 0 && gTuneDashSelection < gTuneDashItemCount) {
            n1 = gTuneDashLayout->Find("name1");
            n2 = gTuneDashLayout->Find("name2");
            v1 = gTuneDashLayout->Find("value1");
            list = gTuneDashLayout->FindBox("listbox");
            if (n1 && n2 && v1 && list) {
                normal = n1->color;
                u32 selected = n2->color;
                FadeTuneDashColor(&normal);
                FadeTuneDashColor(&selected);
                f32 rowH = n2->pos.y - n1->pos.y;
                rows = (int)(list->h / rowH);
                int first = gTuneDashSelection - gTuneDashSelection % rows;
                TextElem name = *n1;
                TextElem value = *v1;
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
                    case 1:
                        DrawTextElementf(&value, "%1.2f", *(f32*)it->value);
                        break;
                    case 0:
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
                case 1:
                    if (key == kKeyRight) {
                        *(f32*)it->value = MIN(it->max, *(f32*)it->value + it->step);
                    } else {
                        *(f32*)it->value = MAX(it->min, *(f32*)it->value - it->step);
                    }
                    break;
                case 0:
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

void AddTuneFloat(const char* name, f32* value, f32 min, f32 max, f32 step) {
    if (gTuneDashItemCount < 0x40) {
        TuneItem* it = &gTuneDashItems[gTuneDashItemCount++];
        it->name = name;
        it->type = 1;
        it->value = value;
        it->min = min;
        it->max = max;
        it->step = step;
    }
}

void AddTuneSwitch(const char* name, u8* value) {
    if (gTuneDashItemCount < 0x40) {
        TuneItem* it = &gTuneDashItems[gTuneDashItemCount++];
        it->name = name;
        it->type = 0;
        it->value = value;
    }
}

void fn_80204A50(void) { TouchTuneDash(); }

}  // extern "C"
