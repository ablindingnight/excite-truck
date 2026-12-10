#include "game/gart.h"
// gArt (0x80234D44-0x80236550): reference-counted 2D art sets. An art set is a texture plus a ".tab"
// table of pictures (texture rectangles and sizes), drawn as screen quads; open sets are tracked so
// they can be reported and freed at shutdown. Also a small set of named textures (dynotex). Names are
// guesses apart from the strings.
// Talks to: texture, res, uidraw, mrender; used across the menus and the HUD.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/uicontext.h"
#include <math.h>
#include <string.h>

struct StringTable;

extern "C" {
double atof(const char* s);
int strcasecmp(const char* a, const char* b);
char* strrchr(const char* s, int c);
extern "C++" void* operator new(unsigned long size, const char* tag);
extern "C++" void* operator new[](unsigned long size, const char* tag);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal
int ResourceExists(const char* name);       // file exists
StringTable* LoadStringTable(const char* name);
int ReleaseStringTable(StringTable* t);
int GetStringTableCount(StringTable* t);
const char* GetStringTableEntry(StringTable* t, int row, int col);
s32 LoadTextureByName(const char* name, s32 key);  // load texture
void gxForgetTexture(s32 tex);
void TouchTexture(s32 tex);
extern f32 __float_epsilon[];
}

static inline int NearZero(f32 x) {
    if ((f32)__fabs(x) <= __float_epsilon[0]) {
        return 1;
    }
    return 0;
}

#include "game/strcat.h"

// One picture: its texture rectangle and its size on screen.
struct Picture {
    f32 u0;         // offset 0x0
    f32 v0;         // offset 0x4
    f32 u1;         // offset 0x8
    f32 v1;         // offset 0xC
    f32 height;     // offset 0x10
    f32 width;      // offset 0x14
    Picture* next;  // offset 0x18
};

struct gArtSet {
    char name[0x80];     // offset 0x0
    int refs;            // offset 0x80
    s32 tex;             // offset 0x84
    Picture* pictures;   // offset 0x88
};

// Unit-local (port ODR: other units define a different TrackNode).
namespace {
struct TrackNode {
    gArtSet* set;     // offset 0x0
    TrackNode* next;  // offset 0x4
};
}  // namespace


#include "game/uivertex.h"
#include "game/mathutil.h"
#include "game/clamp01.h"


extern "C" {

void BeginTexturedDrawWithMatrix(s32 tex, const void* m);
void Begin2DDraw(s32 tex);
u32 ApplyTopUIAlpha(int color);
UIVertex CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 v);
void SetUIVertex(UIVertex* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
void fn_802C8DB8(UIVertex* v, int nv, const u16* idx, int ni);
void EndTexturedDraw(void);
f32 SwapTexLodBias(f32 a);
}

