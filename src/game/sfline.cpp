// Start/finish line (0x802A0D60-0x802A1590): a checkerboard of textured squares laid across the
// track where the racing line crosses its first node, faded out towards the edges. Names are
// guesses apart from the config key and texture.
#include "game/common.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/mathutil.h"
#include "game/round.h"

struct SFPath {
    u8 pad0[0x18];
    u32 flags;  // offset 0x18: node count in the high half
    IdealPoint* nodes;  // offset 0x1C
};

class SFPathSet {
public:
    virtual SFPath* GetPath(int i);  // 0x08
    virtual SFPath* GetLine(int i);  // 0x0C
};

// Ideal-line walker (idealline.cpp).
struct V2;
struct CenterLine;
struct SFConfig {
    u8 pad0[0x8];
    u32 mode;  // offset 0x8
    u8 padC[0x20 - 0xC];
    ValueNode* vals;  // offset 0x20
};

struct DrawList;

extern "C" {
}  // extern "C"
SFConfig* GetRaceEventInfo(void);
extern "C" {
int IsTutorialTaskActive(void);
SFPathSet* GetRacingLines(void);
int SnapToGroundWithHint(s16* h, ValVec3* pos);
void ResetGroundHint(s16* h);
double log2(double x);
double sqrt(double x);
DrawList* CreateRenderFlare(int n);
void DeleteFlare(DrawList* d);
void fn_802CA09C(DrawList* d, u32 color, int flag, f32 x, f32 y, f32 z, f32 u, f32 v);
void fn_802CA0A0(DrawList* d);
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
void InitLapBanner(void);
void UnloadLapModels(void);
void UpdateLapDisplay(void);
}

extern f32 __float_epsilon[];  // FLT_EPSILON


static inline void SFCorner(V2* q, V2* o, V2* a, V2* b, f32 s, f32 t) {
    q->x = o->x + a->x * s;
    q->y = o->y + a->y * s;
    q->x += b->x * t;
    q->y += b->y * t;
}

ModuleTag lbl_8055F838;
DrawList* gSFLineDrawList;
s32 gSFLineSquareTexture;
f32 lbl_8055F848;
V2 lbl_8055F850;  // line centre
V2 lbl_8055F858;  // along the track
V2 lbl_8055F860;  // across the track

