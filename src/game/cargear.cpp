// Automatic gearbox per truck in Excite Race, Challenge, Versus and Tutorial. The engine manager supplies the
// torque curve first. Fetch uses the truck's ratios to find where the next gear pulls harder (see sweep below).
// Reset and CarBody::SetState clear to neutral. Reverse (-1) takes effect here at once with -0.67 times first
// gear's drive ratio. Automatic (-10) starts in first from neutral or reverse.
// Compute runs after StepCarBodies each unpaused tick. In automatic with no shift underway, it compares blended
// wheel and forward speeds with shift thresholds. A shift between forward gears needs over 0.5 s since reset or
// the last timed shift, or over 2.5 s to drop back to the previous gear. The ratio changes first. The gear number
// follows once the shift timer exceeds 0.25 s. During the shift carbody.cpp disengages the clutch and applies any
// throttle adjustment.
// Unused: manual forward selection (auto_shifting stays on) and packet gears (packet playback stays off).
// Talks to: carelem, carbody, playcar, aicar, phystask.
#include "game/raceopts.h"
#include "game/mem.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"


#include "game/updatable.h"

#include "game/drawable.h"


#include "game/carelem.h"

#include "game/cargear.h"

CarGear* gCarGears;

class CarGearMgr : public Drawable {
public:
    // Joins the update and car notification lists behind the engine manager through base construction.
    CarGearMgr(void) {}
    // Deletes the car gear array allocated by Init and clears gCarGears.
    virtual void End(void) {
        delete[] gCarGears;
        gCarGears = 0;
    }
    // Leaves the gearbox alone when a car goes away. End frees all gearboxes together.
    virtual void OnCarDestroyed(s32 a) {}
    // Calls gCarGears[i].Compute(i) for indices 0 through gCarElemCount - 1.
    virtual void Update(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarGears[i].Compute(i);
        }
    }
    // Calls gCarGears[i].Clear(i) for indices 0 through gCarElemCount - 1.
    virtual void Reset(void) {
        int i;
        for (i = 0; i < gCarElemCount; i++) {
            gCarGears[i].Clear(i);
        }
    }
    // Builds the new car's shift thresholds after the engine manager has supplied its torque curve.
    virtual void OnCarInit(s32 car) { gCarGears[car].Update(car); }
    // Allocates the gearbox array with the same slot count as the engine records.
    virtual void Init(void) { gCarGears = new ("carelem") CarGear[gCarElemCount]; }
};

// Creates the manager that computes each car's gear on update and receives car setup notifications.
void CreateCarGearMgr(void) { new ("carelmgr") CarGearMgr; }

// Reads the final drive and gear ratios and works out shift speeds from the car's engine curve.
void CarGear::Update(int car) { Fetch(car); }

// Reads the gear ratios and final drive from the car's setup and works out each gear's shift speeds.
// rpm_to_speed turns rpm into speed: 2*pi/60 times the wheel radius (front/rear blend) over the final drive.
void CarGear::Fetch(int car) {
    CarBody* race_car = gCarBodies[car];
    CarElem* e = &gCarElems[car];
    final_drive = race_car->setupA.finalDrive;
    rpm_to_speed = (2.0f * M_PI / 60.0f) *
                   Lerp(race_car->wheels[0].radius, race_car->wheels[3].radius, race_car->setupA.torqueBalance) /
                   final_drive;
    const CarSetup* src = &race_car->setupA;
    f32 max = e->redline;
    memset(gears, 0, sizeof(gears));
    count = src->numGears;
    int i;
    for (i = 0; i < src->numGears; i++) {
        gears[i].ratio = src->gears[i];
    }
    for (i = 0; i < count; i++) {
        Gear* gear_info = &gears[i];
        f32 r = gear_info->ratio;
        if (i < count - 1) {
            f32 next = gear_info[1].ratio;
            f32 x;
            // Test current rpm x from 3500 in steps of 50 below redline. Compare torque minus drag, times gear
            // ratio, at the same road speed. Stop at the first win for the next gear or when x reaches or passes
            // redline. Store x divided by the current ratio, not the next gear's rpm y.
            for (x = 3500.0f; x < max; x += 50.0f) {
                f32 s = x / r;
                f32 y = s * next;
                f32 now = r * (e->Torque(x) - e->curve.drag * x);
                if (next * (e->Torque(y) - e->curve.drag * y) > now) {
                    break;
                }
            }
            gear_info->up = x / r;
        } else {
            // The top gear never upshifts.
            gear_info->up = 100000.0f;
        }
        if (i - 1 >= 0) {
            f32 v = gears[i - 1].up;
            f32 top = max / r;
            if (v > top) {
                v = top;
            }
            // Downshift speeds: 85% (full load) and 90% (no load) of the lower gear's upshift speed, capped at redline.
            gear_info->down0 = 0.85f * v;
            gear_info->down1 = 0.9f * v;
        } else {
            gear_info->down0 = 0.0f;
            gear_info->down1 = 0.0f;
        }
    }
}

