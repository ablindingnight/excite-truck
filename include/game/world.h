#ifndef GAME_WORLD_H
#define GAME_WORLD_H

struct RaceSetup;
// world.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
class AnimObj;
#endif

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

extern "C" void SetWorldCallback(void (*f)(void), const char* );

extern "C" void ClearWorldCallback(void (*)(void));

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


#ifdef __cplusplus
extern "C" {
#endif
int DidViewCut(int view);
f32 GetViewFarPlane(int view);
f32 GetViewNearPlane(int view);
s32 GetWorldViewMode(int i);
void RegisterAnimObj(AnimObj* anim_obj);
void SetViewTargetCar(int player, int view);
void SetWorldViewMode(int i, s32 v);
void UpdateWorld(void);
void BeginWorld(RaceSetup* setup);
void EndWorld(RaceSetup* setup);
s32 GetDashboardOverlayTexture(void);
int PollWorldPlayerButtonEvent(int view, s32* event_type, s32* event_arg);
void QueueNextViewTarget(int view);
void QueuePrevViewTarget(int view);
void SelectNextViewCar(int view);
void SetRaceState(s32 state);
#ifdef __cplusplus
}
#endif

#endif
