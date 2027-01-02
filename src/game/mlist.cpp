// Unused: US courses have no track.grf scene file. DrawTrackGraf calls DrawGround in groundvis.cpp instead.
// With a scene file the game would prepare two lists of scenery models. It would load the textures,
// sort batches by texture priority, reverse the order of strips in each batch and group objects by pass.
// A camera with fixed near and far planes would use the second list and run only the first and fourth
// of five passes. Other views would use the first list and run all five.
// For the selected list, the game would test visibility, update the objects and save the results.
// The display list allocator returns null, so strips would never draw. Each batch would stop at the
// first matching strip. Objects in the requested passes would still get their draw calls.
// Cleanup would release both lists' textures and delete their objects.
// Talks to: graf, trackmod, fabric, drone, mrender, texture, stub15, groundvis.
#include <string.h>
#include "game/common.h"
#include "game/mlist.h"
#include "game/rvec4.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/vecmul.h"
#include "game/valmatrix_mul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/byteswap.h"
#include <math.h>
#include <stdlib.h>


#include "game/mtx33.h"
#include "game/mathutil.h"
#include "game/swap.h"
#include "game/trackinst.h"
#include "game/stub15.h"
#include "game/scratch.h"


class MList;

// A (0x10): bounding sphere of a group.
struct MLSphere {
    // World centre and radius. MLists only come from track.grf, which is not shipped.
    ValVec3 c;
    f32 r;
};

// B (0x20): a box tested against the eye, gated by its sphere.
struct MLBoxExt {
    // Each compared with +/- b * (a + squared eye distance to the box); what they mean is not known.
    f32 x, y, z;
    // Visibility slot of the sphere that gates the box (slot 0 is always visible).
    u16 sphere;
    u16 padE;
};
struct MLBox {
    MLBoxExt ext;    // offset 0x0
    // Box centre.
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

// What DrawSurfWithState draws: to drsurf and model.cpp it is a Surf, with its draw size at 0x18. The game reads the
// size here at 0x8, where a Surf has its format bytes. Why is unknown, so this view stays apart from Surf.
struct MLPrim {
    u8 pad[8];
    f32 size;     // offset 0x8
};

// D (0xC): one strip.
struct MLStrip {
    // Drawn when flags equals the low seven bits of visibility byte ref.
    u16 ref;        // offset 0x0
    u16 flags;      // offset 0x2
    // Light set slot (matrix) the strip draws with.
    u16 mtx;        // offset 0x4
    u16 pad6;
    // The display list drawn (DrawSurfWithState).
    MLPrim* prim;   // offset 0x8
};

// E (0x1C): a texture batch over a run of strips.
struct MLBatch {
    // Texture name; SortAndInitializeRenderBatches loads it into tex, and ReleaseMList sets tex back to -2.
    char name[16];  // offset 0x0
    s32 tex;        // offset 0x10
    // The batch's strips are d[start] up to d[end - 1].
    s32 start;      // offset 0x14
    s32 end;        // offset 0x18
};

struct MLRange {
    // Widens the range to cover batch i.
    void Add(int i) {
        lo = MinI(i, lo);
        hi = i + 1 > hi ? i + 1 : hi;
    }
    s32 lo;     // offset 0x0 (first batch)
    s32 hi;     // offset 0x4 (last batch + 1)
    s32 first;  // offset 0x8 (first object)
    s32 end;    // offset 0xC (last object + 1)
};

template <class T>
struct MLArray {
    // Byte-swaps the count and pointer words of the MLArray header when file data swapping is enabled.
    void SwapEndian(void) {
        SwapWords(this, 2);
    }

