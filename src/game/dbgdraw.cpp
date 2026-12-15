// Debug drawing (0x801E3640-0x801E45CC): a basis from a direction, wire boxes along a frame, arrow
// heads, camera-facing triangles, axis tripods and a scaled "sphere.mod" drawn at a point, all with the
// "white_zr.tex" texture. Names are guesses apart from the strings.
// Talks to: mrender, model, texture.
#include "game/common.h"
#include "game/dbgdraw.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/tscale.h"

// DVec3: valvec3.h's ValVec3.
typedef Mat3 DBasis;

// Three axes and a position.
struct DbgFrame : DBasis {
    ValVec3 pos;  // offset 0x24
};

struct DVtx {
    ValVec3 pos;    // offset 0x0
    u32 color;    // offset 0xC
    f32 u, v;     // offset 0x10
};

struct DCam {
    ValVec3 right;  // offset 0x0
    ValVec3 up;     // offset 0xC
};

extern "C" {
void DrawWholeModel(s32 model, const DbgFrame* frame);
void BeginTexturedDrawWorld(s32 tex);
int BeginStripDraw(int prim);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int a);
void EndStripDraw(void);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(DVtx* v, int nv, const u16* idx, int ni);
void ResetTevAlpha(void);
DCam* GetCameraMatrix(void);
}

extern f32 __float_epsilon[];  // FLT_EPSILON


static inline void SetLength(ValVec3* v, f32 len) {
    f32 m = PSVECMag(v);
    if ((f32)__fabs(m) <= __float_epsilon[0]) {
        return;
    }
    f32 s = len / m;
    v->x *= s;
    v->y *= s;
    v->z *= s;
}


static inline void AddScaled(DVtx* o, const ValVec3* a, const ValVec3* b, f32 k) {
    o->pos.x = a->x + b->x * k;
    o->pos.y = a->y + b->y * k;
    o->pos.z = a->z + b->z * k;
}


s32 gDebugSphereModel;
f32 gDebugSphereRadius;
s32 gDebugWhiteTexture;

