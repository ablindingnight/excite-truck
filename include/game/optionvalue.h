#ifndef GAME_OPTIONVALUE_H
#define GAME_OPTIONVALUE_H
// Abstract interface for editable menu option values (implemented in uitable.cpp; driven by uiapi.cpp).
#include "game/common.h"

// Value interface used by SpinCtl to format an option, step it up or down
// and read its position as a fraction.
class OptionValue {
public:
    // Leaves the option's backing value alone. No spin control is built in the shipped menus.
    virtual ~OptionValue(void) {}
    virtual void GetPtr(void** p, int* size) = 0;
    virtual void Format(char* buf, int size) = 0;
    virtual void Inc(void) = 0;
    virtual void Dec(void) = 0;
    virtual int CanInc(void) = 0;
    virtual int CanDec(void) = 0;
    virtual f32 GetFrac(void) = 0;
    virtual void SetFrac(f32 f) = 0;
};

#endif
