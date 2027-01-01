// Prepares and draws model surfaces on the Wii, including moving parts, shadows and fading course boundaries.
// 1. When loading a model, check each surface, convert its header and turn file offsets into addresses.
//    Reuse matching instructions for reading vertex data.
// 2. For ordinary models, set lighting and texture effects, select the vertex data and run the surface's
//    drawing commands. Ground models drawn in batches use a separate method for drawing several copies at once.
// 3. For parts moved by two bones, add two weighted offsets to each position before drawing. For course
//    boundaries, scroll the texture and fade the vertices with distance from the camera.
// 4. Extend a shadow vertex along the light direction if its surface normal points more than 90 degrees
//    away from that direction. Add back faces to the shadow mask and subtract front faces. Mirror races
//    reverse which faces add and which subtract.
// Runs but does nothing: the check for deferred changes to vertices at camera changes and frame ends
// finds no work. Two-bone drawing computes positions immediately.
// Unused: other formats would blend animation targets or shift points along the camera's side axis.
// The shipped models do not select those formats.
// Talks to: model, mlist, gndtex, gx, drtex, bonemgr, world, shadowvol.
#include "game/bonemgr.h"
#include "game/drsurf.h"
#include "game/byteswap.h"
#include <string.h>

#include "game/common.h"
#include "game/tvtx.h"
#include "revolution/MTX.h"
#include "game/valvec4.h"
#include "game/mem.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/surf.h"
#include "game/modelinfo.h"
#include "game/texstate.h"
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXDisplayList.h>
#include <revolution/GX/GXGeometry.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/MTX/mtx.h>
#include <revolution/MTX/vec.h>
#include <revolution/OS/OSCache.h>
#include <revolution/OS/OSFastCast.h>
#include "game/math_types.h"
#include "game/plainvec.h"
#include "revolution/GX/GXTypes.h"

#include "game/mathutil.h"
#include "game/v2.h"
#include "game/vec3_inl.h"
#include <revolution/GX/GXHardware.h>

// Two-bone weighted vertex.
struct SkinVtx {
    ValVec3 pos;  // offset 0x0
    // The two bones' gBoneVectors indices; format 0xF (no shipped model) uses index >> 2 into gBoneMatrices.
    u8 bone_vector_index_a;        // offset 0xC
    u8 bone_vector_index_b;        // offset 0xD
    // Weights of bones a and b; 255 is 1.0.
    u8 bone_weight_a;        // offset 0xE
    u8 bone_weight_b;        // offset 0xF
};

// A camera-facing vertex (the "bone delta" paths): drawn at pos + w * the camera's side vector.
struct DirVtx {
    ValVec3 pos;  // offset 0x0
    // Unused: signed offset along the camera's side vector (gGxCameraSide).
    f32 w;        // offset 0xC
};

// Two morph targets.
struct MorphVtx {
    ValVec3 pos;    // offset 0x0
    // Unused: position deltas of the two morph targets, x y z, in 1/255 units.
    s16 a[3];       // offset 0xC
    s16 b[3];       // offset 0x12
    // Unused: the two targets' slots in gGxMorphWeights (0x4C entries, set by SetMorphWeight).
    u8 ia;          // offset 0x18
    u8 ib;          // offset 0x19
    u8 pad1A[2];
};

// Y-morph (wobble) vertex.
struct YMorphVtx {
    ValVec3 pos;  // offset 0x0
    // Unused: Y deltas of the two morph targets, in 1/255 units; applied only when gYMorphQueue is full.
    s16 da;       // offset 0xC
    s16 db;       // offset 0xE
    // Unused: the two targets' slots in gGxMorphWeights.
    u8 ia;        // offset 0x10
    u8 ib;        // offset 0x11
    u8 pad12[2];
};

struct DirYMorphVtx {
    ValVec3 pos;  // offset 0x0
    // Unused: signed offset along gGxCameraSide; FixupVertexSurf sets it when it converts a format 0x19 surface.
    f32 w;        // offset 0xC
    // Unused: Y deltas of the two morph targets, in 1/255 units.
    s16 da;       // offset 0x10
    s16 db;       // offset 0x12
    // Unused: the two targets' slots in gGxMorphWeights.
    u8 ia;        // offset 0x14
    u8 ib;        // offset 0x15
    u8 pad16[2];
};

struct SkinYMorphVtx {
    ValVec3 pos;  // offset 0x0
    // Unused: gBoneVectors indices; 0x4C or 0x4D, with index b 0, on every vertex marks a camera-facing surface.
    u8 bone_vector_index_a;        // offset 0xC
    u8 bone_vector_index_b;        // offset 0xD
    // Unused: weights of bones a and b, 255 is 1.0; in a camera-facing surface a holds the side offset instead.
    u8 bone_weight_a;        // offset 0xE
    u8 bone_weight_b;        // offset 0xF
    // Unused: Y deltas of the two morph targets, in 1/255 units.
    s16 da;       // offset 0x10
    s16 db;       // offset 0x12
    // Unused: the two targets' slots in gGxMorphWeights.
    u8 ia;        // offset 0x14
    u8 ib;        // offset 0x15
    u8 pad16[2];
};

struct SkinMorphVtx {
    ValVec3 pos;  // offset 0x0
    // Unused: gBoneVectors indices of the two bones.
    u8 bone_vector_index_a;        // offset 0xC
    u8 bone_vector_index_b;        // offset 0xD
    // Unused: weights of bones a and b; 255 is 1.0.
    u8 bone_weight_a;        // offset 0xE
    u8 bone_weight_b;        // offset 0xF
    // Unused: position deltas of the two morph targets, x y z, in 1/255 units.
    s16 a[3];     // offset 0x10
    s16 b[3];     // offset 0x16
    // Unused: the two targets' slots in gGxMorphWeights.
    u8 ia;        // offset 0x1C
    u8 ib;        // offset 0x1D
    u8 pad1E[2];
};

struct DLEntry {
    // The surface's vfmt word, which SetSurfVertexDesc records the list from.
    u32 key;   // offset 0x0
    // The surface's b9 byte, also matched on lookup; the recorded list does not depend on it.
    u8 b9;     // offset 0x4
    // The recorded display list, inside gVertexFormatDLBuffer.
    void* dl;  // offset 0x8
    // Its length in bytes, from GXEndDisplayList.
    u32 size;  // offset 0xC
};

struct DeformJob {
    // Unused: vertices to make.
    s32 n;      // offset 0x0
    // Unused: the surface's source vertices; their struct depends on which queue holds the job.
    void* src;  // offset 0x4
    // Unused: where the positions go: a ValVec3 array from AllocDynData.
    void* dst;  // offset 0x8
    // Unused: set to 0 by Queue, never read.
    s32 pad;    // offset 0xC
};

