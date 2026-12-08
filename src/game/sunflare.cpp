// Sun and lens flare (0x80291784-0x802924E8, "flare.val", "burst.tex"): a sun sprite and up to 8 flare
// sprites strung along a rod through the screen centre, shown only on clear days. Names are guesses.
#include "game/common.h"
#include "game/weather.h"
#include <revolution/MTX/vec.h>
#include <math.h>

struct SunVecP : ValVec3 {
    void Set(f32 x_, f32 y_, f32 z_) {
        x = x_;
        z = z_;
        y = y_;
    }
};

// Camera: common.h's PlainValMatrix.
// WeatherDef: game/weather.h.
// A camera-facing sprite; pos holds its projected screen position.
struct Sprite {
    SunVecP pos;    // offset 0x0
    s32 tex;     // offset 0xC
    void* obj;   // offset 0x10
    u8 visible;  // offset 0x14
    u32 color;   // offset 0x18
    f32 radius;  // offset 0x1C
};

struct SunFlare : Sprite {
    f32 slide;  // offset 0x20
};

struct FlareSet {
    SunFlare flares[8];  // offset 0x0
    s32 count;        // offset 0x120
    f32 pivotDepth;   // offset 0x124
    f32 rodLength;    // offset 0x128
    f32 maxRadius;    // offset 0x12C
    SunVecP sunPos;      // offset 0x130
    SunVecP screen;      // offset 0x13C
    u8 visible;       // offset 0x148
};

static inline f32 Mul(f32 b, f32 a) { return a * b; }

extern "C" {
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
ValueTable* TryLoadValueTable(const char* name);  // load value file, quiet
void FreeValueTable(ValueTable* t);
ValueNode* FindTrackEffectNode(const char* name);   // track effect table lookup
WeatherDef* GetWeatherDef(void);
f32 GetSkyParallaxScale(void);
int SetFogEnabled(int on);
PlainValMatrix* GetCameraMatrix(void);
void Begin2DDraw(int a);
void EndTexturedDraw(void);
void TransformWorldToScreen(const SunVecP* p, SunVecP* out);
int IsScreenPointVisible(const SunVecP* p, f32 r);
void GetProjectionParams(f32* fov, f32* znear, f32* zfar, f32* aspect);
void* GetGxTexture(s32 tex);
s32 LoadTextureByName(const char* name, s32 key);
void gxForgetTexture(s32 id);
void* AllocateVisibilityTest(void* tex, f32 scale);
void FreeVisTest(void* obj);
int UpdateVisTest(void* obj, const SunVecP* p);
void fn_802D3BB0(void* obj);
void DrawVisTestQuad(void* obj, f32 radius, const SunVecP* p, const SunVecP* u, const SunVecP* v, u32 color);
extern s32 gScreenWidth;  // screen width
}

ModuleTag lbl_8055F750;
UnkStaticFFFF lbl_8055F758;
static u8 lbl_8055F75C;
u8 lbl_8055C920 = 1;
FlareSet gSunFlareSet;
Sprite lbl_804B4010;

