#ifndef GAME_BALL_H
#define GAME_BALL_H

#include "types.h"

class RigidBody;
class CollVolume;

// Ball registers this interface under its car index and slot zero.
class IBallListener {
public:
    virtual void Input(RigidBody* src, u8* pressed) = 0;
    virtual void Status(const char** text, u8* flash) = 0;
    virtual bool GetPos(f32* xz, f32* vxz) = 0;
};

extern "C" CollVolume* CreateBall(void);

#endif
