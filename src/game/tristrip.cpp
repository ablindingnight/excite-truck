// Builds triangles for effects in Excite Race, Challenge, Versus, Tutorial and replays. Plain strips,
// rain and snow streaks (single view) and tire marks share room for 60 vertices and 174 indices.
// A plain strip can cross a buffer boundary. FlushTriStrip saves the last two vertices so the next
// vertex can finish a triangle. A streak starts a fresh quad, and a skid span starts with its own pair.
// Skids follow a curve between wheel samples. Farther from the camera, fewer straight pieces trace it.
// A wheel sample with draw off leaves a gap but still sets where the next span starts.
// Talks to: drsurf draws the triangles. skid and precip supply samples. billboard, dashhelper,
// lightwall, mrender and racing feed plain strips.
#include "game/drsurf.h"
#include "game/mrender.h"
#include "game/mathutil.h"
#include "game/common.h"
#include "game/tristrip.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/tvtx.h"
#include "game/vec3_inl.h"

struct SkidQuad {
    // Streak vector from each point: the precipitation velocity passed to BeginPrecipStrip.
    ValVec3 dir;  // offset 0x0
    // Half the streak width: 0.025 or 0.0075 for precip.cpp's two callers.
    f32 half;   // offset 0xC
};

// The spline ribbon: the previous edge points, tangent and alpha.
struct SkidSpline {
    // The previous edge's first point (p - side); its camera distance sets the subdivisions.
    ValVec3 p0;     // offset 0x0
    // The previous edge's second point (p + side).
    ValVec3 p1;     // offset 0xC
    // The previous edge's tangent, for the Hermite curve to the next edge.
    ValVec3 tan;    // offset 0x18
    // The previous edge's alpha, 0 to 1; the curve blends it to the new one.
    f32 alpha;    // offset 0x24
    // Edges added since InitSkidSpline; the first edge draws nothing.
    s32 count;    // offset 0x28
    // Edge limit: the skid's total (skid.cpp:138); passing it is fatal.
    s32 max;      // offset 0x2C
    // Most pieces per span: the argument + 1, 5 from skid.cpp.
    s32 subdiv;   // offset 0x30
    // Pieces lost per unit of camera distance (0.075 * the view aspect scale); at least 1 is kept.
    f32 scale;    // offset 0x34
};

s32 gTriStripVertexCount;  // vertices
s32 gTriStripIndexCount;  // indices
s32 gTriStripMode;  // mode

TVtx gTriStripVertices[60];
u16 gTriStripIndices[174];
SkidQuad gPrecipStripQuad;
SkidSpline gSkidTriStrip;

// With at least three vertices, appends the last three indices in ascending order.
static inline void AddTri(int n) {
    if (n > 2) {
        gTriStripIndices[gTriStripIndexCount++] = n - 3;
        gTriStripIndices[gTriStripIndexCount++] = n - 2;
        gTriStripIndices[gTriStripIndexCount++] = n - 1;
    }
}

// When the buffer holds more than 2 vertices, draws it with DrawColVtxTriangles if it has more than 2 indices, then
// keeps the last two vertices as the first two and clears the indices.
void FlushTriStrip(void) {
    if (gTriStripVertexCount > 2) {
        if (gTriStripIndexCount > 2) {
            DrawColVtxTriangles(gTriStripVertices, gTriStripVertexCount, gTriStripIndices, gTriStripIndexCount);
        }
        gTriStripVertices[0] = gTriStripVertices[gTriStripVertexCount - 2];
        gTriStripVertices[1] = gTriStripVertices[gTriStripVertexCount - 1];
        gTriStripVertexCount = 2;
        gTriStripIndexCount = 0;
    }
}

// Ignores the argument, zeroes the vertex and index counts, sets strip mode to 1 and returns 1.
int BeginTriStrip(int) {
    gTriStripVertexCount = 0;
    gTriStripIndexCount = 0;
    gTriStripMode = 1;
    return 1;
}

