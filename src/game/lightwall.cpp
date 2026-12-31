// Light walls: scrolling camera-facing light strips standing on a list of points, fading out with
// distance from the camera, plus a single fading textured gate between two points.
// Called by: tutorial, zone.
#include "game/common.h"
#include "game/lightwall.h"
#include "game/world.h"
#include "game/tristrip.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/vec3_inl.h"



struct LSeg {
    // Unused default constructor. The gate bar always supplies both endpoints.
    LSeg(void) {}
    // Copies both gate endpoints so raising and extending the bar leaves the caller's points unchanged.
    LSeg(const ValVec3* p, const ValVec3* q) : a(*p), b(*q) {}
    // Measures the leveled span to extend bars shorter than 16 units and to scale the height after any extension.
    f32 Length(void) const { return PSVECDistance(&a, &b); }
    // Unused setter. Copies the two positions into a and b. The gate uses the two-pointer constructor.
    void Set(const ValVec3* p, const ValVec3* q) {
        a = *p;
        b = *q;
    }
    ValVec3 a;
    ValVec3 b;
};



// Draws a 105 high strip standing on each point that is under 225 from the camera, across the camera's right
// direction, scrolling the texture with the world time. Width is 5 * (distance - 25) / 200 (at least 1). The bottom
// edge has alpha 196 * (1 - k^2), k = 2 * distance / 225 - 1, kept between 16 and 196; the top edge has alpha 0 (the
// color without alpha), so the strip fades out upward. With tex2 a second, wider (4 times the width) pass is drawn
// the same way.
void DrawLightWall(const ValVec3* pts, int n, u32 color, s32 tex, s32 tex2) {
    const ValVec3* eye = &GetCameraMatrix()->pos;
    const ValVec3* right = &GetCameraMatrix()->rot.x;
    ValMatrix* cam = GetCameraMatrix();
    BeginTexturedDrawWorld(tex);
    f32 t = fmod(GetWorldTime(), 1.0);
    f32 v0 = 1.0f - t;
    f32 v1 = 1.75f + v0;
    if (BeginStripDraw(n * 4)) {
        u32 rgb = color & 0xFFFFFF;
        for (int i = 0; i < n; i++) {
            const ValVec3* p = &pts[i];
            f32 d = PSVECDistance(p, eye);
            if (d < 225.0f) {
                f32 k = 2.0f * d / 225.0f - 1.0f;
                int a = (int)(196.0f * (1.0f - Sq(k)));
                int alpha = MinI(MaxI(a, 16), 196);
                f32 w = 5.0f * (d - 25.0f) / 200.0f;
                if (1.0f > w) {
                    w = 1.0f;
                }
                u32 c = (alpha << 24) | rgb;
                ValVec3 v;
                f32 s = 0.5f * -w;
                AddScaledVec3(&v, *p, *right, s);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v0, c, 0);
                v.AddScaled(*right, w);
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v0, c, 0);
                v.y += 105.0f;
                AddScaledVec3(&v, v, *right, -w);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v1, color & 0xFFFFFF, 1);
                v.AddScaled(*right, w);
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v1, color & 0xFFFFFF, 1);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
    // Shift the wider pass by 0.1 along camera Z, carrying the offset through all four vertices
    if (tex2) {
        BeginTexturedDrawWorld(tex2);
        BeginStripDraw(n * 4);
        for (int i = 0; i < n; pts++, i++) {
            f32 d = PSVECDistance(pts, eye);
            if (d < 225.0f) {
                f32 k = 2.0f * d / 225.0f - 1.0f;
                int a = (int)(196.0f * (1.0f - Sq(k)));
                int alpha = MinI(MaxI(a, 16), 196);
                f32 w = 5.0f * (d - 25.0f) / 200.0f;
                if (1.0f > w) {
                    w = 1.0f;
                }
                u32 c = (alpha << 24) | (color & 0xFFFFFF);
                ValVec3 v;
                f32 s = 2.0f * -w;
                AddScaledVec3(&v, *pts, *right, s);
                AddScaledVec3(&v, v, cam->rot.z, 0.1f);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v0, c, 0);
                s = 4.0f * w;
                v.AddScaled(*right, s);
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v0, c, 0);
                v.y += 105.0f;
                AddScaledVec3(&v, v, *right, 4.0f * -w);
                AddStripDrawVertex(v.x, v.y, v.z, 0.0f, v1, color & 0xFFFFFF, 1);
                s = 4.0f * w;
                v.AddScaled(*right, s);
                AddStripDrawVertex(v.x, v.y, v.z, 1.0f, v1, color & 0xFFFFFF, 1);
            }
        }
        EndStripDraw();
        EndTexturedDraw();
    }
}

// Draws a bar between the two points, 10 above the higher one and lengthened to at least 16 long. The bar stands up
// from the line by (v1 - v0) * length / 216 and uses the texture region (u0, v0) to (u1, v1), each divided by 256.
// The alpha is (0 to 200 as fade goes from 0 to 0.5) with its low 4 bits forced on (the colour constant has seven
// F's), so 15 to 207.
void DrawGateBarSegment(const ValVec3* from, const ValVec3* to, s32 tex, f32 fade, int u0, int v0, int u1, int v1) {
    LSeg seg(from, to);
    f32 top = MaxF(seg.a.y, seg.b.y);
    seg.b.y = 10.0f + top;
    seg.a.y = seg.b.y;
    f32 len = 16.0f;
    if (PSVECSquareDistance(&seg.a, &seg.b) < len * len) {
        len -= seg.Length();
        ValVec3 dir;
        SubtractVec3(&dir, seg.a, seg.b);
        PSVECNormalize(&dir, &dir);
        AddScaledVec3(&seg.a, seg.a, dir, len / 2);
        AddScaledVec3(&seg.b, seg.b, dir, -len / 2);
    }
    int alpha = (int)LerpRange(0.0f, 0.5f, 0.0f, 200.0f, fade);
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
