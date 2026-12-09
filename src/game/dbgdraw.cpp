// Debug drawing (0x801E3640-0x801E45CC): a basis from a direction, wire boxes along a frame, arrow
// heads, camera-facing triangles, axis tripods and a scaled "sphere.mod" drawn at a point, all with the
// "white_zr.tex" texture. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/tscale.h"

// DVec3: valvec3.h's ValVec3.
struct DBasis {
    ValVec3 x;  // offset 0x0
    ValVec3 y;  // offset 0xC
    ValVec3 z;  // offset 0x18
};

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
s32 LoadTextureByName(const char* name, int a);
void gxForgetTexture(s32 tex);
s32 mrModelLoad(const char* name, int a, int b);
void mrModelUnload(s32 model);
void DrawWholeModel(s32 model, const DbgFrame* m);
void GetModelBounds(s32 model, f32* x0, f32* y0, f32* z0, f32* x1, f32* y1, f32* z1);
void BeginTexturedDrawWorld(s32 tex);
int BeginStripDraw(int prim);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int a);
void EndStripDraw(void);
void EndTexturedDraw(void);
void fn_802C8DB8(DVtx* v, int nv, const u16* idx, int ni);
void ResetTevAlpha(void);
DCam* GetCameraMatrix(void);
}

extern f32 __float_epsilon[];  // FLT_EPSILON


static inline void SetLength(ValVec3* v, f32 len) {
    f32 m = PSVECMag((const Vec*)v);
    if ((f32)__fabs(m) <= __float_epsilon[0]) {
        return;
    }
    f32 s = len / m;
    v->x *= s;
    v->y *= s;
    v->z *= s;
}

static inline void MulVec(ValVec3* out, const ValVec3* in, const DbgFrame* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        f32 y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        f32 z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->x.x, in->y, m->y.x, in->z, m->z.x);
        out->y = Dot3(in->x, m->x.y, in->y, m->y.y, in->z, m->z.y);
        out->z = Dot3(in->x, m->x.z, in->y, m->y.z, in->z, m->z.z);
    }
}

static inline void AddScaled(DVtx* o, const ValVec3* a, const ValVec3* b, f32 k) {
    o->pos.x = a->x + b->x * k;
    o->pos.y = a->y + b->y * k;
    o->pos.z = a->z + b->z * k;
}


u32 lbl_8055EA60 = ARGB(0xFF, 0xFF, 0, 0);
s32 gDebugSphereModel;
f32 gDebugSphereRadius;
s32 gDebugWhiteTexture;

extern "C" {

void DrawLineSegment(const ValVec3* a, const ValVec3* b, u32 color, f32 width);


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
    PSVECCrossProduct((const Vec*)&up, (const Vec*)&out->z, (Vec*)&out->x);
    PSVECCrossProduct((const Vec*)&out->z, (const Vec*)&out->x, (Vec*)&out->y);
}

u32 HalveColor(u32 c) { return ((c >> 1) & 0x7F7F7F) | (c & 0xFF000000); }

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
            MulVec(&pos, &dir, m);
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
    DBasis b;
    DVtx v[5];
    BuildBasisFromDirection(dir, &b);
    f32 w = 0.66f * size;
    SetLength(&b.z, -size);
    SetLength(&b.x, w / 2);
    SetLength(&b.y, w / 2);
    v[0].pos.x = 0.0f;
    v[0].pos.y = 0.0f;
    v[0].pos.z = 0.0f;
    AddScaled(&v[1], &b.z, &b.x, -1.0f);
    AddScaled(&v[2], &b.z, &b.x, 1.0f);
    AddScaled(&v[3], &b.z, &b.y, -1.0f);
    AddScaled(&v[4], &b.z, &b.y, 1.0f);
    u32 dark = HalveColor(color);
    for (int i = 0; i < 5; i++) {
        v[i].color = color;
        v[i].u = 0.1f * (f32)i;
        v[i].v = 0.1f * (f32)i;
        AddV(&v[i], &v[i], pos);
    }
    v[0].color = dark;
    u16 idx[6] = {0, 1, 2, 0, 4, 3};
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    fn_802C8DB8(v, 5, idx, 6);
    EndTexturedDraw();
    ResetTevAlpha();
}

static inline void ScaleFrame(DbgFrame* m, f32 s) {
    m->x.x = s;
    m->x.y = 0.0f;
    m->x.z = 0.0f;
    m->y.x = 0.0f;
    m->y.y = s;
    m->y.z = 0.0f;
    m->z.x = 0.0f;
    m->z.y = 0.0f;
    m->z.z = s;
    m->pos.x = 0.0f;
    m->pos.y = 0.0f;
    m->pos.z = 0.0f;
}

void DrawDebugSphere(const ValVec3* pos, f32 radius, u32) {
    DbgFrame m;
    ScaleFrame(&m, radius / gDebugSphereRadius);
    m.pos.x = pos->x;
    m.pos.y = pos->y;
    m.pos.z = pos->z;
    DrawWholeModel(gDebugSphereModel, &m);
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
    DVtx v[3];
    t.v = 0.0f;
    t.u = 0.0f;
    t.color = color;
    v[0] = t;
    v[1] = t;
    v[2] = t;
    u16 idx[3] = {0, 1, 2};
    DCam* cam = GetCameraMatrix();
    v[0].pos.x = pos->x + cam->up.x * size;
    v[0].pos.y = pos->y + cam->up.y * size;
    v[0].pos.z = pos->z + cam->up.z * size;
    v[1].pos.x = pos->x + cam->up.x * (0.5f * -size);
    v[1].pos.y = pos->y + cam->up.y * (0.5f * -size);
    v[1].pos.z = pos->z + cam->up.z * (0.5f * -size);
    v[1].pos.x += cam->right.x * (0.866f * size);
    v[1].pos.y += cam->right.y * (0.866f * size);
    v[1].pos.z += cam->right.z * (0.866f * size);
    v[2].pos.x = pos->x + cam->up.x * (0.5f * -size);
    v[2].pos.y = pos->y + cam->up.y * (0.5f * -size);
    v[2].pos.z = pos->z + cam->up.z * (0.5f * -size);
    v[2].pos.x += cam->right.x * (0.866f * -size);
    v[2].pos.y += cam->right.y * (0.866f * -size);
    v[2].pos.z += cam->right.z * (0.866f * -size);
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    fn_802C8DB8(v, 3, idx, 3);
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
