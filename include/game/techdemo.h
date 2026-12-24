#ifndef GAME_TECHDEMO_H
#define GAME_TECHDEMO_H
// techdemo.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class TriggerMaster {
public:
    virtual ~TriggerMaster(void) {}
    virtual void Draw(void) = 0;
};

extern "C" {
TriggerMaster* CreateTriggerMaster(void);
}

#endif
