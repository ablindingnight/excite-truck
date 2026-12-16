#ifndef GAME_GAMELOOP_H
#define GAME_GAMELOOP_H
// gameloop.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

void SetRacingCamera(s32 cam, int player);

class RaceSetup;
class GameListener;

void EnterVolumeDash(u8 replay);
const char* GetGameModeName(void);
void NextEditMode(void);
void PrevEditMode(void);
void RunRace(RaceSetup* setup, GameListener* listener);
void RunSoloRace(RaceSetup* setup);

extern "C" int HandleMasterKey(int p, u16 key);

#endif
