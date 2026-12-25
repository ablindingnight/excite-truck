#ifndef GAME_PHYSTASK_H
#define GAME_PHYSTASK_H
// phystask.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/physmsg.h"

// Local input and hybrid-driver storage, not a gameplay player promise.
enum LocalPlayerLimits {
    kLocalPlayerSlots = 4,
};


struct BodyDesc;
struct StatePacket;
struct RVec3;
class CollVolume;
class MemBuffer;  // memstream.cpp
class MemStream;  // memstream.cpp
struct SolGroup;

int CheckRayActivePhobs(const RVec3* from, const RVec3* to, RVec3* hit, RVec3* n, s32* tri, CollVolume** body,
                        int (*filter)(s32));
int GetGroundHeightAndNormal(const RVec3* pos, f32* outY, RVec3* outN, s32* outTri, int (*filter)(s32));
s32 GetPhysViewCount(void);
void SwapCarControllers(int a, int b);
void SetWorldMorphWeight(int i, f32 weight);
void PhysTaskResetMorphs(void);
void InitializeRacePhysics(MemBuffer* bodies);
void EnterPostRacePhysics(void);
void PostRacePhobs(void);
void CleanupRaceSession(void);
s32 GetFramesSincePause(void);
void BumpPhysMessageSerial(void);
s32 GetPhysMessageSerial(void);
void ResetRacePhysics(void);
void RunPhysicsTicks(void);
void StartReplayAndPauseAwards(void);
void EndReplayAndResumeAwards(void);
s32 GetPlayerCarIndex(int i);
s32 GetPhysPlayerCount(void);
s32 GetMessageSizeOfType(u32 type);
int IsPhysicsFrozen(void);
void SetChalListOpenRequest(u8 requested);
int IsChalListOpen(void);
void AppendPhysMsg(u8 type, const void* data, u32 n);  // type: a PhysMsg (game/physmsg.h)
void AppendPhysEvent(u8 type, const void* data, u32 n);
f32 GetPhysicsTimeDeviation(void);
void PhobPrint(const char* fmt, ...);
void PhobPrintPlayer(s32 pad, const char* fmt, ...);
void PostPlayerButtonEvent(int i, u32 hi, u32 lo);
StatePacket* PackPhysicsState(void);
u8* GetPhysMessagePhobs(void);
BodyDesc* GetCurrentPhobMsg(void);
void PhysTaskSetSolGroup(SolGroup* group);

extern f32 gPhysicsTickAlpha;  // render interpolation factor between the last two physics steps (1 = current frame)

#endif