extern "C" {



void BuildBasisFromDirection(const ValVec3* dir, DBasis* out) {
    ValVec3 up;
    out->z.x = dir->x;
    out->z.y = dir->y;
    out->z.z = dir->z;
    if (FAbs(dir->x) < 0.01f && FAbs(dir->z) < 0.01f) {
        up.x = 0.0f;
        up.y = 0.0f;
        up.z = 1.0f;
    } else {
        up.x = 0.0f;
        up.y = 1.0f;
        up.z = 0.0f;
    }
    PSVECCrossProduct(&up, &out->z, &out->x);
    PSVECCrossProduct(&out->z, &out->x, &out->y);
}

u32 HalveColor(u32 color) { return ((color >> 1) & 0x7F7F7F) | (color & 0xFF000000); }

// Wire box of the unit cube [-1,1]^3 placed by the frame: c0 for the -z face, c1 for the edges along z
// and the +z face.

void DrawDebugFrameAxes(const DbgFrame* m, u32 c0, u32 c1) {
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    if (BeginStripDraw(0x11)) {
        ValVec3 pos;
        ValVec3 dir;
        pos.x = 0.0f;
        pos.y = 0.0f;
        pos.z = 0.0f;
        for (int i = 0; i < 5; i++) {
            dir.x = (i + (i >> 1)) & 1 ? 1.0f : -1.0f;
            dir.y = i & 2 ? 1.0f : -1.0f;
            dir.z = -1.0f;
            MulVecM(&pos, &dir, m);
            pos.x += m->pos.x;
            pos.y += m->pos.y;
            pos.z += m->pos.z;
            AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
            TAddSTo(&pos, &m->z, 2.0f);
            AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        }
        TAddSTo(&pos, &m->x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 0);
        TAddSTo(&pos, &m->y, 2.0f);
        TAddSTo(&pos, &m->x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        TAddSTo(&pos, &m->x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        TAddSTo(&pos, &m->z, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 0);
        TAddSTo(&pos, &m->x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 0);
        TAddSTo(&pos, &m->y, -2.0f);
        TAddSTo(&pos, &m->x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
        TAddSTo(&pos, &m->x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

void LoadDebugGeometry(void) {
    f32 x0, y0, x1, y1, z0, z1;
    gDebugWhiteTexture = LoadTextureByName("white_zr.tex", 0);
    gDebugSphereModel = mrModelLoad("sphere.mod", 0, 0);
    GetModelBounds(gDebugSphereModel, &x0, &y0, &z0, &x1, &y1, &z1);
    gDebugSphereRadius = (f32)__fabs(y1 - y0) / 2;
}

void FreeDebugGeometry(void) {
    gxForgetTexture(gDebugWhiteTexture);
    mrModelUnload(gDebugSphereModel);
}

// Arrow head (a four-sided pyramid) at pos pointing along dir.
static inline void AddV(DVtx* o, const DVtx* a, const ValVec3* b) {
    o->pos.x = a->pos.x + b->x;
    o->pos.y = a->pos.y + b->y;
    o->pos.z = a->pos.z + b->z;
}

void DrawDebugArrow(const ValVec3* pos, const ValVec3* dir, f32 size, u32 color) {
    DBasis basis;
    DVtx vertices[5];
    BuildBasisFromDirection(dir, &basis);
    f32 w = 0.66f * size;
    SetLength(&basis.z, -size);
    SetLength(&basis.x, w / 2);
    SetLength(&basis.y, w / 2);
    vertices[0].pos.x = 0.0f;
    vertices[0].pos.y = 0.0f;
    vertices[0].pos.z = 0.0f;
    AddScaled(&vertices[1], &basis.z, &basis.x, -1.0f);
    AddScaled(&vertices[2], &basis.z, &basis.x, 1.0f);
    AddScaled(&vertices[3], &basis.z, &basis.y, -1.0f);
    AddScaled(&vertices[4], &basis.z, &basis.y, 1.0f);
    u32 dark = HalveColor(color);
    for (int i = 0; i < 5; i++) {
        vertices[i].color = color;
        vertices[i].u = 0.1f * (f32)i;
        vertices[i].v = 0.1f * (f32)i;
        AddV(&vertices[i], &vertices[i], pos);
    }
    vertices[0].color = dark;
    u16 idx[6] = {0, 1, 2, 0, 4, 3};
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    mrDrawIndexedColorTriangles(vertices, 5, idx, 6);
    EndTexturedDraw();
    ResetTevAlpha();
}

static inline void ScaleFrame(DbgFrame* m, f32 s) {
    m->SetScale(s);
    m->pos.x = 0.0f;
    m->pos.y = 0.0f;
    m->pos.z = 0.0f;
}

void DrawDebugSphere(const ValVec3* pos, f32 radius, u32) {
    DbgFrame frame;
    ScaleFrame(&frame, radius / gDebugSphereRadius);
    frame.pos.x = pos->x;
    frame.pos.y = pos->y;
    frame.pos.z = pos->z;
    DrawWholeModel(gDebugSphereModel, &frame);
}

// Box of the given width from a to b.
void DrawDebugBox(const ValVec3* a, const ValVec3* b, f32 width, u32 c0, u32 c1) {
    ValVec3 d;
    DbgFrame f;
    d.x = b->x - a->x;
    d.y = b->y - a->y;
    d.z = b->z - a->z;
    BuildBasisFromDirection(&d, &f);
    f.z.x = d.x / 2;
    f.z.y = d.y / 2;
    f.z.z = d.z / 2;
    SetLength(&f.x, width / 2);
    SetLength(&f.y, width / 2);
    f.pos.x = a->x + f.z.x;
    f.pos.y = a->y + f.z.y;
    f.pos.z = a->z + f.z.z;
    DrawDebugFrameAxes(&f, c0, c1);
}

void DrawLineSegment(const ValVec3* a, const ValVec3* b, u32 color, f32 width) { DrawDebugBox(a, b, width, color, color); }

// Camera-facing triangle around pos.
void DrawCameraFacingTriangle(const ValVec3* pos, f32 size, u32 color) {
    DVtx t;
    DVtx vertices[3];
    t.v = 0.0f;
    t.u = 0.0f;
    t.color = color;
    vertices[0] = t;
    vertices[1] = t;
    vertices[2] = t;
    u16 idx[3] = {0, 1, 2};
    DCam* cam = GetCameraMatrix();
    vertices[0].pos.x = pos->x + cam->up.x * size;
    vertices[0].pos.y = pos->y + cam->up.y * size;
    vertices[0].pos.z = pos->z + cam->up.z * size;
    vertices[1].pos.x = pos->x + cam->up.x * (0.5f * -size);
    vertices[1].pos.y = pos->y + cam->up.y * (0.5f * -size);
    vertices[1].pos.z = pos->z + cam->up.z * (0.5f * -size);
    vertices[1].pos.x += cam->right.x * (0.866f * size);
    vertices[1].pos.y += cam->right.y * (0.866f * size);
    vertices[1].pos.z += cam->right.z * (0.866f * size);
    vertices[2].pos.x = pos->x + cam->up.x * (0.5f * -size);
    vertices[2].pos.y = pos->y + cam->up.y * (0.5f * -size);
    vertices[2].pos.z = pos->z + cam->up.z * (0.5f * -size);
    vertices[2].pos.x += cam->right.x * (0.866f * -size);
    vertices[2].pos.y += cam->right.y * (0.866f * -size);
    vertices[2].pos.z += cam->right.z * (0.866f * -size);
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    mrDrawIndexedColorTriangles(vertices, 3, idx, 3);
    EndTexturedDraw();
    ResetTevAlpha();
}

// Red/green/blue axis bars of the frame.
void DrawAxisIndicator(const DbgFrame* m, f32 len, f32 width) {
    ValVec3 p;
    p.x = m->pos.x + m->x.x * len;
    p.y = m->pos.y + m->x.y * len;
    p.z = m->pos.z + m->x.z * len;
    DrawLineSegment(&m->pos, &p, 0xFFFF0000, width);
    p.x = m->pos.x + m->y.x * len;
    p.y = m->pos.y + m->y.y * len;
    p.z = m->pos.z + m->y.z * len;
    DrawLineSegment(&m->pos, &p, 0xFF00FF00, width);
    p.x = m->pos.x + m->z.x * len;
    p.y = m->pos.y + m->z.y * len;
    p.z = m->pos.z + m->z.z * len;
    DrawLineSegment(&m->pos, &p, 0xFF0000FF, width);
}

void ScaleAndDrawDebugFrame(const DbgFrame* m, f32 sx, f32 sy, f32 sz, u32 color) {
    DbgFrame f;
    f.pos = m->pos;
    f.x.x = m->x.x * sx;
    f.x.y = m->x.y * sx;
    f.x.z = m->x.z * sx;
    f.y.x = m->y.x * sy;
    f.y.y = m->y.y * sy;
    f.y.z = m->y.z * sy;
    f.z.x = m->z.x * sz;
    f.z.y = m->z.y * sz;
    f.z.z = m->z.z * sz;
    DrawDebugFrameAxes(&f, color, color);
}

}  // extern "C"
