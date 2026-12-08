// Model lists (0x802CCBC0-0x802CE344, mlist.cpp): a baked, byte-swapped list of draw batches for a scene
// (bounding spheres, portal-ish boxes, culled pieces, display-list strips grouped by texture) plus a set of
// render objects. Calc culls everything against the camera once a frame and fills the shared visibility
// bytes; Flush draws one texture-priority band. Names are guesses apart from the strings.
#include "game/common.h"
#include <revolution/MTX/vec.h>
#include "game/byteswap.h"

extern "C" {
void* memset(void* p, int c, u32 n);
void* memcpy(void* d, const void* s, u32 n);
int strcasecmp(const char* a, const char* b);
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
double tan(double x);
}

// MVec3: valvec3.h's ValVec3.
struct MVec4 {
    f32 x, y, z, w;
};

struct MMtx {
    f32 m[12];
};

#include "game/mtx33.h"
#include "game/mathutil.h"


// A projection row as two constructor-less pairs: CalcMList passes three of these BY VALUE, so each pair of the
// argument copies moves as one 8-byte block (lfd/stfd) like retail. The last float is never written (retail copies
// it uninitialised). Names unproven.
struct F2Plain {
    f32 a, b;
};

struct F4 {
    F4() {}
    F4(f32 x, f32 y, f32 z) {
        lo.a = x;
        lo.b = y;
        hi.a = z;
    }
    F2Plain lo, hi;
};

class MList;

class MLObj {
public:
    virtual ~MLObj(void);
    virtual void Calc(MList* m);
    virtual int Priority(void);
    virtual void Flush(MList* m);
};

// A (0x10): bounding sphere of a group.
struct MLSphere {
    ValVec3 c;
    f32 r;
};

// B (0x20): a box tested against the eye, gated by its sphere.
struct MLBox {
    ValVec3 ext;    // offset 0x0
    u16 sphere;   // offset 0xC
    u16 padE;
    ValVec3 c;      // offset 0x10
    f32 pad1C;
};

// C (0x20): a culled piece.
struct MLPiece {
    MLSphere s;   // offset 0x0
    u16 ref;      // offset 0x10 (visibility slot of its parent)
    u16 flags;    // offset 0x12 (0x40: hidden)
    u8 pad[0xC];
};

struct MLPrim {
    u8 pad[8];
    f32 size;     // offset 0x8
};

// D (0xC): one strip.
struct MLStrip {
    u16 ref;        // offset 0x0
    u16 flags;      // offset 0x2
    u16 mtx;        // offset 0x4
    u16 pad6;
    MLPrim* prim;   // offset 0x8
};

// E (0x1C): a texture batch over a run of strips.
struct MLBatch {
    char name[16];  // offset 0x0
    s32 tex;        // offset 0x10
    s32 start;      // offset 0x14
    s32 end;        // offset 0x18
};

struct MLRange {
    // Widens the range to cover batch i.
    void Add(int i) {
        lo = i < lo ? i : lo;
        hi = i + 1 > hi ? i + 1 : hi;
    }
    s32 lo;     // offset 0x0 (first batch)
    s32 hi;     // offset 0x4 (last batch + 1)
    s32 first;  // offset 0x8 (first object)
    s32 end;    // offset 0xC (last object + 1)
};

template <class T>
struct MLArray {
    s32 n;
    T* p;
};

class MList {
public:
    u32 magic;                 // offset 0x0
    u32 version;               // offset 0x4
    u32 flags;                 // offset 0x8 (1: fixed up, 2: prepared)
    u32 unkC;                  // offset 0xC
    MLArray<MLSphere> a;       // offset 0x10
    MLArray<MLBox> b;          // offset 0x18
    MLArray<MLPiece> c;        // offset 0x20
    MLArray<MLStrip> d;        // offset 0x28
    MLArray<MLBatch> e;        // offset 0x30
    MLRange ranges[5];         // offset 0x38
    s32 numObjs;               // offset 0x88
    s32 maxObjs;               // offset 0x8C
    MLObj** objs;              // offset 0x90
};

