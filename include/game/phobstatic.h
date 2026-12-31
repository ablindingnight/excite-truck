#ifndef GAME_PHOBSTATIC_H
#define GAME_PHOBSTATIC_H

#include "game/common.h"
#include "game/collvol.h"

// A static physics object: a collision volume with no rigid body (collvol.cpp; phystask.cpp constructs one under the
// allocation tag "PhobStatic", the game's name).
class PhobStatic : public CollVolume {
public:
    PhobStatic(void);
    virtual void Init(BodyDesc* d);
    // Unused draw-state hook. No physics message requests STAT, which reserves zero bytes and writes nothing.
    virtual void FillDrawState(u8* buf) {}
};

#endif
