#ifndef GAME_GAMEDO_H
#define GAME_GAMEDO_H
// Single events (gamedo.cpp): its functions, as it defines them.
#include "game/common.h"

struct RaceStandings;

extern "C" {
void RunPlayerRace(void);
void StartHeadToHeadMode(void);
void RunEventByIndex(int index, RaceStandings* out);
void ValidatePlayerCount(const char* arg);
void GameDoEve(int track, int eve);
}

#endif
