#ifndef GAME_PHYSLISTENER_H
#define GAME_PHYSLISTENER_H
#include "game/common.h"

class IRaceListener {
public:
    virtual void a0(void) = 0;  // Init in physics.cpp's dispatch
    virtual void a1(void) = 0;  // Start in physics.cpp's dispatch
    virtual void a2(void) = 0;  // Restart in physics.cpp's dispatch
    virtual void a3(void) = 0;  // Pause in physics.cpp's dispatch
    virtual void a4(void) = 0;  // End in physics.cpp's dispatch
};

#endif
