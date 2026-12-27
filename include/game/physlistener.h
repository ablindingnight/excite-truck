#ifndef GAME_PHYSLISTENER_H
#define GAME_PHYSLISTENER_H

// Race physics lifecycle callback interface (dispatched by physics.cpp to registered subsystems).
#include "game/common.h"

// Race callbacks in gPhysicsListeners for setup, start, restart, steps and end.
class IRaceListener {
public:
    virtual void Init(void) = 0;  // Init in physics.cpp's dispatch
    virtual void Start(void) = 0;  // Start in physics.cpp's dispatch
    virtual void Restart(void) = 0;  // Restart in physics.cpp's dispatch
    virtual void Step(void) = 0;  // each physics step while the game is not paused (NotifyPhysicsStep)
    virtual void End(void) = 0;  // End in physics.cpp's dispatch
};

#endif
