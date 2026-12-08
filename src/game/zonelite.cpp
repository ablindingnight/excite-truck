// Zone lights (0x802A8FEC-0x802A96E8): the lap banner over the start/finish line in lap races
// ("start.mod", "lap2.mod", "lap3.mod", "finish.mod"), placed across the line at ground height and switched
// to the current lap of the viewed car, with a short hold after each lap change. Names are guesses apart
// from the strings.
#include "game/common.h"
#include "game/raceprog.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>

extern "C" {
f32 GetGroundHeightNoHint(f32 x, f32 z);  // ground height
void GetStartLine(void* pos, void* dir);
int ResourceExists(const char* name);
s32 mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(s32 model);
void DrawWholeModel(s32 model, const void* frame);
void GetModelBox(s32 model, f32* box);
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
int GetCurrentViewIndex(void);
int GetViewCar(int a);
f32 GetWorldFrameTime(void);
}

struct ZV2 {
    f32 x;
    f32 y;
};

// ZFrame: common.h's PlainValMatrix (ZVec: valvec3.h's ValVec3).
struct LapModel {
    LapModel(const char* n) : name(n), model(-1) {}
    ~LapModel(void) {
        if (model != -1) {
            mrModelUnload(model);
            model = -1;
        }
    }
    const char* name;  // offset 0x0
    s32 model;         // offset 0x4
};

struct LapState {
    s32 car;   // offset 0x0
    s32 shown; // offset 0x4
    s32 lap;   // offset 0x8
    f32 hold;  // offset 0xC
};

struct CarLap {
    u8 pad0[0x1C];
    s32 lap;  // offset 0x1C
};

extern "C" {
CarLap* GetCarInfo(int car);
}

ModuleTag lbl_8055F8E0;
u32 lbl_8055F8E8 = ARGB(0xFF, 0xFF, 0, 0);
u32 lbl_8055F8EC = ARGB(0xFF, 0xFF, 0, 0);
u8 lbl_8055F8F0;  // on
u8 lbl_8055F8F1;  // free laps
ZV2 lbl_8055F8F8;  // line position
ZV2 lbl_8055F900;  // line normal
ZV2 lbl_8055F908;  // line direction
s32 gZoneLightTexture = -2;  // light texture

static ValVec3 gZoneLineStart;
static ValVec3 gZoneLineEnd;
static LapModel gLapModels[4] = {
    LapModel("start.mod"),
    LapModel("lap2.mod"),
    LapModel("lap3.mod"),
    LapModel("finish.mod"),
};
static PlainValMatrix gZoneLineMatrix;
static LapState gLapDisplays[2];

static inline void Perp(ZV2* v) {
    f32 t = v->x;
    v->x = v->y;
    v->y = -t;
}

