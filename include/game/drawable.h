#ifndef GAME_DRAWABLE_H
#define GAME_DRAWABLE_H
// An updatable object with car initialization and destruction callbacks.
#include "game/common.h"
#include "game/updatable.h"

class Drawable : public Updatable {
public:
    Drawable(void);
    virtual ~Drawable(void);
    virtual void OnCarInit(s32 a) = 0;
    virtual void OnCarDestroyed(s32 a) = 0;
};

#endif
