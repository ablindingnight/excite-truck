#ifndef GAME_AIDRIVER_H
#define GAME_AIDRIVER_H
// aidriver.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class IDriver;
#endif

class RaceSetup;

#ifdef __cplusplus
extern "C" {
#endif

f32 GetAiTunable(const char* key, f32 def);

void ActivateAiCars(void);
void FreeAIRaceData(void);
f32 GetAiPitSpeed(void);
char* GetCarNumberString(int i, char* buf);
f32 GetGridStartLongitude(f32 d);
s32 GetRacingCarCount(void);
void InitRaceAi(RaceSetup* race);
void ResetRaceAi(void);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
IDriver* CreateAIDriver(void);
int EvaluateBuildQueryCase(int i);
IDriver* CreateParkDriver(void);
IDriver* GetArenaDriverByType(u32 type);
void UpdateAICarStates(void);
void UpdateProxer(void);
#ifdef __cplusplus
}
#endif

#endif
