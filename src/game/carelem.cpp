// Car element manager (0x801D1184-0x801D14EC): a Drawable that owns one engine-curve record per car and
// refreshes it from the car every frame. Names are guesses apart from the "carelmgr"/"carelem" tags.
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void RegisterUpdatable(class Updatable* u);  // register
}

#include "game/updatable.h"

#include "game/drawable.h"

extern RaceCarRec* gCarBodies[8];
extern s32 gCarElemCount;  // number of cars

#include "game/carelem.h"

extern "C" void BuildTorqueCurveFromConfig(EngineCurve* curve, const CbSetup* src, f32 power_scale, f32 torque_rpm_scale, f32 power_rpm_scale);

class CarElemMgr : public Drawable {
public:
    CarElemMgr(void) {}
    virtual ~CarElemMgr(void);
    virtual void Init(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void End(void);
    virtual void OnCarInit(s32 car);
    virtual void OnCarDestroyed(s32 a);
};

CarElem* gCarElems;

extern "C" void CreateCarElemMgr(void) { new ("carelmgr") CarElemMgr; }

void CarElem::Update(int car) { Fetch(car); }

void CarElem::Fetch(int car) {
    RaceCarRec* race_car = gCarBodies[car];
    CbSetup* src = &race_car->setupA;
    BuildTorqueCurveFromConfig(&curve, src, 1.25f * race_car->engine_power_factor, race_car->torque_rpm_factor, race_car->power_rpm_factor);
    redline = src->redline;
}

void CarElem::Clear(int car) { engine_torque = 0.0f; }

// Evaluates the element curve at x (two quadratic pieces) scaled by k.
// Inline boundary supported by MWCC register allocation: pasted plainly, x/k are numbered first (40 rows off);
// retail needs them created after the curve temporaries (colwhy window scan; 28 helper-free forms miss).
// Original helper structure and name unconfirmed.
inline void CarElem::ApplyCurve(f32 x, f32 k) {
    f32 t;
    if (x > curve.peak) {
        t = x - curve.falloffStart;
        t = 0.0f > t ? 0.0f : t;
        f32 sq = Sq(x);
        t = curve.hiC + (curve.hiB * x + curve.hiA * sq) - curve.falloffRate * t;
        t = curve.floor > t ? curve.floor : t;
    } else {
        f32 sq = Sq(x);
        t = curve.loC + (curve.loB * x + curve.loA * sq);
    }
    engine_torque = k * t - x * curve.drag;
}

void CarElem::Compute(int car) {
    RaceCarRec* race_car = gCarBodies[car];
    ApplyCurve(race_car->engineRpm, race_car->drive_throttle);  // rpm, load
}

CarElemMgr::~CarElemMgr(void) {}

void CarElemMgr::End(void) {
    delete[] gCarElems;
    gCarElems = 0;
}

void CarElemMgr::OnCarDestroyed(s32 a) {}

void CarElemMgr::Update(void) {
    int i;
    for (i = 0; i < gCarElemCount; i++) {
        gCarElems[i].Compute(i);
    }
}

void CarElemMgr::Reset(void) {
    int i;
    for (i = 0; i < gCarElemCount; i++) {
        gCarElems[i].Clear(i);
    }
}

void CarElemMgr::OnCarInit(s32 car) { gCarElems[car].Update(car); }

void CarElemMgr::Init(void) { gCarElems = new ("carelem") CarElem[gCarElemCount]; }
