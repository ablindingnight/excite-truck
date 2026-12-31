#ifndef GAME_PATHMOVER_H
#define GAME_PATHMOVER_H
// A path follower made by the path manager (pathman.cpp; actseq starts and resets them).
#include "game/common.h"

// Interface implemented by PathGroup. PhysPath_ASE owns the group it gets,
// starts it after the delay and resets it on Stop.
class PathMover {
public:
    // Leaves the path group's client array for the derived destructor to free.
    virtual ~PathMover(void) {}
    virtual f32 Length(void) = 0;
    virtual f32 Time(void) = 0;
    virtual void Start(f32 speed) = 0;
    virtual int Done(void) = 0;
    virtual void Reset(void) = 0;
};

#endif
