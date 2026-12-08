// Cloud/environment map (0x80202BE4-0x80203FE0): a 256x256 render target redrawn every other frame with
// the "imap%d.tex" sky band chosen (and blended) by the camera's elevation, a rotated fan of the
// "cenvmap.tex"/"shwenv.tex" texture, and, in mode 2, the surrounding terrain silhouette and objects
// projected onto the same hemisphere map. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/blendpair.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"

// EVec3: valvec3.h's ValVec3.
struct EVec2 {
    f32 x, y;
};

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
double asin(double x);
double atan2(double y, double x);
double cos(double x);
double sin(double x);
double sqrt(double x);
int ResourceExists(const char* name);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
f32 fn_801DCF48(int a, f32 x, f32 z);                          // terrain height
void fn_802BE07C(const ValVec3* pos, void (*cb)(s32, ValVec3*, u32, int, f32, f32));
void SetRenderCamera(const EFrame* cam);
void SetRenderClearColor(u32 color);
void SetRenderViewport(int x, int y, int w, int h);
void ClearRenderScreen(int a);
void BeginTexturedDrawWithMatrix(s32 tex, const EFrame* m);
void BeginTexturedDrawWorld(s32 tex);
void Begin2DDraw(s32 tex);
void EndTexturedDraw(void);
void fn_802C8DB8(EVtx* v, int nv, const u16* idx, int ni);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int a);
void EndStripDraw(void);
void fn_802C9294(s32 rt, int a);
void SetupCameraProjection(f32 a, f32 b, f32 c);
ValVec3* GetLightDirection(void);
void* GetGxTexture(s32 tex);
s32 LoadTextureByName(const char* name, int a);
void gxForgetTexture(s32 tex);
void SetTextureName(s32 tex, const char* name);
void SetTexturePriorities(s32 tex, int a, int b);
s32 CreateRenderTargetTexture(int w, int h, int a, int b);
void DestroyTextureEntry(s32 rt);
void fn_802CB274(s32 rt);
void fn_802CB288(s32 rt);
void fn_802D050C(void* tex);
void fn_802D3050(int a);
void SetDestinationAlpha(int a);
void fn_802D30DC(void* tex);
void fn_802D3ECC(u16 a);
void LoadEnvironmentMapTexture(void* tex);
void BlendTextures(void* dst, void* a, void* b, f32 t);
}

ModuleTag lbl_8055ECE8;
static const u16 lbl_8055ECF0 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055ECF2 = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055ECF4 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
u32 lbl_8055ECF8 = ARGB(0xFF, 0xFF, 0, 0);
s32 gEnvMapRenderTarget;  // render target
s32 gCarEnvMapTexture;  // cenvmap.tex / shwenv.tex
s32 gAmbientMapTexture;  // ambmap.tex
bool lbl_8055ED08;  // draw this frame
s32 gImapTexture;  // imap.tex (blend target)
u8 lbl_8055ED10;
s32 lbl_8055ED14;  // mode
u8 lbl_8055ED18;
s32 lbl_8055ED1C;  // current object texture

TFixed<EnvTex, 64> gEnvTextures;
EFrame lbl_80488B88;


// Horizontal part of v, scaled.
static inline void Flatten(ValVec3* o, const ValVec3* v, f32 k) {
    o->x = v->x * k;
    o->z = v->z * k;
    o->y = 0.0f;
}

static inline void Rotate(EVec2* p, f32 a) {
    f32 x = p->x;
    f32 c = cos(a);
    f32 s = sin(a);
    p->x = p->x * c - p->y * s;
    p->y = x * s + p->y * c;
}

