#ifndef GAME_FLOATVALUE_H
#define GAME_FLOATVALUE_H

#include "game/common.h"
#include "game/optionvalue.h"

// A float option value: range, step, display decimals (uitable.cpp defines it; uiapi builds them).
class FloatValue : public OptionValue {
public:
    FloatValue(f32* target, f32 low, f32 high, f32 step_size, f32 minimum, f32 maximum);
    // Leaves the target float alone. Only the static default spin option exists. US layouts have no spin control.
    virtual ~FloatValue(void) {}
    virtual void GetPtr(void** target, int* size);
    virtual void Format(char* buf, int size);
    virtual void Inc(void);
    virtual void Dec(void);
    virtual int CanInc(void);
    virtual int CanDec(void);
    virtual f32 GetFrac(void);
    virtual void SetFrac(f32 fraction);

    // Format adds a small bias to lo + value * (hi - lo). GetFrac uses min and max. US layouts omit spin controls.
    f32 lo;        // offset 0x4
    // Unused display endpoint at normalized value 1. No US layout creates the spin control that would format it.
    f32 hi;        // offset 0x8
    // Lower end of the fraction range. Dec clamps here and CanDec stops near this value.
    f32 min;       // offset 0xC
    // Unused: US menus build no spin control. Top of the fraction range; Inc clamps here and CanInc stops near it.
    f32 max;       // offset 0x10
    // Unused: US menus build no spin control. Step over (hi - lo); SetFrac, Inc and Dec round to multiples of it.
    f32 step;      // offset 0x14
    // Unused: US menus build no spin control. The float it shows and edits, from the constructor; Inc and Dec clamp it.
    f32* value;    // offset 0x18
    // Decimal places from the unscaled step, capped at four. The only FloatValue uses step 1, so this stays zero.
    s32 decimals;  // offset 0x1C
};

#endif
