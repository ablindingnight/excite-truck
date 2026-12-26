#ifndef GAME_PHYSREPLAY_H
#define GAME_PHYSREPLAY_H
// physreplay.cpp's functions that other files call, as it defines them.
#include "game/common.h"

// The event types that have handlers: 1 and 15 (collisionsound.cpp), 9 (phystask.cpp).
enum ReplayEventType {
    kReplaySound = 1,
    kReplayPhobPrint = 9,
    kReplayCollision = 15,
};

// Replay dispatch supplies packet bytes and gReplayEventArgument; returns the bytes it consumed, not counting the
// type byte.
typedef s32 (*ReplayEventHandler)(u8* data, s32 arg);

class CollVolume;

void ProcessReplayData(CollVolume** list, int n);
int IsPhysicsPacketPlayback(void);
void ResetPhysReplay(void);
void CreateReplay(void);
void FreePhysReplay(void);
void EnablePhysicsReplay(void);
void PhysReplayRecordBodies(CollVolume** list, int n);
void PhysReplayInstallEventHandler(int type, ReplayEventHandler handler);
void PhysReplayUninstallEventHandler(ReplayEventHandler handler);
void PhysReplayRecordMessage(int type, const void* data, int size);
void PhysReplayAddBody(void* p);

#endif
