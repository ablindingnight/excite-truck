#ifndef GAME_WORLD_H
#define GAME_WORLD_H

// World rendering, split-screen view limits, and scene-object registration API (world.cpp).
enum WorldViewLimits {
    kWorldViewSlots = 4,
};

struct RaceSetup;
// world.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class AnimObj;

extern "C" {
void BeginWorld(RaceSetup* setup);
void EndWorld(RaceSetup* setup);
s32 GetWorldViewMode(int i);
void SetWorldViewMode(int i, s32 v);
f32 GetWorldTime(void);
f32 GetWorldFrameTime(void);
s32 GetDashboardOverlayTexture(void);
void UpdateWorld(void);
void DrawWorld(int unused, void (*cb)(void));
s32 GetViewCount(void);
s32 GetWorldNumPlayers(void);
s32 GetCurrentViewIndex(void);
void QueuePrevViewTarget(int view);
void QueueNextViewTarget(int view);
void SelectNextViewCar(int view);
int GetViewCar(int view);
int PollWorldPlayerButtonEvent(int view, s32* event_type, s32* event_arg);
void SetViewTargetCar(int player, int view);
s32 GetViewTargetCar(int view);
ValMatrix* GetViewCamera(int view);
f32 GetViewFov(int view);
int DidViewCut(int view);
RaceSetup* GetWorldRaceSetup(void);
void RegisterAnimObj(AnimObj* anim_obj);
void SetWorldCallback(void (*f)(void), const char* );
void ClearWorldCallback(void (*)(void));
s32 GetWorldFadeAlpha(void);
f32 GetViewNearPlane(int view);
f32 GetViewFarPlane(int view);
void GetViewRect(s32* x, s32* y, s32* w, s32* h, int view);
f32 GetViewAspectScale(int view);
u32 ViewShowsCarBody(int view);
u32 ViewShowsCarSuspension(int view);
u32 ViewShowsTargetCarShadow(int view);
u32 ViewShowsDashboard(int view);
s32 GetRaceState(void);
void SetRaceState(s32 state);
void GetWindVelocity(ValVec3* out);
void GetWind(ValVec3* dir, f32* strength);
void MarkWorldResumed(void);
}

#endif