static inline void DrawRect(u32 c, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u0, f32 v0, f32 u1, f32 v1) {
    UIVertex v[4] __attribute__((aligned(16)));
    v[0] = CreateUIVertex(c, x, y, z, u0, v0);
    v[1] = CreateUIVertex(c, x + w, y, z, u1, v0);
    v[2] = CreateUIVertex(c, x, y - h, z, u0, v1);
    v[3] = CreateUIVertex(c, x + w, y - h, z, u1, v1);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

TrackNode* gArtSetTrackerList;  // the open art sets

extern "C" {


void DrawArtPictureRect(gArtSet* s, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, int color);

void TrackArtSet(gArtSet* s) {
    if (s) {
        TrackNode* n = gArtSetTrackerList;
        if (n == NULL) {
            gArtSetTrackerList = (TrackNode*)operator new(8, "gArt tracker");
            gArtSetTrackerList->set = s;
            gArtSetTrackerList->next = NULL;
        } else {
            while (n->next != NULL) {
                n = n->next;
            }
            TrackNode* t = (TrackNode*)operator new(8, "gArt tracker");
            n->next = t;
            t->set = s;
            t->next = NULL;
        }
    }
}

void UntrackArtSet(gArtSet* s) {
    TrackNode* prev = NULL;
    TrackNode* n = gArtSetTrackerList;
    while (n->set != s) {
        if (n == NULL) {
            GamePanic("Asked to forget art %s that I don't remeber.", s->name);
        }
        prev = n;
        n = n->next;
    }
    if (prev == NULL) {
        gArtSetTrackerList = n->next;
    } else {
        prev->next = n->next;
    }
    n->next = NULL;
    n->set = NULL;
    operator delete(n);
}

gArtSet* FindArtSetByName(const char* name) {
    TrackNode* n = gArtSetTrackerList;
    while (n != NULL && strcasecmp(name, n->set->name) != 0) {
        n = n->next;
    }
    if (n == NULL) {
        return NULL;
    }
    return n->set;
}

void LoadArtSetFromTable(gArtSet* s, const char* file) {
    if (ResourceExists(file)) {
        StringTable* t = LoadStringTable(file);
        int rows = GetStringTableCount(t);
        Picture* prev = NULL;
        for (int i = 0; i < rows; i++) {
            Picture* p = (Picture*)operator new(sizeof(Picture), "gArt");
            p->u0 = atof(GetStringTableEntry(t, i, 0));
            p->v0 = atof(GetStringTableEntry(t, i, 1));
            p->u1 = atof(GetStringTableEntry(t, i, 2));
            p->v1 = atof(GetStringTableEntry(t, i, 3));
            p->width = atof(GetStringTableEntry(t, i, 4));
            p->height = atof(GetStringTableEntry(t, i, 5));
            if (prev == NULL) {
                s->pictures = p;
            } else {
                prev->next = p;
            }
            prev = p;
        }
        ReleaseStringTable(t);
        prev->next = NULL;
    } else {
        GamePanic("gArt: Failed to get (%s) that holds art info. Texture may be absent too.", file);
    }
}

Picture* GetPictureAtIndex(gArtSet* s, int idx) {
    if (idx == 0) {
        return s->pictures;
    }
    Picture* p = s->pictures;
    int i = 0;
    while (p != NULL && i <= idx) {
        if (i == idx) {
            return p;
        }
        p = p->next;
        i++;
    }
    return p;
}

void gArtStartCheck(void) {
    if (gArtSetTrackerList) {
        GamePanic("gArt started twice. (tracker != NULL)");
    }
}

void HandleArtCleanup(void) {
    if (gArtSetTrackerList) {
        DebugPrint("gArt: Doing some cleanup that you should've done yourself:");
    }
    while (gArtSetTrackerList) {
        DebugPrint("gArt:\t removing %s (call gArtForget next time)", gArtSetTrackerList->set->name);
        gArtForget(gArtSetTrackerList->set);
    }
}

gArtSet* gArtGet(const char* name) {
    char path[128];
    SafeStrCopy(path, name, 128);
    if (!ResourceExists(name)) {
        DebugPrint("gArtGet(%s): resource not found", name);
        SafeStrCopy(path, "ugly_x.art", 128);
    }
    gArtSet* s = FindArtSetByName(path);
    if (s) {
        s->refs++;
        return s;
    }
    s = (gArtSet*)operator new(sizeof(gArtSet), "gArtSet");
    s->tex = LoadTextureByName(path, 0);
    if (s->tex == -1) {
        GamePanic("gArt: Null texture from %s", path);
    }
    s->refs = 1;
    s->pictures = NULL;
    SafeStrCopy(s->name, path, 128);
    char info[128];
    SafeStrCopy(info, path, 128);
    char* dot = strrchr(info, '.');
    if (dot) {
        *dot = 0;
    } else {
        GamePanic("gArt: Couldn't find the extension part of %s", info);
    }
    StrNCat(info, ".tab", 128);
    LoadArtSetFromTable(s, info);
    TrackArtSet(s);
    return s;
}

void gArtForget(gArtSet* s) {
    if (--s->refs <= 0) {
        Picture* p = s->pictures;
        while (p != NULL) {
            Picture* next = p->next;
            operator delete(p);
            p = next;
        }
        gxForgetTexture(s->tex);
        UntrackArtSet(s);
        operator delete(s);
    }
}

void DrawArtPictureAtPosition(gArtSet* s, int idx, f32 x, f32 y, f32 z) {
    if (idx >= 0) {
        Picture* p = GetPictureAtIndex(s, idx);
        if (p == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, s->name);
        } else {
            DrawArtPictureRect(s, x, y, z, p->width, p->height, idx, -1);
        }
    }
}

void DrawArtPictureRect(gArtSet* s, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, int color) {
    if (idx >= 0) {
        Picture* p = GetPictureAtIndex(s, idx);
        if (p == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, s->name);
        } else {
            f32 sw, sh, u0, v0, u1, v1;
            sh = h;
            v1 = p->v1;
            sw = w;
            u1 = p->u1;
            v0 = p->v0;
            u0 = p->u0;
            s32 tex = s->tex;
            const UIContext* cam = GetTopUIContext();
            BeginTexturedDrawWithMatrix(tex, cam);
            u32 c = ApplyTopUIAlpha(color);
            if (!NearZero(cam->scale - 1.0f)) {
                sw = w * cam->scale;
                sh = h * cam->scale;
                x += 0.5f * (w * (1.0f - cam->scale));
                y -= 0.5f * (h * (1.0f - cam->scale));
            }
            DrawRect(c, x, y, z, sw, sh, u0, v0, u1, v1);
        }
    }
}


