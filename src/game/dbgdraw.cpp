// Startup loads a white texture and a sphere model for debug shapes. Players cannot turn on these drawings.
// Unused: the terrain editor would show the brush footprint. The interlude editor could mark a selected event's
// target point with a sphere.
// No menu or Wii Remote button opens either editor. The simulation never requests these shapes.
// Only puddles from a list of preset locations would get red markers. The game has no such list.
// Lines would be boxes of the requested width. Boxes, arrowheads, camera-facing triangles and the three
// colored axes would use the white texture. Spheres would use the model and ignore the requested color.
// Talks to: app, pgfx, betarace, sphcoll, pmesh, ppsys, interlude, tedash, mrender, model, texture.
#include "game/common.h"
#include "game/tvtx.h"
#include "game/mrender.h"
#include "game/dbgdraw.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/vec3_inl.h"

// Scales the vector to the given length (unless it is nearly zero).
static inline void SetLength(ValVec3* v, f32 len) {
    f32 m = PSVECMag(v);
    if (FAbs(m) <= FLT_EPSILON) {
        return;
    }
    f32 s = len / m;
    ScaleVector(v, *v, s);
}



s32 gDebugSphereModel;
f32 gDebugSphereRadius;
s32 gDebugWhiteTexture;

// A basis whose z axis is dir; the helper axis is up (y), or z when dir is nearly vertical.
void BuildBasisFromDirection(const ValVec3* dir, Mat3* out) {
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

// Halves red, green and blue and keeps the alpha.
u32 HalveColor(u32 color) { return ((color >> 1) & 0x7F7F7F) | (color & 0xFF000000); }

// Solid box of the unit cube [-1,1]^3 placed by the frame: c0 on the -z face, c1 on the +z face, the sides
// shading from c0 to c1.

void DrawDebugFrameBox(const ValMatrix* m, u32 c0, u32 c1) {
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
            MulVecM(&pos, &dir, &m->rot);
            AddVec3(&pos, pos, m->pos);
            AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
            AddScaledVec3(&pos, pos, m->rot.z, 2.0f);
            AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        }
        AddScaledVec3(&pos, pos, m->rot.x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 0);
        AddScaledVec3(&pos, pos, m->rot.y, 2.0f);
        AddScaledVec3(&pos, pos, m->rot.x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        AddScaledVec3(&pos, pos, m->rot.x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c1, 1);
        AddScaledVec3(&pos, pos, m->rot.z, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 0);
        AddScaledVec3(&pos, pos, m->rot.x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 0);
        AddScaledVec3(&pos, pos, m->rot.y, -2.0f);
        AddScaledVec3(&pos, pos, m->rot.x, 2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
        AddScaledVec3(&pos, pos, m->rot.x, -2.0f);
        AddStripDrawVertex(pos.x, pos.y, pos.z, 0.0f, 0.0f, c0, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

// Load the white texture and sphere model. The model gives the minimum and maximum on each axis in X, Y, Z order.
// The game mixes two axes when it calculates the sphere's radius, taking half the absolute difference
// between minimum Z and maximum X.
void LoadDebugGeometry(void) {
    f32 minX, maxX, maxY, minZ, minY, maxZ;
    gDebugWhiteTexture = LoadTextureByName("white_zr.tex", 0);
    gDebugSphereModel = mrModelLoad("sphere.mod", 0, 0);
    GetModelBounds(gDebugSphereModel, &minX, &maxX, &minY, &maxY, &minZ, &maxZ);
    gDebugSphereRadius = FAbs(minZ - maxX) / 2;
}

// Releases the white texture and sphere model references. Leaves both stored handles unchanged.
void FreeDebugGeometry(void) {
    gxForgetTexture(gDebugWhiteTexture);
    mrModelUnload(gDebugSphereModel);
}

// Arrow head (two crossed triangles) at pos pointing along dir.
void DrawDebugArrow(const ValVec3* pos, const ValVec3* dir, f32 size, u32 color) {
    Mat3 basis;
    TVtx vertices[5];
    BuildBasisFromDirection(dir, &basis);
    f32 w = 0.66f * size;
    SetLength(&basis.z, -size);
    SetLength(&basis.x, w / 2);
    SetLength(&basis.y, w / 2);
    vertices[0].pos.x = 0.0f;
    vertices[0].pos.y = 0.0f;
    vertices[0].pos.z = 0.0f;
    AddScaledVec3(&vertices[1].pos, basis.z, basis.x, -1.0f);
    AddScaledVec3(&vertices[2].pos, basis.z, basis.x, 1.0f);
    AddScaledVec3(&vertices[3].pos, basis.z, basis.y, -1.0f);
    AddScaledVec3(&vertices[4].pos, basis.z, basis.y, 1.0f);
    u32 dark = HalveColor(color);
    for (int i = 0; i < 5; i++) {
        vertices[i].color = color;
        vertices[i].u = 0.1f * i;
        vertices[i].v = 0.1f * i;
        AddVec3(&vertices[i].pos, vertices[i].pos, *pos);
    }
    vertices[0].color = dark;
    u16 idx[6] = {0, 1, 2, 0, 4, 3};
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    mrDrawIndexedColorTriangles(vertices, 5, idx, 6);
    EndTexturedDraw();
    ResetTevAlpha();
}

// Unused: would place the model's origin at the given point and scale the sphere by the requested radius
// divided by the radius calculated at startup. The requested color has no effect.
void DrawDebugSphere(const ValVec3* pos, f32 radius, u32) {
    ValMatrix frame;
    frame.rot.SetScale(radius / gDebugSphereRadius);
    frame.pos.Set(0.0f, 0.0f, 0.0f);
    frame.pos = *pos;
    DrawWholeModel(gDebugSphereModel, &frame);
}

// Box of the given width from a to b.
void DrawDebugBox(const ValVec3* a, const ValVec3* b, f32 width, u32 c0, u32 c1) {
    ValVec3 d;
    ValMatrix f;
    SubtractVec3(&d, *b, *a);
    BuildBasisFromDirection(&d, &f.rot);
    f.rot.z.x = d.x / 2;
    f.rot.z.y = d.y / 2;
    f.rot.z.z = d.z / 2;
    SetLength(&f.rot.x, width / 2);
    SetLength(&f.rot.y, width / 2);
    AddVec3(&f.pos, *a, f.rot.z);
    DrawDebugFrameBox(&f, c0, c1);
}

// A line as a thin box from a to b.
void DrawLineSegment(const ValVec3* a, const ValVec3* b, u32 color, f32 width) {
    DrawDebugBox(a, b, width, color, color);
}

// Camera-facing triangle around pos.
void DrawCameraFacingTriangle(const ValVec3* pos, f32 size, u32 color) {
    TVtx t;
    TVtx vertices[3];
    t.v = 0.0f;
    t.u = 0.0f;
    t.color = color;
    vertices[0] = t;
    vertices[1] = t;
    vertices[2] = t;
    u16 idx[3] = {0, 1, 2};
    ValMatrix* cam = GetCameraMatrix();
    AddScaledVec3(&vertices[0].pos, *pos, cam->rot.y, size);
    vertices[1].pos.x = pos->x + cam->rot.y.x * (0.5f * -size);
    vertices[1].pos.y = pos->y + cam->rot.y.y * (0.5f * -size);
    vertices[1].pos.z = pos->z + cam->rot.y.z * (0.5f * -size);
    vertices[1].pos.x += cam->rot.x.x * (0.866f * size);
    vertices[1].pos.y += cam->rot.x.y * (0.866f * size);
    vertices[1].pos.z += cam->rot.x.z * (0.866f * size);
    vertices[2].pos.x = pos->x + cam->rot.y.x * (0.5f * -size);
    vertices[2].pos.y = pos->y + cam->rot.y.y * (0.5f * -size);
    vertices[2].pos.z = pos->z + cam->rot.y.z * (0.5f * -size);
    vertices[2].pos.x += cam->rot.x.x * (0.866f * -size);
    vertices[2].pos.y += cam->rot.x.y * (0.866f * -size);
    vertices[2].pos.z += cam->rot.x.z * (0.866f * -size);
    BeginTexturedDrawWorld(gDebugWhiteTexture);
    mrDrawIndexedColorTriangles(vertices, 3, idx, 3);
    EndTexturedDraw();
    ResetTevAlpha();
}

// Red/green/blue axis bars of the frame.
void DrawAxisIndicator(const ValMatrix* m, f32 len, f32 width) {
    ValVec3 p;
    AddScaledVec3(&p, m->pos, m->rot.x, len);
    DrawLineSegment(&m->pos, &p, 0xFFFF0000, width);
    AddScaledVec3(&p, m->pos, m->rot.y, len);
    DrawLineSegment(&m->pos, &p, 0xFF00FF00, width);
    AddScaledVec3(&p, m->pos, m->rot.z, len);
    DrawLineSegment(&m->pos, &p, 0xFF0000FF, width);
}

// Draws the box of a frame with each axis scaled.
void ScaleAndDrawDebugFrame(const ValMatrix* m, f32 sx, f32 sy, f32 sz, u32 color) {
    ValMatrix f;
    f.pos = m->pos;
    ScaleVector(&f.rot.x, m->rot.x, sx);
    ScaleVector(&f.rot.y, m->rot.y, sy);
    ScaleVector(&f.rot.z, m->rot.z, sz);
    DrawDebugFrameBox(&f, color, color);
}
