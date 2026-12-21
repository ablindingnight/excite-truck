#ifndef GAME_GAMELISTENER_H
#define GAME_GAMELISTENER_H
// Lifecycle callback interface for a race/event session (used by gamedo and gameloop). Names unproven.
#include "game/common.h"
#include "game/raceresultentry.h"

class GameListener {
public:
    virtual void Begin(void) = 0;              // 0x8
    virtual void End(RaceStandings* result) = 0;  // 0xC
    virtual void Finish(void) = 0;             // 0x10
};

#endif