struct RenderCtx {
    u8 vis[0x64];      // offset 0x0
    void* mtx[256];    // offset 0x64
};

extern "C" {
void SetScratchOwner(const char* name);
void fn_801293D0(void);
void CopyCourseData(void* buf);
void CopyTextureData(void* buf);
const PlainValMatrix* GetCameraMatrix(void);
void BeginTexturedDraw(s32 tex);
void EndTexturedDraw(void);
int TestPointVisibility(const ValVec3* c, u8* clip, f32* dist, f32 r);
void GetProjectionParams(f32* fov, f32* znear, f32* zfar, f32* aspect);
s32 LoadTextureByName(const char* name, s32 key);
void gxForgetTexture(s32 id);
s32 GetTexturePriority(s32 id);
s32 GetTexturePriority2(s32 id);
void NoteTextureDrawSize(s32 id, f32 dist, f32 scale);
void* AddLightSet(const void* m);
void UseGxLightSet(void* m);
void DrawSurfWithState(MLPrim* p);
void fn_802DB2A0(void);
u8* fn_802DB2A8(s32 n);
void fn_802DB2B0(s32 n);
void GamePanic(const char* fmt, ...);
}

extern RenderCtx* gScratchBuffer;

u8 lbl_804C1480[0x4000];   // profile buffer
f32 lbl_804C5480[100];     // on-screen size per visibility slot
PlainValMatrix lbl_804C5610;         // camera of the last calc
u8 lbl_804C5640[0x10];

ModuleTag lbl_8055FCC8;
u32 lbl_8055FCD0 = ARGB(0xFF, 0xFF, 0, 0);
f32 lbl_8055FCD4 = tan(DegToRad(37.5f));  // tan(fov / 2)
MList* lbl_8055FCD8;   // list being drawn
u8 lbl_8055FCDC;       // last cull result
f32 lbl_8055FCE0;      // last cull distance

f32 lbl_8055D0A0 = 0.1f;
f32 lbl_8055D0A4 = 1000.0f;

template <class T>
inline void Relocate(T*& p, u32 base);


template <class T>
static inline void SwapItems(T& a, T& b) {
    T t = a;
    a = b;
    b = t;
}

// Helper name unproven: SwapItems one and two inline levels deeper. Nested inline calls are expanded after every
// top-level one, so their temporaries are numbered later (SwapAndRelocateMList's header: retail colours the three outer-pair
// temps first, then the inner pairs of words 0, 2, 1).
template <class T>
static inline void SwapItems2(T& a, T& b) {
    SwapItems(a, b);
}

template <class T>
static inline void SwapItems3(T& a, T& b) {
    SwapItems2(a, b);
}

// Cull is two inlines: retail's frame has both ValVec3 c objects below every other 16-byte local, i.e. created by
// a nested inline expanded after the first level (stackfit 2026-11-24). Names unproven.
static inline u8 CullPoint(const ValVec3& p, f32 r) {  // name unproven
    ValVec3 c;
    u8 clip;
    c.x = p.x;
    c.y = p.y;
    c.z = p.z;
    if (TestPointVisibility(&c, &clip, &lbl_8055FCE0, r)) {
        lbl_8055FCDC = clip ? 0x81 : 1;
    } else {
        lbl_8055FCDC = 0;
    }
    return lbl_8055FCDC;
}
static inline u8 Cull(const MLSphere* sp) {
    MLSphere s = *sp;
    return CullPoint(s.c, s.r);
}