    s32 n;
    T* p;
};

// Unused: no track.grf ships, so no MList is ever loaded.
class MList {
public:
    // magic, version: byte-swapped on load and never checked.
    u32 magic;                 // offset 0x0
    u32 version;               // offset 0x4
    u32 flags;                 // offset 0x8 (1: fixed up, 2: prepared)
    u32 unkC;                  // offset 0xC
    // Spheres, boxes, pieces, strips and texture batches.
    MLArray<MLSphere> a;       // offset 0x10
    MLArray<MLBox> b;          // offset 0x18
    MLArray<MLPiece> c;        // offset 0x20
    MLArray<MLStrip> d;        // offset 0x28
    MLArray<MLBatch> e;        // offset 0x30
    // One band per draw pass: its batches (by texture priority) and objects (by DrawPass).
    MLRange ranges[5];         // offset 0x38
    // Track objects updated each frame and drawn with their band.
    s32 numObjs;               // offset 0x88
    // Never read; AddMListObject does not check it.
    s32 maxObjs;               // offset 0x8C
    TrackInst** objs;          // offset 0x90
};

// Unused without track.grf: the visibility bytes and light sets of an MList.
struct RenderCtx {
    // One byte of always-visible, then one per sphere, box and piece; 100 bytes, not checked.
    u8 vis[0x64];        // offset 0x0
    // Light set per matrix slot (MLStrip::mtx); 0 is the identity.
    s32 lightSets[256];  // offset 0x64
};

struct Surf;
void DrawSurfWithState(Surf* p);

u8 gMListScratch[0x4000];
f32 gMListCullDistances[100];     // on-screen size per visibility slot
ValMatrix gMListCamera;         // camera of the last calc
u8 lbl_804C5640[0x10];  // never used

f32 gMListTanHalfFov = tan(DegToRad(37.5f));  // tan(fov / 2)
MList* gDrawnMList;   // list being drawn
u8 gLastCullResult;
f32 gLastCullDistance;      // last cull distance

f32 gMListNearZ = 0.1f;
f32 gMListFarZ = 1000.0f;


// Unused: test a sphere. A visible one is always marked clipped, because the test always reports clipping.
static inline u8 CullPoint(const ValVec3& center, f32 radius) {
    ValVec3 c;
    u8 clip;
    c = center;
    if (TestSphereVisibilityDepth(&c, &clip, &gLastCullDistance, radius)) {
        gLastCullResult = clip ? 0x81 : 1;
    } else {
        gLastCullResult = 0;
    }
    return gLastCullResult;
}
// Unused without track.grf. Tests a copy of the sphere and returns the result of CullPoint.
static inline u8 Cull(const MLSphere* sphere) {
    MLSphere s = *sphere;
    return CullPoint(s.c, s.r);
}

// Empty debug box hook on the track.grf path, which the shipped tracks skip.
void DebugDrawMListBox(const Mtx33* r, RVec4 a, RVec4 b, RVec4 c) {}

// Unused: would help choose which scenery pieces to test for visibility once the box's sphere passes.
// For each box extent at or below the limit, add 1 for x, 4 for y or 16 for z. Only pieces marked
// with the resulting sum would get their own visibility test. The limit is the multiplier times
// the sum of the bias and the squared distance from the camera to the box center.
// No course supplies the required track.grf file.
u8 CheckBoxFrustumCull(const MLBox* box, ValVec4 eye, f32 a, f32 b) {
    MLBoxExt w;
    ValVec3 d;
    MLBoxExt v = box->ext;
    memcpy(&w, &v, sizeof(w));
    d.x = eye.x - box->c.x;
    d.y = eye.y - box->c.y;
    d.z = eye.z - box->c.z;
    f32 r = b * (a + PSVECDotProduct(&d, &d));
    MLBoxExt u = w;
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

// qsort order of texture batches: GetTexturePriority, then GetTexturePriority2, then a tex of -1 after the other (1
// whenever a's is -1, even if b's is too), then the names (strcasecmp). SortAndInitializeRenderBatches uses it.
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

// Unused without track.grf. Compares track instances by subtracting the second draw pass from the first.
int SortByDrawPass(const void* pa, const void* pb) {
    TrackInst* a = *(TrackInst**)pa;
    TrackInst* b = *(TrackInst**)pb;
    return a->DrawPass() - b->DrawPass();
}

// Readies an MList for drawing: loads and sorts its texture batches (reversing each one's strips) and fills its 5
// bands with objects by DrawPass and batches by texture priority; ORs 2 into flags.
void SortAndInitializeRenderBatches(MList* list) {
    for (int i = 0; i < list->e.n; i++) {
        MLBatch* batch = &list->e.p[i];
        batch->tex = LoadTextureByName(batch->name, 0);
    }
    qsort(list->e.p, list->e.n, sizeof(MLBatch), CompareMLBatches);
    for (int i = 0; i < list->e.n; i++) {
        MLBatch* batch = &list->e.p[i];
        int n = batch->end - batch->start;
        MLStrip* strip = &list->d.p[batch->start];
        for (int j = 0; j < n / 2; j++) {
            Swap(strip[j], strip[n - j - 1]);
        }
    }
    qsort(list->objs, list->numObjs, sizeof(TrackInst*), SortByDrawPass);
    memset(list->ranges, 0, sizeof(list->ranges));
    for (int p = 0; p < 5; p++) {
        list->ranges[p].lo = list->e.n;
        list->ranges[p].hi = -1;
        list->ranges[p].first = 0;
        list->ranges[p].end = 0;
        for (int j = 0; j < list->numObjs; j++) {
            if (list->objs[j]->DrawPass() == p) {
                list->ranges[p].first = j;
                j++;
                list->ranges[p].end = j;
                for (; j < list->numObjs; j++) {
                    if (list->objs[j]->DrawPass() != p) {
                        break;
                    }
                    list->ranges[p].end++;
                }
                break;
            }
        }
    }
    for (int i = 0; i < list->e.n; i++) {
        s32 pr = GetTexturePriority(list->e.p[i].tex);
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
        list->ranges[cls].Add(i);
    }
    list->flags |= 2;
}

// Unused: no course supplies track.grf. For each of the two course lists, this would release each drawing
// batch's texture, delete the list's objects and mark the list as no longer prepared for drawing.
void ReleaseMList(MList* list) {
    int i;
    for (i = 0; i < list->e.n; i++) {
        MLBatch* batch = &list->e.p[i];
        gxForgetTexture(batch->tex);
        batch->tex = -2;
    }
    for (i = 0; i < list->numObjs; i++) {
        delete list->objs[i];
        list->objs[i] = 0;
    }
    list->numObjs = 0;
    list->flags &= ~2;
}

// Unused without track.grf. Would append a track instance pointer and increment the count without checking capacity.
void AddMListObject(MList* m, TrackInst* o) { m->objs[m->numObjs++] = o; }

// Clears the hide bit 0x40 for on and sets it for off. Link hides both pieces.
void SetMListPieceVisible(MList* list, int piece_index, int on) {
    if (on) {
        list->c.p[piece_index].flags &= ~0x40;
    } else {
        list->c.p[piece_index].flags |= 0x40;
    }
}

// Returns zero for a hidden sphere and otherwise returns the box frustum test result.
static inline u8 CullBox(const MLBox* box, const u8* vis, const ValVec4& eye, f32 a, f32 b) {
    return vis[box->ext.sphere] ? CheckBoxFrustumCull(box, eye, a, b) : 0;
}
// Unused: start with a visible entry and test the spheres for the selected view.
// Skip a box if its sphere is hidden. Test a piece only if its flags match the referenced visibility
// entry after ignoring the clipping bit. Update objects before saving the results for drawing.
// DrawTrackGraf supplies no light matrices. If it supplied any, the loop that fills the remaining
// slots with default lighting would overwrite the last supplied light set.
void CalcMList(MList* list, int unused, const ValMatrix* mats, int n, f32 a, f32 b) {
    SetScratchOwner("mlist: calc");
    ValMatrix ident;
    gDrawnMList = list;
    ident.Identity();
    RenderCtx* ctx = (RenderCtx*)gScratchBuffer;
    s32 id = AddLightSet(&ident);
    ctx->lightSets[0] = id;
    for (int i = 0; i < n; i++) {
        ctx->lightSets[i + 1] = AddLightSet(mats);
        mats++;
    }
    for (int j = n; j < 256; j++) {
        ctx->lightSets[j] = id;
    }
    MLArray<MLSphere> sa = list->a;
    ValMatrix cam = gMListCamera = *GetCameraMatrix();
    ValMatrix inv;
    Invert(&inv, &cam);
    f32 sinHalfFov;
    GetProjectionParams(&gMListTanHalfFov, &gMListNearZ, &gMListFarZ, &sinHalfFov);
    f32 zn = gMListNearZ;
    f32 zf = gMListFarZ;
    f32 t = gMListTanHalfFov;
    f32 ar = sinHalfFov;
    f32 c = (zf + zn) / (zf - zn);
    RVec4 p1;
    p1.x = 1.0f / t;
    p1.y = p1.x;
    p1.z = c;
    RVec4 p2(0.0f, 0.0f, zf * (1.0f - c));
    RVec4 p3(0.0f, 0.0f, 1.0f / ar);
    ValVec4 eye;
    DebugDrawMListBox(&inv.rot, p1, p2, p3);
    u8* vis = ctx->vis;
    int k = 0;
    vis[k++] = 0x81;
    for (int i = 0; i < sa.n; i++, k++) {
        vis[k] = Cull(&sa.p[i]);
    }
    eye.x = cam.pos.x;
    eye.y = cam.pos.y;
    eye.z = cam.pos.z;
    eye.w = 0.0f;
    MLArray<MLBox> ba = list->b;
    for (int i = 0; i < ba.n; i++, k++) {
        vis[k] = CullBox(&ba.p[i], vis, eye, a, b);
    }
    // Reserve a visibility byte for every piece but save a distance only on a flag match.
    MLArray<MLPiece> ca = list->c;
    const MLPiece* cp = ca.p;
    for (int i = 0; i < ca.n; i++) {
        if (cp->flags == (vis[cp->ref] & 0x7F)) {
            u8 r = Cull(&cp->s);
            gMListCullDistances[k] = gLastCullDistance;
            vis[k++] = r;
        } else {
            vis[k++] = 0;
        }
        cp++;
    }
    for (int i = 0; i < list->numObjs; i++) {
        list->objs[i]->Update(list);
    }
    CopyFromScratchBuffer(gMListScratch);
    ClearScratchOwner();
}

// Drops the current list pointer after the last track.grf draw pass, skipped on shipped tracks.
void ClearDrawnMList(void) { gDrawnMList = 0; }

// Unused without track.grf. Stores AddLightSet's result for the rotation matrix in scratch slot i.
void UpdateMatrixSlot(MList* m, int i, const ValMatrix* mtx) {
    RenderCtx* ctx = (RenderCtx*)gScratchBuffer;
    ctx->lightSets[i] = AddLightSet(mtx);
}

// Unused without track.grf. Zeros the piece's visibility byte after the initial slot and both bounds arrays.
void HideMListPiece(MList* list, int piece_index) {
    int k = list->b.n + list->a.n + piece_index + 1;
    ((RenderCtx*)gScratchBuffer)->vis[k] = 0;
}

// Rejects negative indices. Tests scratch visibility at b.n + a.n + piece_index + 1 otherwise.
int IsMListPieceVisible(MList* list, int piece_index) {
    if (piece_index < 0) {
        return 0;
    }
    int k = list->b.n + list->a.n + piece_index + 1;
    return ((RenderCtx*)gScratchBuffer)->vis[k] != 0;
}

// Unused: restore the view's visibility data for one pass. The allocator in stub15 returns null,
// so each batch stops on its first matching strip. The pass would still draw its objects.
void FlushRenderQueue(int pri) {
    MLPrim* pr;
    MList* m;
    RenderCtx* ctx;
    int i;
    int o;
    u32 cur;
    s32 tex;
    int open;
    int n;
    MLStrip* sp;
    u8* dl;
    s32 cnt;
    s32 id;
    SetScratchOwner("mlist: flush");
    CopyToScratchBuffer(gMListScratch);
    m = gDrawnMList;
    MLArray<MLStrip> da = m->d;
    MLRange r = m->ranges[pri];
    MLArray<MLBatch> ea = m->e;
    ValMatrix ident;
    ident.Identity();
    ctx = (RenderCtx*)gScratchBuffer;
    id = AddLightSet(&ident);
    UseGxLightSet(id);
    ctx->lightSets[0] = id;
    cur = 0;
    // AllocMListDL always returns null, so the first matching strip ends each batch and objects still draw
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
                    dl = AllocMListDL(2 * n);
                    if (!dl) {
                        EndTexturedDraw();
                        open = 0;
                        break;
                    }
                }
                s32 mt = ctx->lightSets[s.mtx];
                if (cur != mt) {
                    cur = mt;
                    UseGxLightSet(mt);
                    dl += 0x10;
                    cnt++;
                }
                pr = s.prim;
                DrawSurfWithState((Surf*)pr);
                NoteTextureDrawSize(tex, gMListCullDistances[s.ref], pr->size);
                dl += 0x10;
                cnt++;
            }
        }
        if (open) {
            FinishMListDL(cnt);
            EndTexturedDraw();
        }
    }
    FinishMListBatches();
    ClearScratchOwner();
    for (o = r.first; o < r.end; o++) {
        m->objs[o]->Draw(m);
    }
}