extern "C" {

f32 GetSunFlareDepth(void) {
    f32 fov, znear, zfar, aspect;
    GetProjectionParams(&fov, &znear, &zfar, &aspect);
    return zfar - 1.0f;
}

void InitializeSunFlareSet(FlareSet* fs, ValueNode* node) {
    f32 maxR = 0.0f;
    fs->count = 0;
    while (fs->count < 8) {
        ValueNode* c = node->GetChildAt(fs->count);
        if (c == NULL) {
            break;
        }
        f32 radius = GetRandomFloatInRange(0, 8.0f, 15.0f);
        f32 alpha = GetRandomFloatInRange(0, 0.1f, 0.5f);
        f32 slide = GetRandomFloatInRange(0, -0.5f, 0.5f);
        alpha = c->GetFloat("alpha", alpha);
        SunFlare* f = &fs->flares[fs->count];
        f->pos.x = 0.0f;
        f->pos.y = 0.0f;
        f->pos.z = 0.0f;
        f->tex = LoadTextureByName(c->GetValue("texture"), 0);
        f->obj = NULL;
        f->visible = 0;
        f->color = ((int)(255.0f * alpha) << 24) | 0xFFFFFF;
        f->radius = c->GetFloat("radius", radius);
        f->slide = c->GetFloat("slide", slide);
        maxR = (maxR > f->radius) ? maxR : f->radius;
        fs->count++;
    }
    fs->pivotDepth = node->GetFloat("pivot_depth");
    fs->rodLength = node->GetFloat("rod_length");
    fs->maxRadius = maxR;
}

void ForgetFlareTextures(FlareSet* fs) {
    SunFlare* f = fs->flares;
    for (int i = 0; i < fs->count; f++, i++) {
        gxForgetTexture(f->tex);
        f->tex = -1;
    }
}

void InitializeSunSprite(void) {
    f32 radius = 300.0f;
    ValueNode* n = FindTrackEffectNode("sun");
    if (n != NULL) {
        radius = n->GetFloat("radius", 300.0f);
    }
    Sprite* s = &lbl_804B4010;
    s->pos.x = 0.0f;
    s->pos.y = 0.0f;
    s->pos.z = 0.0f;
    s->tex = LoadTextureByName("burst.tex", 0);
    s->obj = AllocateVisibilityTest(GetGxTexture(s->tex), 0.1f);
    s->visible = 0;
    s->color = 0xFFFFFFFF;
    s->radius = radius;
}

void FreeSunSprite(void) {
    Sprite* s = &lbl_804B4010;
    gxForgetTexture(s->tex);
    s->tex = -1;
    FreeVisTest(s->obj);
    s->obj = NULL;
}

void UpdateSunVisibility(const SunVecP* p, f32 depth) {
    TransformWorldToScreen(p, &lbl_804B4010.pos);
    lbl_804B4010.pos.z = depth;
    u8 vis = 0;
    if (IsScreenPointVisible(&lbl_804B4010.pos, lbl_804B4010.radius) && UpdateVisTest(lbl_804B4010.obj, &lbl_804B4010.pos)) {
        vis = 1;
    }
    lbl_804B4010.visible = vis;
}

void UpdateSunFlareVisibility(FlareSet* fs, const SunVecP* p, f32 depth) {
    fs->sunPos = *p;
    TransformWorldToScreen(p, &fs->screen);
    fs->screen.z = depth;
    if (IsScreenPointVisible(&fs->screen, fs->maxRadius)) {
        fs->visible = fs->count > 0;
        SunFlare* f = fs->flares;
        for (int i = 0; i < fs->count; f++, i++) {
            f->visible = 1;
        }
    } else {
        fs->visible = 0;
        SunFlare* f = fs->flares;
        for (int i = 0; i < fs->count; f++, i++) {
            f->visible = 0;
        }
    }
}

/* Helper name unproven */
static inline f32 LinStep(f32 x, f32 x0, f32 x1, f32 y0, f32 y1) {
    f32 t = (x - x0) / (x1 - x0);
    t = MIN(1.0f, t);
    t = MAX(t, 0.0f);
    return y0 + t * (y1 - y0);
}

void DrawFlareSprite(const Sprite* s, int sun) {
    SunVecP p = s->pos;
    SunVecP u;
    SunVecP v;
    p.z = 0.0f;
    f32 delta = p.x - 0.5f * gScreenWidth;
    f64 distance = fabs(delta);
    f32 x = distance;
    int alpha = Mul(s->color >> 24, LinStep(x, 0.2f * gScreenWidth, 0.5f * gScreenWidth, 1.0f, 0.25f));
    if (alpha > 0) {
        u32 color = (alpha << 24) | (s->color & 0xFFFFFF);
        if (!sun) {
            f32 sn;
            f32 a = fmod((p.x - p.y) / 50.0f, 6.2831855f);
            sn = sin(a);
            f32 cs = cos(a);
            u.Set(cs, sn, 0.0f);
            cs = -cs;
            v.x = sn;
            v.y = cs;
            v.z = 0.0f;
        } else {
            u.x = -0.70711f;
            u.y = 0.70711f;
            u.z = 0.0f;
            v.x = 0.70711f;
            v.y = 0.70711f;
            v.z = 0.0f;
        }
        DrawVisTestQuad(lbl_804B4010.obj, s->radius, &p, &u, &v, color);
    }
}

void DrawLensFlares(FlareSet* fs) {
    PlainValMatrix* c = GetCameraMatrix();
    SunVecP pivot;
    SunVecP dir;
    f32 pivotDepthv = fs->pivotDepth;
    pivot.x = c->origin.x + c->basis[2].x * pivotDepthv;
    pivot.y = c->origin.y + c->basis[2].y * fs->pivotDepth;
    pivot.z = c->origin.z + c->basis[2].z * fs->pivotDepth;
    dir.x = pivot.x - fs->sunPos.x;
    dir.y = pivot.y - fs->sunPos.y;
    dir.z = pivot.z - fs->sunPos.z;
    PSVECNormalize(&dir, &dir);
    f32 back = -(fs->rodLength - fs->pivotDepth);
    SunVecP start;
    SunVecP end;
    start.x = pivot.x + dir.x * back;
    start.y = pivot.y + dir.y * back;
    start.z = pivot.z + dir.z * back;
    end.x = start.x + dir.x * fs->rodLength;
    end.y = start.y + dir.y * fs->rodLength;
    end.z = start.z + dir.z * fs->rodLength;
    f32 startX;
    f32 startY;
    f32 startZ;
    f32 slideK = fs->screen.x / gScreenWidth;
    f32 step = 1.0f / fs->count;
    SunFlare* f = fs->flares;
    for (int i = 0; i < fs->count; f++, i++) {
        f32 t = i * step + f->slide * slideK;
        t = (1.0f < t) ? 1.0f : t;
        t = (t > 0.0f) ? t : 0.0f;
        SunVecP p;
        f32 endX;
        f32 endY;
        f32 endZ;
        f32 deltaX;
        f32 deltaY;
        f32 deltaZ;

        startZ = start.z;
        endY = end.y;
        startY = start.y;
        endZ = end.z;
        endX = end.x;
        startX = start.x;

        deltaZ = endZ - startZ;
        deltaY = endY - startY;
        deltaX = endX - startX;

        f32 projectedZ = startZ + t * deltaZ;
        f32 projectedY = startY + t * deltaY;
        f32 projectedX = startX + t * deltaX;
        p.Set(projectedX, projectedY, projectedZ);
        TransformWorldToScreen(&p, &f->pos);
        if (f->visible && IsScreenPointVisible(&f->pos, 0.0f)) {
            Begin2DDraw(f->tex);
            DrawFlareSprite(f, 0);
            EndTexturedDraw();
        }
    }
}

void DrawSunSprite(void) {
    Sprite* s = &lbl_804B4010;
    Begin2DDraw(s->tex);
    DrawFlareSprite(s, 1);
    EndTexturedDraw();
}


void InitializeSunFlare(void) {
    WeatherDef* w = GetWeatherDef();
    u8 on = 0;
    if (w->Clear()) {
        on = 1;
    }
    lbl_8055F75C = on;
    if (lbl_8055F75C) {
        ValueTable* t = TryLoadValueTable("flare.val");
        if (t != NULL) {
            if (t->HasChild("sun")) {
                InitializeSunFlareSet(&gSunFlareSet, t->FindChild("sun"));
            }
            FreeValueTable(t);
        } else {
            gSunFlareSet.count = 0;
        }
        InitializeSunSprite();
    }
}

void fn_802921F4(void) {
    if (lbl_8055F75C) {
        FreeSunSprite();
        ForgetFlareTextures(&gSunFlareSet);
    }
}

void HideSunFlares(void) {
    if (lbl_8055F75C) {
        SunFlare* f = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; f++, i++) {
            f->visible = 0;
        }
        lbl_804B4010.visible = 0;
    }
}

