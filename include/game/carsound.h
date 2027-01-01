#ifndef GAME_CARSOUND_H
#define GAME_CARSOUND_H
// Each truck has its own boost, heat, landing and water sounds. Engine and tire noise update separately.
#include "game/common.h"

// CarBody's sound interface, implemented by CarSound. Includes update, reset, backfire and landing calls.
class CarSoundBase {
public:
    // Does no further sound cleanup after the derived car sound destructor runs.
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