// Byte-swaps a loaded MList's header, array and range words, strips, batch runs and objs, and relocates its arrays
// and strip prims by base; sets each batch's tex to -2 and ORs 1 into flags.
void SwapAndRelocateMList(MList* list, u32 base) {
    SwapWord(&list->magic);
    SwapWord(&list->version);
    SwapWord(&list->flags);
    list->a.SwapEndian();
    list->b.SwapEndian();
    list->c.SwapEndian();
    list->d.SwapEndian();
    list->e.SwapEndian();
    SwapWords(list->ranges, sizeof(list->ranges) / sizeof(u32));
    SwapWords(&list->numObjs, 3);
    Relocate(list->a.p, base);
    Relocate(list->b.p, base);
    Relocate(list->c.p, base);
    Relocate(list->d.p, base);
    int i;
    for (i = 0; i < list->d.n; i++) {
        MLStrip* s = &list->d.p[i];
        SwapHalf(&s->ref);
        SwapHalf(&s->flags);
        SwapHalf(&s->mtx);
        SwapHalf(&s->pad6);
        SwapWord(&s->prim);
        Relocate(s->prim, base);
    }
    Relocate(list->e.p, base);
    for (int i = 0; i < list->e.n; i++) {
        MLBatch* e = &list->e.p[i];
        SwapWord(&e->start);
        SwapWord(&e->end);
        e->tex = -2;
    }
    Relocate(list->objs, base);
    for (int i = 0; i < list->numObjs; i++) {
        SwapWord(&list->objs[i]);
    }
    list->flags |= 1;
}