// Appends a vertex (position, u, v, color); when strip is nonzero and there are 3 or more, also adds the triangle of
// the last three vertices. Flushes when the buffer reaches 60 vertices or 174 indices. Returns 0.
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int strip) {
    TVtx* p = &gTriStripVertices[gTriStripVertexCount];
    p->pos.Set(x, y, z);
    p->u = u;
    p->v = v;
    gTriStripVertexCount++;
    p->color = color;
    if (strip) {
        AddTri(gTriStripVertexCount);
    }
    if (gTriStripVertexCount == 60 || gTriStripIndexCount == 174) {
        FlushTriStrip();
    }
    return 0;
}

// Flushes the triangle strip and clears gTriStripMode, which is never read.
void EndTriStrip(void) {
    FlushTriStrip();
    gTriStripMode = 0;
}

// Starts mode 2: clears the counts, sets the color of all 60 buffer vertices to (alpha << 24) | 0xFFFFFF, and stores
// dir and half of width in gPrecipStripQuad. Returns 1; the first argument is not used.
int BeginPrecipStrip(int unused, const ValVec3* dir, f32 width, u8 alpha) {
    gTriStripVertexCount = 0;
    gTriStripIndexCount = 0;
    u32 color = (alpha << 24) | 0xFFFFFF;
    for (int i = 0; i < 60; i++) {
        gTriStripVertices[i].color = color;
    }
    gPrecipStripQuad.dir = *dir;
    gPrecipStripQuad.half = 0.5f * width;
    gTriStripMode = 2;
    return 1;
}

// Adds one precipitation streak quad as two triangles: an edge from x - half to x + half at the point and the same edge
// moved by dir (both from BeginPrecipStrip), u 0 to 1 across and v 1 to 0 along. Flushes first when it would not fit.
void AddTriStripQuad(f32 x, f32 y, f32 z) {
    if (gTriStripVertexCount + 4 > 60 || gTriStripIndexCount + 6 > 174) {
        FlushTriStrip();
    }
    SkidQuad* q = &gPrecipStripQuad;
    int n = gTriStripVertexCount;
    TVtx* v0 = &gTriStripVertices[n];
    TVtx* v1 = &gTriStripVertices[n + 1];
    TVtx* v2 = &gTriStripVertices[n + 2];
    TVtx* v3 = &gTriStripVertices[n + 3];
    v0->pos.Set(x - q->half, y, z);
    v1->pos.Set(x + q->half, y, z);
    AddVec3(&v2->pos, v0->pos, q->dir);
    AddVec3(&v3->pos, v1->pos, q->dir);
    v2->u = 0.0f;
    v0->u = 0.0f;
    v3->u = 1.0f;
    v1->u = 1.0f;
    v1->v = 1.0f;
    v0->v = 1.0f;
    v3->v = 0.0f;
    v2->v = 0.0f;
    gTriStripVertexCount = n + 3;
    AddTri(gTriStripVertexCount);
    gTriStripVertexCount++;
    AddTri(gTriStripVertexCount);
}

// Flushes the sprite strip and clears gTriStripMode, which is never read.
void EndTriStripSprites(void) {
    FlushTriStrip();
    gTriStripMode = 0;
}

// Starts mode 3: clears the counts and sets the ribbon's max, subdiv (the argument plus 1) and scale, with no edge yet
// (count 0). Returns 1.
int InitSkidSpline(int max, int subdiv, f32 scale) {
    SkidSpline* s = &gSkidTriStrip;
    gTriStripVertexCount = 0;
    s->max = max;
    gTriStripIndexCount = 0;
    s->count = 0;
    s->subdiv = subdiv + 1;
    s->scale = scale;
    gTriStripMode = 3;
    return 1;
}