extern "C" {

void ResetLapStates(void);

void GetBannerGroundPoint(ValVec3* out, const ZV2* p) {
    f32 z = p->y;
    out->y = GetGroundHeightNoHint(p->x, z);
    out->x = p->x;
    out->z = z;
}

bool fn_802A9048(void) {
    u32 f = GetWorldRaceOpts()->type;
    bool r = false;
    if ((f & 0x100) && f != 0x180303 && f != 0x180304) {
        r = true;
    }
    return r;
}

static inline f32 ZMax(const f32& a, const f32& b) { return a > b ? a : b; }

void SetZoneLine(const ZV2* pos, const ZV2* dir) {
    ZV2 n = *dir;
    Perp(&n);
    f32 half;
    if (gLapModels[0].model != -1) {
        f32 box[6];
        GetModelBox(gLapModels[0].model, box);
        half = box[1] - box[0];
    } else {
        half = 20.0f;
    }
    ZV2 a;
    ZV2 b;
    a.x = pos->x + n.x * -half;
    a.y = pos->y + n.y * -half;
    b.x = pos->x + n.x * half;
    b.y = pos->y + n.y * half;
    ValVec3 va;
    GetBannerGroundPoint(&va, &a);
    gZoneLineStart = va;
    ValVec3 vb;
    GetBannerGroundPoint(&vb, &b);
    gZoneLineEnd = vb;
    gZoneLineMatrix.origin = vb;
    f32 yBase = gZoneLineStart.y;
    gZoneLineMatrix.origin.x = gZoneLineStart.x + gZoneLineMatrix.origin.x;
    gZoneLineMatrix.origin.y = yBase + gZoneLineMatrix.origin.y;
    gZoneLineMatrix.origin.z = gZoneLineStart.z + gZoneLineMatrix.origin.z;
    gZoneLineMatrix.origin.x *= 0.5f;
    gZoneLineMatrix.origin.y *= 0.5f;
    gZoneLineMatrix.origin.z *= 0.5f;
    gZoneLineMatrix.origin.y = ZMax(gZoneLineStart.y, vb.y);
    gZoneLineMatrix.basis[0].x = gZoneLineEnd.x - gZoneLineStart.x;
    gZoneLineMatrix.basis[0].y = gZoneLineEnd.y - gZoneLineStart.y;
    gZoneLineMatrix.basis[0].z = gZoneLineEnd.z - gZoneLineStart.z;
    gZoneLineMatrix.basis[0].y = 0.0f;
    gZoneLineMatrix.basis[1].x = 0.0f;
    gZoneLineMatrix.basis[1].y = 1.0f;
    gZoneLineMatrix.basis[1].z = 0.0f;
    PSVECCrossProduct((const Vec*)&gZoneLineMatrix.basis[0], (const Vec*)&gZoneLineMatrix.basis[1], (Vec*)&gZoneLineMatrix.basis[2]);
    PSVECNormalize((const Vec*)&gZoneLineMatrix.basis[0], (Vec*)&gZoneLineMatrix.basis[0]);
    PSVECNormalize((const Vec*)&gZoneLineMatrix.basis[2], (Vec*)&gZoneLineMatrix.basis[2]);
    PSVECCrossProduct((const Vec*)&gZoneLineMatrix.basis[2], (const Vec*)&gZoneLineMatrix.basis[0], (Vec*)&gZoneLineMatrix.basis[1]);
    if (GetWorldRaceOpts()->flags & 2) {
        gZoneLineMatrix.basis[0].x *= -1.0f;
        gZoneLineMatrix.basis[0].y *= -1.0f;
        gZoneLineMatrix.basis[0].z *= -1.0f;
    }
}

void InitLapBanner(void) {
    if ((lbl_8055F8F0 = fn_802A9048()) != 0) {
        GetStartLine(&lbl_8055F8F8, &lbl_8055F908);
        lbl_8055F900 = lbl_8055F908;
        Perp(&lbl_8055F900);
        LapModel* m = gLapModels;
        for (u32 i = 0; i < 4; i++, m++) {
            if (ResourceExists(m->name)) {
                m->model = mrModelLoad(m->name, 0, 0);
            }
        }
        SetZoneLine(&lbl_8055F8F8, &lbl_8055F908);
        lbl_8055F8F1 = 0;
        gZoneLightTexture = LoadTextureByName("zonelite.tex", 0);
        ResetLapStates();
    }
}

void UnloadLapModels(void) {
    if (lbl_8055F8F0) {
        for (u32 i = 0; i < 4; i++) {
            if (gLapModels[i].model != -1) {
                mrModelUnload(gLapModels[i].model);
                gLapModels[i].model = -1;
            }
        }
        gxForgetTexture(gZoneLightTexture);
        gZoneLightTexture = -2;
    }
}

/* Helper name unproven */
static inline LapState* LapAt(int view) {
    return &gLapDisplays[view];
}

/* Helper name unproven */
static inline s32 LapShown(int view) {
    return gLapDisplays[view].shown;
}

void UpdateLapDisplay(void) {
    if (!lbl_8055F8F0) {
        return;
    }
    s32 shown;
    LapState* s;
    int which = -1;
    int view = GetCurrentViewIndex();
    int car = GetViewCar(-1);
    s32 lap = GetCarInfo(car)->lap;
    s = LapAt(view);
    if (car != s->car || lap < s->lap) {
        gLapDisplays[view].hold = 0.0f;
        s->car = car;
        gLapDisplays[view].shown = lap;
        gLapDisplays[view].lap = lap;
    } else if (lap != s->lap) {
        s->shown = s->lap;
        s->lap = lap;
        s->hold = 3.0f;
    } else if (s->hold < 0.001f) {
        s->shown = s->lap;
    } else {
        s->hold -= GetWorldFrameTime();
    }
    shown = LapShown(view);
    s32 laps = GetRaceProgress()->laps;
    if (lbl_8055F8F1 || shown >= laps) {
        which = 3;
    } else if ((u32)(shown + 1) < 4) {
        which = shown;
    }
    if (which >= 0 && gLapModels[which].model != -1) {
        DrawWholeModel(gLapModels[which].model, &gZoneLineMatrix);
    }
}

void ResetLapStates(void) {
    // A counted-down loop over both views (the compiler unrolls it; the stores stay in source order).
    LapState* s = gLapDisplays;
    int n = 2;
    while (n--) {
        s->lap = -1;
        s->shown = -1;
        s->car = -1;
        s->hold = 0.0f;
        s++;
    }
}

void fn_802A95A8(const ZV2* pos, const ZV2* dir) { SetZoneLine(pos, dir); }

void fn_802A95AC(u8 on) { lbl_8055F8F1 = on; }

}  // extern "C"
