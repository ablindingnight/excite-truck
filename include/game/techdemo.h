#ifndef GAME_TECHDEMO_H
#define GAME_TECHDEMO_H
// techdemo.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class TriggerMaster {
public:
    // Adds no cleanup after the zone trigger master removes its physics listener and frees the zone bounds.
    virtual ~TriggerMaster(void) {}
    virtual void Draw(void) = 0;
};

TriggerMaster* CreateTriggerMaster(void);

#endif