// Saves the new edge even across a gap. With a previous edge and draw set, samples both sides of
// the ribbon along Hermite curves and blends alpha between the two edges.
void AddSkidRibbonSegment(const ValVec3* p, const ValVec3* tan, const ValVec3* side, int draw, f32 alpha) {
    if (gSkidTriStrip.count >= gSkidTriStrip.max) {
        GamePanic("tristrip: exceeded skid vert limit");
    }
    ValVec3 a;
    ValVec3 b;
    SubtractVec3(&a, *p, *side);
    AddVec3(&b, *p, *side);
    // Pick distance-based subdivision count, flush if the batch is full, and emit the starting edge pair.
    if (gSkidTriStrip.count > 0 && draw) {
        f32 len = GetDistanceToCamera(&gSkidTriStrip.p0);
        int n = gSkidTriStrip.subdiv;
        int m = (int)(n - len * gSkidTriStrip.scale);
        int k = MaxI(m, 1);
        if (k < n) {
            n = k;
        }
        f32 step = 1.0f / n;
        if (gTriStripVertexCount + 2 + n * 2 > 60 || gTriStripIndexCount + n * 6 > 174) {
            FlushTriStrip();
        }
        u32 c0 = (ClampByte(255.0f * gSkidTriStrip.alpha) << 24) | 0xFFFFFF;
        TVtx* v = &gTriStripVertices[gTriStripVertexCount];
        v->pos.x = gSkidTriStrip.p0.x;
        v->pos.y = gSkidTriStrip.p0.y;
        v->pos.z = gSkidTriStrip.p0.z;
        v->u = 0.0f;
        v->v = 0.0f;
        v->color = c0;
        gTriStripVertexCount++;
        TVtx* v1 = &gTriStripVertices[gTriStripVertexCount];
        v1->pos.x = gSkidTriStrip.p1.x;
        v1->pos.y = gSkidTriStrip.p1.y;
        v1->pos.z = gSkidTriStrip.p1.z;
        v1->u = 1.0f;
        v1->v = 0.0f;
        gTriStripVertexCount++;
        v1->color = c0;
        // Sample cubic Hermite spline segments between the previous and current edges to build the ribbon.
        for (int i = 1; i <= n; i++) {
            f32 t = i * step;
            f32 t2 = t * t;
            f32 t3 = t2 * t;
            u32 c = (ClampByte(255.0f * Lerp(gSkidTriStrip.alpha, alpha, t)) << 24) | 0xFFFFFF;
            ValVec3 tp;
            tp.x = gSkidTriStrip.tan.x * (t3 - 2.0f * t2 + t);
            tp.y = gSkidTriStrip.tan.y * (t3 - 2.0f * t2 + t);
            tp.z = gSkidTriStrip.tan.z * (t3 - 2.0f * t2 + t);
            tp.x += tan->x * (t3 - t2);
            tp.y += tan->y * (t3 - t2);
            tp.z += tan->z * (t3 - t2);
            v = &gTriStripVertices[gTriStripVertexCount++];
            v->pos.x = tp.x + gSkidTriStrip.p0.x * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.y = tp.y + gSkidTriStrip.p0.y * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.z = tp.z + gSkidTriStrip.p0.z * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.x += a.x * (-2.0f * t3 + 3.0f * t2);
            f32 k = -2.0f * t3 + 3.0f * t2;
            v->pos.y += a.y * k;
            v->pos.z += a.z * k;
            v->u = 0.0f;
            v->v = t;
            v->color = c;
            AddTri(gTriStripVertexCount);
            v = &gTriStripVertices[gTriStripVertexCount++];
            v->pos.x = tp.x + gSkidTriStrip.p1.x * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.y = tp.y + gSkidTriStrip.p1.y * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.z = tp.z + gSkidTriStrip.p1.z * (1.0f + (2.0f * t3 - 3.0f * t2));
            v->pos.x += b.x * (-2.0f * t3 + 3.0f * t2);
            v->pos.y += b.y * (-2.0f * t3 + 3.0f * t2);
            v->pos.z += b.z * (-2.0f * t3 + 3.0f * t2);
            v->u = 1.0f;
            v->v = t;
            v->color = c;
            AddTri(gTriStripVertexCount);
        }
    }
    gSkidTriStrip.p0 = a;
    gSkidTriStrip.p1 = b;
    gSkidTriStrip.tan = *tan;
    gSkidTriStrip.alpha = alpha;
    gSkidTriStrip.count++;
}

// Calls FlushTriStrip and clears gTriStripMode, which is never read.
void EndTriStripMode(void) {
    FlushTriStrip();
    gTriStripMode = 0;
}