extern "C" {

void fn_802CCBC0(const Mtx33* r, F4 a, F4 b, F4 c) {}

u8 CheckBoxFrustumCull(const MLBox* e, MVec4 eye, f32 a, f32 b) {
    MVec4 w;
    ValVec3 d;
    MVec4 v = *(MVec4*)&e->ext;
    memcpy(&w, &v, sizeof(w));
    d.x = eye.x - e->c.x;
    d.y = eye.y - e->c.y;
    d.z = eye.z - e->c.z;
    f32 r = b * (a + PSVECDotProduct((const Vec*)&d, (const Vec*)&d));
    MVec4 u = w;
    u32 code = 0;
    if (u.x > r) {
        code |= 1;
    }
    if (u.x < -r) {
        code |= 2;
    }
    if (u.y > r) {
        code |= 4;
    }
    if (u.y < -r) {
        code |= 8;
    }
    if (u.z > r) {
        code |= 0x10;
    }
    if (u.z < -r) {
        code |= 0x20;
    }
    return ~code & 0x15;
}

int CompareMLBatches(const void* pa, const void* pb) {
    const MLBatch* a = (const MLBatch*)pa;
    const MLBatch* b = (const MLBatch*)pb;
    s32 x = GetTexturePriority(a->tex);
    s32 y = GetTexturePriority(b->tex);
    if (x != y) {
        return x - y;
    }
    x = GetTexturePriority2(a->tex);
    y = GetTexturePriority2(b->tex);
    if (x != y) {
        return x - y;
    }
    if (a->tex == -1) {
        return 1;
    }
    if (b->tex == -1) {
        return -1;
    }
    return strcasecmp(a->name, b->name);
}

int SortByPriority(const void* pa, const void* pb) {
    MLObj* a = *(MLObj**)pa;
    MLObj* b = *(MLObj**)pb;
    return a->Priority() - b->Priority();
}

void SortAndInitializeRenderBatches(MList* m) {
    for (int i = 0; i < m->e.n; i++) {
        MLBatch* e = &m->e.p[i];
        e->tex = LoadTextureByName(e->name, 0);
    }
    qsort(m->e.p, m->e.n, sizeof(MLBatch), CompareMLBatches);
    for (int i = 0; i < m->e.n; i++) {
        MLBatch* e = &m->e.p[i];
        int n = e->end - e->start;
        MLStrip* d = &m->d.p[e->start];
        for (int j = 0; j < n / 2; j++) {
            SwapItems(d[j], d[n - j - 1]);
        }
    }
    qsort(m->objs, m->numObjs, sizeof(MLObj*), SortByPriority);
    memset(m->ranges, 0, sizeof(m->ranges));
    for (int p = 0; p < 5; p++) {
        m->ranges[p].lo = m->e.n;
        m->ranges[p].hi = -1;
        m->ranges[p].first = 0;
        m->ranges[p].end = 0;
        for (int j = 0; j < m->numObjs; j++) {
            if (m->objs[j]->Priority() == p) {
                m->ranges[p].first = j;
                j++;
                m->ranges[p].end = j;
                for (; j < m->numObjs; j++) {
                    if (m->objs[j]->Priority() != p) {
                        break;
                    }
                    m->ranges[p].end++;
                }
                break;
            }
        }
    }
    for (int i = 0; i < m->e.n; i++) {
        s32 pr = GetTexturePriority(m->e.p[i].tex);
        int cls = 0;
        if (pr == 1) {
            cls = 0;
        } else if (pr == 2 || pr == 3) {
            cls = 1;
        } else if (pr == 4) {
            cls = 2;
        } else if (pr >= 5 && pr <= 8) {
            cls = 3;
        } else if (pr == 9) {
            cls = 4;
        } else {
            GamePanic("mlist: unhandled priority %d", pr);
        }
        m->ranges[cls].Add(i);
    }
    m->flags |= 2;
}

void ReleaseMList(MList* m) {
    int i;
    for (i = 0; i < m->e.n; i++) {
        MLBatch* e = &m->e.p[i];
        gxForgetTexture(e->tex);
        e->tex = -2;
    }
    for (i = 0; i < m->numObjs; i++) {
        delete m->objs[i];
        m->objs[i] = 0;
    }
    m->numObjs = 0;
    m->flags &= ~2;
}

void AddMListObject(MList* m, MLObj* o) { m->objs[m->numObjs++] = o; }

void fn_802CD33C(MList* m, int i, int on) {
    if (on) {
        m->c.p[i].flags &= ~0x40;
    } else {
        m->c.p[i].flags |= 0x40;
    }
}

static inline void MulVecT(ValVec3* out, const ValVec3* in, const Mtx33* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->xx, in->y, m->xy, in->z, m->xz);
        f32 y = Dot3(in->x, m->yx, in->y, m->yy, in->z, m->yz);
        f32 z = Dot3(in->x, m->zx, in->y, m->zy, in->z, m->zz);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->xx, in->y, m->xy, in->z, m->xz);
        out->y = Dot3(in->x, m->yx, in->y, m->yy, in->z, m->yz);
        out->z = Dot3(in->x, m->zx, in->y, m->zy, in->z, m->zz);
    }
}

