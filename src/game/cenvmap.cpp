// The truck viewer and races redraw a sky map and a separate reflection map on every other update.
// 1. On a redraw, pick a sky texture by the downward angle from the camera to the target. Use zero
//    degrees for a level or upward direction and also when the camera points nearly straight up or down.
//    The 20 numbered imap textures run from 0 to 85 degrees. Below 85, blend neighboring bands into
//    imap.tex. From 85 up, use the last texture directly. SetBoundEnvMapTex remembers the result.
// 2. Draw a separate 256 by 256 reflection texture. Turn a quad with the light direction, using
//    cenvmap.tex in races and either that or shwenv.tex in the truck viewer. The first update draws,
//    the next reuses the result, and so on. Update binds the reflection and ambient maps either way.
// 3. Racing and replays use the first view's camera and truck. With one view, add trees found near
//    the camera and four rings of terrain heights around the truck. Split screens share the first
//    view's map without that scenery. The truck viewer skips it too.
// OnEnvMapAfterTrackDraw runs but does nothing. Unused: the debug preview, whose switch stays off.
// Talks to: world, caruimod, texture, drtex, gx, mrender, tree and heightfld.
#include "game/cenvmap.h"
#include "game/gx.h"
#include "game/drtex.h"
#include "game/v2.h"
#include "game/common.h"
#include "game/tvtx.h"
#include "game/matrixutil.h"
#include "game/mrender.h"
#include "game/res.h"
#include "game/heightfld.h"
#include "game/texture.h"
#include "game/strfunc.h"
#include "game/plainvec.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/v2ops.h"

// A sky band texture and the elevation (degrees) it is drawn at.
struct EnvTex {
    // Texture id of imapN.tex: blended into imap.tex, or bound itself at or past the last band.
    s32 tex;  // offset 0x0
    // The N of imapN.tex. Bands load in rising N, so the search takes the first one above the view.
    s32 idx;  // offset 0x4
};

#include "game/simplearray.h"
#include "game/vec3_inl.h"
#include "game/tree.h"


s32 gEnvMapRenderTarget;  // render target
s32 gCarEnvMapTexture;  // cenvmap.tex / shwenv.tex
s32 gAmbientMapTexture;  // ambmap.tex
bool gDrawEnvMapThisFrame;  // draw this frame
s32 gImapTexture;  // imap.tex (blend target)
u8 gShowEnvMapPreview;
s32 gEnvMapMode;
u8 gEnvMapsLoaded;
s32 gEnvMapObjectTexture;  // current object texture

FixedSimpleArray<EnvTex, 64> gEnvTextures;
ValMatrix gEnvMapFrame;

// Only mode 2 draws the surrounding terrain and objects into the map.
int EnvMapSkipsObjectCapture(void) { return gEnvMapMode != 2; }

// Debug view: draws a square of colour 0 and then the render target as a 256 by 256 square at (50, 50).
void DrawEnvMapPreview(s32 rt) {
    s32 tex[2] = {-1, rt};
    u32 colors[2] = {0, 0xFFFFFFFF};
    for (u32 i = 0; i < 2; i++) {
        Begin2DDraw(tex[i]);
        u16 idx[6] = {0, 1, 2, 1, 2, 3};
        TVtx vertices[4];
        vertices[0].pos.x = 50.0f;
        vertices[0].pos.y = 50.0f;
        vertices[0].pos.z = 0.0f;
        vertices[1].pos.x = 306.0f;
        vertices[1].pos.y = 50.0f;
        vertices[1].pos.z = 0.0f;
        vertices[2].pos.x = 50.0f;
        vertices[2].pos.y = 306.0f;
        vertices[2].pos.z = 0.0f;
        vertices[3].pos.x = 306.0f;
        vertices[3].pos.y = 306.0f;
        vertices[3].pos.z = 0.0f;
        vertices[2].u = 0.0f;
        vertices[0].u = 0.0f;
        vertices[3].u = 1.0f;
        vertices[1].u = 1.0f;
        vertices[1].v = 0.0f;
        vertices[0].v = 0.0f;
        vertices[3].v = 1.0f;
        vertices[2].v = 1.0f;
        u32 c = colors[i];
        vertices[3].color = c;
        vertices[2].color = c;
        vertices[1].color = c;
        vertices[0].color = c;
        mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
        EndTexturedDraw();
    }
}

