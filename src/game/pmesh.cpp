// Triangle collision meshes in Excite Race, Challenge, Versus, Tutorial and replays.
// 1. sphcoll.cpp uses meshes embedded in track.sol and named .msh files for phys_mesh obstacles.
//    The separate track.msh lookup finds nothing. SwapPMesh fixes byte order and locates the cells,
//    vertices and triangles in the same buffer.
// 2. Each cell's bounding sphere limits the triangles tested. A sphere centre must be on or in front of
//    the face. Contacts on edges and vertices need the matching flags. Tangency alone gives no point.
// 3. A ray can hit either side. It keeps the closest accepted hit below the caller's limit and returns
//    the stored face normal. MeshShape turns that normal back into world space.
// Unused: the wireframe draw. Talks to: sphcoll, obstacles, res, shapes.h.
#include "game/common.h"
#include "game/shapes.h"
#include "game/res.h"
#include "game/mrender.h"
#include "game/dbgdraw.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"

struct PCell {
    // center and radius bound the cell's triangles, tris[first] to tris[end - 1].
    ValVec3 center;  // offset 0x0
    f32 radius;    // offset 0xC
    s32 first;     // offset 0x10
    s32 end;       // offset 0x14
};

// flags bits 0-2: vertex k is a contact vertex; bits 3-5: edge k is a contact edge.
struct PTri {
    u16 flags;       // offset 0x0
    s16 v[3];        // offset 0x2
    // The face's plane: points p on it have dot(n, p) = d.
    ValVec3 n;       // offset 0x8
    f32 d;           // offset 0x14
    // Outward direction across each edge, v[k] to v[k+1]: a positive dot from v[k] is outside.
    ValVec3 edge[3];  // offset 0x18
};






// Returns a writable pointer to the triangle's stored normal.
static inline ValVec3* TriNormal(PTri* triangle) {
    return &triangle->n;
}

// Work in mesh space, then write up to the incoming *count points in world space and return the count
// through the same pointer. The caller supplies a search radius, which can exceed the physical radius.
void FindSphereMeshContacts(PMesh* mesh, const ValVec3* pos, RVec3* out, int* count, const ValMatrix* mesh_frame,
                            f32 radius) {
    ValVec3 lp;
    if (mesh_frame) {
        InverseTransformPoint(&lp, *pos, mesh_frame);
    } else {
        lp = *pos;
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
            f32 dist = t->d - PSVECDotProduct(&lp, TriNormal(t));
            if (-dist > radius || -dist < 0.0f) {
                continue;
            }
            ValVec3* edge = t->edge;
            ValVec3 proj;
            AddScaledVec3(&proj, lp, *TriNormal(t), dist);
            ValVec3 tv[3];
            tv[0] = mesh->verts[t->v[0]];
            tv[1] = mesh->verts[t->v[1]];
            tv[2] = mesh->verts[t->v[2]];
            f32 ed[3];
            int outIdx[3];
            int outside = 0;
            int inside = -1;
            int k;
            // Count an exact edge hit as outside so the contact still has to pass the feature flags
            for (k = 0; k < 3; k++) {
                ValVec3 d;
                SubtractVec3(&d, proj, tv[k]);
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
                ValVec3 cp = proj;
                // A projection beyond an edge endpoint becomes a vertex test.
                if (outside == 1) {
                    const int k0 = outIdx[0];
                    cp.x = proj.x + edge[k0].x * (-ed[k0]);
                    cp.y = proj.y + edge[k0].y * (-ed[k0]);
                    cp.z = proj.z + edge[k0].z * (-ed[k0]);
                    const int k1 = (k0 + 1) % 3;
                    ValVec3 a = tv[k0];
                    ValVec3 b = tv[k1];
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
                    cp = proj;
                } else if (outside == 2) {
                    int v = (inside + 2) % 3;
                    if (!(flags & (1 << v))) {
                        continue;
                    }
                    cp = tv[v];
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
                    ValVec3 w;
                    if (mesh_frame) {
                        MulVecM(&w, &cp, &mesh_frame->rot);
                        AddVec3(&w, w, mesh_frame->pos);
                    } else {
                        w = cp;
                    }
                    out[n++] = w;
                }
            }
        next:;  // the edge loop jumps here when the sphere is more than its radius outside an edge
        }
    }
    *count = n;
}

