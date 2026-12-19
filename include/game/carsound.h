#ifndef GAME_CARSOUND_H
#define GAME_CARSOUND_H
// A car's sounds (carsnd.cpp): CarBody owns one at 0x2584 and drives it through this interface. Names unproven.
#include "game/common.h"

class CarSoundBase {
public:
    virtual ~CarSoundBase() {}
    virtual void Update() = 0;
    virtual void Reset() = 0;
    virtual void PlayOverheatStart() = 0;
    virtual void PlayWaterBounce() = 0;
    virtual void PlayBackfire() = 0;
    virtual void PlayNiceLand() = 0;
    virtual void PlayBadLand() = 0;
    virtual void PlayTurboTap() = 0;
    virtual void Land(f32 sink) = 0;
    virtual void PlayWaterSink() = 0;
    virtual void vf34() = 0;
    virtual void QueueInvulnerableSound() = 0;
};

#endif
