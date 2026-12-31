// Garage tweak menu: a debug page that lists the tunable values of the first
// local player's car (collected through the car's tweak visitor), lets left/right step them within
// their range, up/down pick one and "RESTORE DEFAULTS" reset them, and draws the list with the
// garage.val layout, fading out a few seconds after the last input.
// Talks to: carbody (tweak visitor), phystask, ovlayout, dashhelper, uidraw.
#include "game/raceopts.h"
#include "game/common.h"
#include "game/ovlayout.h"
#include "game/uidraw.h"
#include "game/phystask.h"
#include "game/kernel.h"
#include "game/mrender.h"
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
#include "game/dashhelper.h"
#include "game/garagetweak.h"

// A tunable value of the car.
// Unit-local (port ODR: other units define a different Tweak).
namespace {
struct Tweak {
    // Label. Never built: only the unused garage tweak page (game mode 20) fills the list.
    const char* name;  // offset 0x0
    // Unused: printed after the value.
    const char* unit;  // offset 0x4
    // Unused: the car value being tuned.
    f32* value;        // offset 0x8
    // Unused: what RESTORE DEFAULTS puts back: the value when the list was built, rounded to step.
    f32 def;           // offset 0xC
    // Unused: left and right keep the value within min..max.
    f32 min;           // offset 0x10
    f32 max;           // offset 0x14
    // Unused: how far one press moves the value; values are rounded to multiples of it.
    f32 step;          // offset 0x18
};
}  // namespace

void RegisterTweakVariable(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step);

s32 gGarageTweakSelection;      // selected row (-1: restore defaults)
ILayout* gGarageLayout;  // garage.val
s32 gGarageTweakCount;      // tweak count
CarBody* gGarageTweakCar;  // car the list was built for
s32 gTweakInputTime;      // time of the last input
Tweak gGarageTweaks[32];

class Collector : public TweakVisitor {
public:
    // Unused garage editor visitor. Registers a tweak's name, value pointer, unit, limits and step.
    virtual void Add(const char* name, f32* value, const char* unit, f32 min, f32 max, f32 step) {
        RegisterTweakVariable(name, value, unit, min, max, step);
    }
};

// Unused mode 20 would find player zero's car for collecting, changing and resetting tuning values.
CarBody* GetLocalRaceCar(void) { return gCarBodies[GetPlayerCarIndex(0)]; }

// Unused garage tweak input would take player zero's setupA to copy left wheel settings to the right.
CarSetup* GetLocalCarSetup(void) { return &GetLocalRaceCar()->setupA; }

// Appends a tweak row for *value to gGarageTweaks, its current value as the default (Collector::Add calls it).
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

// When player 0's car is not the one the list was built for, rebuilds the list from its tunables, snapping each value
// to a multiple of its step and taking that as the default (DrawGarageTweaks and HandleGarageInput call it).
void CollectCarTweaks(void) {
    CarBody* car = GetLocalRaceCar();
    if (car != gGarageTweakCar) {
        gGarageTweakCar = car;
        Collector collector;
        gGarageTweakCount = 0;
        car->AddTuningEntries(&collector);
        for (int i = 0; i < gGarageTweakCount; i++) {
            Tweak* t = &gGarageTweaks[i];
            *t->value = t->step * Round(*t->value / t->step);
            t->def = *t->value;
        }
    }
}

// Wheel order is front left, front right, rear left, rear right.
void CopyLeftWheelTuningToRight(CarSetup* t) {
    t->wheels[1] = t->wheels[0];
    t->wheels[3] = t->wheels[2];
}

// InitializeRacePhysics resets the tweak selection, car and count here, loads
// the layout and starts the input timer.
void LoadGarageValues(void) {
    gGarageTweakSelection = 0;
    gGarageTweakCar = 0;
    gGarageTweakCount = 0;
    gGarageLayout = LoadOverlayLayout("garage.val");
    gTweakInputTime = GetMilliseconds();
}

// Deletes the garage tweak layout and clears its global pointer.
void FreeGarageTweak(void) {
    delete gGarageLayout;
    gGarageLayout = 0;
}

// Unused mode 20 entry would start the five-second wait before the tuning text begins to fade.
void ResetTweakFadeTimer(void) { gTweakInputTime = GetMilliseconds(); }

// Empty in the game. The garage tweak mode's leave hook (gameloop).
void LeaveGarageTweaks(void) {}

// Draws the garage.val tweak list: "RESTORE DEFAULTS", then each tweak's value with +/- off its default, the
// selected row highlighted; it dims from 5 s after the last input.
void DrawGarageTweaks(void) {
    CollectCarTweaks();
    ValMatrix cam;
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
        int alpha = (t - 5000) * 0xC0 / 1000;
        alpha = MAX(alpha, 0);
        alpha = MIN(alpha, 0xC0);
        TextElem* elems[3] = {&name, &name2, &value};
        for (int k = 0; k < 3; k++) {
            elems[k]->color -= alpha << 24;
        }
    }
    for (int i = -1; i < gGarageTweakCount; i++) {
        TextElem n = name;
        TextElem v = value;
        n.pos.x += step.x * i;
        n.pos.y += step.y * i;
        v.pos.x += step.x * i;
        v.pos.y += step.y * i;
        if (i == gGarageTweakSelection) {
            v.color = n.color = name2.color;
        }
        if (i >= 0) {
            Tweak* tweak = &gGarageTweaks[i];
            DrawTextElementf(&n, "%s", tweak->name);
            const char* mark;
            if (Round(*tweak->value / tweak->step) == Round(tweak->def / tweak->step)) {
                mark = "";
            } else if (*tweak->value > tweak->def) {
                mark = " +";
            } else {
                mark = " -";
            }
            DrawTextElementf(&v, "%1.*f%s%s", tweak->step > 0.99f ? 0 : 2, *tweak->value, tweak->unit, mark);
        } else {
            DrawTextElementf(&n, "RESTORE DEFAULTS");
            if (i == gGarageTweakSelection) {
                DrawTextElementf(&v, "(A)");
            }
        }
    }
    FlushDashDrawing();
}

// Tweak list keys: up/down pick a row, left/right step the selected tweak within its range, copy the left wheels to
// the right ones and apply the setup; 0x58 on "RESTORE DEFAULTS" resets all tweaks and applies the setup without
// that copy, so the right wheels keep the values of the last step. Returns 0.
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
            CarBody* car = GetLocalRaceCar();
            Tweak* t = &gGarageTweaks[gGarageTweakSelection];
            if (key == kKeyRight) {
                *t->value = MinF(t->max, *t->value + t->step);
            } else {
                *t->value = MaxF(t->min, *t->value - t->step);
            }
            CopyLeftWheelTuningToRight(GetLocalCarSetup());
            car->ApplySetup();
        }
        break;
    case 0x58:
        if (gGarageTweakSelection == -1) {
            handled = 1;
            CarBody* car = GetLocalRaceCar();
            for (int i = 0; i < gGarageTweakCount; i++) {
                *gGarageTweaks[i].value = gGarageTweaks[i].def;
            }
            car->ApplySetup();
            gGarageTweakSelection = 0;
        }
        break;
    }
    if (handled) {
        gTweakInputTime = GetMilliseconds();
    }
    return 0;
}
