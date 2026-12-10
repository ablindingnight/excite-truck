// Garage tweak menu (0x801DDE78-0x801DE7E8): a debug page that lists the tunable values of the first
// local player's car (collected through the car's tweak visitor), lets left/right step them within
// their range, up/down pick one and "RESTORE DEFAULTS" reset them, and draws the list with the
// garage.val layout, fading out a few seconds after the last input. Names are guesses apart from the
// strings.
// Talks to: carbody (tweak visitor), phystask, ovlayout, dashhelper, uidraw.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/carbody.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/gart.h"
#include "game/mathutil.h"
#include "game/round.h"
#include "game/keycode.h"

// Camera: common.h's PlainValMatrix.
// A tunable value of the car.
// Unit-local (port ODR: other units define a different Tweak).
namespace {
struct Tweak {
    const char* name;  // offset 0x0
    const char* unit;  // offset 0x4
    f32* value;        // offset 0x8
    f32 def;           // offset 0xC
    f32 min;           // offset 0x10
    f32 max;           // offset 0x14
    f32 step;          // offset 0x18
};
}  // namespace

class TweakVisitor {
public:
    virtual void Add(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step) = 0;
};

struct Params {
    Params& operator=(const Params& o) {
        a = o.a;
        b = o.b;
        c = o.c;
        d = o.d;
        e = o.e;
        f = o.f;
        g = o.g;
        h = o.h;
        i = o.i;
        return *this;
    }
    f32 a, b, c, d, e, f, g, h, i;
};

struct CarTune {
    u8 pad0[0x80];
    Params cur0;    // offset 0x80
    Params saved0;  // offset 0xA4
    Params cur1;    // offset 0xC8
    Params saved1;  // offset 0xEC
};

extern "C" {
ILayout* LoadOverlayLayout(const char* name);  // load layout
void DrawTextElementf(TextElem* e, const char* fmt, ...);
int GetMilliseconds(void);  // milliseconds
int GetPlayerCarIndex(int view);
void AddCarTuningEntries(RaceCarRec* car, TweakVisitor* v);  // visit the car's tweaks
void ApplyCarSetup(RaceCarRec* car);                   // apply the car's tweaks
void ResetTransformMatrix(PlainValMatrix* c);
void SetRenderCamera(PlainValMatrix* c);
void SetupCameraProjection(f32 nearZ, f32 farZ, f32 fov);
void FlushDashDrawing(void);
extern RaceCarRec* gCarBodies[8];
void RegisterTweakVariable(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step);
}

s32 gGarageTweakSelection;      // selected row (-1: restore defaults)
ILayout* gGarageLayout;  // garage.val
s32 gGarageTweakCount;      // tweak count
RaceCarRec* gGarageTweakCar;  // car the list was built for
s32 gTweakInputTime;      // time of the last input
Tweak gGarageTweaks[32];

class Collector : public TweakVisitor {
public:
    virtual void Add(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step) {
        RegisterTweakVariable(name, value, unit, min, max, step);
    }
};


