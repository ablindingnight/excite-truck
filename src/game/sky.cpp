// Sky (0x802C0D70-0x802C110C): the sky model and the sun direction, taken from the track's "sun"
// object and clamped to a minimum elevation. Names are guesses apart from the messages and keys.
#include "game/common.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/tscale.h"

extern "C" {
double sqrt(double x);
double atan(double x);
double sin(double x);
double cos(double x);
void DebugPrint(const char* fmt, ...);  // debug print
int ResourceExists(const char* name);
void* LoadModelInfo(const char* name);
s32 GetOrCreateModelInstance(const char* name, void* model, int a, int b);
void mrModelUnload(s32 inst);
void DrawWholeModel(s32 inst, const ValMatrix* m);
void ProcessScreenEffects(void);
}

struct SkyObj {
    u8 pad0[0x24];
    ValVec3 pos;  // offset 0x24
};

struct SkyCam {
    u8 pad0[0x24];
    ValVec3 pos;  // offset 0x24
};

typedef void* (*ModelLoader)(const char* name);

extern "C" {
int FindJointMatrixByName(s32 inst, const char* name, SkyObj** out);
void SetRenderLightDirection(ValVec3* dir);
void SetSunFlareDirection(ValVec3* dir);
void* fn_802B2C34(ModelLoader f, const char* name);
SkyCam* GetCameraMatrix(void);
}



struct SkyMtx {
    SkyMtx(void) {
        ValVec3* b = (ValVec3*)this;
        b[0].x = 1.0f;
        b[0].y = 0.0f;
        b[0].z = 0.0f;
        b[1].x = 0.0f;
        b[1].y = 1.0f;
        b[1].z = 0.0f;
        b[2].x = 0.0f;
        b[2].y = 0.0f;
        b[2].z = 1.0f;
    }
    ValVec3 basis[3];
    ValVec3 origin;
};

ModuleTag lbl_8055FB08;
extern const f32 kMinSunElevation = DegToRad(45.0f);  // minimum sun elevation
s32 gCurrentSkyModel;                    // current sky instance
s32 gLoadedSkyModel;                    // loaded sky instance
ValVec3 gSkySunPosition;                // sun position

extern "C" {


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

void SetCurrentSky(s32 inst) {
    if (gCurrentSkyModel != inst) {
        SkyObj* sun;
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
        TScale(&dir, &gSkySunPosition, -1.0f);
        PSVECNormalize((const Vec*)&dir, (Vec*)&dir);
        ClampSunElevation(&dir);
        SetRenderLightDirection(&dir);
    }
}

void LoadSkyModel(void) {
    gLoadedSkyModel = -1;
    if (ResourceExists("sky.mod")) {
        const char* name = "sky.mod";
        void* model = fn_802B2C34(LoadModelInfo, name);
        gLoadedSkyModel = model ? GetOrCreateModelInstance(name, model, 0, 0) : -1;
    }
    SetCurrentSky(gLoadedSkyModel);
}

void UnloadModelInstance(s32* inst) {
    if (*inst != -1) {
        mrModelUnload(*inst);
        *inst = -1;
    }
}

void fn_802C1018(void) { UnloadModelInstance(&gLoadedSkyModel); }

// Every function matches (2026-11-14 audit); not linked yet - run flipcheck.py before flipping it to Matching.
void DrawSky(void) {
    if (gCurrentSkyModel != -1) {
        SkyMtx m;
        SkyCam* cam = GetCameraMatrix();
        m.origin.x = cam->pos.x;
        m.origin.y = cam->pos.y;
        m.origin.z = cam->pos.z;
        DrawWholeModel(gCurrentSkyModel, (ValMatrix*)&m);
    }
    ProcessScreenEffects();
    SetSunFlareDirection(&gSkySunPosition);
}

void InitSky(void) {
    gCurrentSkyModel = -1;
    LoadSkyModel();
}

void fn_802C10C4(void) { fn_802C1018(); }

void fn_802C10C8(void) { DrawSky(); }

void fn_802C10CC(s32 inst) {
    if (inst == -1) {
        SetCurrentSky(gLoadedSkyModel);
    } else {
        SetCurrentSky(inst);
    }
}

}  // extern "C"