// Blend into imap.tex between successive elevation bands. At the last band or above it, bind that
// texture directly. Upward and level directions both use zero degrees.
void SelectSkyTextureByElevation(ValVec3 dir) {
    f32 m = PSVECMag(&dir);
    m = MaxF(m, 0.001f);
    f32 s = 1.0f / m;
    ScaleVector(&dir, dir, s);
    f32 y = -dir.y;
    f32 elev = 180.0f * (f32)asin(MaxF(0.0f, y)) / M_PI;
    GXTex* result = 0;
    for (int i = 1; i < gEnvTextures.count; i++) {
        if (gEnvTextures[i].idx > elev) {
            f32 t = LerpRange(gEnvTextures[i - 1].idx, gEnvTextures[i].idx, 0.0f, 1.0f, elev);
            BlendTextures(GetGxTexture(gImapTexture), GetGxTexture(gEnvTextures[i - 1].tex),
                          GetGxTexture(gEnvTextures[i].tex), t);
            result = GetGxTexture(gImapTexture);
            break;
        }
    }
    if (!result) {
        int last = gEnvTextures.count - 1;
        result = GetGxTexture(gEnvTextures[last].tex);
    }
    SetBoundEnvMapTex(result);
}

// Draws the car environment texture as a quad turned to the light's heading. Unless the camera frame's z axis is
// nearly vertical (|f->rot.z.y| of 0.999 or more), it picks the sky band for the direction from f to the position v
// and uses a level frame whose z axis points from v back toward f; otherwise it picks the band for a level direction
// and uses the world frame. out is that frame (with its x axis negated) or the identity.
void DrawEnvMapSky(const ValVec3* v, const ValMatrix* f, ValMatrix* out) {
    if (FAbs(f->rot.z.y) < 0.999f) {
        ValVec3 d;
        ValMatrix m;
        SubtractVec3(&d, *v, f->pos);
        m.pos.x = 0.0f;
        m.pos.y = 0.0f;
        m.pos.z = 0.0f;
        ScaleVector(&m.rot.z, d, -1.0f);
        m.rot.z.y = 0.0f;
        f32 len = PSVECMag(&m.rot.z);
        len = MaxF(0.001f, len);
        m.rot.z.x *= (1.0f / len);
        m.rot.z.y *= (1.0f / len);
        m.rot.z.z *= (1.0f / len);
        m.rot.y.x = 0.0f;
        m.rot.y.y = 1.0f;
        m.rot.y.z = 0.0f;
        SelectSkyTextureByElevation(d);
        PSVECCrossProduct(&m.rot.y, &m.rot.z, &m.rot.x);
        BeginTexturedDrawWithMatrix(gCarEnvMapTexture, &m);
        *out = m;
        ScaleVector(&out->rot.x, out->rot.x, -1.0f);
    } else {
        SelectSkyTextureByElevation(ValV3(0.0f, 0.0f, 1.0f));
        BeginTexturedDrawWorld(gCarEnvMapTexture);
        out->Identity();
    }
    if (BeginStripDraw(4)) {
        ValVec3* light_dir = GetLightDirection();
        V2C h;
        h.SetXZ(*light_dir);
        f32 len = sqrt(Len2(h.x, h.y));
        len = MaxF(0.01f, len);
        f32 s = 1.0f / len;
        ScaleVector2f(&h, &h, s);
        h.x *= -1.0f;
        h.y *= -1.0f;
        f32 angle = -(f32)atan2(-h.x, h.y);
        V2 p;
        p.x = -128.0f * 1.414213f;
        p.y = 128.0f * 1.414213f;
        Rotate2D(&p, angle);
        AddStripDrawVertex(p.x, 0.0f, p.y, (0.5f - 0.5f * 1.414213f), (0.5f - 0.5f * 1.414213f), -1, 0);
        Rotate2D(&p, -M_PI / 2.0f);
        AddStripDrawVertex(p.x, 0.0f, p.y, (0.5f + 0.5f * 1.414213f), (0.5f - 0.5f * 1.414213f), -1, 0);
        ScaleVector2f(&p, &p, -1.0f);
        AddStripDrawVertex(p.x, 0.0f, p.y, (0.5f - 0.5f * 1.414213f), (0.5f + 0.5f * 1.414213f), -1, 1);
        Rotate2D(&p, M_PI / 2.0f);
        AddStripDrawVertex(p.x, 0.0f, p.y, (0.5f + 0.5f * 1.414213f), (0.5f + 0.5f * 1.414213f), -1, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

// Projects a world point onto the map: the direction from the frame's origin, normalised in the frame's space (length
// at least 0.01), then x / (1 + y) and z / (1 + y), scaled by 256 / 3.46.
static inline void EnvProject(const ValMatrix* m, const ValVec3& w, ValVec3& d, f32& sx, f32& sy) {
    InverseTransformPoint(&d, w, m);
    f32 len = PSVECMag(&d);
    if (0.01f > len) {
        len = 0.01f;
    }
    f32 s = 1.0f / len;
    ScaleVector(&d, d, s);
    sx = (256.0f / 3.46f) * d.x / (1.0f + d.y);
    sy = (256.0f / 3.46f) * d.z / (1.0f + d.y);
}

// When a race or replay with one view redraws the truck's reflection map, adds terrain sampled at 20 points
// on each of four circles around the truck. The circles have radii of 5, 30, 70 and 120 m.
// Split screen and the truck viewer skip this scenery.
void DrawEnvironmentRings(ValMatrix* m) {
    u32 r;
    int i;
    f32 a;
    BeginTexturedDrawWorld(-1);
    f32 dist;
    f32 rings[4] = {5.0f, 30.0f, 70.0f, 120.0f};
    BeginStripDraw(0xA0);
    for (r = 0; r < 4; r++) {
        dist = rings[r];
        for (i = 0; i < 20; i++) {
            V2 p;
            f32 sx, sy;
            a = M_PI * (i * 2) / 20.0f;
            p.x = 0.0f;
            ValVec3 w;
            p.y = dist;
            Rotate2D(&p, a);
            p.x += m->pos.x;
            p.y += m->pos.z;
            w.Set(p.x, GetHeightfieldHeight(0, p.x, p.y), p.y);
            ValVec3 d;
            EnvProject(m, w, d, sx, sy);
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
            w.y = -200.0f;
            ValVec3 unused;
            EnvProject(m, w, unused, sx, sy);
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
        }
    }
    EndStripDraw();
    EndTexturedDraw();
}


// Draws each point as a quad 2 * w wide and h high, turned to face gEnvMapFrame.pos; points within 0.1 of it in x
// and z are skipped.
void DrawEnvMapTreeBatch(s32 tex, const ValVec3* pts, u32 stride, int n, f32 w, f32 h) {
    if (tex != gEnvMapObjectTexture) {
        gEnvMapObjectTexture = tex;
        EndTexturedDraw();
        BeginTexturedDrawWorld(gEnvMapObjectTexture);
        SetGxBlendMode(kBlendNone);
    }
    if (BeginStripDraw(n * 8)) {
        const ValMatrix* m = &gEnvMapFrame;
        int k;
        int hi;
        int lo;
        for (int i = 0; i < n; i++) {
            const ValVec3* tree_pos = (const ValVec3*)((const u8*)pts + i * stride);
            ValVec3 corner;
            ValVec3 d;
            SubtractVec3(&d, *tree_pos, gEnvMapFrame.pos);
            V2 side;
            side.x = d.z;
            side.y = -d.x;
            f32 len = sqrt(Len2(side.x, side.y));
            if (len > 0.1f) {
                f32 s = 1.0f / len;
                ScaleVector2f(&side, &side, s);
                for (k = 0; k < 4; k++) {
                    corner = *tree_pos;
                    f32 sx, sy;
                    lo = k & 1;
                    if (lo) {
                        corner.x += side.x * w;
                        corner.z += side.y * w;
                    } else {
                        corner.x -= side.x * w;
                        corner.z -= side.y * w;
                    }
                    hi = k & 2;
                    if (hi) {
                        corner.y += h;
                    }
                    ValVec3 e;
                    EnvProject(m, corner, e, sx, sy);
                    f32 u = hi ? 1.0f : 0.0f;
                    f32 v = lo ? 1.0f : 0.0f;
                    AddStripDrawVertex(sx, 0.0f, sy, u, v, 0xFF404040, k >= 2);
                }
            }
        }
        EndStripDraw();
    }
}

// DrawEnvironmentRingsAtPosition uses the supplied frame to draw environment
// map trees near the camera.
void DrawEnvMapTrees(const ValMatrix* cam, const ValMatrix* m) {
    gEnvMapObjectTexture = -1;
    BeginTexturedDrawWorld(-1);
    gEnvMapFrame = *m;
    ForEachNearbyTree(&cam->pos, DrawEnvMapTreeBatch);
    EndTexturedDraw();
}

// In mode 2 only: draws the nearby trees and the rings from 0.5 above the position, with destination alpha 90.
void DrawEnvironmentRingsAtPosition(const ValVec3* position, const ValMatrix* cam, ValMatrix* m) {
    if (EnvMapSkipsObjectCapture() == 0) {
        SetGxAlphaUpdate(1);
        SetDestinationAlpha(90);
        m->pos = *position;
        m->pos.y += 0.5f;
        DrawEnvMapTrees(cam, m);
        DrawEnvironmentRings(m);
        SetDestinationAlpha(0);
    }
}

// Redraws the 256 by 256 map on every second call (it toggles once per call): the sky and, when objects is set (mode
// 2 only), the surroundings.
void RenderEnvMap(const ValMatrix* cam, const ValVec3* position, int objects) {
    BeginRenderTarget(gEnvMapRenderTarget);
    if (gDrawEnvMapThisFrame) {
        SetRenderToTexture(gEnvMapRenderTarget, 0);
        ValMatrix view;
        view.pos.x = 0.0f;
        view.pos.y = 128.0f;
        view.pos.z = 0.0f;
        SetOverheadBasis(view.rot);
        SetRenderCamera(&view);
        SetRenderViewport(0, 0, 0x100, 0x100);
        SetupCameraProjection(1.0f, 512.0f, DegToRad(90.0f));
        SetRenderClearColor(0xFF00FF00);
        ClearRenderScreen(-1);
        ValMatrix out;
        DrawEnvMapSky(position, cam, &out);
        if (EnvMapSkipsObjectCapture() == 0 && objects) {
            DrawEnvironmentRingsAtPosition(position, cam, &out);
        }
        SetRenderToTexture(-1, 0);
    }
    gDrawEnvMapThisFrame = gDrawEnvMapThisFrame == 0;
}

// Loads cenvmap.tex (shwenv.tex in mode 1), ambmap.tex, imap.tex and every imapN.tex (N below 90 that exists), and
// creates the 256 by 256 render target.
void LoadEnvironmentMaps(int mode) {
    char buf[32];
    gEnvMapMode = mode;
    gEnvMapsLoaded = 1;
    const char* name = "cenvmap.tex";
    const char* texture_name = name;
    if (mode == 1) {
        texture_name = "shwenv.tex";
    }
    gCarEnvMapTexture = LoadTextureByName(texture_name, 0);
    gAmbientMapTexture = LoadTextureByName("ambmap.tex", 0);
    gImapTexture = LoadTextureByName("imap.tex", 0);
    for (int i = 0; i < 90; i++) {
        SafeSprintf(buf, 32, "imap%d.tex", i);
        if (ResourceExists(buf)) {
            EnvTex texture_entry;
            texture_entry.tex = LoadTextureByName(buf, 0);
            texture_entry.idx = i;
            gEnvTextures.Push(texture_entry);
        }
    }
    gEnvMapRenderTarget = CreateRenderTargetTexture(0x100, 0x100, 0, 1);
    SetTextureName(gEnvMapRenderTarget, name);
    SetTextureName(gCarEnvMapTexture, "bad*name.tex");
    SetTexturePriorities(gEnvMapRenderTarget, 6, 0x50);
    EnvMapSkipsObjectCapture();
    gDrawEnvMapThisFrame = 1;
}

// Skips -2. Forgets a valid environment texture and marks the slot -2 even if the handle was already -1.
void ForgetEnvMapTexture(s32* tex) { ForgetOptionalTexture(tex); }

// Frees the env map textures and render target that LoadEnvironmentMaps made and unbinds the ambient and env maps.
void FreeEnvMaps(void) {
    gEnvMapsLoaded = 0;
    if (gEnvMapRenderTarget != -2) {
        DestroyTextureEntry(gEnvMapRenderTarget);
        gEnvMapRenderTarget = -2;
    }
    ForgetEnvMapTexture(&gCarEnvMapTexture);
    ForgetEnvMapTexture(&gAmbientMapTexture);
    ForgetEnvMapTexture(&gImapTexture);
    SetGxAmbientMap(0);
    SetBoundEnvMapTex(0);
    for (int i = 0; i < gEnvTextures.count; i++) {
        ForgetEnvMapTexture(&gEnvTextures[i].tex);
    }
    gEnvTextures.count = 0;
}

// Runs the environment map render step, then binds the environment and ambient textures even on a skipped redraw.
void UpdateEnvMaps(const ValMatrix* cam, const ValVec3* position, int objects) {
    RenderEnvMap(cam, position, objects);
    LoadEnvironmentMapTexture(GetGxTexture(gEnvMapRenderTarget));
    SetGxAmbientMap(GetGxTexture(gAmbientMapTexture));
}

// Runs but does nothing between track drawing and the world model queue.
void OnEnvMapAfterTrackDraw(void) {}

// Ends the environment map render target only in capture mode 2.
void EndEnvironmentMapCapture(void) {
    if (EnvMapSkipsObjectCapture() == 0) {
        EndRenderTarget(gEnvMapRenderTarget);
    }
}

// Runs but does nothing. The preview flag stays zero.
void DrawEnvMapDebug(void) {
    if (gShowEnvMapPreview) {
        DrawEnvMapPreview(gEnvMapRenderTarget);
    }
}

// Unused -autogen_envmap handler. Generates no map, but the parser would still enable direct track entry.
void SetAutogenEnvMap(const char*) {}
