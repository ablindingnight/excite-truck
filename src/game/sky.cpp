// Draws the course sky for the race and for water reflections. The sky moves with the camera
// but keeps the same orientation as the camera turns. For water reflections the game makes six pictures
// of the sky once, then keeps reusing them.
// Course setup clears the sky selection. If sky.mod fails to load, no sky is selected and the stored
// sun position stays unchanged. Even without a sky model the game still checks for lightning and sun flare.
// When a different sky is selected, the game takes the sun position from a point named "sun" in the model.
// If the model lacks that point, the game uses a fixed position. The light shines down from at least
// 45 degrees above the horizon. Raising the light to that angle leaves the stored sun position unchanged.
// In dry daylight the game checks for flare at that stored position relative to the camera.
// The game draws sun flare only in a single view.
// Unused: a ground material would override sky.mod if it named another model. No course does.
// Talks to: model, joint, res, mrender, umat, water, precip, sunflare.
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/precip.h"
#include "game/modelinfo.h"
#include "game/joint.h"
#include "game/mrender.h"

#include "game/res.h"
#include "game/model.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/sunelev.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/sky.h"
#include "game/sunflare.h"

s32 gCurrentSkyModel;                    // current sky instance
s32 gLoadedSkyModel;                    // loaded sky instance
ValVec3 gSkySunPosition;                // sun position

// When the direction's elevation above the horizon (atan of -y over the horizontal length) is below kMinSunElevation,
// calls silent DebugPrint and raises the elevation to that minimum while keeping the horizontal heading.
void ClampSunElevation(ValVec3* d) {
    f32 h = sqrt(Sq(d->x) + Sq(d->z));
    f32 up = -d->y;
    if ((f32)atan(up / h) < kMinSunElevation) {
        DebugPrint("sky: bad sun direction (%.0f < %.0f degrees); adjusting", 180.0f * (f32)atan(up / h) / M_PI,
                    180.0f * kMinSunElevation / M_PI);
        d->x = d->x * ((f32)cos(kMinSunElevation) / h);
        d->y = -(f32)sin(kMinSunElevation);
        d->z = d->z * ((f32)cos(kMinSunElevation) / h);
    }
}

// Makes inst the current sky, unless it already is. The sun is the model's "sun" joint position, else (0, 250, -150)
// (also for -1); the light direction is the negated, normalised and clamped sun position.
void SetCurrentSky(s32 inst) {
    if (gCurrentSkyModel != inst) {
        ValMatrix* sun;
        ValVec3 dir;
        gCurrentSkyModel = inst;
        sun = 0;
        if (inst != -1 && FindJointMatrixByName(inst, "sun", &sun)) {
            gSkySunPosition.x = sun->pos.x;
            gSkySunPosition.y = sun->pos.y;
            gSkySunPosition.z = sun->pos.z;
        } else {
            gSkySunPosition.x = 0.0f;
            gSkySunPosition.y = 250.0f;
            gSkySunPosition.z = -150.0f;
        }
        ScaleVector(&dir, gSkySunPosition, -1.0f);
        PSVECNormalize(&dir, &dir);
        ClampSunElevation(&dir);
        SetRenderLightDirection(&dir);
    }
}

// Loads sky.mod when that resource exists (else, or if it fails to load, -1) and makes the result the current sky.
void LoadSkyModel(void) {
    gLoadedSkyModel = -1;
    if (ResourceExists("sky.mod")) {
        const char* name = "sky.mod";
        ModelInfo* model = LoadModelWithLoader(LoadModelInfo, name);
        gLoadedSkyModel = model ? GetOrCreateModelInstance(name, model, 0, 0) : -1;
    }
    SetCurrentSky(gLoadedSkyModel);
}

// Unloads the model and writes -1 back through the handle pointer unless it already holds -1.
void UnloadModelInstance(s32* inst) { UnloadModelHandle(inst); }

// Releases the loaded default sky model without changing the current sky selection.
void UnloadSky(void) { UnloadModelInstance(&gLoadedSkyModel); }

// Draws the current sky model, when there is one, centred on the camera position with no rotation; always draws the
// lightning and gives the sun flare the sun position.
void DrawSky(void) {
    if (gCurrentSkyModel != -1) {
        ValMatrix m;
        m.rot.Identity();
        ValMatrix* cam = GetCameraMatrix();
        m.pos.x = cam->pos.x;
        m.pos.y = cam->pos.y;
        m.pos.z = cam->pos.z;
        DrawWholeModel(gCurrentSkyModel, &m);
    }
    DrawLightning();
    SetSunFlareDirection(&gSkySunPosition);
}

// Sets the current sky model to -1 before trying to load and select the sky model.
void InitSky(void) {
    gCurrentSkyModel = -1;
    LoadSkyModel();
}

// Releases the default sky instance during ground cleanup if a model was loaded.
void SkyUnload(void) { UnloadSky(); }

// Draws a valid sky model at the camera. Even without one, it checks for lightning and sets the sun flare direction.
void SkyDraw(void) { DrawSky(); }

// Selects inst, or the loaded sky.mod when inst is -1.
void SetSkyOrDefault(s32 inst) {
    if (inst == -1) {
        SetCurrentSky(gLoadedSkyModel);
    } else {
        SetCurrentSky(inst);
    }
}