extern "C" {

RaceCarRec* GetLocalRaceCar(void) { return gCarBodies[GetPlayerCarIndex(0)]; }

CarTune* GetLocalCarTune(void) { return (CarTune*)&GetLocalRaceCar()->setupA; }  // the tuned setup (CbSetup)

void RegisterTweakVariable(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step) {
    Tweak* t = &gGarageTweaks[gGarageTweakCount++];
    t->name = name;
    t->unit = unit;
    t->value = value;
    t->def = *value;
    t->min = min;
    t->max = max;
    t->step = step;
}

void CollectCarTweaks(void) {
    RaceCarRec* car = GetLocalRaceCar();
    if (car != gGarageTweakCar) {
        gGarageTweakCar = car;
        Collector c;
        gGarageTweakCount = 0;
        AddCarTuningEntries(car, &c);
        for (int i = 0; i < gGarageTweakCount; i++) {
            Tweak* t = &gGarageTweaks[i];
            *t->value = t->step * (f32)Round(*t->value / t->step);
            t->def = *t->value;
        }
    }
}

void SaveCarTune(CarTune* t) {
    t->saved0 = t->cur0;
    t->saved1 = t->cur1;
}

void LoadGarageValues(void) {
    gGarageTweakSelection = 0;
    gGarageTweakCar = 0;
    gGarageTweakCount = 0;
    gGarageLayout = LoadOverlayLayout("garage.val");
    gTweakInputTime = GetMilliseconds();
}

void FreeGarageTweak(void) {
    delete gGarageLayout;
    gGarageLayout = 0;
}

void ResetTweakFadeTimer(void) { gTweakInputTime = GetMilliseconds(); }

void LeaveGarageTweaks(void) {}

void DrawGarageTweaks(void) {
    CollectCarTweaks();
    PlainValMatrix cam;
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(1.0f, 1000.0f, 1.4396f);
    gGarageLayout->Edit();
    TextElem name = *gGarageLayout->Find("name");
    TextElem name2 = *gGarageLayout->Find("name2");
    V2 step;
    step.x = name2.pos.x - name.pos.x;
    step.y = name2.pos.y - name.pos.y;
    TextElem value = *gGarageLayout->Find("value");
    int t = GetMilliseconds() - gTweakInputTime;
    if (t >= 5000) {
        int a = (t - 5000) * 0xC0 / 1000;
        a = MAX(a, 0);
        a = MIN(a, 0xC0);
        TextElem* elems[3] = {&name, &name2, &value};
        for (int k = 0; k < 3; k++) {
            elems[k]->color -= a << 24;
        }
    }
    for (int i = -1; i < gGarageTweakCount; i++) {
        TextElem n = name;
        TextElem v = value;
        n.pos.x += step.x * (f32)i;
        n.pos.y += step.y * (f32)i;
        v.pos.x += step.x * (f32)i;
        v.pos.y += step.y * (f32)i;
        if (i == gGarageTweakSelection) {
            v.color = n.color = name2.color;
        }
        if (i >= 0) {
            Tweak* tw = &gGarageTweaks[i];
            DrawTextElementf(&n, "%s", tw->name);
            const char* mark;
            if (Round(*tw->value / tw->step) == Round(tw->def / tw->step)) {
                mark = "";
            } else if (*tw->value > tw->def) {
                mark = " +";
            } else {
                mark = " -";
            }
            DrawTextElementf(&v, "%1.*f%s%s", tw->step > 0.99f ? 0 : 2, *tw->value, tw->unit, mark);
        } else {
            DrawTextElementf(&n, "RESTORE DEFAULTS");
            if (i == gGarageTweakSelection) {
                DrawTextElementf(&v, "(A)");
            }
        }
    }
    FlushDashDrawing();
}

int HandleGarageInput(int key) {
    CollectCarTweaks();
    int handled = 0;
    switch (key) {
    case kKeyUp:
        handled = 1;
        gGarageTweakSelection = MaxI(gGarageTweakSelection - 1, -1);
        break;
    case kKeyDown: {
        handled = 1;
        int next = gGarageTweakSelection + 1;
        gGarageTweakSelection = MinI(next, gGarageTweakCount - 1);
        break;
    }
    case kKeyLeft:
    case kKeyRight:
        handled = 1;
        if (gGarageTweakSelection >= 0 && gGarageTweakSelection < gGarageTweakCount) {
            RaceCarRec* car = GetLocalRaceCar();
            Tweak* t = &gGarageTweaks[gGarageTweakSelection];
            if ((u32)key == kKeyRight) {
                *t->value = MinF(t->max, *t->value + t->step);
            } else {
                *t->value = MaxF(t->min, *t->value - t->step);
            }
            SaveCarTune(GetLocalCarTune());
            ApplyCarSetup(car);
        }
        break;
    case 0x58:
        if (gGarageTweakSelection == -1) {
            handled = 1;
            RaceCarRec* car = GetLocalRaceCar();
            for (int i = 0; i < gGarageTweakCount; i++) {
                *gGarageTweaks[i].value = gGarageTweaks[i].def;
            }
            ApplyCarSetup(car);
            gGarageTweakSelection = 0;
        }
        break;
    }
    if (handled) {
        gTweakInputTime = GetMilliseconds();
    }
    return 0;
}

}  // extern "C"
