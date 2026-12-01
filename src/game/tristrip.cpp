// Triangle strip batcher (0x801E4E44-0x801E592C): a 60-vertex / 174-index buffer flushed to the GPU
// when full, used for plain strips, two-sided skid quads and Hermite-spline skid ribbons (fading
// with alpha along the curve). Names are guesses apart from the string.
#include "game/mathutil.h"
#include "game/common.h"
#include "game/tvtx.h"

struct SkidQuad {
    ValVec3 dir;  // offset 0x0
    f32 half;   // offset 0xC
};

// The spline ribbon: the previous edge points, tangent and alpha.
struct SkidSpline {
    ValVec3 p0;     // offset 0x0
    ValVec3 p1;     // offset 0xC
    ValVec3 tan;    // offset 0x18
    f32 alpha;    // offset 0x24
    s32 count;    // offset 0x28
    s32 max;      // offset 0x2C
    s32 subdiv;   // offset 0x30
    f32 scale;    // offset 0x34
};

extern "C" {
void fn_802D68C4(TVtx* v, int nv, const u16* idx, int ni);
f32 fn_802C88D4(const SkidSpline* s);
void fn_802E317C(const char* fmt, ...);
}

ModuleTag lbl_8055EAA0;
s32 lbl_8055EAA8;  // vertices
s32 lbl_8055EAAC;  // indices
s32 lbl_8055EAB0;  // mode

TVtx lbl_80487578[60];
u16 lbl_80487B18[174];
SkidQuad lbl_80487C78;
SkidSpline lbl_80487C88;

static inline void AddTri(int n) {
    if (n > 2) {
        lbl_80487B18[lbl_8055EAAC++] = n - 3;
        lbl_80487B18[lbl_8055EAAC++] = n - 2;
        lbl_80487B18[lbl_8055EAAC++] = n - 1;
    }
}

static inline int AlphaByte(f32 a) {
    int v = (int)(255.0f * a);
    v = v > 0 ? v : 0;
    int c = 0xFF;
    c = v < 0xFF ? v : c;
    return c;
}

