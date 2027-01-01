// Draws the sun and a line of lens flares in daylight without rain or snow. Fog does not rule them out.
// Only a single view draws them: split screen shows none.
// 1. Effects setup loads burst.tex for the sun and eight flares from flare.val. Each flare supplies its
//    radius and alpha but leaves its slide along the line to chance.
// 2. The sky supplies the sun position relative to the camera. The sun and flare set use different screen
//    margins. A depth sample from an earlier test makes them fade in or out together as the sun comes
//    into view or passes behind scenery.
// 3. Drawing temporarily turns fog off. Each flare slides according to the sun's horizontal position.
//    Both sun and flares fade towards the left and right edges of the screen.
// 4. An effects reset hides the individual sprites. Teardown releases the textures and the sun's depth test.
// Unused: track.grf could change the sun colour and intensity. US tracks have no such resource.
// Talks to: efxman, weather, trkefx, sky, world, mrender, gx, texture.
#include "game/clamp01.h"
#include "game/graf.h"
#include "game/common.h"
#include "game/vidsetup.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/weather.h"
#include "game/mathutil.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include <math.h>
#include "game/vec3_inl.h"
#include "game/gx.h"
#include "game/sunflare.h"

// WeatherDef: game/weather.h.
struct VisTest;  // visibility handle defined by gx.cpp

// A camera-facing sprite; pos holds its projected screen position.
struct Sprite {
    RVec3 pos;    // offset 0x0
    // burst.tex for the sun, flare.val's "texture" for a flare; -1 once forgotten.
    s32 tex;     // offset 0xC
    // The sun's visibility test; NULL in flares.
    VisTest* obj;   // offset 0x10
    // Drawn while set; the sun's also needs its visibility test.
    u8 visible;  // offset 0x14
    // ARGB; a flare's alpha is flare.val's "alpha" (random 0.1..0.5 if absent), scaled by SetSunFlareIntensity.
    u32 color;   // offset 0x18
    // Draw size; a flare's "radius", random 8..15 if absent.
    f32 radius;  // offset 0x1C
};

struct SunFlare : Sprite {
    // flare.val's "slide" (none ships, so random -0.5..0.5): shifts the flare along the rod by the sun's screen x.
    f32 slide;  // offset 0x20
};

struct FlareSet {
    SunFlare flares[8];  // offset 0x0
    // At most 8, one per child of flare.val's "sun".
    s32 count;        // offset 0x120
    // "pivot_depth": the rod's pivot is this far along the camera matrix's z axis.
    f32 pivotDepth;   // offset 0x124
    // "rod_length": the flares spread along this much of the line from the sun through the pivot.
    f32 rodLength;    // offset 0x128
    // The largest flare radius, the screen margin for showing the set.
    f32 maxRadius;    // offset 0x12C
    RVec3 sunPos;      // offset 0x130
    // The sun on screen (z = depth); its x scales each flare's slide.
    RVec3 screen;      // offset 0x13C
    // Set while the sun is on screen and there are flares.
    u8 visible;       // offset 0x148
};


static u8 gSunFlareEnabled;
u8 gSunFlareDrawEnabled = 1;
FlareSet gSunFlareSet;
Sprite gSunSprite;

// The far plane minus 1.
f32 GetSunFlareDepth(void) {
    f32 fov, znear, zfar, aspect;
    GetProjectionParams(&fov, &znear, &zfar, &aspect);
    return zfar - 1.0f;
}

// Read up to eight children. Roll radius, alpha and slide on random stream 0 before applying the file values.
// The largest radius gives the whole set its screen margin.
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

// Forgets each flare's texture.
void ForgetFlareTextures(FlareSet* flare_set) {
    SunFlare* flare = flare_set->flares;
    for (int i = 0; i < flare_set->count; flare++, i++) {
        gxForgetTexture(flare->tex);
        flare->tex = -1;
    }
}

// Sets up the sun sprite: burst.tex, a visibility test, white, with the radius of the track's "sun" effect node
// (default 300).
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

// Forgets the sun sprite's texture and frees its visibility test.
void FreeSunSprite(void) {
    Sprite* s = &gSunSprite;
    gxForgetTexture(s->tex);
    s->tex = -1;
    FreeVisTest(s->obj);
    s->obj = NULL;
}

// Test the sun with its radius as margin and update its depth test if in range. Visibility follows
// the previous depth result gradually.
void UpdateSunVisibility(const RVec3* sun_position, f32 depth) {
    TransformWorldToScreen(sun_position, &gSunSprite.pos);
    gSunSprite.pos.z = depth;
    gSunSprite.visible = IsScreenPointVisible(&gSunSprite.pos, gSunSprite.radius) && UpdateVisTest(gSunSprite.obj, &gSunSprite.pos);
}

// Store the sun's world and screen positions. Replace its projected depth with the supplied depth,
// one unit short of the camera's far limit. Test that depth against the camera's near and far limits
// and the sun's screen position against the view extended by the largest flare radius on all sides.
// If both tests pass, mark every flare for drawing and mark the set if it contains any flares.
// If either test fails, clear all the marks. Drawing still tests each flare's own position without the margin.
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

