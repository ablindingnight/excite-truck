// Start/finish line: a checkerboard of textured squares laid across the
// track where the racing line crosses its first node, faded out towards the edges.
// Texture sfsquare.tex, switch "show_ground_sfline". Talks to: idealline, ground, mrender, texture.
#include "game/common.h"
#include "game/v2ops.h"

struct DrawListWrapper;
#include "game/pathset.h"
#include "game/configroot.h"
#include "game/tutorial.h"
#include "game/sfline.h"
#include "game/ground.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/moduletag.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/mathutil.h"
#include "game/round.h"
#include <math.h>
#include "game/eventtype.h"
#include "game/v2.h"
#include "game/zonelite.h"

// Ideal-line walker (idealline.cpp).
struct V2;
struct IdealLineRes;

struct DrawListWrapper;




// Sets *q to *o + (*a) * s + (*b) * t.
static inline void SFCorner(V2* q, V2* o, const V2* a, const V2* b, f32 s, f32 t) {
    q->x = o->x + a->x * s;
    q->y = o->y + a->y * s;
    q->x += b->x * t;
    q->y += b->y * t;
}

DrawListWrapper* gSFLineDrawList;
s32 gSFLineSquareTexture;
f32 gSFLineLodBias;
V2 gSFLineCenter;  // line centre
V2 gSFLineAlong;  // along the track
V2 gSFLineAcross;  // across the track

// Adds one square to the draw list, only when white is non-zero and alpha is not zero; the corners are put on the
// ground, and alpha (0 to 1) fades it.
void DrawSFLineSquare(s16* h, V2* o, const V2* a, const V2* b, f32 size, f32 alpha, int white) {
    if (white && !(FAbs(alpha) <= FLT_EPSILON)) {
        int al = ClampByte(Round(255.0f * alpha));
        u32 c = (u8)-white;
        for (int i = 0; i < 4; i++) {
            V2 q;
            ValVec3 p;
            SFCorner(&q, o, a, b, size * ((i & 1) == 0), size * ((i & 2) == 0));
            FromGround(&p, &q);
            SnapToGroundWithHint(h, &p);
            f32 u = (i & 1) ? 1.0f : 0.0f;
            f32 v = (i & 2) ? 1.0f : 0.0f;
            AddMrDrawListVertex(gSFLineDrawList, ARGB(al, c, c, c), i > 1, p.x, p.y, p.z, u, v);
        }
    }
}

// Dot product of dir with a - b.
f32 ProjectVectorOntoDirection(const V2* dir, const V2* a, const V2* b) {
    return ProjectFromOrigin(dir, a, b);
}

// True for race event types other than crush, unless the event turns "show_ground_sfline" off or a tutorial task is
// active.
int ShouldShowGroundSFLine(void) {
    EventInfo* event = GetRaceEventInfo();
    int show = event->node->GetBool("show_ground_sfline", 1);
    u32 mode = event->type;
    return show && mode != kEventCrush && (mode & kEventRaceFlag) && !IsTutorialTaskActive();
}

// Walks along the racing line (at most 11 tries) to the segment that crosses the first point's plane; the walk goes
// back when the segment is ahead of it.
IdealPoint* FindStartLineSegment(IdealPoint* first, IdealPoint* n, IdealLineRes* path) {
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
            if (n == path->points) {
                n = path->points + (path->total >> 16) - 1;
            } else {
                n--;
            }
        }
    } while (i++ < 10);
    return n;
}

// The line's centre and direction: the direction of the first ideal-line point and the position on the racing line
// where it crosses that point's plane.
void GetStartLine(V2* pos, V2* dir) {
    IdealLineRes* path = GetRacingLines()->GetLine(0);
    IdealPoint* f = path->points;
    *dir = f->dir;
    CenterLine it;
    IdealLineRes* line = GetRacingLines()->GetRacingLine(0);
    it.SetLine(line);
    ILPos h;
    it.Locate(&path->points->pos, 0, &h, 0);
    IdealPoint* n = FindStartLineSegment(path->points, h.seg, line);
    for (f32 t = 0.0f; t < 1.0f; t += 0.025f) {
        pos->x = Lerp(n->pos.x, n->next->pos.x, t);
        pos->y = Lerp(n->pos.y, n->next->pos.y, t);
        if (ProjectVectorOntoDirection(&path->points->dir, pos, &path->points->pos) >= 0.0f) {
            break;
        }
    }
}

// Builds the draw list for a grid of 1.5 unit squares, 3 along by n across (n = 45 / 1.5, made odd): centred across
// the start line and running 4.5 units along the track from it. Squares are drawn on alternate cells and fade out
// toward the edge.
void InitSFLine(void) {
    InitLapBanner();
    if (ShouldShowGroundSFLine()) {
        int n;
        s16 h;
        gSFLineSquareTexture = LoadTextureByName("sfsquare.tex", 0);
        f32 len = 45.0f;
        f32 sz = 1.5f;
        n = (int)(len / sz) | 1;
        f32 width = sz * n;
        gSFLineDrawList = CreateMrDrawList(n * 12 / 2);
        gSFLineLodBias = log2(1.0f / 3.0f);
        GetStartLine(&gSFLineCenter, &gSFLineAlong);
        gSFLineAcross = gSFLineAlong;
        Perpendicular(&gSFLineAcross);
        ResetGroundHint(&h);
        f32 halfScale = 0.5f;
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < 3; j++) {
                V2 q;
                SFCorner(&q, &gSFLineCenter, &gSFLineAlong, &gSFLineAcross, 1.5f * j, 1.5f * i - (width * halfScale));
                V2C d(q.x - gSFLineCenter.x, q.y - gSFLineCenter.y);
                f32 a = LerpRange(0.5f * (0.75f * width), width * halfScale, 1.0f, 0.0f, (f32)sqrt(Len2(d.x, d.y)));
                DrawSFLineSquare(&h, &q, &gSFLineAlong, &gSFLineAcross, 1.5f, a, (i + j) & 1);
            }
        }
    } else {
        gSFLineDrawList = 0;
        gSFLineSquareTexture = -2;
    }
}

// Forgets the square texture if one is loaded (sets it to -2), deletes the draw list if there is one, and unloads
// the lap models.
void FreeSFLine(void) {
    if (gSFLineSquareTexture != -2) {
        gxForgetTexture(gSFLineSquareTexture);
        gSFLineSquareTexture = -2;
    }
    if (gSFLineDrawList) {
        DeleteMrDrawList(gSFLineDrawList);
        gSFLineDrawList = 0;
    }
    UnloadLapModels();
}

// Submits the start/finish line with the square texture when the list exists.
// The draw list checks visibility before drawing.
void DrawSFLine(void) {
    if (gSFLineDrawList) {
        BeginTexturedDrawWorld(gSFLineSquareTexture);
        DrawMrDrawList(gSFLineDrawList);
        EndTexturedDraw();
    }
}

// Updates the current view's lap display and draws its banner if enabled and the chosen model is loaded.
void DrawLapBanner(void) { UpdateAndDrawLapBanner(); }
