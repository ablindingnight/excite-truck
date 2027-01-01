// Calculates engine torque for each truck and supplies the torque curve and redline used to choose gears.
// Physics setup builds a curve per truck before the gearbox works out its shift speeds. The curve uses
// 125 percent of the truck's peak power and torque ratings, with the original RPM for each peak.
// Above redline the truck cuts throttle. At or below peak torque RPM the engine uses the lower part of
// the curve. Above peak torque RPM the engine uses the upper part, subtracts extra torque for RPM beyond peak power
// and keeps the curve value at least zero. The engine multiplies either result by drive throttle, then subtracts
// engine RPM times drag. With the throttle closed, drag can give negative torque.
// Each unpaused physics tick computes torque after truck movement, ready for the next tick. A physics reset
// zeros the saved torque and keeps the curve and redline. Race cleanup frees the engine records.
// Talks to: carbody, cargear, phystask, drawlist, updlist, driver, camdefs, carsetup.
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
    // Computes torque for each truck after the truck physics step.
    virtual void Update(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarElems[i].Compute(i);
        }
    }
    // Clears the last torque for each truck without rebuilding the curves.
    virtual void Reset(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarElems[i].Clear(i);
        }
    }
    // Builds this truck's curve and copies its redline when the truck is initialized.
    virtual void OnCarInit(s32 car) { gCarElems[car].Update(car); }
    // Reserves one engine record per truck before the trucks supply their individual setups.
    virtual void Init(void) { gCarElems = new ("carelem") CarElem[gCarElemCount]; }
};

CarElem* gCarElems;

// Schedules engine setup first so the gearbox can use the finished torque curve to choose shift speeds.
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

// Uses the low-RPM curve up to and including peak torque RPM. Above peak torque RPM, the game
// uses the high-RPM curve, subtracts extra torque for any RPM beyond peak power and keeps at least zero.
// It then multiplies the result from either curve by throttle before subtracting drag.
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

// Multiplies curve torque at the current engine RPM by drive throttle, then subtracts engine RPM times drag.
void CarElem::Compute(int car) {
    CarBody* race_car = gCarBodies[car];
    ApplyCurve(race_car->engineRpm, race_car->drive_throttle);  // rpm, load
}