extern "C" {

int fn_80202BE4(void) { return lbl_8055ED14 != 2; }

void DrawEnvMapPreview(s32 rt) {
    s32 tex[2] = {-1, rt};
    u32 colors[2] = {0, 0xFFFFFFFF};
    for (u32 i = 0; i < 2; i++) {
        Begin2DDraw(tex[i]);
        u16 idx[6] = {0, 1, 2, 1, 2, 3};
        EVtx v[4];
        v[0].x = 50.0f;
        v[0].y = 50.0f;
        v[0].z = 0.0f;
        v[1].x = 306.0f;
        v[1].y = 50.0f;
        v[1].z = 0.0f;
        v[2].x = 50.0f;
        v[2].y = 306.0f;
        v[2].z = 0.0f;
        v[3].x = 306.0f;
        v[3].y = 306.0f;
        v[3].z = 0.0f;
        v[2].u = 0.0f;
        v[0].u = 0.0f;
        v[3].u = 1.0f;
        v[1].u = 1.0f;
        v[1].v = 0.0f;
        v[0].v = 0.0f;
        v[3].v = 1.0f;
        v[2].v = 1.0f;
        u32 c = colors[i];
        v[3].color = c;
        v[2].color = c;
        v[1].color = c;
        v[0].color = c;
        fn_802C8DB8(v, 4, idx, 6);
        EndTexturedDraw();
    }
}

// Picks (and blends) the sky band for a view direction.
}
template <class O> static inline void TMulEq(O* o, f32 k) { o->x *= k; o->y *= k; o->z *= k; }  /* Helper name unproven */
extern "C" {
void SelectSkyTextureByElevation(ValVec3 dir) {
    f32 m = PSVECMag((const Vec*)&dir);
    m = m > 0.001f ? m : 0.001f;
    f32 s = 1.0f / m;
    TMulEq(&dir, s);
    f32 y = -dir.y;
    f32 elev = 180.0f * (f32)asin(0.0f > y ? 0.0f : y) / 3.1415927f;
    void* result = 0;
    EnvTex* e = gEnvTextures.data + 1;
    for (int i = 1; i < gEnvTextures.n; e++, i++) {
        if (e->idx > elev) {
            EnvTex* b = &gEnvTextures.data[i];
            EnvTex* a = &gEnvTextures.data[i - 1];
            f32 t = InvLerp(a->idx, b->idx, elev);
            t = 1.0f < t ? 1.0f : t;
            t = t > 0.0f ? t : 0.0f;
            t = Lerp(0.0f, 1.0f, t);
            void* tb = GetGxTexture(b->tex);
            void* ta = GetGxTexture(a->tex);
            BlendTextures(GetGxTexture(gImapTexture), ta, tb, t);
            result = GetGxTexture(gImapTexture);
            break;
        }
    }
    if (!result) {
        int last = gEnvTextures.n - 1;
        result = GetGxTexture(gEnvTextures.data[last].tex);
    }
    fn_802D30DC(result);
}

/* Helper name unproven */
static inline ValVec3 MakeVec3(f32 x, f32 y, f32 z) {
    ValVec3 r;
    r.x = x;
    r.y = y;
    r.z = z;
    return r;
}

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
        f32 len = PSVECMag((const Vec*)&m.z);
        len = 0.001f > len ? 0.001f : len;
        m.z.x *= (1.0f / len);
        m.z.y *= (1.0f / len);
        m.z.z *= (1.0f / len);
        m.y.x = 0.0f;
        m.y.y = 1.0f;
        m.y.z = 0.0f;
        SelectSkyTextureByElevation(d);
        PSVECCrossProduct((const Vec*)&m.y, (const Vec*)&m.z, (Vec*)&m.x);
        BeginTexturedDrawWithMatrix(gCarEnvMapTexture, &m);
        *out = m;
        out->x.x *= -1.0f;
        out->x.y *= -1.0f;
        out->x.z *= -1.0f;
    } else {
        SelectSkyTextureByElevation(MakeVec3(0.0f, 0.0f, 1.0f));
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
        ValVec3* c = GetLightDirection();
        EVec2 h;
        h.x = c->x;
        h.y = c->z;
        f32 len = sqrt(h.x * h.x + h.y * h.y);
        len = 0.01f > len ? 0.01f : len;
        f32 s = 1.0f / len;
        h.x *= s;
        h.y *= s;
        h.x *= -1.0f;
        h.y *= -1.0f;
        f32 a = -(f32)atan2(-h.x, h.y);
        EVec2 p;
        p.x = -181.01926f;
        p.y = 181.01926f;
        Rotate(&p, a);
        AddStripDrawVertex(p.x, 0.0f, p.y, -0.20710647f, -0.20710647f, -1, 0);
        Rotate(&p, -1.5707963705062866);
        AddStripDrawVertex(p.x, 0.0f, p.y, 1.2071065f, -0.20710647f, -1, 0);
        p.x *= -1.0f;
        p.y *= -1.0f;
        AddStripDrawVertex(p.x, 0.0f, p.y, -0.20710647f, 1.2071065f, -1, 1);
        Rotate(&p, 1.5707963705062866);
        AddStripDrawVertex(p.x, 0.0f, p.y, 1.2071065f, 1.2071065f, -1, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

#define ENV_PROJECT(m, w, d, sx, sy)                                      d.x = (w).x - (m)->pos.x;                                             d.y = (w).y - (m)->pos.y;                                             d.z = (w).z - (m)->pos.z;                                             {                                                                         f32 x = Dot3(d.x, (m)->x.x, d.y, (m)->x.y, d.z, (m)->x.z);             f32 y = Dot3(d.x, (m)->y.x, d.y, (m)->y.y, d.z, (m)->y.z);             f32 z = Dot3(d.x, (m)->z.x, d.y, (m)->z.y, d.z, (m)->z.z);             d.x = x;                                                              d.y = y;                                                              d.z = z;                                                          }                                                                     {                                                                         f32 len = PSVECMag((const Vec*)&d);                                               if (0.01f > len) {                                                        len = 0.01f;                                                      }                                                                     f32 s = 1.0f / len;                                                   d.x *= s;                                                             d.y *= s;                                                             d.z *= s;                                                         }                                                                     sx = 73.98844f * d.x / (1.0f + d.y);                                  sy = 73.98844f * d.z / (1.0f + d.y);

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
            EVec2 p;
            f32 sx, sy;
            a = 3.1415927f * (i * 2) / 20.0f;
            p.x = 0.0f;
            ValVec3 w;
            p.y = dist;
            Rotate(&p, a);
            p.x += m->pos.x;
            f32 z = p.y + m->pos.z;
            p.y = z;
            w.Set(p.x, fn_801DCF48(0, p.x, z), z);
            {
                ValVec3 d;
                ENV_PROJECT(m, w, d, sx, sy);
            }
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
            w.y = -200.0f;
            {
                ValVec3 d;
                ENV_PROJECT(m, w, d, sx, sy);
            }
            AddStripDrawVertex(sx, 0.0f, sy, 0.0f, 0.0f, 0xFF000000, 1);
        }
    }
    EndStripDraw();
    EndTexturedDraw();
}