static inline void SetIdentity(PlainValMatrix* m) {
    m->basis[0].x = 1.0f;
    m->basis[0].y = 0.0f;
    m->basis[0].z = 0.0f;
    m->basis[1].x = 0.0f;
    m->basis[1].y = 1.0f;
    m->basis[1].z = 0.0f;
    m->basis[2].x = 0.0f;
    m->basis[2].y = 0.0f;
    m->basis[2].z = 1.0f;
    m->origin.x = 0.0f;
    m->origin.y = 0.0f;
    m->origin.z = 0.0f;
}

// opt_lifetimes off comes from the unit-wide flag in configure.py (per-file flag rule, FACTS 2026-11-16)
// gx.cpp's Invert (rows copied as 12-byte array blocks, transpose, rotated and negated origin). Here each swap has
// its own temporary (one shared t serialises the swaps), declared xz, yz, xy (numbering, 2026-11-24). Retail
// copies each camera row as lfd + lwz only when the source local is a PlainValMatrix (basis[] array member); an
// Mtx33-field view of the same bytes gives word copies (2026-11-24). The two copies should share one header.
struct MRow3 {
    f32 v[3];
};
static inline void Invert(PlainValMatrix* out, const PlainValMatrix* m) {
    for (int i = 0; i < 3; i++) {
        *(MRow3*)&out->basis[i] = *(const MRow3*)&m->basis[i];
    }
    f32 xz, yz, xy;
    xy = out->basis[0].y;
    out->basis[0].y = out->basis[1].x;
    out->basis[1].x = xy;
    xz = out->basis[0].z;
    out->basis[0].z = out->basis[2].x;
    out->basis[2].x = xz;
    yz = out->basis[1].z;
    out->basis[1].z = out->basis[2].y;
    out->basis[2].y = yz;
    MulVecT(&out->origin, &m->origin, (const Mtx33*)m->basis);
    out->origin.x *= -1.0f;
    out->origin.y *= -1.0f;
    out->origin.z *= -1.0f;
}

