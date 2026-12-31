// Car element manager: a Drawable that owns one engine-curve record per car and refreshes it from
// the car every frame. Called by: carbody. carbody calls CreateCarElemMgr, cargear and carbody read gCarElems,
// and phystask sets gCarElemCount.
#include "game/raceopts.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/updlist.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"


#include "game/updatable.h"

#include "game/drawable.h"


#include "game/carelem.h"


class CarElemMgr : public Drawable {
public:
    // Registers the engine manager through its bases. Its car array is allocated later by Init.
    CarElemMgr(void) {}
    // Deletes the car element array allocated by Init and clears gCarElems.
    virtual void End(void) {
        delete[] gCarElems;
        gCarElems = 0;
    }
    // Ignores individual car destruction. The engine records stay allocated until the manager ends.
    virtual void OnCarDestroyed(s32 a) {}
    // Calls gCarElems[i].Compute(i) for indices 0 through gCarElemCount - 1.
    virtual void Update(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarElems[i].Compute(i);
        }
    }
    // Calls gCarElems[i].Clear(i) for indices 0 through gCarElemCount - 1.
    virtual void Reset(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarElems[i].Clear(i);
        }
    }
    // Loads the new car's engine curve and redline into its slot on the car initialization notification.
    virtual void OnCarInit(s32 car) { gCarElems[car].Update(car); }
    // Allocates one engine record per physics car slot before the cars supply their individual setups.
    virtual void Init(void) { gCarElems = new ("carelem") CarElem[gCarElemCount]; }
};

CarElem* gCarElems;

// Creates the engine manager first so its car setup callback runs before the gearbox reads the torque curve.
void CreateCarElemMgr(void) { new ("carelmgr") CarElemMgr; }

// Rebuilds this engine record from the car's setup and power and rpm factors at initialization.
void CarElem::Update(int car) { Fetch(car); }

// Builds the engine torque curve from the car's setup: 1.25 times its engine power factor scales the power and torque
// maxima, and its torque and power rpm factors scale the curve's rpm points; copies the redline.
void CarElem::Fetch(int car) {
    CarBody* race_car = gCarBodies[car];
    CarSetup* src = &race_car->setupA;
    BuildTorqueCurveFromConfig(&curve, src, 1.25f * race_car->look.engine_power_factor,
                               race_car->look.torque_rpm_factor, race_car->look.power_rpm_factor);
    redline = src->redline;
}

// Zeros the last engine torque on reset while keeping the torque curve and redline.
void CarElem::Clear(int car) { engine_torque = 0.0f; }

// Evaluates the element curve at x (two quadratic pieces) scaled by k.
inline void CarElem::ApplyCurve(f32 x, f32 k) {
    f32 t;
    if (x > curve.peak) {
        t = x - curve.falloffStart;
        t = MaxF(0.0f, t);
        f32 sq = Sq(x);
        t = curve.hiC + (curve.hiB * x + curve.hiA * sq) - curve.falloffRate * t;
        t = MaxF(curve.floor, t);
    } else {
        f32 sq = Sq(x);
        t = curve.loC + (curve.loB * x + curve.loA * sq);
    }
    engine_torque = k * t - x * curve.drag;
}

// Sets the torque to the curve at the car's engine rpm times its drive throttle, minus the rpm times the curve's
// drag.
void CarElem::Compute(int car) {
    CarBody* race_car = gCarBodies[car];
    ApplyCurve(race_car->engineRpm, race_car->drive_throttle);  // rpm, load
}
