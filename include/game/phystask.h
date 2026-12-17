#ifndef GAME_PHYSTASK_H
#define GAME_PHYSTASK_H
// phystask.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
struct StatePacket;
#endif

extern f32 gPhysicsTickAlpha;  // render interpolation factor between the last two physics steps (1 = current frame)

#ifdef __cplusplus
extern "C" {
#endif

void PhobPrintPlayer(s32 pad, const char* fmt, ...);
s32 GetPlayerCarIndex(int i);
void AppendPhysMsg(u8 type, const void* data, u32 n);
s32 GetPhysPlayerCount(void);
s32 GetPhysViewCount(void);
void AppendPhysEvent(u8 type, const void* data, u32 n);
int IsPhysicsFrozen(void);

#ifdef __cplusplus
}
#endif

extern "C" void SetChalListOpenRequest(u8 requested);

#ifdef __cplusplus
extern "C" {
#endif

void SetWorldMorphWeight(int i, f32 weight);
int GetGroundHeightAndNormal(const f32* pos, f32* outY, f32* outN, s32* outTri, int(*x)(s32));
int IsChalListOpen(void);
void PhobPrint(const char* fmt, ...);
void ResetRacePhysics(void);
void BumpPhysMessageSerial(void);
void CleanupRaceSession(void);
void EndReplayAndResumeAwards(void);
s32 GetMessageSizeOfType(u32 type);
u8* GetPhysMessagePhobs(void);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void EnterPostRacePhysics(void);
s32 GetFramesSincePause(void);
s32 GetPhysMessageSerial(void);
f32 GetPhysicsTimeDeviation(void);
void InitializeRacePhysics(s32 stream);
StatePacket* PackPhysicsState(void);
void PhysTaskResetMorphs(void);
void PostPlayerButtonEvent(int i, u32 hi, u32 lo);
void PostRacePhobs(void);
void RunPhysicsTicks(void);
void StartReplayAndPauseAwards(void);
void SwapCarControllers(int a, int b);
#ifdef __cplusplus
}
#endif

#endif
