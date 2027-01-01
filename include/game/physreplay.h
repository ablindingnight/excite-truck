#ifndef GAME_PHYSREPLAY_H
#define GAME_PHYSREPLAY_H
// Physics snapshot queue (physreplay.cpp). For the Replay menu's driver inputs see playcar.cpp.
#include "game/common.h"

// The event types that have handlers: 1 and 15 (collisionsound.cpp), 9 (phystask.cpp).
enum ReplayEventType {
    kReplaySound = 1,
    kReplayPhobPrint = 9,
    kReplayCollision = 15,
};

// Unused: packet dispatch would pass the bytes after the type and argument 3, then skip the returned byte count.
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