// Back to neutral with no shift in progress.
void CarGear::Clear(int car) {
    drive_ratio = 0.0f;
    shift_throttle_adjustment = 0.0f;
    sinceShift = 0.0f;
    shiftTime = 0.0f;
    prev = 0;
    target = 0;
    gear = 0;
    request = 0;
}

// Automatic uses 85% driven-wheel speed plus 15% of 1.12 times forward speed, divided by rpm_to_speed.
// Fixed requests set gear and target together, bypassing the shift timers.
void CarGear::Compute(int car) {
    CarBody* race_car = gCarBodies[car];
    f32 load = race_car->drive_throttle;
    shift_throttle_adjustment = 0.0f;
    if (request == -10) {
        if (gear < 1) {
            gear = 1;
            target = 1;
        }
    } else {
        gear = request;
    }
    int selected_gear = target;
    // Honor explicit gear requests or evaluate automatic upshift/downshift speed thresholds.
    if (request != -10) {
        target = request;
        selected_gear = request;
    } else if (selected_gear == gear) {
        if (selected_gear < 1) {
            selected_gear = 1;
            gear = 1;
        }
        Gear* cur = &gears[selected_gear - 1];
        f32 hi = race_car->forwardSpeed;
        f32 top = 1.12f * hi;
        f32 lo = race_car->driven_wheel_speed;
        f32 speed = (lo + 0.15f * (top - lo)) / rpm_to_speed;
        f32 down = Lerp(cur->down1, cur->down0, load);
        if (selected_gear > 0) {
            if (speed > cur->up) {
                if (selected_gear < count) {
                    selected_gear++;
                }
            } else if (speed < down) {
                if (selected_gear > 1) {
                    selected_gear--;
                }
            }
        }
        target = selected_gear;
    }
    // Enforce shift cooldown timers, apply brief throttle cut/blip during shifts, and update drive ratio.
    // A change is held off until sinceShift passes 0.5 s, or 2.5 s when it would drop back to the previous gear.
    if (selected_gear != gear) {
        int back = selected_gear == prev && selected_gear < gear;
        f32 wait = back ? 2.5f : 0.5f;
        if (selected_gear >= 1 && gear >= 1 && !(sinceShift > wait)) {
            selected_gear = gear;
            target = gear;
        }
    }
    sinceShift += kFrameTime;
    // Until shiftTime exceeds 0.25 s, subtract 1 on an upshift or add 0.8 on a downshift ending above first.
    if (gear != selected_gear) {
        shiftTime += kFrameTime;
        if (selected_gear < 1 || gear < 1 || shiftTime > 0.25f) {
            prev = gear;
            gear = selected_gear;
            shiftTime = 0.0f;
            sinceShift = 0.0f;
        } else if (selected_gear > 1 && gear > selected_gear) {
            shift_throttle_adjustment = 0.8f;
        } else if (gear < selected_gear && gear != 0) {
            shift_throttle_adjustment = -1.0f;
        }
    } else {
        shiftTime = 0.0f;
    }
    // Reverse (negative gear) uses 0.67 of the matching gear ratio, with the sign flipped.
    drive_ratio = selected_gear ? final_drive * gears[abs(selected_gear) - 1].ratio : 0.0f;
    if (selected_gear < 0) {
        drive_ratio *= -0.67f;
    }
}
