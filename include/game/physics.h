#ifndef GAME_PHYSICS_H
#define GAME_PHYSICS_H
// physics.cpp controls the simulation clock, pause requests, speed and listeners.
// PhysicsGetStatePacked runs PhysicsUpdate at least once, then packs and returns the StatePacket for UpdateWorld.

struct RaceOpts;
// physics.cpp's functions that other files call, as it defines them.
#include "game/common.h"

enum PhysicsSpeedMode {
    kPhysicsFastForward = 0,
    kPhysicsRealTime = 1,
    kPhysicsSlowMotion = 2,
};


class IRaceListener;
struct StatePacket;

void BeginPhysicsInit(const RaceOpts* opts, const char* name, const s32* seed);
void ShutdownPhysics(void);
void PhysicsUpdate(void);
void FinishPhysicsInit(void);
void EndPhysics(void);
void RestartPhysics(void);
void StartPhysicsMode(int mode, const u8* extra);
void PhysicsFadeOutResume(void);
void StartPostRacePhysics(int arg);
void FadeOutAndEndRaceIfIdle(void);
void PhysicsAddMessage(s32* data, s32* pos);
s32 GetPhysicsFlags(void);
s32 GetPhysicsMode(void);
s32 GetPostRaceMode(void);
s32* GetPhysicsSeed(void);
void PausePhysics(void);
void ResumePhysics(void);
int IsPhysicsPaused(void);
void SetPhysicsSpeedMode(s32 mode);
s32 GetPhysicsSpeedMode(void);
void SetSlowMotionScale(f32 scale);
f32 GetSlowMotionScale(void);
void SetPhysicsFrame(s32 frame);
void PhysicsUpdateFade(void);
void UpdatePhysicsDeltaTime(void);
void RestartPhysListeners(void);
void NotifyPhysicsStep(void);
void AddPhysicsListener(IRaceListener* l);
void RemovePhysicsListener(IRaceListener* listener);
void FormatRaceTimes(void);
StatePacket* PhysicsGetStatePacked(void);

extern f32 gPhysicsTime;
extern s32 gPhysicsFrame;
extern s32 gPhysicsPauseRequest;
extern s32 gPhysMessageSize;
extern u8 gPhysicsPaused;

#endif