struct DeformQueue {
    // Unused: only formats 0x18, 0x1A and 0x1B queue jobs, and no shipped model has them, so count stays 0.
    DeformJob jobs[0x400];  // offset 0x0
    s32 count;              // offset 0x4000
};


static f32 gGxMorphWeights[0x4C];       // morph weights
static DLEntry gVertexFormatLists[0x80];   // vertex format display lists
static DeformQueue gTwoBoneQueue;     // two-bone (never filled: nothing queues on it)
static DeformQueue gBoneDeltaQueue;     // camera-facing (DirVtx)
static DeformQueue gYMorphQueue;     // y-morph
static DeformQueue gBoneDeltaYMorphQueue;     // camera-facing + y-morph

f32 gShadowExtrusion;   // shadow extrusion
u8 gDrawMirrored;    // mirrored
u32 gBoundVertexFormat;   // bound vertex format
u8 gBoundVertexFormatB9;  // set with gBoundVertexFormat, never read
s32 gVertexFormatCount;   // cached formats
u8* gVertexFormatDLBuffer;   // format DL buffer
u8* gVertexFormatDLCursor;   // format DL cursor
u8 gGxEnvMapActive;
s32 gYMorphVertexCount;   // y-morph vertices

// Unused: each queue would accept up to 1024 groups of vertices for later processing, then refuse
// further groups until emptied. No shipped surface uses a queued format.
static inline int Queue(DeformQueue* q, int n, void* src, void* dst) {
    if (q->count < 0x400) {
        DeformJob* j = &q->jobs[q->count++];
        j->n = n;
        j->src = src;
        j->dst = dst;
        j->pad = 0;
        return 1;
    }
    return 0;
}

// Move each position by the sum of two bone offsets. Scale each offset by its
// own byte weight divided by 255. Write the result immediately.
static inline void Skin2(const SkinVtx* v, ValVec3* out, int n) {
    for (int i = n; i > 0; i--) {
        const ValVec3* a = &gBoneVectors[v->bone_vector_index_a];
        const ValVec3* b = &gBoneVectors[v->bone_vector_index_b];
        f32 w0 = (1.0f / 255) * v->bone_weight_a;
        f32 w1 = (1.0f / 255) * v->bone_weight_b;
        AddScaledVec3(out, v->pos, *a, w0);
        v++;
        AddScaledVec3(out, *out, *b, w1);
        out++;
    }
}

// Binds POS (stride 12), CLR0 (stride 2) and TEX0 (stride 4) arrays from s and executes its display list.
void DrawSurfClr16Tex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_CLR0, s->attr, 2);
    GXSetArray(GX_VA_TEX0, s->uv, 4);  // four-byte texture coordinate stride
    GXCallDisplayList(s->dl, s->dlSize);
}

