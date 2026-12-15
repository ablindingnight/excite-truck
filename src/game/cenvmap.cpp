// Cloud/environment map (0x80202BE4-0x80203FE0): a 256x256 render target redrawn every other frame with
// the "imap%d.tex" sky band chosen (and blended) by the camera's elevation, a rotated fan of the
// "cenvmap.tex"/"shwenv.tex" texture, and, in mode 2, the surrounding terrain silhouette and objects
// projected onto the same hemisphere map. Names are guesses apart from the strings.
// Talks to: mrender, texture and drtex, heightfld, tree, gx.
#include "game/v2.h"
#include "game/common.h"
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

struct EFrame {
    struct {
        ValVec3 x;    // offset 0x0
        ValVec3 y;    // offset 0xC
    };
    ValVec3 z;    // offset 0x18
    ValVec3 pos;  // offset 0x24
};

struct EVtx {
    f32 x, y, z;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u, v;     // offset 0x10
};

// A sky band texture and the elevation (degrees) it is drawn at.
struct EnvTex {
    s32 tex;  // offset 0x0
    s32 idx;  // offset 0x4
};

#include "game/tarray.h"

#include "game/tfixed.h"

extern "C" {
void ForEachNearbyTree(const ValVec3* pos, void (*cb)(s32, ValVec3*, u32, int, f32, f32));
void SetRenderCamera(const EFrame* cam);
void SetRenderClearColor(u32 color);
void SetRenderViewport(int x, int y, int w, int h);
void ClearRenderScreen(int a);
void BeginTexturedDrawWithMatrix(s32 tex, const EFrame* m);
void BeginTexturedDrawWorld(s32 tex);
void Begin2DDraw(s32 tex);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(EVtx* v, int nv, const u16* idx, int ni);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int a);
void EndStripDraw(void);
void SetRenderToTexture(s32 rt, int a);
void SetupCameraProjection(f32 a, f32 b, f32 c);
ValVec3* GetLightDirection(void);
void SetTextureName(s32 tex, const char* name);
void SetTexturePriorities(s32 tex, int a, int b);
s32 CreateRenderTargetTexture(int w, int h, int a, int b);
void EndRenderTarget(s32 rt);
void SetGxAmbientMap(struct GXTex* tex);
void SetGxAlphaUpdate(int a);
void SetDestinationAlpha(int a);
void SetBoundEnvMapTex(struct GXTex* tex);
void SetGxBlendMode(u16 a);
void LoadEnvironmentMapTexture(struct GXTex* tex);
void BlendTextures(void* dst, void* a, void* b, f32 t);
}

s32 gEnvMapRenderTarget;  // render target
s32 gCarEnvMapTexture;  // cenvmap.tex / shwenv.tex
s32 gAmbientMapTexture;  // ambmap.tex
bool gDrawEnvMapThisFrame;  // draw this frame
s32 gImapTexture;  // imap.tex (blend target)
u8 gShowEnvMapPreview;
s32 gEnvMapMode;
u8 gEnvMapsLoaded;
s32 gEnvMapObjectTexture;  // current object texture

TFixed<EnvTex, 64> gEnvTextures;
EFrame gEnvMapFrame;


// Horizontal part of v, scaled.
static inline void Flatten(ValVec3* o, const ValVec3* v, f32 k) {
    o->x = v->x * k;
    o->z = v->z * k;
    o->y = 0.0f;
}


