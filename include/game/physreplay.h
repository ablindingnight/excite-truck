#ifndef GAME_PHYSREPLAY_H
#define GAME_PHYSREPLAY_H
// physreplay.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

// Only these three replay event meanings are proved.
enum ReplayEventType {
    kReplaySound = 1,
    kReplayPhobPrint = 9,
    kReplayCollision = 15,
};

// Replay dispatch supplies packet bytes and gReplayEventArgument; returns bytes consumed.
typedef s32 (*ReplayEventHandler)(u8* data, s32 arg);

class Phob;

extern "C" {
void ProcessReplayData(Phob** list, int n);
int IsPhysicsPacketPlayback(void);
void ResetPhysReplay(void);
void CreateReplay(void);
void FreePhysReplay(void);
void EnablePhysicsReplay(void);
void PhysReplayRecordBodies(Phob** list, int n);
void SetEventHandler(int type, ReplayEventHandler handler);
void PhysReplayUninstallEventHandler(ReplayEventHandler handler);
}

#endif