// Binds POS (stride 12), CLR0 (stride 4) and TEX0 (stride 4) arrays from s and executes its display list.
void DrawSurfClr32Tex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_CLR0, s->attr, 4);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Unused: format 0xC would draw with positions spaced 12 bytes apart and two sets of texture
// coordinates, each set using four bytes per vertex.
void DrawSurfTwoTex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXSetArray(GX_VA_TEX1, s->attr, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Unused: format 0xD would apply two bone offsets and draw with two sets of
// texture coordinates. Without temporary storage it would skip the draw.
void DrawSkinnedSurfTwoTex(Surf* s) {
    SkinVtx* v = (SkinVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        Skin2(v, out, n);
        GXSetArray(GX_VA_POS, out, 0xC);  // 12 bytes per position
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXSetArray(GX_VA_TEX1, s->attr, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Binds POS (stride 12), NRM (stride 3) and TEX0 (stride 4) arrays from s and executes its display list.
void DrawSurfNrmTex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_NRM, s->attr, 3);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Unused: the position-and-texture format would read positions every 12 bytes
// and texture coordinates every four bytes, then run the surface commands.
void DrawSurfTex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Binds POS (stride 16), NRM (stride 3) and TEX0 (stride 4) arrays from s and executes its display list.
void DrawUnskinnedSurfNrmTex(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0x10);
    GXSetArray(GX_VA_NRM, s->attr, 3);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// For a two-bone draw in format 0xE, move positions by both weighted offsets and draw with the original
// surface normals and texture coordinates. Temporary storage wraps to the start when space runs out.
// Unused: if no storage were returned, the draw would use the original positions.
void DrawSkinnedSurfNrmTex(Surf* s) {
    SkinVtx* v = (SkinVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (!out) {
        DrawUnskinnedSurfNrmTex(s);
        return;
    }
    Skin2(v, out, n);
    GXSetArray(GX_VA_POS, out, 0xC);
    GXSetArray(GX_VA_NRM, s->attr, 3);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    GXCallDisplayList(s->dl, s->dlSize);
}

// For format 0x13, draw the positions moved by two weighted bone offsets with the original colours and
// texture coordinates. Temporary storage wraps to the start when space runs out.
// Unused: if no storage were returned, the game would skip the draw.
void DrawSkinnedSurfClrTex(Surf* s) {
    SkinVtx* v = (SkinVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        Skin2(v, out, n);
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: format 0x1A would draw with colours, texture coordinates and temporary
// positions. The queued job would copy positions unchanged. Only a full queue
// would cause an immediate shift along the camera's side axis by each point's weight.
void DrawDirectionalSurf(Surf* s) {
    DirVtx* v = (DirVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        if (!Queue(&gBoneDeltaQueue, n, v, out)) {
            ValVec3* o = out;
            for (; n > 0; n--) {
                f32 w = v->w;
                AddScaledVec3(o, v->pos, gGxCameraSide, w);
                v++;
                o++;
            }
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: a signed animation offset would be divided by 255 before weighting.
static inline f32 DecodeMorphDelta(s16 raw) { return (1.0f / 255) * raw; }

// Unused: with or without bone movement, the two weighted animation offsets would add to the
// starting position along all three axes.
template <class Vertex>
static inline void ApplyMorph(ValVec3* o, const ValVec3& p, const Vertex* v) {
    f32 wa = gGxMorphWeights[v->ia];
    f32 wb = gGxMorphWeights[v->ib];
    ValVec3 a;
    a.Set(DecodeMorphDelta(v->a[0]), DecodeMorphDelta(v->a[1]), DecodeMorphDelta(v->a[2]));
    ValVec3 b;
    b.Set(DecodeMorphDelta(v->b[0]), DecodeMorphDelta(v->b[1]), DecodeMorphDelta(v->b[2]));
    AddScaledVec3(o, p, a, wa);
    AddScaledVec3(o, *o, b, wb);
}

// Unused: format 0x15 would blend two animation targets into temporary positions
// and draw them with the original colours and texture coordinates.
void DrawMorphSurf(Surf* s) {
    MorphVtx* v = (MorphVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        MorphVtx* m = v;
        ValVec3* o = out;
        for (int i = n; i > 0; i--) {
            ApplyMorph(o, v->pos, m);
            m++;
            v++;
            o++;
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: both ordinary and bone-driven animation would add the two weighted height offsets to the
// starting height, keeping the other two coordinates unchanged.
template <class Vertex>
static inline void ApplyYMorph(ValVec3* o, const ValVec3& p, const Vertex* v) {
    f32 wa = gGxMorphWeights[v->ia];
    f32 wb = gGxMorphWeights[v->ib];
    f32 a = DecodeMorphDelta(v->da);
    f32 b = DecodeMorphDelta(v->db);
    o->Set(p.x, p.y + a * wa + b * wb, p.z);
}

// Unused: format 0x18 would add the surface's vertex count to a running total and discard the distance
// from the camera to the first vertex. A queued draw would copy positions unchanged. Only a full queue
// would force both height offsets to be applied immediately. Either draw would keep the original colours
// and texture coordinates.
void DrawYMorphSurf(Surf* s) {
    YMorphVtx* v = (YMorphVtx*)s->verts;
    PSVECDistance(&gGxCamera.pos, &v->pos);
    int n = s->nverts;
    gYMorphVertexCount += n;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        if (!Queue(&gYMorphQueue, n, v, out)) {
            YMorphVtx* m = v;
            ValVec3* o = out;
            for (; n > 0; n--) {
                ApplyYMorph(o, v->pos, m);
                m++;
                v++;
                o++;
            }
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Blends a vertex position by its two bone vectors, each weighted by its byte weight / 255.
template <class Vertex>
static inline void BlendBoneVectors(ValVec3* p, const Vertex* v) {
    const ValVec3* ba = &gBoneVectors[v->bone_vector_index_a];
    const ValVec3* bb = &gBoneVectors[v->bone_vector_index_b];
    f32 w0 = (1.0f / 255) * v->bone_weight_a;
    f32 w1 = (1.0f / 255) * v->bone_weight_b;
    AddScaledVec3(p, v->pos, *ba, w0);
    AddScaledVec3(p, *p, *bb, w1);
}

// Unused: each vertex would move by both weighted bone offsets, then by both weighted animation offsets.
static inline void SkinMorphVertex(ValVec3* o, const SkinMorphVtx* v) {

    ValVec3 p;
    BlendBoneVectors(&p, v);
    ApplyMorph(o, p, v);

}

// Unused: format 0x16 would combine bone and animation offsets into temporary
// positions and draw with the original colours and texture coordinates.
void DrawSkinMorphSurf(Surf* s) {
    SkinMorphVtx* v = (SkinMorphVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        ValVec3* o = out;
        for (int i = n; i > 0; i--) {
            SkinMorphVertex(o, v);
            v++;
            o++;
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: each vertex would move by both weighted bone offsets, then by both weighted height offsets.
static inline void SkinYMorphVertex(ValVec3* o, const SkinYMorphVtx* v) {
    ValVec3 p;
    BlendBoneVectors(&p, v);
    ApplyYMorph(o, p, v);
}

// Unused: format 0x19 would blend bone offsets and adjust height, then draw
// the temporary positions with the original colours and texture coordinates.
void DrawSkinYMorphSurf(Surf* s) {
    SkinYMorphVtx* v = (SkinYMorphVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        ValVec3* o = out;
        for (int i = n; i > 0; i--) {
            SkinYMorphVertex(o, v);
            v++;
            o++;
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: format 0x1B would shift points along the camera's side axis and add both weighted height
// offsets. A full queue would force immediate work. Queued and immediate draws would both apply all
// three offsets and keep the original colours and texture coordinates.
void DrawDirYMorphSurf(Surf* s) {
    DirYMorphVtx* v = (DirYMorphVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        if (!Queue(&gBoneDeltaYMorphQueue, n, v, out)) {
            ValVec3* o = out;
            for (int i = n; i > 0; i--) {
                f32 a;
                f32 wa;
                f32 wb;
                f32 w;
                f32 b;
                ValVec3 p;
                w = v->w;
                AddScaledVec3(&p, v->pos, gGxCameraSide, w);
                wa = gGxMorphWeights[v->ia];
                wb = gGxMorphWeights[v->ib];
                a = (1.0f / 255) * v->da;
                b = (1.0f / 255) * v->db;
                o->x = p.x;
                o->y = p.y + a * wa + b * wb;
                o->z = p.z;
                v++;
                o++;
            }
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_CLR0, s->attr, 2);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: format 0xF would transform each position by two bone matrices, weight
// each result by its byte weight divided by 255 and draw the sum with the original
// normals and texture coordinates.
void DrawMatrixSkinnedSurf(Surf* s) {
    int n;
    ValVec3* out;
    const ValMatrix* ma;
    const SkinVtx* v = (const SkinVtx*)s->verts;
    n = s->nverts;
    out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        for (int i = 0; i < n; i++) {
            f32 w1;
            f32 w0;
            ValVec3 b, a;
            const ValMatrix* mb;
            ma = &gBoneMatrices[v[i].bone_vector_index_a >> 2];
            mb = &gBoneMatrices[v[i].bone_vector_index_b >> 2];
            w0 = v[i].bone_weight_a * (1.0f / 255);
            w1 = v[i].bone_weight_b * (1.0f / 255);
            TransformPointByMtx(&a, v[i].pos, ma);
            TransformPointByMtx(&b, v[i].pos, mb);
            ScaleVector(&out[i], a, w0);
            AddScaledVec3(&out[i], out[i], b, w1);
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetArray(GX_VA_NRM, s->attr, 3);
        GXSetArray(GX_VA_TEX0, s->uv, 4);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Binds positions at a 16-byte stride and normals at a 3-byte stride, then runs the surface display list.
void DrawUnskinnedSurfNrm(Surf* s) {
    GXSetArray(GX_VA_POS, s->verts, 0x10);
    GXSetArray(GX_VA_NRM, s->attr, 3);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Formats 0x10 and 0x12: skins the vertices (Skin2) into a dynamic position array and draws it with NRM only; when
// AllocDynData fails, draws them unskinned (DrawUnskinnedSurfNrm).
void DrawSkinnedSurfNrm(Surf* s) {
    SkinVtx* v = (SkinVtx*)s->verts;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (!out) {
        DrawUnskinnedSurfNrm(s);
        return;
    }
    Skin2(v, out, n);
    GXSetArray(GX_VA_POS, out, 0xC);
    GXSetArray(GX_VA_NRM, s->attr, 3);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Format 0x11 shadow volume: moves the vertices whose normal has a negative dot with the light along it by
// gShadowExtrusion; draws twice, added then subtracted, culling front then back (swapped with gDrawMirrored).
void DrawShadowVolumeSurf(Surf* s) {
    ValVec3* o;
    ValVec3* p = (ValVec3*)s->verts;
    ValVec3* nrm = (ValVec3*)s->attr;
    int n = s->nverts;
    ValVec3* out = (ValVec3*)AllocDynData(n * sizeof(ValVec3));
    if (out) {
        ValVec3 l;
        const ValVec3* dir = GetGxLightDir();
        const Mat3* rot = &gGxModelMatrix.rot;
        MulVecT(&l, dir, rot);
        o = out;
        for (int i = 0; i < n; i++) {
            if (PSVECDotProduct(nrm, &l) < 0.0f) {
                f32 e = gShadowExtrusion;
                AddScaledVec3(o, *p, l, e);
            } else {
                *o = *p;
            }
            nrm++;
            p++;
            o++;
        }
        GXSetArray(GX_VA_POS, out, 0xC);
        GXSetCullMode(gDrawMirrored ? GX_CULL_BACK : GX_CULL_FRONT);
        GXSetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_ONE, GX_LO_NOOP);
        GXCallDisplayList(s->dl, s->dlSize);
        GXSetCullMode(gDrawMirrored ? GX_CULL_FRONT : GX_CULL_BACK);
        GXSetBlendMode(GX_BM_SUBTRACT, GX_BL_ONE, GX_BL_ONE, GX_LO_NOOP);
        GXCallDisplayList(s->dl, s->dlSize);
    }
}

// Unused: format 0x14 would load two copies of the current position matrix with separate horizontal
// offsets and draw with colours and texture coordinates. The next model view update would switch back
// to the ordinary position matrix.
void DrawOffsetMatrixSurf(Surf* s) {
    Mtx m;
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_CLR0, s->attr, 2);
    GXSetArray(GX_VA_TEX0, s->uv, 4);
    PSMTXTransApply(gGxPositionMatrix, m, s->off0, 0.0f, 0.0f);
    GXLoadPosMtxImm(m, 3);
    PSMTXTransApply(gGxPositionMatrix, m, s->off1, 0.0f, 0.0f);
    GXLoadPosMtxImm(m, 6);
    GXCallDisplayList(s->dl, s->dlSize);
    gGxResetCurrentMtx = 1;
}

// A vertex colour with its low byte, the alpha, as a field.
union FadeColor {
    u32 w;
    struct {
        u32 rgb : 24;
        u32 alpha : 8;
    } f;
};

// For each boundary vertex, preserve the colour and shift the texture by the horizontal and vertical
// amounts in the second bone vector. Its third component sets the fade rate. Measure the squared distance
// from the camera in model coordinates. Multiply the original opacity by (1 - squared distance * fade rate),
// drop the fractional part and limit the result to 0 through 255. The race wall uses a fade rate of
// 1 divided by 50 squared, so each vertex reaches zero opacity by 50 game units from the camera.
static inline void FillDistanceFade(Surf* s, int n, u32* col, f32* uv) {
    int i;
    f32* t;
    f32* suv;
    u32* c;
    u32* src;
    ValVec3* p;
    p = (ValVec3*)s->verts;
    src = (u32*)s->attr;
    c = col;
    suv = (f32*)s->uv;
    ValVec3 d;
    V2C uvOffset(gBoneVectors[1].x, gBoneVectors[1].y);
    f32 fadeRate = gBoneVectors[1].z;
    SubtractVec3(&d, gGxCamera.pos, gGxModelMatrix.pos);
    const Vec* r = &gGxModelMatrix.rot.x;
    MulVecTSelf(&d, r);
    t = uv;
    i = 0;
    while (i < n) {
        f32 dist = PSVECSquareDistance(p, &d);
        u32 v = *src;
        int x = MAX((int)((u8)v * (1.0f - dist * fadeRate)), 0);
        int lo = MinI(x, 0xFF);
        FadeColor o;
        o.w = v & ~0xFF;
        o.f.alpha = lo;
        *c = o.w;
        p++;
        src++;
        c++;
        i++;
        t[0] = suv[0] + uvOffset.x;
        t[1] = suv[1] + uvOffset.y;
        suv += 2;
        t += 2;
    }
}

// Format 0x17: draws the surface with FillDistanceFade's colours (alpha fading with the squared camera distance) and
// shifted texture coordinates, both in dynamic arrays; nothing when either cannot be allocated.
void DrawDistanceFadedSurface(Surf* s) {
    int n = s->nverts;
    u32* col = (u32*)AllocDynData(n * sizeof(*col));
    f32* uv = (f32*)AllocDynData(n * 2 * sizeof(*uv));
    if (!col || !uv) {
        return;
    }
    FillDistanceFade(s, n, col, uv);
    GXSetArray(GX_VA_POS, s->verts, 0xC);
    GXSetArray(GX_VA_CLR0, col, 4);
    GXSetArray(GX_VA_TEX0, uv, 8);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Clears and sets the GX vertex descriptors for the format bits: a direct matrix index, then position, normal,
// colour 0 and textures 0 and 1, each indexed by 8 or 16 bits.
void SetSurfVertexDesc(u32 fmt) {
    GXVtxDescList list[27];
    memset(list, 0, sizeof(list));
    GXVtxDescList* p = list;
    if (fmt & 1) {
        p->attr = (GXAttr)0;
        p->type = (GXAttrType)1;
        p++;
    }
    if (fmt & 2) {
        p->attr = (GXAttr)9;
        p->type = (GXAttrType)2;
        p++;
    } else if (fmt & 4) {
        p->attr = (GXAttr)9;
        p->type = (GXAttrType)3;
        p++;
    }
    if (fmt & 8) {
        p->attr = (GXAttr)0xA;
        p->type = (GXAttrType)2;
        p++;
    } else if (fmt & 0x10) {
        p->attr = (GXAttr)0xA;
        p->type = (GXAttrType)3;
        p++;
    }
    if (fmt & 0x20) {
        p->attr = (GXAttr)0xB;
        p->type = (GXAttrType)2;
        p++;
    } else if (fmt & 0x40) {
        p->attr = (GXAttr)0xB;
        p->type = (GXAttrType)3;
        p++;
    }
    if (fmt & 0x80) {
        p->attr = (GXAttr)0xD;
        p->type = (GXAttrType)2;
        p++;
    } else if (fmt & 0x100) {
        p->attr = (GXAttr)0xD;
        p->type = (GXAttrType)3;
        p++;
    }
    if (fmt & 0x200) {
        p->attr = (GXAttr)0xE;
        p->type = (GXAttrType)2;
        p++;
    } else if (fmt & 0x400) {
        p->attr = (GXAttr)0xE;
        p->type = (GXAttrType)3;
        p++;
    }
    p->attr = (GXAttr)0xFF;
    p->type = (GXAttrType)0;
    GXClearVtxDesc();
    GXSetVtxDescv(list);
}

// When drawing, reuse the current vertex layout if the format words match after ignoring the two bits
// covered by 0x300000. Ignore the extra byte just after the surface format. Loading compares that byte
// and the entire word. Resetting the vertex layout clears both saved values.
void ApplySurfVertexDesc(const Surf* s) {
    u32 key = s->VFmt() & ~0x300000;
    u32 b = s->b9;
    if (key != gBoundVertexFormat) {
        GXCallDisplayList(s->fmtDL, (u32)(s->dlBlocks << 5));
        gBoundVertexFormat = key;
        gBoundVertexFormatB9 = b;
    }
}

// Select the vertex layout and draw according to surface format. Formats 0xE, 0x10 and 0x12 keep
// the original positions when the bone command skips movement, as when drawing a truck with a damage
// reading of zero. Otherwise apply both weighted offsets. An unknown format or a ground batch sent
// through this ordinary draw would halt the game.
void DrawSurfByFormat(Surf* s) {
    ApplySurfVertexDesc(s);
    switch (s->fmt) {
    case VF_NRM_TEX:
        DrawSurfNrmTex(s);
        break;
    case VF_SKIN_NRM_TEX:
        if (BoneMgrUsesUnskinnedSurfaces()) {
            DrawUnskinnedSurfNrmTex(s);
        } else {
            DrawSkinnedSurfNrmTex(s);
        }
        break;
    case VF_SKIN_CLR_TEX:
        DrawSkinnedSurfClrTex(s);
        break;
    case 0x1A:
        DrawDirectionalSurf(s);
        break;
    case 0x1B:
        DrawDirYMorphSurf(s);
        break;
    case VF_MATRIX_SKIN:
        DrawMatrixSkinnedSurf(s);
        break;
    case VF_CLR16_TEX:
        DrawSurfClr16Tex(s);
        break;
    case VF_CLR32_TEX:
        DrawSurfClr32Tex(s);
        break;
    case VF_TWO_TEX:
        DrawSurfTwoTex(s);
        break;
    case VF_SKIN_TWO_TEX:
        DrawSkinnedSurfTwoTex(s);
        break;
    case 0x10:
    case 0x12:
        if (BoneMgrUsesUnskinnedSurfaces()) {
            DrawUnskinnedSurfNrm(s);
        } else {
            DrawSkinnedSurfNrm(s);
        }
        break;
    case VF_SHADOW_VOLUME:
        DrawShadowVolumeSurf(s);
        break;
    case VF_OFFSET_MATRIX:
        DrawOffsetMatrixSurf(s);
        break;
    case VF_MORPH:
        DrawMorphSurf(s);
        break;
    case VF_YMORPH:
        DrawYMorphSurf(s);
        break;
    case VF_SKIN_MORPH:
        DrawSkinMorphSurf(s);
        break;
    case VF_SKIN_YMORPH:
        DrawSkinYMorphSurf(s);
        break;
    case VF_DISTANCE_FADE:
        DrawDistanceFadedSurface(s);
        break;
    case VF_DXL_NMATRIX_LMSURF:
        GamePanic("drgc/surf: Can't draw VF_DXL_NMATRIX_LMSURF conventionally.");
        break;
    case VF_TEX:
        DrawSurfTex(s);
        break;
    default:
        GamePanic("drDrawSurface (DL): unhandled vertex fmt %d", s->fmt);
        break;
    }
}

// When a texture calls for two passes, test depth both times. First draw pixels at or below the opacity
// threshold without changing depth. Repeat the same drawing commands for pixels above the threshold,
// this time writing depth.
void DrawSurfTwoPass(Surf* s) {
    SetAlphaPassState(0);
    DrawSurfByFormat(s);
    SetAlphaPassState(1);
    GXCallDisplayList(s->dl, s->dlSize);
}

// Sets the GX lighting, lightmap and texture mode from the surface's flags and format (and gGxTevColor2 from tevColor
// with flags & 4), then applies them.
void SetSurfRenderState(Surf* s) {
    gGxLightingOn = (s->flags >> 3) & 1;
    gGxTexState.lmap = (s->flags >> 4) & 1;
    gGxTexState.mode = 6;  // overwritten on every path of the switch below
    switch (s->fmt) {
    case 0x10:
        gGxTexState.mode = 2;
        break;
    case 0x12:
        gGxTexState.mode = 1;
        break;
    default:
        if (s->flags & 1) {
            gGxTexState.mode = 3;
        } else if (s->flags & 2) {
            if (gGxEnvMapActive) {
                gGxTexState.mode = 5;
            } else {
                gGxTexState.mode = 4;
            }
        } else {
            gGxTexState.mode = 0;
        }
        break;
    }
    if (s->flags & 4) {
        if (gGxTevColor2 != s->tevColor) {
            gGxDirtyBits |= 0x20;
        }
        gGxTevColor2 = s->tevColor;
    }
    UpdateGxDrawState();
    ApplyGxTexState();
}

// Returns s when s->magic equals 'NDL2', or null otherwise.
Surf* CheckSurfaceMagic(Surf* s) {
    if (s->magic == 'NDL2') {
        return s;
    }
    return 0;
}

// When loading a surface, reuse the layout commands and their byte count if both the full format word
// and the extra byte just after the surface format match. Otherwise build the commands from the word
// alone and save them under the pair.
void GetSurfVertexDescList(const Surf* s, void** dl, u32* size) {
    u32 key = s->VFmt();
    DLEntry* e = gVertexFormatLists;
    const u8 b = s->b9;
    for (int i = gVertexFormatCount; i > 0; i--) {
        if (e->key == key && e->b9 == b) {
            *dl = e->dl;
            *size = e->size;
            return;
        }
        e++;
    }
    e = &gVertexFormatLists[gVertexFormatCount++];
    e->key = key;
    e->b9 = b;
    GXBeginDisplayList(gVertexFormatDLCursor, (u32)(gVertexFormatDLBuffer + 0x4000 - gVertexFormatDLCursor));
    SetSurfVertexDesc(key);
    u32 n = GXEndDisplayList();
    e->dl = gVertexFormatDLCursor;
    e->size = n;
    gVertexFormatDLCursor += n;
    *dl = e->dl;
    *size = e->size;
}

#ifndef __MWERKS__
// PORT: On a little-endian computer, convert the big-endian vertex data read by the CPU when a model
// loads. For each supported layout, reverse the bytes within each leading float, then within each
// signed 16-bit animation offset starting at the specified byte. Leave one-byte bone and animation
// indices and weights unchanged. Wii builds read the big-endian vertices directly.
static void PortHostOrderVerts(Surf* s, int stride, int nf, int so, int ns) {
    u8* p = (u8*)s->verts;
    if (!p) {
        return;
    }
    for (int i = 0; i < s->nverts; i++, p += stride) {
        for (int k = 0; k < nf; k++) {
            u8* w = p + k * 4;
            u8 t0 = w[0], t1 = w[1];
            w[0] = w[3];
            w[1] = w[2];
            w[2] = t1;
            w[3] = t0;
        }
        for (int k = 0; k < ns; k++) {
            u8* h = p + so + k * 2;
            u8 t = h[0];
            h[0] = h[1];
            h[1] = t;
        }
    }
}

// Byte-swaps the CPU-read vertex data of the skinned, morphing and directional formats to host order
// (PortHostOrderVerts); other formats are left alone.
static void PortHostOrderSurf(Surf* s) {
    switch (s->fmt) {
    case VF_SKIN_TWO_TEX: case VF_SKIN_NRM_TEX: case VF_MATRIX_SKIN: case 0x10: case 0x12: case VF_SKIN_CLR_TEX:
        PortHostOrderVerts(s, sizeof(SkinVtx), 3, 0, 0);
        break;
    case 0x1A:
        PortHostOrderVerts(s, sizeof(DirVtx), 4, 0, 0);
        break;
    case VF_MORPH:
        PortHostOrderVerts(s, sizeof(MorphVtx), 3, 0xC, 6);
        break;
    case VF_YMORPH:
        PortHostOrderVerts(s, sizeof(YMorphVtx), 3, 0xC, 2);
        break;
    case VF_SKIN_MORPH:
        PortHostOrderVerts(s, sizeof(SkinMorphVtx), 3, 0x10, 6);
        break;
    case VF_SKIN_YMORPH:
        PortHostOrderVerts(s, sizeof(SkinYMorphVtx), 3, 0x10, 2);
        break;
    case 0x1B:
        PortHostOrderVerts(s, sizeof(DirYMorphVtx), 4, 0x10, 2);
        break;
    }
}
#endif

// FixupVertexSurf gets the format list length here in 32-byte blocks
// before it relocates the surface display list.
void FixupSurfaceHeader(Surf* s, u32 base) {  // one surface: header swap, file offsets to pointers, format DL
    // Byte order first, then file offsets to pointers.
    SwapWordLocal(&s->nverts);
    SwapWordLocal(&s->verts);
    SwapWordLocal(&s->attr);
    SwapWordLocal(&s->uv);
    SwapWordLocal(&s->size);
    SwapWordLocal(&s->vfmt);
    SwapWordLocal(&s->fmtDL);
    Relocate(s->verts, base);
    Relocate(s->attr, base);
    Relocate(s->uv, base);
#ifndef __MWERKS__
    PortHostOrderSurf(s);  // PORT: CPU-read vertex arrays to host byte order
#endif
    u32 size;
    GetSurfVertexDescList(s, &s->fmtDL, &size);
    size >>= 5;
    s->dlBlocks = size;
}

// Unused: loading camera-facing format 0x1A would reverse the byte order of the entry count and
// then of each following four-byte entry.
void SwapSurfaceFacingData(Surf* s) {
    int i;
    SwapWord(&s->nfacing);
    for (i = 0; i < s->nfacing; i++) {
        SwapWord(&(&s->off0)[i]);
    }
}

// Turn the file offset for the drawing commands into an address. For a two-bone colour surface
// (format 0x13), check each vertex for a first bone index of 0x4C or 0x4D and a second index of zero.
// Stop at the first mismatch, as happens on every shipped surface of this kind.
// Unused: a match throughout would halt the game before converting the colour surface. A two-bone
// height animation (format 0x19) passing the same test would become camera-facing (format 0x1B).
// Each sideways shift would be ten times the first bone weight divided by 255, negated for index 0x4D.
void FixupVertexSurf(Surf* s, u32 base, const char* name) {
    FixupSurfaceHeader(s, base);
    SwapWord(&s->dlSize);
    SwapWordLocal(&s->dl);
    Relocate(s->dl, base);
    // Vertex format 0x1A: camera-facing surfaces. (The 0x13 conversion below is never reached: see above.)
    if ((int)s->fmt == 0x1A) {
        SwapSurfaceFacingData(s);
    }
    if (s->fmt == VF_SKIN_CLR_TEX) {
        SkinVtx* v = (SkinVtx*)s->verts;
        for (int i = s->nverts; i > 0; i--) {
            if (v->bone_vector_index_a != 0x4C && v->bone_vector_index_a != 0x4D) {
                return;
            }
            if (v->bone_vector_index_b != 0) {
                return;
            }
            v++;
        }
        GamePanic("surf: a color facing surf got through!");
        s->fmt = 0x1A;
        v = (SkinVtx*)s->verts;
        for (int i = 0; i < s->nverts; i++) {
            // The word at 0xC holds the colour tag bytes (0x4C/0x4D, 0, weight) until the signed weight replaces it.
            f32 w = 10.0f * v->bone_weight_a / 255.0f;
            if (v->bone_vector_index_a == 0x4C) {
                ((DirVtx*)v)->w = w;
            } else {
                ((DirVtx*)v)->w = -w;
            }
            v++;
        }
    }
    if (s->fmt == VF_SKIN_YMORPH) {
        SkinYMorphVtx* v = (SkinYMorphVtx*)s->verts;
        for (int i = s->nverts; i > 0; i--) {
            if (v->bone_vector_index_a != 0x4C && v->bone_vector_index_a != 0x4D) {
                return;
            }
            if (v->bone_vector_index_b != 0) {
                return;
            }
            v++;
        }
        s->fmt = 0x1B;
        v = (SkinYMorphVtx*)s->verts;
        for (int i = 0; i < s->nverts; i++) {
            f32 w = 10.0f * v->bone_weight_a / 255.0f;
            if (v->bone_vector_index_a == 0x4C) {
                ((DirYMorphVtx*)v)->w = w;
            } else {
                ((DirYMorphVtx*)v)->w = -w;
            }
            v++;
        }
    }
}


// InitializeGraphicsSystem resets the vertex format count and state here
// and allocates and invalidates a 16 KiB display list buffer.
void InitVertexFormats(void) {
    gVertexFormatCount = 0;
    SetMemAlignment(0x20);
    gVertexFormatDLCursor = gVertexFormatDLBuffer = new ("vertex_format_dl_buf") u8[0x4000];
    DCInvalidateRange(gVertexFormatDLBuffer, 0x4000);
    ResetVertexFormatState();
}

// Releases the vertex format display list buffer for CleanupGraphicsAndDisplay and clears its cursor.
void ShutdownVertexFormats(void) {
    DebugPrint("dr: vertex format dl took %d bytes for %d formats", gVertexFormatDLCursor - gVertexFormatDLBuffer,
               gVertexFormatCount);
    delete[] gVertexFormatDLBuffer;
    gVertexFormatDLBuffer = 0;
    gVertexFormatDLCursor = 0;
    DebugPrint("total ymorph verts = %d", gYMorphVertexCount);
}

// Draws n indexed TVtx vertices as GX triangles in immediate mode (colour turned from ARGB to RGBA), with lighting
// and lightmap off and texture mode 0; vertexCount is not read.
void DrawColVtxTriangles(const void* vertices, int vertexCount, const u16* idx, int n) {
    const TVtx* verts = (const TVtx*)vertices;
    gGxLightingOn = 0;
    gGxTexState.lmap = 0;
    gGxTexState.mode = 0;
    UpdateGxDrawState();
    ApplyGxTexState();
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXBegin(GX_TRIANGLES, GX_VTXFMT0, (u16)n);
    for (int i = 0; i < n; i++) {
        TVtx v;
        f32 x;
        f32 y;
        f32 z;
        v = verts[idx[i]];
        x = v.pos.x;
        y = v.pos.y;
        z = v.pos.z;
        WGPIPE.f = x;
        WGPIPE.f = y;
        WGPIPE.f = z;
        WGPIPE.ui = (v.color << 8) | (v.color >> 24);
        WGPIPE.f = v.u;
        WGPIPE.f = v.v;
    }
    ResetVertexFormatState();
}

// Queued, textured and shadow-volume draws set surface state here.
// Flag 8 adds a second pass after the format-specific draw.
void DrawSurfWithState(Surf* s) {
    SetSurfRenderState(s);
    if (gGxRenderFlags & 8) {
        DrawSurfTwoPass(s);
    } else {
        DrawSurfByFormat(s);
    }
}

// Sets the pending batch's NDL2 format if both buffer allocations succeed. A matching masked key skips the reload.
void drSurfSetVtxDesc(Surf* s) { ApplySurfVertexDesc(CheckSurfaceMagic(s)); }

// Draws a changed, unbatched ground model by surface format when one pass is enough.
void drSurfDraw(Surf* s) { DrawSurfByFormat(s); }

// For a new ground model in two-pass mode, draws by format for pass zero and replays the list for pass one.
void drSurfDrawTwoPass(Surf* s) { DrawSurfTwoPass(s); }

// Readies a loaded model element's surface (mrModelFixup): swaps its magic and, for 'NDL2', fixes it up from base
// (FixupVertexSurf); any other magic panics "gx: %s has bad surf type %s" with name.
void FixupSurf(Surf* s, u32 base, const char* name) {
    SwapWord(s);
    Surf* t = CheckSurfaceMagic(s);
    if (t) {
        FixupVertexSurf(t, base, name);
    } else {
        char type[5];
        *(u32*)type = s->magic;
        SwapWord(type);
        type[4] = 0;
        GamePanic("gx: %s has bad surf type %s", name, type);
    }
}

// Runs but does nothing: model release visits each model part, but there is nothing to free here.
void drFreeSurface(MPrim*) {}

// Runs but does nothing: on the first load of a model, this step builds no drawing commands.
// The model already supplies them and loading has prepared the vertex layout.
void drBuildSurfaceDisplayList(MPrim*) {}

// Stores the visible model's extrusion distance for shadow vertices whose normals oppose the light direction.
void SetShadowExtrusion(f32 x) { gShadowExtrusion = x; }

// Copies one of 75 world weights to the surface array each view. No shipped model uses these morph weights.
void SetMorphWeight(int i, f32 w) { gGxMorphWeights[i] = w; }

// Zeros the cached vertex format key and its write-only companion byte gBoundVertexFormatB9.
void ResetVertexFormatState(void) {
    gBoundVertexFormat = 0;
    gBoundVertexFormatB9 = 0;
}

#define LC_BUF(i) ((u8*)OS_CACHE_BASE + ((i) << 13))

// Unused: a queued two-bone draw would add both weighted bone offsets to each position.
static inline void SkinJob(DeformJob* j) {
    int n = j->n;
    for (int i = 0; i < n; i++) {
        const SkinVtx* v = &((const SkinVtx*)j->src)[i];
        ValVec3* o = &((ValVec3*)j->dst)[i];
        const ValVec3* a = &gBoneVectors[v->bone_vector_index_a];
        const ValVec3* b = &gBoneVectors[v->bone_vector_index_b];
        f32 w0 = (1.0f / 255) * v->bone_weight_a;
        f32 w1 = (1.0f / 255) * v->bone_weight_b;
        AddScaledVec3(o, v->pos, *a, w0);
        AddScaledVec3(o, *o, *b, w1);
    }
}

// Unused: copying just the three coordinates would pack each position into 12 bytes.
static inline void CopyXYZ(f32* pout, u8* in, int pc, int stride) {
    f32* out = pout;
    for (int i = 0; i < pc; i++) {
        const ValVec3* v = (const ValVec3*)in;
        SetVec((ValVec3*)out, v->x, v->y, v->z);
        in += stride;
        out += 3;
    }
}

// Check for deferred changes to model positions before changing the camera and before sending a
// frame's drawing data to the graphics chip. Even with no work waiting, set the processor to convert
// signed 16-bit values with eight fractional bits.
// Runs but does nothing: the queue checks find no work because shipped models use no queued formats.
void ProcessDeformQueues(void) {
    DeformQueue* q;
    // Runs but does nothing: the two-bone queue stays empty because those draws compute positions immediately.
    for (int k = 0; k < gTwoBoneQueue.count; k++) {
        SkinJob(&gTwoBoneQueue.jobs[k]);
    }
    gTwoBoneQueue.count = 0;
    OSSetGQR6(OS_GQR_TYPE_S16, 8);
    OSSetGQR6(OS_GQR_TYPE_S16, 8);
    // Unused: height morph jobs would alternate two locked-cache buffers and
    // copy positions without applying the height offsets.
    q = &gYMorphQueue;
    int count = q->count;
    if (count) {
        u8* in;
        f32* pout;
        u8* pdst;
        int pc;
        u8* cur;
        int buf;
        int c;
        u8* dst;
        YMorphVtx* src;
        int n;
        DeformJob* next;
        int left;
        left = count - 1;
        next = q->jobs;
        n = next->n;
        src = (YMorphVtx*)next->src;
        dst = (u8*)next->dst;
        next++;
        c = n > 0x100 ? 0x100 : n;
        cur = LC_BUF(0);
        buf = 1;
        LCLoadData(LC_BUF(0), src, c * 0x14);
        n -= c;
        src += c;
        pc = 0;
        pdst = 0;
        pout = 0;
        // Store the previous batch and prefetch the next before copying the current one
        for (;;) {
            LCQueueWait(0);
            if (pc > 0) {
                LCStoreData(pdst, pout, (u32)((pc * 0xC + 0x1F) & ~0x1F));
            }
            pdst = dst;
            pc = c;
            in = cur;
            dst += c * 0xC;
            if (n == 0 && left > 0) {
                n = next->n;
                left--;
                src = (YMorphVtx*)next->src;
                dst = (u8*)next->dst;
                next++;
            }
            c = n > 0x100 ? 0x100 : n;
            if (n > 0) {
                cur = LC_BUF(buf);
                buf = 1 - buf;
                LCLoadData(cur, src, (c * 0x14 + 0x1F) & ~0x1F);
                src += c;
                n -= c;
            }
            if (pc == 0) {
                break;
            }
            pout = (f32*)LC_BUF(buf) + 0x500;
            CopyXYZ(pout, in, pc, 0x14);
        }
        LCQueueWait(0);
        gYMorphQueue.count = 0;
    }
    OSSetGQR6(OS_GQR_TYPE_S16, 8);
    // Unused: queued camera-facing height animations would shift points along the camera's side axis
    // and apply both weighted height offsets using two alternating buffers in locked cache.
    q = &gBoneDeltaYMorphQueue;
    count = q->count;
    if (count) {
        DirYMorphVtx* v;
        f32* pout;
        u8* pdst;
        int pc;
        u8* cur;
        int buf;
        int c;
        u8* dst;
        DirYMorphVtx* src;
        int n;
        DeformJob* next;
        int left;
        left = count - 1;
        next = q->jobs;
        n = next->n;
        src = (DirYMorphVtx*)next->src;
        dst = (u8*)next->dst;
        next++;
        c = n > 0xE0 ? 0xE0 : n;
        cur = LC_BUF(0);
        buf = 1;
        LCLoadData(LC_BUF(0), src, c * 0x18);
        n -= c;
        src += c;
        pc = 0;
        pdst = 0;
        pout = 0;
        for (;;) {
            LCQueueWait(0);
            if (pc > 0) {
                LCStoreData(pdst, pout, (u32)((pc * 0xC + 0x1F) & ~0x1F));
            }
            pdst = dst;
            pc = c;
            v = (DirYMorphVtx*)cur;
            dst += c * 0xC;
            if (n == 0 && left > 0) {
                n = next->n;
                left--;
                src = (DirYMorphVtx*)next->src;
                dst = (u8*)next->dst;
                next++;
            }
            c = n > 0xE0 ? 0xE0 : n;
            if (n > 0) {
                cur = LC_BUF(buf);
                buf = 1 - buf;
                LCLoadData(cur, src, (c * 0x18 + 0x1F) & ~0x1F);
                src += c;
                n -= c;
            }
            if (pc == 0) {
                break;
            }
            pout = (f32*)LC_BUF(buf) + 0x540;
            ValVec3* o = (ValVec3*)pout;
            for (int i = 0; i < pc; i++) {
                ValVec3 d = gGxCameraSide;
                f32 wa;
                f32 a;
                f32 wb;
                f32 w;
                f32 b;
                ValVec3 p;
                w = v->w;
                AddScaledVec3(&p, v->pos, d, w);
                wa = gGxMorphWeights[v->ia];
                wb = gGxMorphWeights[v->ib];
                a = (1.0f / 255) * v->da;
                b = (1.0f / 255) * v->db;
                o->x = p.x;
                o->y = p.y + a * wa + b * wb;
                o->z = p.z;
                v++;
                o++;
            }
        }
        LCQueueWait(0);
        gBoneDeltaYMorphQueue.count = 0;
    }
    OSSetGQR6(OS_GQR_TYPE_S16, 8);
    // Unused: ordinary camera-facing jobs would alternate two locked-cache buffers
    // and copy the positions without adding the offset along the camera's side axis.
    q = &gBoneDeltaQueue;
    count = q->count;
    if (count) {
        u8* in;
        f32* pout;
        u8* pdst;
        int pc;
        u8* cur;
        int buf;
        int c;
        u8* dst;
        DirVtx* src;
        int n;
        DeformJob* next;
        int left;
        next = q->jobs;
        left = count - 1;
        n = next->n;
        src = (DirVtx*)next->src;
        dst = (u8*)next->dst;
        next++;
        c = n > 0x100 ? 0x100 : n;
        cur = LC_BUF(0);
        buf = 1;
        LCLoadData(LC_BUF(0), src, c * 0x10);
        n -= c;
        src += c;
        pc = 0;
        pdst = 0;
        pout = 0;
        for (;;) {
            LCQueueWait(0);
            if (pc > 0) {
                LCStoreData(pdst, pout, (u32)((pc * 0xC + 0x1F) & ~0x1F));
            }
            pdst = dst;
            pc = c;
            in = cur;
            dst += c * 0xC;
            if (n == 0 && left > 0) {
                n = next->n;
                left--;
                src = (DirVtx*)next->src;
                dst = (u8*)next->dst;
                next++;
            }
            c = n > 0x100 ? 0x100 : n;
            if (n > 0) {
                cur = LC_BUF(buf);
                buf = 1 - buf;
                LCLoadData(cur, src, (c * 0x10 + 0x1F) & ~0x1F);
                src += c;
                n -= c;
            }
            if (pc == 0) {
                break;
            }
            pout = (f32*)LC_BUF(buf) + 0x400;
            CopyXYZ(pout, in, pc, 0x10);
        }
        LCQueueWait(0);
        gBoneDeltaQueue.count = 0;
    }
}

// Reverses the shadow volume culling order for mirrored races, selecting back faces for culling first.
void SetDrawMirrored(u8 on) { gDrawMirrored = on; }

// Switches the trophy draw's environment flag on and off. Surfaces taking the flag 2 branch use mode 5 while on.
void SetEnvMapActive(u8 on) { gGxEnvMapActive = on; }
