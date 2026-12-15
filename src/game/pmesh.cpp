// Physics collision meshes (0x801CF080-0x801D02B0): "PMsh" resources of bounding-sphere cells over
// triangles (plane, per-edge inward planes, vertex/edge flags), with a sphere contact query, a raycast,
// the endian swap/relocation on load and a back-face-culled wireframe debug draw. Names are guesses.
// Talks to: res, sphcoll.
#include "game/common.h"
#include "game/dbgdraw.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"

struct PFrame {
    PVec3 x;    // offset 0x0
    PVec3 y;    // offset 0xC
    PVec3 z;    // offset 0x18
    PVec3 pos;  // offset 0x24
};

struct PCell {
    PVec3 center;  // offset 0x0
    f32 radius;    // offset 0xC
    s32 first;     // offset 0x10
    s32 end;       // offset 0x14
};

// flags bits 0-2: vertex k is a contact vertex; bits 3-5: edge k is a contact edge.
struct PTri {
    u16 flags;       // offset 0x0
    s16 v[3];        // offset 0x2
    PVec3 n;         // offset 0x8
    f32 d;           // offset 0x14
    PVec3 edge[3];   // offset 0x18
};

struct PMesh {
    PCell* cells;    // offset 0x0
    s32 numCells;    // offset 0x4
    PVec3* verts;    // offset 0x8
    s32 numVerts;    // offset 0xC
    PTri* tris;      // offset 0x10
    s32 numTris;     // offset 0x14
};

