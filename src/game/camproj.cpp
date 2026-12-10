// Camera projection setup (0x801EA1FC-0x801EA4B4): field of view, near/far planes and clear color
// for the race, the menus and the intro. Names are guesses.
// Also resets sky and fog.
// Talks to: mrender (projection), world, eve (event settings), vidsetup.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/mathutil.h"

int GetEventSizeClass(int type);

extern "C" {
f32 GetViewFov(int cam);
f32 GetViewNearPlane(int cam);
f32 GetViewFarPlane(int cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void SetCameraFarPlane(f32 farPlane);
void fn_801EBC2C(void);
void ClearGrafLists(void);
void UpdateModelHandlers(void);
void SetRenderClearColor(u32 color);
void SetFogColor(u32 color);
void StoreAndSetFogRange(f32 r, f32 g, f32 b);
void PrepareTrackGrafView(void);
void DrawTrackGrafView(int a);
void DrawSkyAndLightning(void);
}

struct ProjState {
    f32 farPlane;  // offset 0x0
    bool large;    // offset 0x4
};

extern const f32 kDefaultFovDegrees = 61.5f;  // default field of view (degrees)
f32 gProjectionFov = 61.5f;  // field of view (radians once set)

u8 gUseFixedNearFar;
u8 gRaceProjectionActive;
ProjState gRaceCameraProjection;

extern "C" {

void SetDefaultProjectionFov(void) {
    f32 degrees = kDefaultFovDegrees;
    gProjectionFov = DegToRad(degrees);
}

void SetupViewProjectionWithFov(int cam, f32 fov) {
    if (!gUseFixedNearFar) {
        f32 nearPlane = GetViewNearPlane(cam);
        SetupCameraProjection(nearPlane, GetViewFarPlane(cam), fov);
    } else {
        SetupCameraProjection(1.0f, 150.0f, gProjectionFov);
    }
}

void SetupProjectionForView(int cam, f32 fov) {
    f32 nearPlane = GetViewNearPlane(cam);
    SetupCameraProjection(nearPlane, GetViewFarPlane(cam), fov);
}

void ResetCameraProjection(void) {
    SetDefaultProjectionFov();
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(67.5f));
}

void fn_801EA318(void) {}

void InitRaceCameraProjection(int* event) {
    gRaceCameraProjection.farPlane = 2250.0f;
    SetCameraFarPlane(gRaceCameraProjection.farPlane);
    gRaceCameraProjection.large = GetEventSizeClass(*event) == 2;
    SetupCameraProjection(1.0f, gRaceCameraProjection.farPlane, DegToRad(37.5f));
    gUseFixedNearFar = 0;
    gRaceProjectionActive = 1;
}

void InitWorldRenderBatches(void) { fn_801EBC2C(); }

void ReleaseTrackGrafLists(void) { ClearGrafLists(); }

void SetWorldClearColor(void) {
    if (gRaceCameraProjection.large) {
        SetRenderClearColor(0xFF000000);
    } else {
        SetRenderClearColor(0xFFC9C9EA);
    }
}

void ResetSkyAndFog(void) {
    SetFogColor(0x00C9C9EB);
    SetRenderClearColor(0xFF000000);
    StoreAndSetFogRange(0.0f, 100.0f, 0.0f);
    gRaceProjectionActive = 0;
}

void UpdateTrackModels(void) { UpdateModelHandlers(); }

void DrawSkyAndTrack(int unused, int arg) {
    f32 fov = GetViewFov(-1);
    SetupViewProjectionWithFov(-1, fov);
    PrepareTrackGrafView();
    SetupProjectionForView(-1, fov);
    DrawSkyAndLightning();
    SetupViewProjectionWithFov(-1, fov);
    DrawTrackGrafView(arg);
}

int IsFixedNearFar(void) { return gUseFixedNearFar; }

void SetupViewProjection(int cam) { SetupViewProjectionWithFov(cam, GetViewFov(cam)); }

}  // extern "C"

