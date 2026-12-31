#ifndef GAME_LISTENER_H
#define GAME_LISTENER_H
// 3D audio listener pose and velocity binding (used by sound and soundmgr).
#include "game/common.h"
#include "game/valvec3.h"

// SoundManager's listener record. Camera code supplies the target ID and
// pointers to the listener's pose and velocity.
struct Listener {
    s32 id;                // offset 0x0: the car it hears from
    // Listener pose. Sound uses its position for distance and its right and forward axes for direction.
    const ValMatrix* mtx;  // offset 0x4
    // Velocity subtracted from the source for Doppler shift. The interlude camera points to a saved car velocity.
    const ValVec3* vel;    // offset 0x8
};

void SetSoundListener(const Listener& listener, int i);

#endif