// Object silhouettes: a camera-facing w x h quad over each of the n points.
// Helper name unproven: ENV_PROJECT as an inline that reads the frame as twelve floats (the target addresses the
// global frame through one register, with no folded offset-0 load).
static inline void EnvProject(const EFrame* m, const ValVec3& w, ValVec3& d, f32& sx, f32& sy) {
    const f32* f = (const f32*)m;
    d.x = w.x - f[9];
    d.y = w.y - f[10];
    d.z = w.z - f[11];
    {
    f32 x = Dot3(d.x, f[0], d.y, f[1], d.z, f[2]);
    f32 y = Dot3(d.x, f[3], d.y, f[4], d.z, f[5]);
    f32 z = Dot3(d.x, f[6], d.y, f[7], d.z, f[8]);
    d.x = x;
    d.y = y;
    d.z = z;
    }
    {
    f32 len = PSVECMag((const Vec*)&d);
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
static inline f32 SideLen(f32 x, f32 y) { return sqrt(x * x + y * y); }

void DrawEnvMapTreeBatch(s32 tex, ValVec3* pts, u32 stride, int n, f32 w, f32 h) {
    if (tex != lbl_8055ED1C) {
        lbl_8055ED1C = tex;
        EndTexturedDraw();
        BeginTexturedDrawWorld(lbl_8055ED1C);
        fn_802D3ECC(lbl_8055ECF0);
    }
    if (BeginStripDraw(n * 8)) {
        const EFrame* m = &lbl_80488B88;
        int k;
        int hi;
        int lo;
        for (int i = 0; i < n; i++) {
            ValVec3* p = (ValVec3*)((u8*)pts + i * stride);
            ValVec3 q;
            ValVec3 d;
            d.x = p->x - (&lbl_80488B88)->pos.x;
            d.y = p->y - (&lbl_80488B88)->pos.y;
            d.z = p->z - (&lbl_80488B88)->pos.z;
            EVec2 side;
            side.x = d.z;
            side.y = -d.x;
            f32 len = SideLen(side.x, side.y);
            if (len > 0.1f) {
                f32 s = 1.0f / len;
                side.x *= s;
                side.y *= s;
                for (k = 0; k < 4; k++) {
                    q = *p;
                    f32 sx, sy;
                    lo = k & 1;
                    if (lo) {
                        q.x += side.x * w;
                        q.z += side.y * w;
                    } else {
                        q.x -= side.x * w;
                        q.z -= side.y * w;
                    }
                    hi = k & 2;
                    if (hi) {
                        q.y += h;
                    }
                    ValVec3 e;
                    EnvProject(m, q, e, sx, sy);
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
    lbl_8055ED1C = -1;
    BeginTexturedDrawWorld(-1);
    lbl_80488B88 = *m;
    fn_802BE07C(&cam->pos, DrawEnvMapTreeBatch);
    EndTexturedDraw();
}

void DrawEnvironmentRingsAtPosition(const ValVec3* v, const EFrame* cam, EFrame* m) {
    if (fn_80202BE4() == 0) {
        fn_802D3050(1);
        SetDestinationAlpha(90);
        m->pos = *v;
        m->pos.y += 0.5f;
        DrawEnvMapTrees(cam, m);
        DrawEnvironmentRings(m);
        SetDestinationAlpha(0);
    }
}

void RenderEnvMap(const EFrame* cam, const ValVec3* v, int objects) {
    fn_802CB274(gEnvMapRenderTarget);
    if (lbl_8055ED08) {
        fn_802C9294(gEnvMapRenderTarget, 0);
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
        DrawEnvMapSky(v, cam, &out);
        if (fn_80202BE4() == 0 && objects) {
            DrawEnvironmentRingsAtPosition(v, cam, &out);
        }
        fn_802C9294(-1, 0);
    }
    lbl_8055ED08 = lbl_8055ED08 == 0;
}

void LoadEnvironmentMaps(int mode) {
    char buf[32];
    lbl_8055ED14 = mode;
    lbl_8055ED18 = 1;
    const char* name = "cenvmap.tex";
    const char* tn = name;
    if (mode == 1) {
        tn = "shwenv.tex";
    }
    gCarEnvMapTexture = LoadTextureByName(tn, 0);
    gAmbientMapTexture = LoadTextureByName("ambmap.tex", 0);
    gImapTexture = LoadTextureByName("imap.tex", 0);
    for (int i = 0; i < 90; i++) {
        SafeSprintf(buf, 32, "imap%d.tex", i);
        if (ResourceExists(buf)) {
            EnvTex e;
            e.tex = LoadTextureByName(buf, 0);
            e.idx = i;
            gEnvTextures.Push(e);
        }
    }
    gEnvMapRenderTarget = CreateRenderTargetTexture(0x100, 0x100, 0, 1);
    SetTextureName(gEnvMapRenderTarget, name);
    SetTextureName(gCarEnvMapTexture, "bad*name.tex");
    SetTexturePriorities(gEnvMapRenderTarget, 6, 0x50);
    fn_80202BE4();
    lbl_8055ED08 = 1;
}

void ForgetEnvMapTexture(s32* tex) {
    if (*tex != -2) {
        gxForgetTexture(*tex);
        *tex = -2;
    }
}

void FreeEnvMaps(void) {
    lbl_8055ED18 = 0;
    if (gEnvMapRenderTarget != -2) {
        DestroyTextureEntry(gEnvMapRenderTarget);
        gEnvMapRenderTarget = -2;
    }
    ForgetEnvMapTexture(&gCarEnvMapTexture);
    ForgetEnvMapTexture(&gAmbientMapTexture);
    ForgetEnvMapTexture(&gImapTexture);
    fn_802D050C(0);
    fn_802D30DC(0);
    for (int i = 0; i < gEnvTextures.n; i++) {
        ForgetEnvMapTexture(&gEnvTextures.data[i].tex);
    }
    gEnvTextures.n = 0;
}

void UpdateEnvMaps(const EFrame* cam, const ValVec3* v, int objects) {
    RenderEnvMap(cam, v, objects);
    LoadEnvironmentMapTexture(GetGxTexture(gEnvMapRenderTarget));
    fn_802D050C(GetGxTexture(gAmbientMapTexture));
}

void fn_80203EC0(void) {}

void fn_80203EC4(void) {
    if (fn_80202BE4() == 0) {
        fn_802CB288(gEnvMapRenderTarget);
    }
}

void fn_80203EF4(void) {
    if (lbl_8055ED10) {
        DrawEnvMapPreview(gEnvMapRenderTarget);
    }
}

void fn_80203F0C(const char*) {}

}  // extern "C"