extern "C" {

void fn_801E4E44(void) {
    if (lbl_8055EAA8 > 2) {
        if (lbl_8055EAAC > 2) {
            fn_802D68C4(lbl_80487578, lbl_8055EAA8, lbl_80487B18, lbl_8055EAAC);
        }
        lbl_80487578[0] = lbl_80487578[lbl_8055EAA8 - 2];
        lbl_80487578[1] = lbl_80487578[lbl_8055EAA8 - 1];
        lbl_8055EAA8 = 2;
        lbl_8055EAAC = 0;
    }
}

int fn_801E4F20(int) {
    lbl_8055EAA8 = 0;
    lbl_8055EAAC = 0;
    lbl_8055EAB0 = 1;
    return 1;
}

int fn_801E4F3C(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip) {
    TVtx* p = &lbl_80487578[lbl_8055EAA8];
    p->pos.x = x;
    p->pos.y = y;
    p->pos.z = z;
    p->u = u;
    p->v = v;
    lbl_8055EAA8++;
    p->color = color;
    if (strip) {
        AddTri(lbl_8055EAA8);
    }
    if (lbl_8055EAA8 == 60 || lbl_8055EAAC == 174) {
        fn_801E4E44();
    }
    return 0;
}

void fn_801E4FF4(void) {
    fn_801E4E44();
    lbl_8055EAB0 = 0;
}

int fn_801E501C(int unused, const ValVec3* dir, f32 width, u8 alpha) {
    lbl_8055EAA8 = 0;
    lbl_8055EAAC = 0;
    u32 color = (alpha << 24) | 0xFFFFFF;
    for (int i = 0; i < 60; i++) {
        lbl_80487578[i].color = color;
    }
    lbl_80487C78.dir = *dir;
    lbl_80487C78.half = 0.5f * width;
    lbl_8055EAB0 = 2;
    return 1;
}

void fn_801E5174(f32 x, f32 y, f32 z) {
    if (lbl_8055EAA8 + 4 > 60 || lbl_8055EAAC + 6 > 174) {
        fn_801E4E44();
    }
    SkidQuad* q = &lbl_80487C78;
    int n = lbl_8055EAA8;
    TVtx* v0 = &lbl_80487578[n];
    TVtx* v1 = &lbl_80487578[n + 1];
    TVtx* v2 = &lbl_80487578[n + 2];
    TVtx* v3 = &lbl_80487578[n + 3];
    v0->pos.Set(x - q->half, y, z);
    v1->pos.x = x + q->half;
    v1->pos.y = y;
    v1->pos.z = z;
    v2->pos.x = v0->pos.x + q->dir.x;
    v2->pos.y = v0->pos.y + q->dir.y;
    v2->pos.z = v0->pos.z + q->dir.z;
    v3->pos.x = v1->pos.x + q->dir.x;
    v3->pos.y = v1->pos.y + q->dir.y;
    v3->pos.z = v1->pos.z + q->dir.z;
    v2->u = 0.0f;
    v0->u = 0.0f;
    v3->u = 1.0f;
    v1->u = 1.0f;
    v1->v = 1.0f;
    v0->v = 1.0f;
    v3->v = 0.0f;
    v2->v = 0.0f;
    lbl_8055EAA8 = n + 3;
    AddTri(lbl_8055EAA8);
    lbl_8055EAA8++;
    AddTri(lbl_8055EAA8);
}

void fn_801E5348(void) {
    fn_801E4E44();
    lbl_8055EAB0 = 0;
}

int fn_801E5370(int max, int subdiv, f32 scale) {
    SkidSpline* s = &lbl_80487C88;
    lbl_8055EAA8 = 0;
    s->max = max;
    lbl_8055EAAC = 0;
    s->count = 0;
    s->subdiv = subdiv + 1;
    s->scale = scale;
    lbl_8055EAB0 = 3;
    return 1;
}

// Adds a ribbon edge (p - side, p + side) with tangent tan; when drawing, the span from the previous
// edge is tessellated with a Hermite curve.
/* Helper name and ownership unproven: read a computed ribbon coordinate. */
static inline f32 RibbonCoordinateValue(const f32& value) { return value; }

/* Helper name unproven. */
static inline f64 SumD(f32 a, f32 b) { return a + b; }

/* Helper name unproven: difference of two products. */
static inline f32 MulSub(f32 a, f32 b, f32 c, f32 d) { return a * b - c * d; }

/* Helper name unproven: Hermite tangent term m0*h2 + m1*h4 (m0 read through a reference). */
static inline f32 HermiteTanR(const f32& m0, f32 t3, f32 t2, f32 t, f32 m1) { return m0 * (t3 - 2.0f * t2 + t) + m1 * (t3 - t2); }

void fn_801E53A8(const ValVec3* p, const ValVec3* tan, const ValVec3* side, int draw, f32 alpha) {
    if (lbl_80487C88.count >= lbl_80487C88.max) {
        fn_802E317C("tristrip: exceeded skid vert limit");
    }
    ValVec3 a;
    ValVec3 b;
    a.x = p->x - side->x;
    a.y = p->y - side->y;
    a.z = p->z - side->z;
    b.x = p->x + side->x;
    b.y = p->y + side->y;
    b.z = p->z + side->z;
    if (lbl_80487C88.count > 0 && draw) {
        f32 len = fn_802C88D4(&lbl_80487C88);
        int n = lbl_80487C88.subdiv;
        int m = (int)((f32)n - len * lbl_80487C88.scale);
        int k = m > 1 ? m : 1;
        if (k < n) {
            n = k;
        }
        f32 step = 1.0f / (f32)n;
        if (lbl_8055EAA8 + n * 2 + 2 > 60 || lbl_8055EAAC + n * 6 > 174) {
            fn_801E4E44();
        }
        u32 c0 = (AlphaByte(lbl_80487C88.alpha) << 24) | 0xFFFFFF;
        int i;
        TVtx* v = &lbl_80487578[lbl_8055EAA8];
        v->pos.x = lbl_80487C88.p0.x;
        v->pos.y = lbl_80487C88.p0.y;
        v->pos.z = lbl_80487C88.p0.z;
        v->u = 0.0f;
        v->v = 0.0f;
        v->color = c0;
        lbl_8055EAA8++;
        v = &lbl_80487578[lbl_8055EAA8];
        v->pos.Set(lbl_80487C88.p1.x, lbl_80487C88.p1.y, lbl_80487C88.p1.z);
        v->color = c0;
        lbl_8055EAA8++;
        v->u = 1.0f;
        v->v = 0.0f;
        for (i = 1; i <= n; i++) {
            f32 t = (f32)i * step;
            f32 t2 = t * t;
            f32 t3 = Mul(t2, t);
            u32 c = (AlphaByte(Lerp(lbl_80487C88.alpha, alpha, t)) << 24) | 0xFFFFFF;
            ValVec3 tp;
            tp.x = HermiteTanR(lbl_80487C88.tan.x, t3, t2, t, tan->x);
            tp.y = Mul(lbl_80487C88.tan.y, t3 - 2.0f * t2 + t) + tan->y * (t3 - t2);
            tp.z = lbl_80487C88.tan.z * (t3 - 2.0f * t2 + t) + tan->z * (t3 - t2);
            v = &lbl_80487578[lbl_8055EAA8++];
            v->pos.x = tp.x + lbl_80487C88.p0.x * (1.0f + (Mul(2.0f, t3) - 3.0f * t2)) + (-2.0f * t3 + 3.0f * t2) * a.x;
            v->pos.y = tp.y + lbl_80487C88.p0.y * (1.0f + (Mul(2.0f, t3) - 3.0f * t2));
            v->u = 0.0f;
            v->pos.z = tp.z + lbl_80487C88.p0.z * (1.0f + (Mul(2.0f, t3) - 3.0f * t2));
            f32* w = &v->pos.y;
            w[0] += a.y * (-2.0f * t3 + 3.0f * t2);
            w[1] += a.z * (-2.0f * t3 + 3.0f * t2);
            v->v = t;
            v->color = c;
            AddTri(lbl_8055EAA8);
            f32 h1 = 1.0f + MulSub(2.0f, t3, 3.0f, t2);
            f32 h3 = -2.0f * t3 + 3.0f * t2;
            v = &lbl_80487578[lbl_8055EAA8++];
            v->pos.x = tp.x + lbl_80487C88.p1.x * h1 + b.x * h3;
            v->pos.y = tp.y + Mul(lbl_80487C88.p1.y, h1) + b.y * h3;
            f32 zv = lbl_80487C88.p1.z;
            v->pos.z = tp.z + zv * h1 + b.z * h3;
            v->u = 1.0f;
            v->v = t;
            v->color = c;
            AddTri(lbl_8055EAA8);
        }
    }
    lbl_80487C88.p0 = a;
    lbl_80487C88.p1 = b;
    lbl_80487C88.tan = *tan;
    lbl_80487C88.alpha = alpha;
    lbl_80487C88.count++;
}

void fn_801E58FC(void) {
    fn_801E4E44();
    lbl_8055EAB0 = 0;
}

}  // extern "C"
