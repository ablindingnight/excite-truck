#ifndef GAME_WORLD_H
#define GAME_WORLD_H

struct RaceSetup;
// world.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

f32 GetWorldTime(void);
f32 GetWorldFrameTime(void);
int GetViewCar(int view);
ValMatrix* GetViewCamera(int view);
s32 GetViewCount(void);
s32 GetCurrentViewIndex(void);
f32 GetViewAspectScale(int view);
s32 GetWorldFadeAlpha(void);
s32 GetViewTargetCar(int view);
f32 GetViewFov(int view);
s32 GetRaceState(void);
void GetViewRect(s32* x, s32* y, s32* w, s32* h, int view);
s32 GetWorldNumPlayers(void);

#ifdef __cplusplus
}
#endif

extern "C" void SetWorldCallback(void (*callback)(void), const char* owner);

extern "C" void ClearWorldCallback(void (*callback)(void));

#ifdef __cplusplus
extern "C" {
#endif
void GetWindVelocity(ValVec3* out);
void GetWind(ValVec3* dir, f32* strength);
u32 ViewShowsCarBody(int view);
u32 ViewShowsDashboard(int view);
u32 ViewShowsCarSuspension(int view);
u32 ViewShowsTargetCarShadow(int view);
RaceSetup* GetWorldRaceSetup(void);
void DrawWorld(int unused, void (*cb)(void));
#ifdef __cplusplus
}
#endif

#endif
