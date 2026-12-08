// Physics collision meshes (0x801CF080-0x801D02B0): "PMsh" resources of bounding-sphere cells over
// triangles (plane, per-edge inward planes, vertex/edge flags), with a sphere contact query, a raycast,
// the endian swap/relocation on load and a back-face-culled wireframe debug draw. Names are guesses.
#include "game/common.h"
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
void DrawLineSegment(const PVec3* a, const PVec3* b, u32 color, f32 width);
}

extern f32 __float_epsilon[];  // FLT_EPSILON


static inline void MulVec(PVec3* out, const PVec3* in, const PFrame* m) {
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


ModuleTag lbl_8055E8A8;
u32 lbl_8055E8B0 = ARGB(0xFF, 0xFF, 0, 0);

extern "C" {

// Contact points of a sphere (pos, radius) with the mesh placed at xf (or untransformed). Writes up to
// *count points to out and returns the number written in *count.
void FindSphereMeshContacts(PMesh* mesh, const PVec3* pos, PVec3* out, int* count, const PFrame* xf, f32 radius) {
    PVec3 lp;
    if (xf) {
        lp.x = pos->x - xf->pos.x;
        lp.y = pos->y - xf->pos.y;
        lp.z = pos->z - xf->pos.z;
        f32 x = Dot3(lp.x, xf->x.x, lp.y, xf->x.y, lp.z, xf->x.z);
        f32 y = Dot3(lp.x, xf->y.x, lp.y, xf->y.y, lp.z, xf->y.z);
        f32 z = Dot3(lp.x, xf->z.x, lp.y, xf->z.y, lp.z, xf->z.z);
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
        if (PSVECSquareDistance((const Vec*)&c->center, (const Vec*)&lp) > (c->radius + radius) * (c->radius + radius)) {
            continue;
        }
        int j;
        for (j = c->first; j < c->end; j++) {
            PTri* t = &mesh->tris[j];
            f32 dist = t->d - PSVECDotProduct((const Vec*)&lp, (const Vec*)&t->n);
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
                f32 e = PSVECDotProduct((const Vec*)&d, (const Vec*)&t->edge[k]);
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
                    f32 dab = PSVECSquareDistance((const Vec*)&a, (const Vec*)&b);
                    f32 dca = PSVECSquareDistance((const Vec*)&cp, (const Vec*)&a);
                    f32 dcb = PSVECSquareDistance((const Vec*)&cp, (const Vec*)&b);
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
                if (PSVECSquareDistance((const Vec*)&cp, (const Vec*)&lp) < radius * radius && n < max) {
                    PVec3 w;
                    if (xf) {
                        MulVec(&w, &cp, xf);
                        w.x += xf->pos.x;
                        w.y += xf->pos.y;
                        w.z += xf->pos.z;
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
f32 GetSquaredDistanceToLine(const PVec3* p, const PVec3* o, const PVec3* dir) {
    PVec3 d;
    d.x = p->x - o->x;
    d.y = p->y - o->y;
    d.z = p->z - o->z;
    f32 t = -PSVECDotProduct((const Vec*)&d, (const Vec*)dir);
    d.x += dir->x * t;
    d.y += dir->y * t;
    d.z += dir->z * t;
    return PSVECDotProduct((const Vec*)&d, (const Vec*)&d);
}

// Ray against the mesh; *t holds the current best distance and is lowered on a hit.
static inline PVec3* TriNormal(PTri* tr) {
    return &tr->n;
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
            f32 dn = PSVECDotProduct((const Vec*)dir, (const Vec*)n);
            if ((f32)__fabs(dn) < 0.001f) {
                continue;
            }
            f32 s = (d - PSVECDotProduct((const Vec*)org, (const Vec*)n)) / dn;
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
                    if (PSVECDotProduct((const Vec*)&e, (const Vec*)&tr->edge[k]) > __float_epsilon[0]) {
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


/* Helper names unproven: per-element byte swaps. */
/* Helper names unproven: one byte-swap scratch owned by the caller (meshswap FixMeshHeaders shape) */
#if defined(__MWERKS__) || defined(GAME_FILE_DATA_NEEDS_SWAP)
static inline void SwapWordS(void* p, u8& t) { u8* b = (u8*)p; t = b[0]; b[0] = b[3]; b[3] = t; t = b[1]; b[1] = b[2]; b[2] = t; }
static inline void SwapHalfS(void* p, u8& t) { u8* b = (u8*)p; t = b[0]; b[0] = b[1]; b[1] = t; }
#else  // PORT: file data is already in host byte order (game/byteswap.h)
static inline void SwapWordS(void*, u8&) {}
static inline void SwapHalfS(void*, u8&) {}
#endif
/* Helper name unproven: swaps the vector word by word. */
static inline void SwapVec(PVec3* v, u8& sc) {
    f32* f = &v->x;
    for (int j = 0; j < sizeof(PVec3) / sizeof(f32); j++) {
        SwapWordS(&f[j], sc);
    }
}

static inline void SwapCell(PCell* c, u8& sc) {
    SwapVec(&c->center, sc);
    SwapWordS(&c->radius, sc);
    SwapWordS(&c->first, sc);
    SwapWordS(&c->end, sc);
}

/* The header is swapped as a loop over its six words (SwapWordB per word; the trackmod FlareSourceTMH::Swap
   spelling): before unrolling, the byte addresses have no known offset, so their alias is the whole object and the
   scheduler keeps every byte load/store in order while still moving the field loads and loop counters (retail).
   Written as six SwapWord(&m->field) calls the bytes get exact offsets and interleave. (TC 2026-11-22, schedray) */
/* Helper name/ownership unproven: complete cell operation owns its actual record cursor and swap workspace. */
static inline void SwapCells(PMesh* m) {
    int i;
    u8* p;
    int off;
    u8 sc;
    for (i = 0, off = 0; i < m->numCells; off += sizeof(m->cells[0]), i++) {
        p = (u8*)m->cells + off;
        SwapCell((PCell*)p, sc);
    }
}
/* Helper names unproven: per-table swap loops. The triangle record is swapped in place with the loop's own
   v/e sub-pointers (locals declared between i and off, the record pointer before the counter). Their addi forms
   live until register allocation and are folded into displacements only afterwards (post-RA ADDI_L_S), so they
   take r6/r7 and push the counter/pointer to retail's r8/r9 (FACTS ADDPROP-ONE-LINK-PER-INVOCATION; Fable/TC 2026-11-30). */
static inline void SwapTris(PMesh* m) {
    u8* p;
    int i;
    s16* v;
    PVec3* e;
    int off;
    u8 sc;
    int k;
    for (i = 0, off = 0; i < m->numTris; off += sizeof(m->tris[0]), i++) {
        p = (u8*)m->tris + off;
        SwapHalfS(&((PTri*)p)->flags, sc);
        v = ((PTri*)p)->v;
        e = ((PTri*)p)->edge;
        for (k = 0; k < 3; k++, v++, e++) {
            SwapHalfS(v, sc);
            SwapVec(e, sc);
        }
        SwapVec(&((PTri*)p)->n, sc);
        SwapWordS(&((PTri*)p)->d, sc);
    }
}
/* Helper name unproven: straight three-word vector swap for the vertex table. */
static inline void SwapVec3(PVec3* v, u8& sc) {
    SwapWordS(&v->x, sc);
    SwapWordS(&v->y, sc);
    SwapWordS(&v->z, sc);
}
/* Helper name unproven */
// PROVISIONAL vertex operation: same real counted record/byte-stride ownership as the cell operation.
static inline void SwapVerts(PMesh* m) {
    int i;
    u8* p;
    int off;
    u8 sc;
    for (i = 0, off = 0; i < m->numVerts; off += sizeof(PVec3), i++) {
        p = (u8*)m->verts + off;
        SwapVec3((PVec3*)p, sc);
    }
}
// PROVISIONAL resource-slice API: returned table starts and the updated cursor are all consumed.
static inline u8* TakeTableBytes(u8*& cursor, u32 bytes) {
    u8* start = cursor;
    cursor += bytes;
    return start;
}
/* Header words indexed as a u32 array (spelling unproven): no constant propagation is needed for the six
   addresses, so AddPropagation's third invocation never runs and the triangle sub-pointers survive to allocation. */
void SwapPMesh(PMesh* m) {
    int i;
    for (i = 0; i < 6; i++) {
        SwapWordB((u8*)&((u32*)m)[i]);
    }
    u8* tableCursor = (u8*)(m + 1);
    m->cells = (PCell*)TakeTableBytes(tableCursor, m->numCells * sizeof(PCell));
    m->verts = (PVec3*)TakeTableBytes(tableCursor, m->numVerts * sizeof(PVec3));
    m->tris = (PTri*)tableCursor;
    SwapCells(m);
    SwapVerts(m);
    SwapTris(m);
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

void fn_801CFF14(PMesh* m) { ReleaseResource(m); }

// Wireframe of the mesh's front faces.
void DrawPMeshWireframe(PMesh* m, const PFrame* xf) {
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
    for (int i = 0; i < m->numTris; i++) {
        PTri* t = &m->tris[i];
        PVec3 v[3];
        for (int k = 0; k < 3; k++) {
            MulVec(&v[k], &m->verts[t->v[k]], &f);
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
        PSVECCrossProduct((const Vec*)&e1, (const Vec*)&e2, (Vec*)&nrm);
        d.x = v[0].x - cam.pos.x;
        d.y = v[0].y - cam.pos.y;
        d.z = v[0].z - cam.pos.z;
        if (PSVECDotProduct((const Vec*)&nrm, (const Vec*)&d) > 0.0f) {
            continue;
        }
        DrawLineSegment(&v[0], &v[1], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[1], &v[2], 0x80FFFF00, 0.2f);
        DrawLineSegment(&v[2], &v[0], 0x80FFFF00, 0.2f);
    }
}

}  // extern "C"