// Squared distance of point from the line through origin along dir (unit).
f32 GetSquaredDistanceToLine(const ValVec3* point, const ValVec3* origin, const ValVec3* dir) {
    ValVec3 d;
    SubtractVec3(&d, *point, *origin);
    f32 t = -PSVECDotProduct(&d, dir);
    d.AddScaled(*dir, t);
    return PSVECDotProduct(&d, &d);
}

// For a mesh ray test, keep the nearest hit from the starting point up to but short of the caller's limit.
// Skip cells the line misses and nearly parallel faces. Either side can hit, including the edges within
// rounding tolerance. Give the caller the distance and the face's stored normal only on a hit.
int RaycastPMesh(PMesh* mesh, const ValVec3* org, const ValVec3* dir, f32* t, ValVec3* nrm) {
    ValVec3* n;
    int hit = 0;
    for (int i = 0; i < mesh->numCells; i++) {
        PCell* c = &mesh->cells[i];
        f32 r2 = Sq(c->radius);
        if (GetSquaredDistanceToLine(&c->center, org, dir) > r2) {
            continue;
        }
        for (int j = c->first; j < c->end; j++) {
            PTri* tr = &mesh->tris[j];
            n = TriNormal(tr);
            f32 d = tr->d;
            f32 dn = PSVECDotProduct(dir, n);
            if (FAbs(dn) < 0.001f) {
                continue;
            }
            f32 s = (d - PSVECDotProduct(org, n)) / dn;
            if (s >= 0.0f && s < *t) {
                ValVec3 p;
                AddScaledVec3(&p, *org, *dir, s);
                int in = 1;
                for (int k = 0; k < 3; k++) {
                    ValVec3 v = mesh->verts[tr->v[k]];
                    ValVec3 e;
                    SubtractVec3(&e, p, v);
                    if (PSVECDotProduct(&e, &tr->edge[k]) > FLT_EPSILON) {
                        in = 0;
                    }
                }
                if (in) {
                    *t = s;
                    hit = 1;
                    *nrm = *n;
                }
            }
        }
    }
    return hit;
}


// Byte-swaps a loaded collision mesh in place: its header, then, with cells, verts and tris pointed at the tables that
// follow it in that order, every cell, vertex and triangle (flags, vertex indices, edge planes, normal and d).
void SwapPMesh(PMesh* mesh) {
    int i;
    SwapWords(mesh, sizeof(PMesh) / sizeof(u32));
    u8* tableCursor = (u8*)(mesh + 1);  // the tables start right after the header
    mesh->cells = (PCell*)tableCursor;
    tableCursor += mesh->numCells * sizeof(PCell);
    mesh->verts = (ValVec3*)tableCursor;
    tableCursor += mesh->numVerts * sizeof(ValVec3);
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
        SwapWords(TriNormal(t), 3);
        SwapWord(&t->d);
    }
}

// Ask for PMsh version 1 and byte-swap it on the first fetch. The track.msh request returns null.
PMesh* LoadPMesh(const char* name) {
    u32 ver = 1;
    bool swapped = 0;
    PMesh* m = (PMesh*)ResourceGet(name, 'PMsh', &ver, 0, 0, &swapped);
    if (swapped) {
        SwapPMesh(m);
    }
    return m;
}

// Release the named shape's mesh reference. The track.msh lookup left no separate track mesh to release.
void ReleasePMesh(PMesh* mesh) { ReleaseResource(mesh); }

// Unused: MeshShape::DrawDebug has no live caller. Draw the three edges unless the face points away.
void DrawPMeshWireframe(PMesh* mesh, const ValMatrix* xf) {
    ValMatrix f;
    if (xf) {
        f = *xf;
    } else {
        f.Identity();
    }
    ValMatrix cam;
    GetRenderCamera(&cam);
    for (int i = 0; i < mesh->numTris; i++) {
        PTri* t = &mesh->tris[i];
        ValVec3 v[3];
        for (int k = 0; k < 3; k++) {
            MulVecM(&v[k], &mesh->verts[t->v[k]], &f.rot);
            AddVec3(&v[k], v[k], f.pos);
        }
        ValVec3 e1;
        ValVec3 e2;
        ValVec3 nrm;
        ValVec3 d;
        SubtractVec3(&e1, v[1], v[0]);
        SubtractVec3(&e2, v[2], v[0]);
        PSVECCrossProduct(&e1, &e2, &nrm);
        SubtractVec3(&d, v[0], cam.pos);
        if (PSVECDotProduct(&nrm, &d) > 0.0f) {
            continue;
        }
        DrawLineSegment(&v[0], &v[1], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[1], &v[2], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[2], &v[0], 0x80FFFF00, 0.2f);
    }
}