static inline void SetCroppedUV(f32& ul, f32& vt, f32& ur, f32& vb,
                               f32 leftU, f32 topV, f32 rightU, f32 bottomV) {
    ul = leftU;
    vt = topV;
    ur = rightU;
    vb = bottomV;
}

void DrawCroppedPicture(gArtSet* s, int idx, f32 x, f32 y, f32 w, f32 h, f32 left, f32 top, f32 right, f32 bottom,
                 int color) {
    if (idx >= 0) {
        Picture* p = GetPictureAtIndex(s, idx);
        if (p == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, s->name);
        } else {
            f32 sw, sh, vb, ur, vt, ul;
            SetCroppedUV(ul, vt, ur, vb,
                         LerpClamped(p->u0, p->u1, left),
                         LerpClamped(p->v0, p->v1, top),
                         LerpClamped(p->u0, p->u1, right),
                         LerpClamped(p->v0, p->v1, bottom));
            s32 tex = s->tex;
            sh = h;
            sw = w;
            const UIContext* cam = GetTopUIContext();
            BeginTexturedDrawWithMatrix(tex, cam);
            u32 c = ApplyTopUIAlpha(color);
            if (!NearZero(cam->scale - 1.0f)) {
                sw = w * cam->scale;
                sh = h * cam->scale;
                x += 0.5f * (w * (1.0f - cam->scale));
                y -= 0.5f * (h * (1.0f - cam->scale));
            }
            DrawRect(c, x, y, 0.0f, sw, sh, ul, vt, ur, vb);
        }
    }
}

void DrawRotatedPicture(gArtSet* s, int idx, u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 angle) {
    UIXform m;
    UIXform* mp = &m;
    mp->translation.v[0] = x;
    mp->translation.v[1] = y;
    mp->translation.v[2] = z;
    f32 c = cos(angle);
    f32 sn = sin(angle);
    f32 zero = 0.0f;
    mp->basis.x.x = c;
    mp->basis.x.y = sn;
    mp->basis.x.z = zero;
    mp->basis.y.x = -sn;
    mp->basis.y.y = c;
    mp->basis.y.z = zero;
    mp->basis.z.x = zero;
    mp->basis.z.y = zero;
    mp->basis.z.z = 1.0f;
    Picture* p = GetPictureAtIndex(s, idx);
    f32 hw = w / 2.0f;
    f32 hh = h / 2.0f;
    UIVertex v[4] __attribute__((aligned(16)));
    SetUIVertex(&v[0], color, -hw, hh, zero, p->u0, p->v0);
    SetUIVertex(&v[1], color, hw, hh, zero, p->u1, p->v0);
    SetUIVertex(&v[2], color, -hw, -hh, zero, p->u0, p->v1);
    SetUIVertex(&v[3], color, hw, -hh, zero, p->u1, p->v1);
    s32 tex = s->tex;
    u16 idx6[6] = {0, 1, 3, 0, 3, 2};
    BeginTexturedDrawWithMatrix(tex, mp);
    fn_802C8DB8(v, 4, idx6, 6);
    EndTexturedDraw();
}