static inline u8 CullBox(const MLBox* e, const u8* vis, const MVec4& eye, f32 a, f32 b) {  // name unproven
    return vis[e->sphere] ? CheckBoxFrustumCull(e, eye, a, b) : 0;
}
void CalcMList(MList* m, int unused, const MMtx* mats, int n, f32 a, f32 b) {
    SetScratchOwner("mlist: calc");
    PlainValMatrix ident;
    lbl_8055FCD8 = m;
    SetIdentity(&ident);
    RenderCtx* ctx = gScratchBuffer;
    void* id = AddLightSet(&ident);
    ctx->mtx[0] = id;
    for (int i = 0; i < n; i++) {
        ctx->mtx[i + 1] = AddLightSet(mats);
        mats++;
    }
    for (int j = n; j < 256; j++) {
        ctx->mtx[j] = id;
    }
    MLArray<MLSphere> sa = m->a;
    PlainValMatrix cam = lbl_804C5610 = *GetCameraMatrix();
    PlainValMatrix inv;
    Invert(&inv, &cam);
    f32 aspect;
    GetProjectionParams(&lbl_8055FCD4, &lbl_8055D0A0, &lbl_8055D0A4, &aspect);
    f32 zn = lbl_8055D0A0;
    f32 zf = lbl_8055D0A4;
    f32 s;  // declared before ar, filled after it; t stored first and divided from the read-back (FPR numbering, 2026-11-24)
    F4 p1;
    f32 t = lbl_8055FCD4;
    p1.lo.a = t;
    f32 ar = aspect;
    s = zf + zn;
    f32 c = s / (zf - zn);
    p1.lo.a = 1.0f / p1.lo.a;
    p1.lo.b = p1.lo.a;
    p1.hi.a = c;
    F4 p2(0.0f, 0.0f, zf * (1.0f - c));
    F4 p3(0.0f, 0.0f, 1.0f / ar);
    MVec4 eye;
    fn_802CCBC0((const Mtx33*)inv.basis, p1, p2, p3);
    u8* vis = ctx->vis;
    int k = 0;
    vis[k++] = 0x81;
    for (int i = 0; i < sa.n; i++, k++) {
        vis[k] = Cull(&sa.p[i]);
    }
    eye.x = cam.origin.x;
    eye.y = cam.origin.y;
    eye.z = cam.origin.z;
    eye.w = 0.0f;
    MLArray<MLBox> ba = m->b;
    for (int i = 0; i < ba.n; i++, k++) {
        vis[k] = CullBox(&ba.p[i], vis, eye, a, b);
    }
    MLArray<MLPiece> ca = m->c;
    const MLPiece* cp = ca.p;
    for (int i = 0; i < ca.n; i++) {
        if (cp->flags == (vis[cp->ref] & 0x7F)) {
            u8 r = Cull(&cp->s);
            lbl_804C5480[k] = lbl_8055FCE0;
            vis[k++] = r;
        } else {
            vis[k++] = 0;
        }
        cp++;
    }
    for (int i = 0; i < m->numObjs; i++) {
        m->objs[i]->Calc(m);
    }
    CopyCourseData(lbl_804C1480);
    fn_801293D0();
}

void fn_802CDAA8(void) { lbl_8055FCD8 = 0; }

void UpdateMatrixSlot(MList* m, int i, const MMtx* mtx) {
    RenderCtx* ctx = gScratchBuffer;
    ctx->mtx[i] = AddLightSet(mtx);
}

void HideMListPiece(MList* m, int i) {
    int k = m->b.n + m->a.n + i + 1;
    gScratchBuffer->vis[k] = 0;
}

int IsVisibleAtIndex(MList* m, int i) {
    if (i < 0) {
        return 0;
    }
    int k = m->b.n + m->a.n + i + 1;
    return gScratchBuffer->vis[k] != 0;
}

void FlushRenderQueue(int pri) {
    MLPrim* pr;
    MList* m;
    RenderCtx* ctx;
    int i;
    int o;
    void* cur;
    s32 tex;
    int open;
    int n;
    MLStrip* sp;
    u8* dl;
    s32 cnt;
    void* id;
    SetScratchOwner("mlist: flush");
    CopyTextureData(lbl_804C1480);
    m = lbl_8055FCD8;
    MLArray<MLStrip> da = m->d;
    MLRange r = m->ranges[pri];
    MLArray<MLBatch> ea = m->e;
    PlainValMatrix ident;
    SetIdentity(&ident);
    ctx = gScratchBuffer;
    id = AddLightSet(&ident);
    UseGxLightSet(id);
    ctx->mtx[0] = id;
    cur = 0;
    for (i = r.lo; i < r.hi; i++) {
        MLBatch* e = &ea.p[i];
        open = 0;
        dl = 0;
        cnt = 0;
        tex = e->tex;
        n = e->end - e->start;
        sp = &da.p[e->start];
        for (int j = 0; j < n; j++) {
            MLStrip s = *sp++;
            if (s.flags == (ctx->vis[s.ref] & 0x7F)) {
                if (!open) {
                    open = 1;
                    BeginTexturedDraw(tex);
                    dl = fn_802DB2A8(2 * n);
                    if (!dl) {
                        EndTexturedDraw();
                        open = 0;
                        break;
                    }
                }
                void* mt = ctx->mtx[s.mtx];
                if (cur != mt) {
                    cur = mt;
                    UseGxLightSet(mt);
                    dl = 0x10 + dl;
                    cnt++;
                }
                pr = s.prim;
                DrawSurfWithState(pr);
                NoteTextureDrawSize(tex, lbl_804C5480[s.ref], pr->size);
                dl = dl + 0x10;
                cnt++;
            }
        }
        if (open) {
            fn_802DB2B0(cnt);
            EndTexturedDraw();
        }
    }
    fn_802DB2A0();
    fn_801293D0();
    for (o = r.first; o < r.end; o++) {
        m->objs[o]->Flush(m);
    }
}

