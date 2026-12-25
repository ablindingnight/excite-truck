#ifndef GAME_PHOBSTATIC_H
#define GAME_PHOBSTATIC_H

#include "game/common.h"
#include "game/collvol.h"

// A static physics object: a collision volume with no rigid body (collvol.cpp; phystask.cpp constructs one under the
// allocation tag "PhobStatic", the game's name). The other names are guesses.
class PhobStatic : public CollVolume {
public:
    PhobStatic(void);
    virtual void Init(BodyDesc* d);
    virtual void FillDrawState(u8* buf) {}
};

#endif
