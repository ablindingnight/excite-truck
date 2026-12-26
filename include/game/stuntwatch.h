#ifndef GAME_STUNTWATCH_H
#define GAME_STUNTWATCH_H
// Something told about every awarded stunt (the only one is the tutorial's StuntChallenge): stunts.cpp's
// trackers notify them.
#include "game/common.h"

class StuntWatcher {
public:
    virtual void Notify(s32 type, int car, int rank) = 0;  // 0x08
};

#endif
