#ifndef GAME_DRAWABLE_H
#define GAME_DRAWABLE_H
// An updatable object with car initialization and destruction callbacks.
#include "game/common.h"
#include "game/updatable.h"

// Draw list base. Car init notifications run forward, car destruction notifications in reverse.
// The destructor clears the last list slot.
class Drawable : public Updatable {
public:
    Drawable(void);
    virtual ~Drawable(void);
    virtual void OnCarInit(s32 a) = 0;
    virtual void OnCarDestroyed(s32 a) = 0;
};

#endif
