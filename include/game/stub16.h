#ifndef GAME_STUB16_H
#define GAME_STUB16_H

struct RaceSetup;

class CarBody;
// stub16.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Blend;
struct Blend* fn_80265D98(void);
int IsNetworkSessionActive(void);

void NetCarDestroy(CarBody*);
void NetCarInit(CarBody*, s32);
void SpringCarDestroy(CarBody*);
void SpringCarInit(CarBody*, s32);
void OnWorldBegin(RaceSetup*);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
int IsNetworkHost(void);
int IsRemoteCarConnected(int);
void NetworkRequestRaceExit(void);
void NetworkRequestRaceRestart(int);
void OnWorldEnd(void);
void Stub16ModeDraw(void);
#ifdef __cplusplus
}
#endif

#endif