void DrawGArtPictureAt(gArtSet* s, int idx, f32 x, f32 y, f32 z, f32 w, f32 h, int color) {
    if (idx >= 0) {
        Picture* p = GetPictureAtIndex(s, idx);
        if (p == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, s->name);
        } else {
            f32 u0 = p->u0;
            f32 v0 = p->v0;
            f32 u1 = p->u1;
            f32 v1 = p->v1;
            Begin2DDraw(s->tex);
            u32 c = ApplyTopUIAlpha(color);
            UIVertex v[4] __attribute__((aligned(16)));
            v[0] = CreateUIVertex(c, x, y, z, u0, v0);
            v[1] = CreateUIVertex(c, x + w, y, z, u1, v0);
            v[2] = CreateUIVertex(c, x, y - h, z, u0, v1);
            v[3] = CreateUIVertex(c, x + w, y - h, z, u1, v1);
            u16 idx6[6] = {0, 1, 3, 0, 3, 2};
            fn_802C8DB8(v, 4, idx6, 6);
            EndTexturedDraw();
        }
    }
}

f32 GetPictureWidth(gArtSet* s, int idx) {
    if (s == NULL) {
        return 0.0f;
    }
    Picture* p = GetPictureAtIndex(s, idx);
    if (p == NULL) {
        DebugPrint("gArt: width requested on art that's not part of this set(%s, %d)", s->name, idx);
        return 0.0f;
    }
    return p->width;
}

f32 GetArtHeight(gArtSet* s, int idx) {
    if (s == NULL) {
        return 0.0f;
    }
    Picture* p = GetPictureAtIndex(s, idx);
    if (p == NULL) {
        DebugPrint("gArt: height requested on art that's not part of this set(%s, %d)", s->name, idx);
        return 0.0f;
    }
    return p->height;
}

int CountArtSetPictures(gArtSet* s) {
    if (s == NULL) {
        return 0;
    }
    int n = 0;
    for (Picture* p = s->pictures; p != NULL; p = p->next) {
        n++;
    }
    return n;
}

// Stripped from ET; only its string remains.
const char* GArtStrippedUnknownId(void) { return "<unknown-id>"; }

// Stripped from ET; only its int-to-float constant remains (it pools ahead of DynoTex::Draw's -10.0f).
f32 GArtStrippedToFloat(int i) { return i; }

}  // extern "C"

// A set of named textures, one of which is drawn at a time.
#include "game/dynotex.h"

DynoTex::DynoTex(int max, int flip) {
    this->max = max;
    entries = (Entry*)operator new[](max * sizeof(Entry), "dynotex");
    count = 0;
    current = -2;
    this->flip = flip;
}

DynoTex::~DynoTex(void) {
    for (int i = 0; i < count; i++) {
        gxForgetTexture(entries[i].tex);
    }
    operator delete[](entries);
    max = 0;
    count = 0;
    if (current != -2) {
        gxForgetTexture(current);
    }
}

void DynoTex::Add(int id, const char* name) {
    if (ResourceExists(name)) {
        s32 tex = LoadTextureByName(name, 0);
        Entry* e = &entries[count++];
        SafeStrCopy(e->name, name, 33);
        e->id = id;
        e->tex = tex;
    }
}

void DynoTex::Draw(int id, int x, int y, int w, int h) {
    s32 tex = current;
    for (int i = 0; i < count; i++) {
        Entry* e = &entries[i];
        if (e->id == id) {
            TouchTexture(e->tex);
            tex = e->tex;
            break;
        }
    }
    if (tex != -2) {
        f32 fx, fy, fw, fh, ur, ul, old;
        old = SwapTexLodBias(-10.0f);
        ur = flip ? 0.0f : 1.0f;
        ul = flip ? 1.0f : 0.0f;
        fh = h;
        fw = w;
        fy = y;
        fx = x;
        const UIContext* cam = GetTopUIContext();
        BeginTexturedDrawWithMatrix(tex, cam);
        u32 c = ApplyTopUIAlpha(-1);
        if (!NearZero(cam->scale - 1.0f)) {
            fx += 0.5f * (fw * (1.0f - cam->scale));
            fy -= 0.5f * (fh * (1.0f - cam->scale));
            fw *= cam->scale;
            fh *= cam->scale;
        }
        DrawRect(c, fx, fy, 0.0f, fw, fh, ul, 0.0f, ur, 1.0f);
        SwapTexLodBias(old);
    }
}
