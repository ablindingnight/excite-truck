// Light walls (0x802A96E8-0x802A9F30): scrolling camera-facing light strips standing on a list of points,
// fading out with distance from the camera, plus a single fading textured gate between two points. Names
// are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/tscale.h"

extern "C" {
double fmod(double x, double y);
f32 GetWorldTime(void);  // time
void BeginTexturedDrawWorld(s32 tex);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
void EndTexturedDraw(void);
void BeginTriStrip(int n);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int back);
void EndTriStrip(void);
}

// LVec: valvec3.h's ValVec3.
struct LCam {
    ValVec3 right;  // offset 0x0
    ValVec3 up;     // offset 0xC
    ValVec3 fwd;    // offset 0x18
    ValVec3 pos;    // offset 0x24
};

extern "C" LCam* GetCameraMatrix(void);

struct LSeg {
    LSeg(void) {}
    LSeg(const ValVec3* p, const ValVec3* q) : a(*p), b(*q) {}
    f32 Length(void) const { return PSVECDistance((const Vec*)&a, (const Vec*)&b); } /* Helper name unproven */
    void Set(const ValVec3* p, const ValVec3* q) {
        a = *p;
        b = *q;
    }
    ValVec3 a;
    ValVec3 b;
};


static inline void LAddScaled2(ValVec3* v, const ValVec3* d, f32 k) {
    v->x = v->x + k * d->x;
    v->y = v->y + k * d->y;
    v->z = v->z + k * d->z;
}
static inline void LAddScaled3(ValVec3* v, const ValVec3* d, f32 a, f32 b) {
    f32 k = a * b;
    v->x += d->x * k;
    v->y += d->y * k;
    v->z += d->z * k;
}

static inline f32 LScaleH(int n, f32 k) { return n * k / 72.0f; }


extern "C" {

void DrawLightWall(const ValVec3* pts, int n, u32 color, s32 tex, s32 tex2) {
    const ValVec3* eye = &GetCameraMatrix()->pos;
    const ValVec3* right = &GetCameraMatrix()->right;
    LCam* cam = GetCameraMatrix();
    BeginTexturedDrawWorld(tex);
    f32 t = fmod(GetWorldTime(), 1.0);
    f32 v0 = 1.0f - t;
    f32 v1 = 1.75f + v0;
    if (BeginStripDraw(n * 4)) {
        u32 rgb = color & 0xFFFFFF;
        for (int i = 0; i < n; i++) {
            const ValVec3* p = &pts[i];
            f32 d = PSVECDistance((const Vec*)p, (const Vec*)eye);
            if (d < 225.0f) {
                f32 k = 2.0f * d / 225.0f - 1.0f;
                int a = (int)(196.0f * (1.0f - k * k));
                int lo = 16;
                if (a > 16) {
                    lo = a;
                }
                int alpha = 196;
                if (lo < 196) {
                    alpha = lo;
                }
                f32 w = 5.0f * (d - 25.0f) / 200.0f;
                if (1.0f > w) {
                    w = 1.0f;
                }
                u32 c = (alpha << 24) | rgb;
                ValVec3 v;
                f32 s = 0.5f * -w;
                v.x = p->x + right->x * s;
                v.y = p->y + right->y * s;
                v.z = p->z + right->z * s;
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v0, c, 0);
                v.x += right->x * w;
                v.y += right->y * w;
                v.z += right->z * w;
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v0, c, 0);
                v.y += 105.0f;
                TAddSTo(&v, right, -w);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v1, color & 0xFFFFFF, 1);
                v.x += right->x * w;
                v.y += right->y * w;
                v.z += right->z * w;
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v1, color & 0xFFFFFF, 1);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
    if (tex2) {
        BeginTexturedDrawWorld(tex2);
        BeginStripDraw(n * 4);
        for (int i = 0; i < n; pts++, i++) {
            f32 d = PSVECDistance((const Vec*)pts, (const Vec*)eye);
            if (d < 225.0f) {
                f32 k = 2.0f * d / 225.0f - 1.0f;
                int a = (int)(196.0f * (1.0f - k * k));
                int lo = 16;
                if (a > 16) {
                    lo = a;
                }
                int alpha = 196;
                if (lo < 196) {
                    alpha = lo;
                }
                f32 w = 5.0f * (d - 25.0f) / 200.0f;
                if (1.0f > w) {
                    w = 1.0f;
                }
                u32 c = (alpha << 24) | (color & 0xFFFFFF);
                ValVec3 v;
                f32 s = 2.0f * -w;
                v.x = pts->x + right->x * s;
                v.y = pts->y + right->y * s;
                v.z = pts->z + right->z * s;
                TAddSTo(&v, &cam->fwd, 0.1f);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v0, c, 0);
                s = 4.0f * w;
                v.x += right->x * s;
                v.y += right->y * s;
                v.z += right->z * s;
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v0, c, 0);
                v.y += 105.0f;
                TAddSTo(&v, right, 4.0f * -w);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v1, color & 0xFFFFFF, 1);
                s = 4.0f * w;
                v.x += right->x * s;
                v.y += right->y * s;
                v.z += right->z * s;
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v1, color & 0xFFFFFF, 1);
            }
        }
        EndStripDraw();
        EndTexturedDraw();
    }
}

void DrawGateBarSegment(const ValVec3* from, const ValVec3* to, s32 tex, f32 fade, int u0, int v0, int u1, int v1) {
    LSeg seg(from, to);
    f32 top = seg.a.y > seg.b.y ? seg.a.y : seg.b.y;
    seg.b.y = 10.0f + top;
    seg.a.y = seg.b.y;
    f32 len = 16.0f;
    if (PSVECSquareDistance((const Vec*)&seg.a, (const Vec*)&seg.b) < len * len) {
        len -= seg.Length();
        ValVec3 dir;
        dir.x = seg.a.x - seg.b.x;
        dir.y = seg.a.y - seg.b.y;
        dir.z = seg.a.z - seg.b.z;
        PSVECNormalize((const Vec*)&dir, (Vec*)&dir);
        TAddSTo(&seg.a, &dir, len / 2);
        TAddSTo(&seg.b, &dir, -len / 2);
    }
    f32 m = MaxF(MinF(1.0f, InvLerp(0.0f, 0.5f, fade)), 0.0f);
    int alpha = (int)Lerp(0.0f, 200.0f, m);
    u32 c = (alpha << 24) | 0xFFFFFFF;
    f32 fu0 = u0 / 256.0f;
    f32 fu1 = u1 / 256.0f;
    f32 fv0 = v0 / 256.0f;
    f32 fv1 = v1 / 256.0f;
    f32 h = (v1 - v0) * (seg.Length() / 3.0f) / 72.0f;
    BeginTexturedDrawWorld(tex);
    BeginTriStrip(4);
    AddStripVertex(seg.a.x, seg.a.y, seg.a.z, fu0, fv1, c, 0);
    AddStripVertex(seg.b.x, seg.b.y, seg.b.z, fu1, fv1, c, 0);
    AddStripVertex(seg.a.x, seg.a.y + h, seg.a.z, fu0, fv0, c, 1);
    AddStripVertex(seg.b.x, seg.b.y + h, seg.b.z, fu1, fv0, c, 1);
    EndTriStrip();
    EndTexturedDraw();
}

}  // extern "C"