extern "C" {

void DrawSFLineSquare(s16* h, V2* o, V2* a, V2* __restrict b, f32 size, f32 alpha, int white) {
    if (white && !((f32)__fabs(alpha) <= __float_epsilon[0])) {
        int al = Round(255.0f * alpha);
        al = MAX(al, 0);
        al = MIN(al, 255);
        u32 c = (u8)-white;
        for (int i = 0; i < 4; i++) {
            V2 q;
            ValVec3 p;
            SFCorner(&q, o, a, b, size * ((i & 1) == 0), size * ((i & 2) == 0));
            p.x = q.x;
            p.y = 0.0f;
            p.z = q.y;
            SnapToGroundWithHint(h, &p);
            f32 u = (i & 1) ? 1.0f : 0.0f;
            f32 v = (i & 2) ? 1.0f : 0.0f;
            fn_802CA09C(gSFLineDrawList, ARGB(al, c, c, c), i > 1, p.x, p.y, p.z, u, v);
        }
    }
}

// Projects (a - b) onto dir.
f32 ProjectVectorOntoDirection(const V2* dir, const V2* a, const V2* b) {
    V2 d;
    d.x = a->x - b->x;
    d.y = a->y - b->y;
    f32 dx = dir->x;
    f32 dy = dir->y;
    return dx * d.x + dy * d.y;
}

int ShouldShowGroundSFLine(void) {
    SFConfig* c = GetRaceEventInfo();
    int show = c->vals->GetBool("show_ground_sfline", 1);
    u32 mode = c->mode;
    return show && mode != 0x180304 && (mode & 0x100) && !IsTutorialTaskActive();
}

IdealPoint* FindStartLineSegment(IdealPoint* first, IdealPoint* n, SFPath* path) {
    int i = 0;
    do {
        f32 d0 = ProjectVectorOntoDirection(&first->dir, &n->pos, &first->pos);
        f32 d1 = ProjectVectorOntoDirection(&first->dir, &n->next->pos, &first->pos);
        if (d0 < 0.0f && d1 > 0.0f) {
            break;
        }
        if (d0 < 0.0f) {
            n = n->next;
        } else if (d0 > 0.0f) {
            if (n == path->nodes) {
                n = path->nodes + (path->flags >> 16) - 1;
            } else {
                n--;
            }
        }
    } while (i++ < 10);
    return n;
}

void GetStartLine(V2* pos, V2* dir) {
    SFPath* path = GetRacingLines()->GetPath(0);
    IdealPoint* f = path->nodes;
    dir->x = f->dir.x;
    dir->y = f->dir.y;
    LineFollower it;
    SFPath* line = GetRacingLines()->GetLine(0);
    it.SetLine((CenterLine*)line);
    ILPos h;
    it.Locate((V2*)path->nodes, 0, &h, 0);
    IdealPoint* n = FindStartLineSegment(path->nodes, h.seg, line);
    for (f32 t = 0.0f; t < 1.0f; t += 0.025f) {
        pos->x = n->pos.x + t * (n->next->pos.x - n->pos.x);
        pos->y = n->pos.y + t * (n->next->pos.y - n->pos.y);
        if (ProjectVectorOntoDirection(&path->nodes->dir, pos, &path->nodes->pos) >= 0.0f) {
            break;
        }
    }
}

void InitSFLine(void) {
    InitLapBanner();
    if (ShouldShowGroundSFLine()) {
        int n;
        f32 negative;
        f32 zero;
        f32 range;
        s16 h;
        gSFLineSquareTexture = LoadTextureByName("sfsquare.tex", 0);
        f32 len = 45.0f;
        f32 sz = 1.5f;
        n = (int)(len / sz) | 1;
        f32 width = sz * n;
        gSFLineDrawList = CreateRenderFlare(n * 12 / 2);
        lbl_8055F848 = log2(1.0f / 3.0f);
        GetStartLine(&lbl_8055F850, &lbl_8055F858);
        lbl_8055F860 = lbl_8055F858;
        f32 t = lbl_8055F860.x;
        lbl_8055F860.x = lbl_8055F860.y;
        lbl_8055F860.y = -t;
        ResetGroundHint(&h);
        f32 halfScale = 0.5f;
        f32 inner = 0.5f * (0.75f * width);
        for (int i = 0; i < n; i++) {
            range = (width * halfScale) - inner;
            f32 one = 1.0f;
            zero = 0.0f;
            negative = -1.0f;
            for (int j = 0; j < 3; j++) {
                V2 q;
                V2 d;
                SFCorner(&q, &lbl_8055F850, &lbl_8055F858, &lbl_8055F860, 1.5f * j, 1.5f * i - (width * halfScale));
                f32 dy = q.y - lbl_8055F850.y;
                d.x = q.x - lbl_8055F850.x;
                d.y = dy;
                f32 a = ((f32)sqrt(d.x * d.x + d.y * d.y) - inner) / range;
                if (one < a) {
                    a = one;
                }
                a = a > zero ? a : zero;
                DrawSFLineSquare(&h, &q, &lbl_8055F858, &lbl_8055F860, 1.5f, one + a * negative, (i + j) & 1);
            }
        }
    } else {
        gSFLineDrawList = 0;
        gSFLineSquareTexture = -2;
    }
}

void FreeSFLine(void) {
    if (gSFLineSquareTexture != -2) {
        gxForgetTexture(gSFLineSquareTexture);
        gSFLineSquareTexture = -2;
    }
    if (gSFLineDrawList) {
        DeleteFlare(gSFLineDrawList);
        gSFLineDrawList = 0;
    }
    UnloadLapModels();
}

void DrawSFLine(void) {
    if (gSFLineDrawList) {
        BeginTexturedDrawWorld(gSFLineSquareTexture);
        fn_802CA0A0(gSFLineDrawList);
        EndTexturedDraw();
    }
}

void fn_802A1584(void) { UpdateLapDisplay(); }
}
