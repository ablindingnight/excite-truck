// Shadow volumes (0x802978B8-0x80297D5C): the static shadow list, faded out with distance from the
// camera, and the registered shadow casters drawn each frame. Names are guesses apart from the
// messages.
// Talks to: model, mrender, world.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/sunelev.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
int BeginShadowAlphaDraw(u32 color);
void CopyScreenTexture(void);
void SetModelMirrored(int flag);
void DrawModelShadowVolume(s32 inst, const ValMatrix* m, u32 color, f32 alpha);
s32 mrModelLoad(void* model, int a, int b);
void mrModelUnload(s32 inst);
f32 GetViewAspectScale(int car);
extern f32 __float_epsilon[];  // FLT_EPSILON
}

void* operator new[](size_t size, const char* tag);

struct ShadowCam {
    u8 pad0[0x24];
    ValVec3 pos;  // offset 0x24
};

extern "C" {
ShadowCam* GetCameraMatrix(void);
}

class ShadowCaster {
public:
    virtual ~ShadowCaster(void);  // 0x08 (a WObj (CarModel/StaticObject/WheelAnim): slot 0 is its destructor)
    virtual void Unk0C(void);
    virtual void Unk10(void);
    virtual void Unk14(void);
    virtual void Unk18(void);
    virtual void Draw(void);  // 0x1C
};

class StaticShadow {
public:
    StaticShadow(void) {}
    s32 inst;        // offset 0x0
    u32 color;       // offset 0x4
    ValMatrix mtx;   // offset 0x8
    f32 alpha;       // offset 0x38
    f32 radius;      // offset 0x3C
};


namespace {
extern const f32 kFadeLower;
extern const f32 kFadeRange;
}
int gShadowCasterCount;            // caster count
StaticShadow* gStaticShadows;  // static shadows
int gStaticShadowCount;            // static shadow count
u32 gShadowColor;            // shadow colour
u8 gShadowVolumesFailed;             // failure reported
ShadowCaster* gShadowCasters[64];

extern "C" {

void ClearShadowVolumes(void);
void InitializeStaticShadows(void);
void UnloadModelInstances(void);
void UpdateShadowAlpha(void);
void DrawShadowVolumes(void);
void AddShadowCaster(ShadowCaster* c);
void StoreStaticShadow(void* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius);

void InitShadowVolumes(void*) {
    ClearShadowVolumes();
    InitializeStaticShadows();
    gShadowColor = 0x50000000;
}

void FreeShadowVolumes(void) {
    UnloadModelInstances();
    gShadowCasterCount = 0;
}

void DrawShadowVolumePass(int) {
    if (BeginShadowAlphaDraw(gShadowColor)) {
        SetModelMirrored((GetWorldRaceOpts()->flags >> 1) & 1);
        UpdateShadowAlpha();
        DrawShadowVolumes();
        CopyScreenTexture();
    } else if (!gShadowVolumesFailed) {
        gShadowVolumesFailed = 1;
        DebugPrint("%s", "shadow: shadow volumes failed!");
    }
}

void fn_80297980(void) {}

void fn_80297984(void) {}

void RegisterShadowCaster(ShadowCaster* c) { AddShadowCaster(c); }

void AddStaticShadow(void* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius) {
    StoreStaticShadow(model, mtx, color, alpha, radius);
}

void SetShadowColor(u32 color) { gShadowColor = color; }

void ClearShadowVolumes(void) { gShadowCasterCount = 0; }

void DrawShadowVolumes(void) {
    for (int i = 0; i < gShadowCasterCount; i++) {
        gShadowCasters[i]->Draw();
    }
}

void AddShadowCaster(ShadowCaster* c) {
    if (gShadowCasterCount < 64) {
        gShadowCasters[gShadowCasterCount] = c;
        gShadowCasterCount++;
    }
}

void InitializeStaticShadows(void) {
    gStaticShadows = new ("static shadows") StaticShadow[128];
    gStaticShadowCount = 0;
}

void UnloadModelInstances(void) {
    for (int i = 0; i < gStaticShadowCount; i++) {
        mrModelUnload(gStaticShadows[i].inst);
    }
    delete[] gStaticShadows;
    gStaticShadows = NULL;
    gStaticShadowCount = 0;
}

void UpdateShadowAlpha(void) {
    f32 range;
    f32 zero;
    f32 one;
    ValVec3 camPos = GetCameraMatrix()->pos;
    zero = kFadeLower;
    one = 1.0f;
    range = kFadeRange;
    for (int i = 0; i < gStaticShadowCount; i++) {
        StaticShadow* s = &gStaticShadows[i];
        f32 scale = GetViewAspectScale(-1);
        scale *= scale;
        f32 d2 = PSVECSquareDistance(&camPos, &s->mtx.origin);
        d2 *= scale;
        f32 alpha;
        if (d2 > s->radius * s->radius) {
            f32 dist = sqrt(d2);
            alpha = s->alpha;
            f32 t = (dist - s->radius - zero) / range;
            t = MaxF(MinF(one, t), zero);
            alpha = alpha + t * (zero - alpha);
        } else {
            alpha = s->alpha;
        }
        if (!((f32)__fabs(alpha) <= __float_epsilon[0])) {
            DrawModelShadowVolume(s->inst, &s->mtx, s->color, alpha);
        }
    }
}

void StoreStaticShadow(void* model, const ValMatrix* mtx, u32 color, f32 alpha, f32 radius) {
    if (gStaticShadowCount < 128) {
        StaticShadow* s = &gStaticShadows[gStaticShadowCount];
        s->inst = mrModelLoad(model, 0, 0);
        s->color = color;
        s->mtx = *mtx;
        s->alpha = alpha;
        s->radius = radius;
        gStaticShadowCount++;
    }
}

}  // extern "C"

// The pool defines the upper bound before the lower bound.
namespace {
const f32 kFadeLower = 0.0f;
const f32 kFadeRange = 5.0f;
}