extern "C" {

int fn_80202BE4(void) { return gEnvMapMode != 2; }

void DrawEnvMapPreview(s32 rt) {
    s32 tex[2] = {-1, rt};
    u32 colors[2] = {0, 0xFFFFFFFF};
    for (u32 i = 0; i < 2; i++) {
        Begin2DDraw(tex[i]);
        u16 idx[6] = {0, 1, 2, 1, 2, 3};
        EVtx vertices[4];
        vertices[0].x = 50.0f;
        vertices[0].y = 50.0f;
        vertices[0].z = 0.0f;
        vertices[1].x = 306.0f;
        vertices[1].y = 50.0f;
        vertices[1].z = 0.0f;
        vertices[2].x = 50.0f;
        vertices[2].y = 306.0f;
        vertices[2].z = 0.0f;
        vertices[3].x = 306.0f;
        vertices[3].y = 306.0f;
        vertices[3].z = 0.0f;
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

// Picks (and blends) the sky band for a view direction.
}
extern "C" {
void SelectSkyTextureByElevation(ValVec3 dir) {
    f32 m = PSVECMag(&dir);
    m = m > 0.001f ? m : 0.001f;
    f32 s = 1.0f / m;
    dir.x *= s;
    dir.y *= s;
    dir.z *= s;
    f32 y = -dir.y;
    f32 elev = 180.0f * (f32)asin(0.0f > y ? 0.0f : y) / 3.1415927f;
    GXTex* result = 0;
    EnvTex* texture_entry = gEnvTextures.data + 1;
    for (int i = 1; i < gEnvTextures.n; texture_entry++, i++) {
        if (texture_entry->idx > elev) {
            EnvTex* to_texture = &gEnvTextures.data[i];
            EnvTex* from_texture = &gEnvTextures.data[i - 1];
            f32 t = LerpRange(from_texture->idx, to_texture->idx, 0.0f, 1.0f, elev);
            void* tb = GetGxTexture(to_texture->tex);
            void* ta = GetGxTexture(from_texture->tex);
            BlendTextures(GetGxTexture(gImapTexture), ta, tb, t);
            result = GetGxTexture(gImapTexture);
            break;
        }
    }
    if (!result) {
        int last = gEnvTextures.n - 1;
        result = GetGxTexture(gEnvTextures.data[last].tex);
    }
    SetBoundEnvMapTex(result);
}

/* Helper name unproven */

void DrawEnvMapSky(const ValVec3* v, const EFrame* f, EFrame* out) {
    if ((f32)__fabs(f->z.y) < 0.999f) {
        ValVec3 d;
        EFrame m;
        d.x = v->x - f->pos.x;
        d.y = v->y - f->pos.y;
        d.z = v->z - f->pos.z;
        m.pos.x = 0.0f;
        m.pos.y = 0.0f;
        m.pos.z = 0.0f;
        Flatten(&m.z, &d, -1.0f);
        f32 len = PSVECMag(&m.z);
        len = 0.001f > len ? 0.001f : len;
        m.z.x *= (1.0f / len);
        m.z.y *= (1.0f / len);
        m.z.z *= (1.0f / len);
        m.y.x = 0.0f;
        m.y.y = 1.0f;
        m.y.z = 0.0f;
        SelectSkyTextureByElevation(d);
        PSVECCrossProduct(&m.y, &m.z, &m.x);
        BeginTexturedDrawWithMatrix(gCarEnvMapTexture, &m);
        *out = m;
        out->x.x *= -1.0f;
        out->x.y *= -1.0f;
        out->x.z *= -1.0f;
    } else {
        SelectSkyTextureByElevation(ValV3(0.0f, 0.0f, 1.0f));
        BeginTexturedDrawWorld(gCarEnvMapTexture);
        out->x.x = 1.0f;
        out->x.y = 0.0f;
        out->x.z = 0.0f;
        out->y.x = 0.0f;
        out->y.y = 1.0f;
        out->y.z = 0.0f;
        out->z.x = 0.0f;
        out->z.y = 0.0f;
        out->z.z = 1.0f;
        out->pos.x = 0.0f;
        out->pos.y = 0.0f;
        out->pos.z = 0.0f;
    }
    if (BeginStripDraw(4)) {
        ValVec3* light_dir = GetLightDirection();
        V2 h;
        h.x = light_dir->x;
        h.y = light_dir->z;
        f32 len = sqrt(h.x * h.x + h.y * h.y);
        len = 0.01f > len ? 0.01f : len;
        f32 s = 1.0f / len;
        h.x *= s;
        h.y *= s;
        h.x *= -1.0f;
        h.y *= -1.0f;
        f32 angle = -(f32)atan2(-h.x, h.y);
        V2 p;
        p.x = -181.01926f;
        p.y = 181.01926f;
        Rotate2D(&p, angle);
        AddStripDrawVertex(p.x, 0.0f, p.y, -0.20710647f, -0.20710647f, -1, 0);
        Rotate2D(&p, -1.5707964f);
        AddStripDrawVertex(p.x, 0.0f, p.y, 1.2071065f, -0.20710647f, -1, 0);
        p.x *= -1.0f;
        p.y *= -1.0f;
        AddStripDrawVertex(p.x, 0.0f, p.y, -0.20710647f, 1.2071065f, -1, 1);
        Rotate2D(&p, 1.5707964f);
        AddStripDrawVertex(p.x, 0.0f, p.y, 1.2071065f, 1.2071065f, -1, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

/* Helper name unproven */
static inline void EnvProject(const EFrame* m, const ValVec3& w, ValVec3& d, f32& sx, f32& sy) {
    d.x = w.x - m->pos.x;
    d.y = w.y - m->pos.y;
    d.z = w.z - m->pos.z;
    {
        f32 x = Dot3(d.x, m->x.x, d.y, m->x.y, d.z, m->x.z);
        f32 y = Dot3(d.x, m->y.x, d.y, m->y.y, d.z, m->y.z);
        f32 z = Dot3(d.x, m->z.x, d.y, m->z.y, d.z, m->z.z);
        d.x = x;
        d.y = y;
        d.z = z;
    }
    {
        f32 len = PSVECMag(&d);
        if (0.01f > len) {
            len = 0.01f;
        }
        f32 s = 1.0f / len;
        d.x *= s;
        d.y *= s;
        d.z *= s;
    }
    sx = (256.0f / 3.46f) * d.x / (1.0f + d.y);
    sy = (256.0f / 3.46f) * d.z / (1.0f + d.y);
}

// Terrain silhouette rings around the camera.

void DrawEnvironmentRings(EFrame* m) {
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
            a = 3.1415927f * (i * 2) / 20.0f;
            p.x = 0.0f;
            ValVec3 w;
            p.y = dist;
            Rotate2D(&p, a);
            p.x += m->pos.x;
            f32 z = p.y + m->pos.z;
            p.y = z;
            w.Set(p.x, GetHeightfieldHeight(0, p.x, z), z);
            {
                ValVec3 d;
                EnvProject(m, w, d, sx, sy);
            }
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
            w.y = -200.0f;
            {
                ValVec3 d;
                EnvProject(m, w, d, sx, sy);
            }
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
        }
    }
    EndStripDraw();
    EndTexturedDraw();
}

// Object silhouettes: a camera-facing w x h quad over each of the n points.

void DrawEnvMapTreeBatch(s32 tex, ValVec3* pts, u32 stride, int n, f32 w, f32 h) {
    if (tex != gEnvMapObjectTexture) {
        gEnvMapObjectTexture = tex;
        EndTexturedDraw();
        BeginTexturedDrawWorld(gEnvMapObjectTexture);
        SetGxBlendMode(kBlendNone);
    }
    if (BeginStripDraw(n * 8)) {
        const EFrame* m = &gEnvMapFrame;
        int k;
        int hi;
        int lo;
        for (int i = 0; i < n; i++) {
            ValVec3* tree_pos = (ValVec3*)((u8*)pts + i * stride);
            ValVec3 corner;
            ValVec3 d;
            d.x = tree_pos->x - (&gEnvMapFrame)->pos.x;
            d.y = tree_pos->y - (&gEnvMapFrame)->pos.y;
            d.z = tree_pos->z - (&gEnvMapFrame)->pos.z;
            V2 side;
            side.x = d.z;
            side.y = -d.x;
            f32 len = sqrt(Len2(side.x, side.y));
            if (len > 0.1f) {
                f32 s = 1.0f / len;
                side.x *= s;
                side.y *= s;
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

void DrawEnvMapTrees(const EFrame* cam, const EFrame* m) {
    gEnvMapObjectTexture = -1;
    BeginTexturedDrawWorld(-1);
    gEnvMapFrame = *m;
    ForEachNearbyTree(&cam->pos, DrawEnvMapTreeBatch);
    EndTexturedDraw();
}

void DrawEnvironmentRingsAtPosition(const ValVec3* position, const EFrame* cam, EFrame* m) {
    if (fn_80202BE4() == 0) {
        SetGxAlphaUpdate(1);
        SetDestinationAlpha(90);
        m->pos = *position;
        m->pos.y += 0.5f;
        DrawEnvMapTrees(cam, m);
        DrawEnvironmentRings(m);
        SetDestinationAlpha(0);
    }
}

void RenderEnvMap(const EFrame* cam, const ValVec3* position, int objects) {
    BeginRenderTarget(gEnvMapRenderTarget);
    if (gDrawEnvMapThisFrame) {
        SetRenderToTexture(gEnvMapRenderTarget, 0);
        EFrame view;
        view.pos.x = 0.0f;
        view.pos.y = 128.0f;
        view.pos.z = 0.0f;
        view.x.x = 1.0f;
        view.x.y = 0.0f;
        view.x.z = 0.0f;
        view.y.x = 0.0f;
        view.y.y = 0.0f;
        view.y.z = 1.0f;
        view.z.x = 0.0f;
        view.z.y = -1.0f;
        view.z.z = 0.0f;
        SetRenderCamera(&view);
        SetRenderViewport(0, 0, 0x100, 0x100);
        SetupCameraProjection(1.0f, 512.0f, 1.5707964f);
        SetRenderClearColor(0xFF00FF00);
        ClearRenderScreen(-1);
        EFrame out;
        DrawEnvMapSky(position, cam, &out);
        if (fn_80202BE4() == 0 && objects) {
            DrawEnvironmentRingsAtPosition(position, cam, &out);
        }
        SetRenderToTexture(-1, 0);
    }
    gDrawEnvMapThisFrame = gDrawEnvMapThisFrame == 0;
}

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
    fn_80202BE4();
    gDrawEnvMapThisFrame = 1;
}

void ForgetEnvMapTexture(s32* tex) { ForgetOptionalTexture(tex); }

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
    for (int i = 0; i < gEnvTextures.n; i++) {
        ForgetEnvMapTexture(&gEnvTextures.data[i].tex);
    }
    gEnvTextures.n = 0;
}

void UpdateEnvMaps(const EFrame* cam, const ValVec3* position, int objects) {
    RenderEnvMap(cam, position, objects);
    LoadEnvironmentMapTexture(GetGxTexture(gEnvMapRenderTarget));
    SetGxAmbientMap(GetGxTexture(gAmbientMapTexture));
}

void fn_80203EC0(void) {}

void EndEnvironmentMapCapture(void) {
    if (fn_80202BE4() == 0) {
        EndRenderTarget(gEnvMapRenderTarget);
    }
}

void DrawEnvMapDebug(void) {
    if (gShowEnvMapPreview) {
        DrawEnvMapPreview(gEnvMapRenderTarget);
    }
}

void SetAutogenEnvMap(const char*) {}

}  // extern "C"
