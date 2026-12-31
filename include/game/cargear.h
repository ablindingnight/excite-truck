#ifndef GAME_CARGEAR_H
#define GAME_CARGEAR_H
// cargear.cpp keeps a shift table and gearbox state for each car.
// carbody.cpp requests a specific gear or selects automatic shifting with -10.

#include "game/common.h"

// One gear of a car's gearbox.
struct Gear {
    // Ratio for one gear. Fetch compares adjacent gears for the shift point and Compute uses the selected ratio.
    f32 ratio;  // offset 0x0
    f32 up;     // offset 0x4: upshift speed
    f32 down0;  // offset 0x8: downshift speed at full load
    f32 down1;  // offset 0xC: downshift speed at no load
};

// A car's gearbox state (cargear.cpp keeps one per car, 0x9C apart; carbody fetches and clears it).
struct CarGear {
    // Leaves gear ratios and shift speeds unset until Fetch reads the car setup.
    CarGear(void) {}
    void Update(int car);
    void Fetch(int car);
    void Clear(int car);
    void Compute(int car);
    // Final drive times the selected gear ratio, even mid-shift. Neutral gives zero and reverse scales by -0.67.
    f32 drive_ratio;         // offset 0x0
    // Added before clamping throttle. Zero unless shifting, +0.8 on a downshift above first or -1 on an upshift.
    f32 shift_throttle_adjustment;         // offset 0x4
    s32 request;    // offset 0x8: -10 for automatic
    // Selected gear carried between updates. During the automatic shift cooldown it reverts to the current gear.
    s32 target;     // offset 0xC
    // Gear left at the last shift. A downshift back to it between forward gears waits over 2.5 s instead of 0.5 s.
    s32 prev;       // offset 0x10
    // Requests other than -10 and packets set gear directly. Automatic forward shifts test sinceShift and shiftTime.
    s32 gear;       // offset 0x14
    // Automatic shifts between forward gears need over 0.25 seconds. Fixed requests bypass this timer.
    f32 shiftTime;  // offset 0x18
    // Automatic forward shifts wait over 0.5 seconds, or over 2.5 for a downshift back to prev.
    f32 sinceShift; // offset 0x1C
    // Forward gears, copied from setupA's numGears (Fetch); shifting and GetGearCount stop there.
    s32 count;      // offset 0x20
    // Blended wheel radius times radians per second per RPM, divided by final drive. Divides the automatic shift speed.
    f32 rpm_to_speed;        // offset 0x24
    // Divides the RPM to speed conversion and multiplies the selected gear ratio. Reverse adds a factor of -0.67.
    f32 final_drive;        // offset 0x28
    // Ratios and shift speeds. Reverse reuses the corresponding forward ratio with a factor of -0.67.
    Gear gears[7];  // offset 0x2C
};

void CreateCarGearMgr(void);

extern CarGear* gCarGears;

#endif