// Keep the sprite's alpha within 20% of screen width either side of centre. Scale it down to a quarter
// at either edge. Then apply the sun's visibility factor. The sun uses fixed diagonal axes. A flare
// rotates by (screen x - screen y) / 50 radians.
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
            f32 a = fmod((p.x - p.y) / 50.0f, 2.0f * M_PI);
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

// Centre a 250-unit line 125 units ahead of the camera, pointing away from the sun.
// Flare i (0 through 7) goes the fraction i / 8 + slide * (sun screen x / screen width) of the way along it,
// from the sunward end, and stays on the line. Draw only visible flares whose projected centres are on screen.
void DrawLensFlares(FlareSet* flare_set) {
    ValMatrix* c = GetCameraMatrix();
    RVec3 pivot;
    RVec3 dir;
    AddScaledVec3(&pivot, c->pos, c->rot.z, flare_set->pivotDepth);
    SubtractVec3(&dir, pivot, flare_set->sunPos);
    PSVECNormalize(&dir, &dir);
    f32 back = -(flare_set->rodLength - flare_set->pivotDepth);
    RVec3 start;
    RVec3 end;
    AddScaledVec3(&start, pivot, dir, back);
    AddScaledVec3(&end, start, dir, flare_set->rodLength);
    f32 slideK = flare_set->screen.x / gScreenWidth;
    f32 step = 1.0f / flare_set->count;
    SunFlare* flare = flare_set->flares;
    for (int i = 0; i < flare_set->count; flare++, i++) {
        f32 t = i * step + flare->slide * slideK;
        t = Clamp01(t);
        RVec3 p(Lerp(start.x, end.x, t), Lerp(start.y, end.y, t), Lerp(start.z, end.z, t));
        TransformWorldToScreen(&p, &flare->pos);
        if (flare->visible && IsScreenPointVisible(&flare->pos, 0.0f)) {
            Begin2DDraw(flare->tex);
            DrawFlareSprite(flare, 0);
            EndTexturedDraw();
        }
    }
}

// Draws the sun sprite with its texture.
void DrawSunSprite(void) {
    Begin2DDraw(gSunSprite.tex);
    DrawFlareSprite(&gSunSprite, 1);
    EndTexturedDraw();
}


// Set up both the flare set and the sun sprite when night and precipitation are both zero.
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

// When enabled, frees the sun sprite and forgets the flare textures.
void FreeSunFlare(void) {
    if (gSunFlareEnabled) {
        FreeSunSprite();
        ForgetFlareTextures(&gSunFlareSet);
    }
}

// Hide the sun and each flare on reset. The set's own visibility flag stays as it was.
void HideSunFlares(void) {
    if (gSunFlareEnabled) {
        SunFlare* f = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; f++, i++) {
            f->visible = 0;
        }
        gSunSprite.visible = 0;
    }
}

// Save and disable fog, draw visible sprites and restore fog. The sun's DrawVisibilityTest is empty.
// The sky update can queue a depth sample for a later update if the sun is on screen and the queue has room.
void DrawSunAndFlares(void) {
    if (!gSunFlareEnabled || !gSunFlareDrawEnabled) {
        return;
    }
    int old = SetFogEnabled(0);
    if (gSunSprite.visible) {
        DrawVisibilityTest(gSunSprite.obj);
    }
    if (gSunSprite.visible) {
        DrawSunSprite();
    }
    if (gSunFlareSet.visible) {
        DrawLensFlares(&gSunFlareSet);
    }
    SetFogEnabled(old);
}

// When enabled, puts the sun at the camera position plus the direction times the sky parallax scale and updates the
// visibility of the sun and of the flares.
void SetSunFlareDirection(const ValVec3* dir) {
    if (gSunFlareEnabled) {
        f32 dist = GetSkyParallaxScale();
        ValMatrix* c = GetCameraMatrix();
        RVec3 p;
        AddScaledVec3(&p, c->pos, *dir, dist);
        f32 depth = GetSunFlareDepth();
        UpdateSunVisibility(&p, depth);
        UpdateSunFlareVisibility(&gSunFlareSet, &p, depth);
    }
}

// Unused: replace the sun's RGB while keeping its alpha.
void SetSunColor(u32 rgb) {
    if (gSunFlareEnabled) {
        gSunSprite.color = (gSunSprite.color & 0xFF000000) | (rgb & 0xFFFFFF);
    }
}

// Unused: clamp intensity, set the sun's alpha and multiply each flare's current alpha by that intensity.
void SetSunFlareIntensity(f32 intensity) {
    if (gSunFlareEnabled) {
        intensity = Clamp01(intensity);
        gSunSprite.color = ((int)(255.0f * intensity) << 24) | (gSunSprite.color & 0xFFFFFF);
        SunFlare* flare = gSunFlareSet.flares;
        for (int i = 0; i < gSunFlareSet.count; flare++, i++) {
            flare->color = ((int)(intensity * (flare->color >> 24)) << 24) | (flare->color & 0xFFFFFF);
        }
    }
}