void DrawSunAndFlares(void) {
    if (!lbl_8055F75C || !lbl_8055C920) {
        return;
    }
    {
        int old = SetFogEnabled(0);
        if (lbl_804B4010.visible) {
            fn_802D3BB0(lbl_804B4010.obj);
        }
        if (lbl_804B4010.visible) {
            DrawSunSprite();
        }
        if (gSunFlareSet.visible) {
            DrawLensFlares(&gSunFlareSet);
        }
        SetFogEnabled(old);
    }
}

void SetSunFlareDirection(const SunVecP* dir) {
    if (lbl_8055F75C) {
        f32 dist = GetSkyParallaxScale();
        PlainValMatrix* c = GetCameraMatrix();
        SunVecP p;
        p.x = c->origin.x + dir->x * dist;
        p.y = c->origin.y + dir->y * dist;
        p.z = c->origin.z + dir->z * dist;
        f32 depth = GetSunFlareDepth();
        UpdateSunVisibility(&p, depth);
        UpdateSunFlareVisibility(&gSunFlareSet, &p, depth);
    }
}

void SetSunColor(u32 rgb) {
    if (lbl_8055F75C) {
        lbl_804B4010.color = (lbl_804B4010.color & 0xFF000000) | (rgb & 0xFFFFFF);
    }
}

void SetSunFlareIntensity(f32 a) {
    if (lbl_8055F75C) {
        a = (1.0f < a) ? 1.0f : a;
        a = (a > 0.0f) ? a : 0.0f;
        lbl_804B4010.color = ((int)(255.0f * a) << 24) | (lbl_804B4010.color & 0xFFFFFF);
        SunFlare* f = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; f++, i++) {
            f->color = ((int)(a * (f->color >> 24)) << 24) | (f->color & 0xFFFFFF);
        }
    }
}

}  // extern "C"
