#ifndef GAME_GAMELISTENER_H
#define GAME_GAMELISTENER_H
// GameListener: one declaration for the units that each carried an identical copy (gamedo, gameloop). Port ODR work,
// 2026-11-16 (samesize.py). Names unproven.
#include "game/common.h"
#include "game/raceresultentry.h"

class GameListener {
public:
    virtual void Begin(void) = 0;              // 0x8
    virtual void End(RaceStandings* result) = 0;  // 0xC
    virtual void Finish(void) = 0;             // 0x10
};

#endif
