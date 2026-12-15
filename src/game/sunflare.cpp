// Sun and lens flare (0x80291784-0x802924E8, "flare.val", "burst.tex"): a sun sprite and up to 8 flare
// sprites strung along a rod through the screen centre, shown only on clear days. Names are guesses.
// Talks to: weather, trkefx, mrender, texture, gx, sky.
#include "game/common.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/weather.h"
#include "game/tadds.h"
#include "game/mathutil.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include <math.h>

// Camera: common.h's PlainValMatrix.
// WeatherDef: game/weather.h.
struct VisTest;  // visibility handle defined by gx.cpp

// A camera-facing sprite; pos holds its projected screen position.
struct Sprite {
    RVec3 pos;    // offset 0x0
    s32 tex;     // offset 0xC
    VisTest* obj;   // offset 0x10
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
    RVec3 sunPos;      // offset 0x130
    RVec3 screen;      // offset 0x13C
    u8 visible;       // offset 0x148
};

extern "C" {
f32 GetSkyParallaxScale(void);
int SetFogEnabled(int on);
void TransformWorldToScreen(const RVec3* world_point, RVec3* out);
int IsScreenPointVisible(const RVec3* screen_point, f32 margin);
VisTest* AllocateVisibilityTest(void* tex, f32 scale);
void FreeVisTest(VisTest* obj);
int UpdateVisTest(VisTest* obj, const ValVec3* p);
void fn_802D3BB0(void* obj);
void DrawVisTestQuad(VisTest* obj, f32 radius, const ValVec3* p, const ValVec3* u, const ValVec3* v, u32 color);
extern s32 gScreenWidth;  // screen width
}

static u8 gSunFlareEnabled;
u8 gSunFlareDrawEnabled = 1;
FlareSet gSunFlareSet;
Sprite gSunSprite;

extern "C" {

f32 GetSunFlareDepth(void) {
    f32 fov, znear, zfar, aspect;
    GetProjectionParams(&fov, &znear, &zfar, &aspect);
    return zfar - 1.0f;
}

void InitializeSunFlareSet(FlareSet* flare_set, ValueNode* node) {
    f32 maxR = 0.0f;
    flare_set->count = 0;
    while (flare_set->count < 8) {
        ValueNode* node_entry = node->GetChildAt(flare_set->count);
        if (node_entry == NULL) {
            break;
        }
        f32 radius = GetRandomFloatInRange(0, 8.0f, 15.0f);
        f32 alpha = GetRandomFloatInRange(0, 0.1f, 0.5f);
        f32 slide = GetRandomFloatInRange(0, -0.5f, 0.5f);
        alpha = node_entry->GetFloat("alpha", alpha);
        SunFlare* flare = &flare_set->flares[flare_set->count];
        flare->pos.x = 0.0f;
        flare->pos.y = 0.0f;
        flare->pos.z = 0.0f;
        flare->tex = LoadTextureByName(node_entry->GetValue("texture"), 0);
        flare->obj = NULL;
        flare->visible = 0;
        flare->color = AlphaRGB(alpha, 0xFFFFFF);
        flare->radius = node_entry->GetFloat("radius", radius);
        flare->slide = node_entry->GetFloat("slide", slide);
        maxR = (maxR > flare->radius) ? maxR : flare->radius;
        flare_set->count++;
    }
    flare_set->pivotDepth = node->GetFloat("pivot_depth");
    flare_set->rodLength = node->GetFloat("rod_length");
    flare_set->maxRadius = maxR;
}

void ForgetFlareTextures(FlareSet* flare_set) {
    SunFlare* flare = flare_set->flares;
    for (int i = 0; i < flare_set->count; flare++, i++) {
        gxForgetTexture(flare->tex);
        flare->tex = -1;
    }
}

void InitializeSunSprite(void) {
    f32 radius = 300.0f;
    ValueNode* node = FindTrackEffectNode("sun");
    if (node != NULL) {
        radius = node->GetFloat("radius", 300.0f);
    }
    Sprite* s = &gSunSprite;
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
    Sprite* s = &gSunSprite;
    gxForgetTexture(s->tex);
    s->tex = -1;
    FreeVisTest(s->obj);
    s->obj = NULL;
}

void UpdateSunVisibility(const RVec3* sun_position, f32 depth) {
    TransformWorldToScreen(sun_position, &gSunSprite.pos);
    gSunSprite.pos.z = depth;
    u8 vis = 0;
    if (IsScreenPointVisible(&gSunSprite.pos, gSunSprite.radius) && UpdateVisTest(gSunSprite.obj, &gSunSprite.pos)) {
        vis = 1;
    }
    gSunSprite.visible = vis;
}

void UpdateSunFlareVisibility(FlareSet* flare_set, const RVec3* sun_position, f32 depth) {
    flare_set->sunPos = *sun_position;
    TransformWorldToScreen(sun_position, &flare_set->screen);
    flare_set->screen.z = depth;
    if (IsScreenPointVisible(&flare_set->screen, flare_set->maxRadius)) {
        flare_set->visible = flare_set->count > 0;
        SunFlare* flare = flare_set->flares;
        for (int i = 0; i < flare_set->count; flare++, i++) {
            flare->visible = 1;
        }
    } else {
        flare_set->visible = 0;
        SunFlare* flare = flare_set->flares;
        for (int i = 0; i < flare_set->count; flare++, i++) {
            flare->visible = 0;
        }
    }
}

void DrawFlareSprite(const Sprite* sprite, int sun) {
    RVec3 p = sprite->pos;
    RVec3 u;
    RVec3 v;
    p.z = 0.0f;
    f32 x = AbsD(p.x - 0.5f * gScreenWidth);
    f32 fade = LerpRange(0.2f * gScreenWidth, 0.5f * gScreenWidth, 1.0f, 0.25f, x);
    int alpha = fade * (sprite->color >> 24);
    if (alpha > 0) {
        u32 color = (alpha << 24) | (sprite->color & 0xFFFFFF);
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
        DrawVisTestQuad(gSunSprite.obj, sprite->radius, &p, &u, &v, color);
    }
}

void DrawLensFlares(FlareSet* flare_set) {
    PlainValMatrix* c = GetCameraMatrix();
    RVec3 pivot;
    RVec3 dir;
    TAddS(&pivot, &c->origin, &c->basis.z, flare_set->pivotDepth);
    dir.x = pivot.x - flare_set->sunPos.x;
    dir.y = pivot.y - flare_set->sunPos.y;
    dir.z = pivot.z - flare_set->sunPos.z;
    PSVECNormalize(&dir, &dir);
    f32 back = -(flare_set->rodLength - flare_set->pivotDepth);
    RVec3 start;
    RVec3 end;
    start.x = pivot.x + dir.x * back;
    start.y = pivot.y + dir.y * back;
    start.z = pivot.z + dir.z * back;
    end.x = start.x + dir.x * flare_set->rodLength;
    end.y = start.y + dir.y * flare_set->rodLength;
    end.z = start.z + dir.z * flare_set->rodLength;
    f32 slideK = flare_set->screen.x / gScreenWidth;
    f32 step = 1.0f / flare_set->count;
    SunFlare* flare = flare_set->flares;
    for (int i = 0; i < flare_set->count; flare++, i++) {
        f32 t = i * step + flare->slide * slideK;
        t = (1.0f < t) ? 1.0f : t;
        t = (t > 0.0f) ? t : 0.0f;
        RVec3 p(Lerp(start.x, end.x, t), Lerp(start.y, end.y, t), Lerp(start.z, end.z, t));
        TransformWorldToScreen(&p, &flare->pos);
        if (flare->visible && IsScreenPointVisible(&flare->pos, 0.0f)) {
            Begin2DDraw(flare->tex);
            DrawFlareSprite(flare, 0);
            EndTexturedDraw();
        }
    }
}

void DrawSunSprite(void) {
    Sprite* s = &gSunSprite;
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
    gSunFlareEnabled = on;
    if (gSunFlareEnabled) {
        ValueTable* table = TryLoadValueTable("flare.val");
        if (table != NULL) {
            if (table->HasChild("sun")) {
                InitializeSunFlareSet(&gSunFlareSet, table->FindChild("sun"));
            }
            FreeValueTable(table);
        } else {
            gSunFlareSet.count = 0;
        }
        InitializeSunSprite();
    }
}

void FreeSunFlare(void) {
    if (gSunFlareEnabled) {
        FreeSunSprite();
        ForgetFlareTextures(&gSunFlareSet);
    }
}

void HideSunFlares(void) {
    if (gSunFlareEnabled) {
        SunFlare* f = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; f++, i++) {
            f->visible = 0;
        }
        gSunSprite.visible = 0;
    }
}

