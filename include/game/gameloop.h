#ifndef GAME_GAMELOOP_H
#define GAME_GAMELOOP_H
// gameloop.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/amaster.h"
#include "game/common.h"

class GameListener;

void EnterVolumeDash(u8 replay);
void RunRace(RaceSetup* setup, GameListener* listener);
void RunSoloRace(RaceSetup* setup);
void SetRacingCamera(s32 cam, int player);
const char* GetGameModeName(void);
void NextEditMode(void);
void PrevEditMode(void);

#endif
