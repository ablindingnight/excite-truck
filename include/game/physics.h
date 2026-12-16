#ifndef GAME_PHYSICS_H
#define GAME_PHYSICS_H

struct RaceOpts;
// physics.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class IRaceListener;
#endif

extern f32 gPhysicsTime;

extern s32 gPhysicsFrame;

#ifdef __cplusplus
extern "C" {
#endif

int IsPhysicsPaused(void);
void PausePhysics(void);
void ResumePhysics(void);
s32 GetPhysicsFlags(void);
void FadeOutAndEndRaceIfIdle(void);
s32 GetPhysicsMode(void);
void RestartPhysics(void);
void SetPhysicsSpeedMode(s32 mode);
void StartPhysicsMode(int mode, const u8* extra);
s32 GetPhysicsSpeedMode(void);
f32 GetSlowMotionScale(void);

s32* GetPhysicsSeed(void);
s32 GetPostRaceMode(void);
void SetPhysicsFrame(s32 frame);
void SetSlowMotionScale(f32 scale);
void PhysicsUpdate(void);
void UpdatePhysicsDeltaTime(void);

void EndPhysics(void);
void FinishPhysicsInit(void);
void NotifyPhysicsPaused(void);
void PhysicsFadeOutResume(void);
void PhysicsUpdateFade(void);
void ShutdownPhysics(void);
void StartPostRacePhysics(int arg);


void AddPhysicsListener(IRaceListener* l);
void RemovePhysicsListener(IRaceListener* listener);
void PhysicsAddMessage(s32* data, s32* pos);
void RestartPhysListeners(void);
void BeginPhysicsInit(const RaceOpts* opts, const char* name, const s32* seed);
#ifdef __cplusplus
}
#endif

#endif
