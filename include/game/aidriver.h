#ifndef GAME_AIDRIVER_H
#define GAME_AIDRIVER_H
// aidriver.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class IDriver;
class CollVolume;

class RaceSetup;

extern "C" {
void InitRaceAi(RaceSetup* race);
void FreeAIRaceData(void);
void ResetRaceAi(void);
void ActivateAiCars(void);
int EvaluateBuildQueryCase(int i);
void UpdateAICarStates(void);
void UpdateProxer(void);
f32 GetAiTunable(const char* key, f32 def);
f32 GetAiPitSpeed(void);
char* GetCarNumberString(int i, char* buf);
f32 GetGridStartLongitude(f32 d);
IDriver* CreateAIDriver(void);
IDriver* GetArenaDriverByType(u32 type);
IDriver* CreateParkDriver(void);
s32 GetRacingCarCount(void);
CollVolume* CreateAICar(void);
void UpdateRaceAi(void);
}

#endif
