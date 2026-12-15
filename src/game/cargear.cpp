// Car gearboxes (0x801D14EC-0x801D1C68): a Drawable that owns one gearbox per car. Each gearbox takes
// its ratios from the car, finds the upshift speeds by sweeping the engine curve (carelem) until the
// next gear pulls harder, and shifts automatically with a short delay between shifts. Names are
// guesses apart from the "carelmgr"/"carelem" tags.
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);


#include "game/updatable.h"

#include "game/drawable.h"

struct GearSrc {
    u8 pad0[0x2C];
    f32 torque_balance;        // offset 0x2C
    f32 wheel;      // offset 0x30
    s32 count;      // offset 0x34
    f32 ratio[7];   // offset 0x38
};

extern RaceCarRec* gCarBodies[8];
extern s32 gCarElemCount;  // number of cars

#include "game/carelem.h"

extern CarElem* gCarElems;

#include "game/cargear.h"


class CarGearMgr : public Drawable {
public:
    CarGearMgr(void) {}
    virtual ~CarGearMgr(void);
    virtual void Init(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void End(void);
    virtual void OnCarInit(s32 car);
    virtual void OnCarDestroyed(s32 a);
};

CarGear* gCarGears;

extern "C" void CreateCarGearMgr(void) { new ("carelmgr") CarGearMgr; }

void CarGear::Update(int car) { Fetch(car); }


void CarGear::Fetch(int car) {
    RaceCarRec* race_car = gCarBodies[car];
    CarElem* e = &gCarElems[car];
    final_drive = ((GearSrc*)&race_car->setupA)->wheel;
    rpm_to_speed = (6.2831855f / 60.0f) * Lerp(race_car->wheels[0].radius, race_car->wheels[3].radius, ((GearSrc*)&race_car->setupA)->torque_balance) / final_drive;
    GearSrc* src = (GearSrc*)&race_car->setupA;  // the tuned setup (CbSetup)
    f32 max = e->redline;
    memset(gears, 0, sizeof(gears));
    count = src->count;
    int i;
    for (i = 0; i < src->count; i++) {
        gears[i].ratio = src->ratio[i];
    }
    for (i = 0; i < count; i++) {
        Gear* gear_info = &gears[i];
        f32 r = gear_info->ratio;
        if (i < count - 1) {
            f32 next = gear_info[1].ratio;
            f32 x;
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
            gear_info->up = 100000.0f;
        }
        if (i - 1 >= 0) {
            f32 v = gears[i - 1].up;
            f32 top = max / r;
            if (v > top) {
                v = top;
            }
            gear_info->down0 = 0.85f * v;
            gear_info->down1 = 0.9f * v;
        } else {
            gear_info->down0 = 0.0f;
            gear_info->down1 = 0.0f;
        }
    }
}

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

void CarGear::Compute(int car) {
    RaceCarRec* race_car = gCarBodies[car];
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
    if (selected_gear != gear) {
        int back = 0;
        if (selected_gear == prev && selected_gear < gear) {
            back = 1;
        }
        f32 wait = back ? 2.5f : 0.5f;
        if (selected_gear >= 1 && gear >= 1 && !(sinceShift > wait)) {
            selected_gear = gear;
            target = gear;
        }
    }
    sinceShift += 0.016683351f;
    if (gear != selected_gear) {
        shiftTime += 0.016683351f;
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
    drive_ratio = selected_gear ? final_drive * gears[abs(selected_gear) - 1].ratio : 0.0f;
    if (selected_gear < 0) {
        drive_ratio *= -0.67f;
    }
}

CarGearMgr::~CarGearMgr(void) {}

void CarGearMgr::End(void) {
    delete[] gCarGears;
    gCarGears = 0;
}

void CarGearMgr::OnCarDestroyed(s32 a) {}

void CarGearMgr::Update(void) {
    int i;
    for (i = 0; i < gCarElemCount; i++) {
        gCarGears[i].Compute(i);
    }
}

void CarGearMgr::Reset(void) {
    int i;
    for (i = 0; i < gCarElemCount; i++) {
        gCarGears[i].Clear(i);
    }
}

void CarGearMgr::OnCarInit(s32 car) { gCarGears[car].Update(car); }

void CarGearMgr::Init(void) { gCarGears = new ("carelem") CarGear[gCarElemCount]; }
