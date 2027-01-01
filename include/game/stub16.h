#ifndef GAME_STUB16_H
#define GAME_STUB16_H
// Local race controls and empty network operations. No remote trucks join a race.

struct RaceSetup;

class CarBody;
// stub16.cpp's functions that other files call, as it defines them.
#include "game/common.h"

struct Blend;

void SpringCarInit(CarBody*, s32);
void SpringCarDestroy(CarBody*);
void NetCarInit(CarBody*, s32);
void NetCarDestroy(CarBody*);
void NetworkRequestRaceExit(void);
void NetworkRequestRaceRestart(int);
int IsNetworkSessionActive(void);
int IsNetworkHost(void);
int IsRemoteCarConnected(int);
void OnWorldBegin(RaceSetup*);
void OnWorldEnd(void);
void Stub16ModeDraw(void);
struct Blend* GetNetCarBlend(void);
void NetworkRaceBegin(void);
void NetworkRaceEnd(void);
void NetworkPhysicsPreStep(void);
void NetworkPhysicsPostStep(void);
void NetworkResetRace(void);

#endif
