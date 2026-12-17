#ifndef GAME_PHYSREPLAY_H
#define GAME_PHYSREPLAY_H
// physreplay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class Phob;
#endif

#ifdef __cplusplus
extern "C" {
#endif


int IsPhysicsPacketPlayback(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void CreateReplay(void);
void EnablePhysicsReplay(void);
void FreePhysReplay(void);
void PhysReplayRecordBodies(Phob** list, int n);
void ProcessReplayData(Phob** list, int n);
void ResetPhysReplay(void);
#ifdef __cplusplus
}
#endif

#endif
