#ifndef GAME_HEADING_H
#define GAME_HEADING_H

#include "game/common.h"
#include "game/trigf.h"

// Heading of the frame's forward axis in the ground plane.
inline f32 Heading(const ValMatrix& frame) {
    return Atan2F(frame.basis.z.x, frame.basis.z.z);
}

#endif