void SwapAndRelocateMList(MList* m, u32 base) {
    // Header words: one temporary per byte pair (retail loads all twelve bytes before any store; SwapWord's one t
    // serialises them, FACTS ONE-SHARED-SWAP-TEMP-SERIALISES). The inner pairs go through deeper inlines so their
    // temps are created after the outer ones, word 1's last (retail colour order h0,h4,h8,h1,h9,h5).
    u8* h = (u8*)m;
    SwapItems(h[0], h[3]);
    SwapItems2(h[1], h[2]);
    SwapItems(h[4], h[7]);
    SwapItems3(h[5], h[6]);
    SwapItems(h[8], h[11]);
    SwapItems2(h[9], h[10]);
    u32* w = (u32*)&m->a;
    // Two loops (8 + 2): the next loop's preheader merges into the last fully unrolled loop before it, which puts retail's
    // li/mtctr among words 9-10 (TC helper CFG-merge trace, 2026-11-24).
    for (int i = 0; i < 8; i++) {
        SwapItems(((u8*)&w[i])[0], ((u8*)&w[i])[3]);
        SwapItems(((u8*)&w[i])[1], ((u8*)&w[i])[2]);
    }
    for (int i = 8; i < 10; i++) {
        SwapItems(((u8*)&w[i])[0], ((u8*)&w[i])[3]);
        SwapItems(((u8*)&w[i])[1], ((u8*)&w[i])[2]);
    }
    w = (u32*)m->ranges;
    for (int i = 0; i < 20; i++) {
        SwapWordV(&w[i]);
    }
    for (int word = 0; word < 3; word++) {
        SwapWordB((u8*)&m->numObjs + word * 4);
    }
    Relocate(m->a.p, base);
    Relocate(m->b.p, base);
    Relocate(m->c.p, base);
    Relocate(m->d.p, base);
    // s declared before the strip counter (named locals number in reverse declaration order: retail's strip i takes
    // r31); the batch loop has its own counter (retail r6, not the strip loop's r31).
    MLStrip* s;
    int i;
    for (i = 0; i < m->d.n; i++) {
        s = &m->d.p[i];
        SwapHalf(&s->ref);
        SwapHalf(&s->flags);
        SwapHalf(&s->mtx);
        SwapHalf(&s->pad6);
        SwapWordV(&s->prim);
        Relocate(s->prim, base);
    }
    Relocate(m->e.p, base);
    for (int i = 0; i < m->e.n; i++) {
        MLBatch* e = &m->e.p[i];
        SwapWordV(&e->start);
        SwapWordV(&e->end);
        e->tex = -2;
    }
    Relocate(m->objs, base);
    for (int i = 0; i < m->numObjs; i++) {
        SwapWordV(&m->objs[i]);
    }
    m->flags |= 1;
}

}  // extern "C"

template <class T>
inline void Relocate(T*& p, u32 base) {
    if (p) {
        p = (T*)((u8*)p + base);
    }
}

template void Relocate<MLSphere>(MLSphere*&, u32);
template void Relocate<MLBox>(MLBox*&, u32);
template void Relocate<MLPiece>(MLPiece*&, u32);
template void Relocate<MLStrip>(MLStrip*&, u32);
template void Relocate<MLPrim>(MLPrim*&, u32);
template void Relocate<MLBatch>(MLBatch*&, u32);
template void Relocate<MLObj*>(MLObj**&, u32);
