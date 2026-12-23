// Sky: the sky model and the sun direction, taken from the track's "sun"
// object and clamped to a minimum elevation. Names are guesses apart from the messages and keys.
// The model is "sky.mod". Talks to: model, joint, res, mrender, sunflare, precip.
#include "game/matrixutil.h"
#include "game/common.h"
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

extern "C" {
void DrawLightning(void);
}

extern "C" {
void SetSunFlareDirection(const ValVec3* dir);
}

s32 gCurrentSkyModel;                    // current sky instance
s32 gLoadedSkyModel;                    // loaded sky instance
ValVec3 gSkySunPosition;                // sun position

extern "C" {

// When the direction's elevation above the horizon (atan of -y over the horizontal length) is below kMinSunElevation,
// prints a message and raises it to that elevation, keeping the horizontal heading.
void ClampSunElevation(ValVec3* d) {
    f32 h = sqrt(Sq(d->x) + Sq(d->z));
    f32 up = -d->y;
    if ((f32)atan(up / h) < kMinSunElevation) {
        DebugPrint("sky: bad sun direction (%.0f < %.0f degrees); adjusting", 180.0f * (f32)atan(up / h) / 3.1415927f,
                    180.0f * kMinSunElevation / 3.1415927f);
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

void UnloadModelInstance(s32* inst) { UnloadModelHandle(inst); }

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

void InitSky(void) {
    gCurrentSkyModel = -1;
    LoadSkyModel();
}

void SkyUnload(void) { UnloadSky(); }

void SkyDraw(void) { DrawSky(); }

// Selects inst, or the loaded sky.mod when inst is -1.
void SetSkyOrDefault(s32 inst) {
    if (inst == -1) {
        SetCurrentSky(gLoadedSkyModel);
    } else {
        SetCurrentSky(inst);
    }
}

}  // extern "C"
