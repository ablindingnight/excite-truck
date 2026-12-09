#ifndef GAME_CARSOUND_H
#define GAME_CARSOUND_H
// A car's sounds (carsnd.cpp): CarBody owns one at 0x2584 and drives it through this interface. Names unproven.
#include "game/common.h"

class CarSoundBase {
public:
    virtual ~CarSoundBase() {}  // fn_801837DC (its weak copy sits after ~CarBody)
    virtual void Update() = 0;
    virtual void Reset() = 0;
    virtual void vf14() = 0;
    virtual void vf18() = 0;
    virtual void vf1C() = 0;
    virtual void vf20() = 0;
    virtual void vf24() = 0;
    virtual void vf28() = 0;
    virtual void Land(f32 sink) = 0;
    virtual void vf30() = 0;
    virtual void vf34() = 0;
    virtual void vf38() = 0;
};

#endif