extern "C" {
void* ResourceGet(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
void ReleaseResource(void* res);
void GetRenderCamera(PFrame* cam);
}

extern f32 __float_epsilon[];  // FLT_EPSILON




extern "C" {

// Contact points of a sphere (pos, radius) with the mesh placed at xf (or untransformed). Writes up to
// *count points to out and returns the number written in *count.
void FindSphereMeshContacts(PMesh* mesh, const PVec3* pos, PVec3* out, int* count, const PFrame* mesh_frame, f32 radius) {
    PVec3 lp;
    if (mesh_frame) {
        lp.x = pos->x - mesh_frame->pos.x;
        lp.y = pos->y - mesh_frame->pos.y;
        lp.z = pos->z - mesh_frame->pos.z;
        f32 x = Dot3(lp.x, mesh_frame->x.x, lp.y, mesh_frame->x.y, lp.z, mesh_frame->x.z);
        f32 y = Dot3(lp.x, mesh_frame->y.x, lp.y, mesh_frame->y.y, lp.z, mesh_frame->y.z);
        f32 z = Dot3(lp.x, mesh_frame->z.x, lp.y, mesh_frame->z.y, lp.z, mesh_frame->z.z);
        lp.x = x;
        lp.y = y;
        lp.z = z;
    } else {
        lp.x = pos->x;
        lp.y = pos->y;
        lp.z = pos->z;
    }
    int n = 0;
    int max = *count;
    for (int i = 0; i < mesh->numCells; i++) {
        PCell* c = &mesh->cells[i];
        if (PSVECSquareDistance(&c->center, &lp) > (c->radius + radius) * (c->radius + radius)) {
            continue;
        }
        int j;
        for (j = c->first; j < c->end; j++) {
            PTri* t = &mesh->tris[j];
            f32 dist = t->d - PSVECDotProduct(&lp, &t->n);
            if (-dist > radius || -dist < 0.0f) {
                continue;
            }
            PVec3* edge = t->edge;
            PVec3 proj;
            proj.x = lp.x + t->n.x * dist;
            proj.y = lp.y + t->n.y * dist;
            proj.z = lp.z + t->n.z * dist;
            PVec3 tv[3];
            tv[0] = mesh->verts[t->v[0]];
            tv[1] = mesh->verts[t->v[1]];
            tv[2] = mesh->verts[t->v[2]];
            f32 ed[3];
            int outIdx[3];
            int outside = 0;
            int inside = -1;
            int k;
            for (k = 0; k < 3; k++) {
                PVec3 d;
                d.x = proj.x - tv[k].x;
                d.y = proj.y - tv[k].y;
                d.z = proj.z - tv[k].z;
                f32 e = PSVECDotProduct(&d, &t->edge[k]);
                if (e > radius) {
                    goto next;
                }
                if (e >= 0.0f) {
                    outIdx[outside++] = k;
                } else {
                    inside = k;
                }
                ed[k] = e;
            }
            if (outside == 3) {
                continue;
            }
            {
                u16 flags = t->flags;
                PVec3 cp = proj;
                if (outside == 1) {
                    const int k0 = outIdx[0];
                    cp.x = proj.x + edge[k0].x * (-ed[k0]);
                    cp.y = proj.y + edge[k0].y * (-ed[k0]);
                    cp.z = proj.z + edge[k0].z * (-ed[k0]);
                    const int k1 = (k0 + 1) % 3;
                    PVec3 a = tv[k0];
                    PVec3 b = tv[k1];
                    f32 dab = PSVECSquareDistance(&a, &b);
                    f32 dca = PSVECSquareDistance(&cp, &a);
                    f32 dcb = PSVECSquareDistance(&cp, &b);
                    if (dca > dab) {
                        inside = k1 - 2;
                        outside = 2;
                    } else if (dcb > dab) {
                        outside = 2;
                        inside = k0 - 2;
                    }
                }
                if (outside == 0) {
                    cp.x = proj.x;
                    cp.y = proj.y;
                    cp.z = proj.z;
                } else if (outside == 2) {
                    int v = (inside + 2) % 3;
                    if (!(flags & (1 << v))) {
                        continue;
                    }
                    cp.x = tv[v].x;
                    cp.y = tv[v].y;
                    cp.z = tv[v].z;
                } else if (outside == 1) {
                    const int k0 = outIdx[0];
                    if (!(flags & (1 << (k0 + 3)))) {
                        continue;
                    }
                    cp.x = proj.x + edge[k0].x * (-ed[k0]);
                    cp.y = proj.y + edge[k0].y * (-ed[k0]);
                    cp.z = proj.z + edge[k0].z * (-ed[k0]);
                }
                if (PSVECSquareDistance(&cp, &lp) < radius * radius && n < max) {
                    PVec3 w;
                    if (mesh_frame) {
                        MulVecM(&w, &cp, mesh_frame);
                        w.x += mesh_frame->pos.x;
                        w.y += mesh_frame->pos.y;
                        w.z += mesh_frame->pos.z;
                    } else {
                        w.x = cp.x;
                        w.y = cp.y;
                        w.z = cp.z;
                    }
                    out[n++] = w;
                }
            }
        next:;
        }
    }
    *count = n;
}

// Squared distance of p from the line through o along dir (unit).
f32 GetSquaredDistanceToLine(const PVec3* point, const PVec3* origin, const PVec3* dir) {
    PVec3 d;
    d.x = point->x - origin->x;
    d.y = point->y - origin->y;
    d.z = point->z - origin->z;
    f32 t = -PSVECDotProduct(&d, dir);
    d.x += dir->x * t;
    d.y += dir->y * t;
    d.z += dir->z * t;
    return PSVECDotProduct(&d, &d);
}

// Ray against the mesh; *t holds the current best distance and is lowered on a hit.
static inline PVec3* TriNormal(PTri* triangle) {
    return &triangle->n;
}

int RaycastPMesh(PMesh* mesh, const PVec3* org, const PVec3* dir, f32* t, PVec3* nrm) {
    PVec3* n;
    int hit = 0;
    for (int i = 0; i < mesh->numCells; i++) {
        PCell* c = &mesh->cells[i];
        f32 r2 = c->radius * c->radius;
        if (GetSquaredDistanceToLine(&c->center, org, dir) > r2) {
            continue;
        }
        for (int j = c->first; j < c->end; j++) {
            PTri* tr = &mesh->tris[j];
            n = TriNormal(tr);
            f32 d = tr->d;
            f32 dn = PSVECDotProduct(dir, n);
            if ((f32)__fabs(dn) < 0.001f) {
                continue;
            }
            f32 s = (d - PSVECDotProduct(org, n)) / dn;
            if (s >= 0.0f && s < *t) {
                PVec3 p;
                p.x = org->x + dir->x * s;
                p.y = org->y + dir->y * s;
                p.z = org->z + dir->z * s;
                int in = 1;
                for (int k = 0; k < 3; k++) {
                    PVec3 v = mesh->verts[tr->v[k]];
                    PVec3 e;
                    e.x = p.x - v.x;
                    e.y = p.y - v.y;
                    e.z = p.z - v.z;
                    if (PSVECDotProduct(&e, &tr->edge[k]) > __float_epsilon[0]) {
                        in = 0;
                    }
                }
                if (in) {
                    *t = s;
                    hit = 1;
                    nrm->x = n->x;
                    nrm->y = n->y;
                    nrm->z = n->z;
                }
            }
        }
    }
    return hit;
}


/* Helper name unproven: byte-swaps a run of 32-bit fields in place. */
static inline void SwapWords(void* p, int count) {
    u32* w = (u32*)p;
    for (int j = 0; j < count; j++) {
        SwapWord(&w[j]);
    }
}
// PROVISIONAL resource-slice API: returned table starts and the updated cursor are all consumed.
static inline u8* TakeTableBytes(u8*& cursor, u32 bytes) {
    u8* start = cursor;
    cursor += bytes;
    return start;
}
void SwapPMesh(PMesh* mesh) {
    int i;
    SwapWords(mesh, sizeof(PMesh) / sizeof(u32));
    u8* tableCursor = (u8*)(mesh + 1);
    mesh->cells = (PCell*)TakeTableBytes(tableCursor, mesh->numCells * sizeof(PCell));
    mesh->verts = (PVec3*)TakeTableBytes(tableCursor, mesh->numVerts * sizeof(PVec3));
    mesh->tris = (PTri*)tableCursor;
    for (i = 0; i < mesh->numCells; i++) {
        SwapWords(&mesh->cells[i], sizeof(PCell) / sizeof(u32));
    }
    for (i = 0; i < mesh->numVerts; i++) {
        SwapWords(&mesh->verts[i], 3);
    }
    for (i = 0; i < mesh->numTris; i++) {
        PTri* t = &mesh->tris[i];
        SwapHalf(&t->flags);
        for (int k = 0; k < 3; k++) {
            SwapHalf(&t->v[k]);
            SwapWords(&t->edge[k], 3);
        }
        SwapWords(&t->n, 3);
        SwapWord(&t->d);
    }
}

PMesh* LoadPMesh(const char* name) {
    u32 ver = 1;
    u8 swapped = 0;
    PMesh* m = (PMesh*)ResourceGet(name, 'PMsh', &ver, 0, 0, &swapped);
    if (swapped) {
        SwapPMesh(m);
    }
    return m;
}

void ReleasePMesh(PMesh* mesh) { ReleaseResource(mesh); }

// Wireframe of the mesh's front faces.
void DrawPMeshWireframe(PMesh* mesh, const PFrame* xf) {
    PFrame f;
    if (xf) {
        f = *xf;
    } else {
        f.x.x = 1.0f;
        f.x.y = 0.0f;
        f.x.z = 0.0f;
        f.y.x = 0.0f;
        f.y.y = 1.0f;
        f.y.z = 0.0f;
        f.z.x = 0.0f;
        f.z.y = 0.0f;
        f.z.z = 1.0f;
        f.pos.x = 0.0f;
        f.pos.y = 0.0f;
        f.pos.z = 0.0f;
    }
    PFrame cam;
    GetRenderCamera(&cam);
    for (int i = 0; i < mesh->numTris; i++) {
        PTri* t = &mesh->tris[i];
        PVec3 v[3];
        for (int k = 0; k < 3; k++) {
            MulVecM(&v[k], &mesh->verts[t->v[k]], &f);
            v[k].x += f.pos.x;
            v[k].y += f.pos.y;
            v[k].z += f.pos.z;
        }
        PVec3 e1;
        PVec3 e2;
        PVec3 nrm;
        PVec3 d;
        e1.x = v[1].x - v[0].x;
        e1.y = v[1].y - v[0].y;
        e1.z = v[1].z - v[0].z;
        e2.x = v[2].x - v[0].x;
        e2.y = v[2].y - v[0].y;
        e2.z = v[2].z - v[0].z;
        PSVECCrossProduct(&e1, &e2, &nrm);
        d.x = v[0].x - cam.pos.x;
        d.y = v[0].y - cam.pos.y;
        d.z = v[0].z - cam.pos.z;
        if (PSVECDotProduct(&nrm, &d) > 0.0f) {
            continue;
        }
        DrawLineSegment(&v[0], &v[1], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[1], &v[2], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[2], &v[0], 0x80FFFF00, 0.2f);
    }
}

}  // extern "C"
