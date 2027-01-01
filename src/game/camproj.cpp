// Sets up the race camera and draws the sky and track for each view.
// Race setup requests a viewing angle of 37.5 degrees. Each view then uses its camera's own angle
// and near and far distance limits. Widescreen can widen the requested angle. In split-screen Versus
// the game sets up each half separately. Once the finish delay ends, only the first view draws,
// filling the screen.
// The game prepares the ground, draws the sky and any lightning, then draws the ground.
// The race sets the clear colour to pale blue. The game fills six images with this colour before drawing
// the sky into them for water reflections. It reuses those images and skips that fill in the main race view.
// Leaving the race sets the clear colour to black and turns fog off.
// Talks to: world, eve, mrender, graf, trackgrf, vidsetup.
#include "game/camproj.h"
#include "game/graf.h"
#include "game/cammgr.h"
#include "game/eve.h"
#include "game/common.h"
#include "game/vidsetup.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/trackgrf.h"


struct ProjState {
    // Far plane of the race projection; always 2250.
    f32 farPlane;  // offset 0x0
    // Always false in US races. Tracks load with size 12 and only sizes above 16 select the black clear colour.
    bool large;    // offset 0x4
};

extern const f32 kDefaultFovDegrees = 61.5f;  // default field of view (degrees)
f32 gProjectionFov = 61.5f;  // field of view (radians once set)

u8 gUseFixedNearFar;
u8 gRaceProjectionActive;
ProjState gRaceCameraProjection;

// Sets the default field of view, 61.5 degrees, as radians.
void SetDefaultProjectionFov(void) {
    f32 degrees = kDefaultFovDegrees;
    gProjectionFov = DegToRad(degrees);
}

// Uses the supplied viewing angle and the camera's near and far limits.
// Unused: fixed limits would replace those distances with 1 and 150 world units and use the saved viewing angle.
void SetupViewProjectionWithFov(int cam, f32 fov) {
    if (!gUseFixedNearFar) {
        f32 nearPlane = GetViewNearPlane(cam);
        SetupCameraProjection(nearPlane, GetViewFarPlane(cam), fov);
    } else {
        SetupCameraProjection(1.0f, 150.0f, gProjectionFov);
    }
}

// Sets up projection with the supplied FOV and the view's clip planes. A negative index uses the drawn view.
void SetupProjectionForView(int cam, f32 fov) {
    f32 nearPlane = GetViewNearPlane(cam);
    SetupCameraProjection(nearPlane, GetViewFarPlane(cam), fov);
}

// Sets the default field of view and a projection with near 1, far 1000 and 67.5 degrees.
void ResetCameraProjection(void) {
    SetDefaultProjectionFov();
    SetupCameraProjection(1.0f, 1000.0f, DegToRad(67.5f));
}

// Empty world shutdown hook. ResetSkyAndFog clears the race projection flag separately.
void CamProjectionEnd(void) {}

// Race projection: near 1, far 2250 and 37.5 degrees; remembers whether the event's size class is 2.
void InitRaceCameraProjection(s32* event) {
    gRaceCameraProjection.farPlane = 2250.0f;
    SetCameraFarPlane(gRaceCameraProjection.farPlane);
    gRaceCameraProjection.large = GetEventSizeClass(*event) == 2;
    SetupCameraProjection(1.0f, gRaceCameraProjection.farPlane, DegToRad(37.5f));
    gUseFixedNearFar = 0;
    gRaceProjectionActive = 1;
}

// Prepares the ground scene in US races. The two model lists would be prepared only with a track graph.
void InitWorldRenderBatches(void) { PrepareTrackRenderResources(); }

// World teardown has no track graph in US races, so it skips both model list releases.
void ReleaseTrackGrafLists(void) { ClearGrafLists(); }

// Black for a size class 2 event, else 0xFFC9C9EA.
void SetWorldClearColor(void) {
    if (gRaceCameraProjection.large) {
        SetRenderClearColor(0xFF000000);  // opaque black
    } else {
        SetRenderClearColor(0xFFC9C9EA);
    }
}

// Fog colour 0x00C9C9EB, black clear colour, fog range (0, 100, 0); turns the race projection off.
void ResetSkyAndFog(void) {
    SetFogColor(0x00C9C9EB);
    SetRenderClearColor(0xFF000000);
    StoreAndSetFogRange(0.0f, 100.0f, 0.0f);
    gRaceProjectionActive = 0;
}

// The world calls this each update. No US track has the graph needed to run the 24 model handlers.
void UpdateTrackModels(void) { UpdateModelHandlers(); }

// Set the viewing angle and distance limits for the current camera before preparing the ground.
// Set them again before drawing the sky and any lightning, then once more before drawing the ground.
void DrawSkyAndTrack(const ValMatrix* unused, int arg) {
    f32 fov = GetViewFov(-1);
    SetupViewProjectionWithFov(-1, fov);
    PrepareTrackGrafView();
    SetupProjectionForView(-1, fov);
    DrawSkyAndLightning();
    SetupViewProjectionWithFov(-1, fov);
    DrawTrackGrafView(arg);
}

// Unused without a track graph. Zero would select list0. Projection reads the flag separately for view planes.
int IsFixedNearFar(void) { return gUseFixedNearFar; }

// Unused interlude editor helper. Would set view zero's projection with its current field of view.
void SetupViewProjection(int cam) { SetupViewProjectionWithFov(cam, GetViewFov(cam)); }

