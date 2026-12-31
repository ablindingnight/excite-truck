#ifndef GAME_TIMER_H
#define GAME_TIMER_H

#include "game/common.h"

// A one-shot timer on the game clock (stdoverlay.cpp defines the constructor, Now and Progress): start it, ask
// whether it is still running or how far along it is. crushmaster, stdoverlay and zone use it.
class Timer {
public:
    Timer(f32 duration);
    f32 Now(void) const;
    f32 Progress(void) const;
    // Restarts the interval at the physics time. The zero-duration crush win timer never becomes active.
    void Start(void) { start = Now(); }
    // Returns true from the start time up to, but excluding, the end of the duration in physics seconds.
    int Active(void) const {
        f32 t = Now() - start;
        return t >= 0.0f && t < len;
    }
    // Sets the start to -999 seconds so the timer reads as expired without changing its duration.
    void Clear(void) { start = -999.0f; }

    // Duration in physics seconds. Active excludes the end and Progress clamps the elapsed fraction to [0, 1].
    f32 len;    // offset 0x0
    // Physics time of the last Start; -999 from Clear, which reads as expired.
    f32 start;  // offset 0x4
};

#endif