void DrawSunAndFlares(void) {
    if (!gSunFlareEnabled || !gSunFlareDrawEnabled) {
        return;
    }
    {
        int old = SetFogEnabled(0);
        if (gSunSprite.visible) {
            fn_802D3BB0(gSunSprite.obj);
        }
        if (gSunSprite.visible) {
            DrawSunSprite();
        }
        if (gSunFlareSet.visible) {
            DrawLensFlares(&gSunFlareSet);
        }
        SetFogEnabled(old);
    }
}

void SetSunFlareDirection(const RVec3* dir) {
    if (gSunFlareEnabled) {
        f32 dist = GetSkyParallaxScale();
        PlainValMatrix* c = GetCameraMatrix();
        RVec3 p;
        p.x = c->origin.x + dir->x * dist;
        p.y = c->origin.y + dir->y * dist;
        p.z = c->origin.z + dir->z * dist;
        f32 depth = GetSunFlareDepth();
        UpdateSunVisibility(&p, depth);
        UpdateSunFlareVisibility(&gSunFlareSet, &p, depth);
    }
}

void SetSunColor(u32 rgb) {
    if (gSunFlareEnabled) {
        gSunSprite.color = (gSunSprite.color & 0xFF000000) | (rgb & 0xFFFFFF);
    }
}

void SetSunFlareIntensity(f32 intensity) {
    if (gSunFlareEnabled) {
        intensity = (1.0f < intensity) ? 1.0f : intensity;
        intensity = (intensity > 0.0f) ? intensity : 0.0f;
        gSunSprite.color = ((int)(255.0f * intensity) << 24) | (gSunSprite.color & 0xFFFFFF);
        SunFlare* flare = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; flare++, i++) {
            flare->color = ((int)(intensity * (flare->color >> 24)) << 24) | (flare->color & 0xFFFFFF);
        }
    }
}

}  // extern "C"
