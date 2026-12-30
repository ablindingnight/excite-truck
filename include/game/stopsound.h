#ifndef GAME_STOPSOUND_H
#define GAME_STOPSOUND_H
// Null-safe helper to stop an optional GameSound (used by betarace, stunts, and zone).
#include "game/sound.h"

// Requests a stop and cancels restart when a sound is present.
static inline void StopSound(GameSound* s) {
    if (s) {
        s->stop = 1;
        s->restart = 0;
    }
}

// Starts an optional sound unless it is already playing (crushmaster, ringchal).
static inline void PlayIdle(GameSound* s) {
    if (s && !s->playing) {
        s->Play();
    }
}

#endif
