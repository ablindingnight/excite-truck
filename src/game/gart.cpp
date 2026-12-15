#include <stdlib.h>
#include "game/gart.h"
// gArt (0x80234D44-0x80236550): reference-counted 2D art sets. An art set is a texture plus a ".tab"
// table of pictures (texture rectangles and sizes), drawn as screen quads; open sets are tracked so
// they can be reported and freed at shutdown. Also a small set of named textures (dynotex). Names are
// guesses apart from the strings.
// Talks to: texture, res, uidraw, mrender; used across the menus and the HUD.
#include "game/common.h"
#include "game/res.h"
#include "game/uidraw.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/strcopy.h"
#include "game/uicontext.h"
#include <math.h>
#include <string.h>

struct StringTable;

extern "C" {
extern "C++" void* operator new(unsigned long size, const char* tag);
extern "C++" void* operator new[](unsigned long size, const char* tag);
StringTable* LoadStringTable(const char* name);
int ReleaseStringTable(StringTable* t);
int GetStringTableCount(StringTable* t);
const char* GetStringTableEntry(StringTable* t, int row, int col);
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
UIVertex CreateUIVertex(u32 color, f32 x, f32 y, f32 z, f32 u, f32 v);
void SetUIVertex(UIVertex* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);
void mrDrawIndexedColorTriangles(UIVertex* v, int nv, const u16* idx, int ni);
void EndTexturedDraw(void);
f32 SwapTexLodBias(f32 a);
}

static inline void DrawRect(u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u0, f32 v0, f32 u1, f32 v1) {
    UIVertex vertices[4] __attribute__((aligned(16)));
    vertices[0] = CreateUIVertex(color, x, y, z, u0, v0);
    vertices[1] = CreateUIVertex(color, x + w, y, z, u1, v0);
    vertices[2] = CreateUIVertex(color, x, y - h, z, u0, v1);
    vertices[3] = CreateUIVertex(color, x + w, y - h, z, u1, v1);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    EndTexturedDraw();
}

TrackNode* gArtSetTrackerList;  // the open art sets

extern "C" {


void DrawArtPictureRect(gArtSet* art_set, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, int color);

void TrackArtSet(gArtSet* art_set) {
    if (art_set) {
        TrackNode* n = gArtSetTrackerList;
        if (n == NULL) {
            gArtSetTrackerList = (TrackNode*)operator new(8, "gArt tracker");
            gArtSetTrackerList->set = art_set;
            gArtSetTrackerList->next = NULL;
        } else {
            while (n->next != NULL) {
                n = n->next;
            }
            TrackNode* t = (TrackNode*)operator new(8, "gArt tracker");
            n->next = t;
            t->set = art_set;
            t->next = NULL;
        }
    }
}

void UntrackArtSet(gArtSet* art_set) {
    TrackNode* prev = NULL;
    TrackNode* n = gArtSetTrackerList;
    while (n->set != art_set) {
        if (n == NULL) {
            GamePanic("Asked to forget art %s that I don't remeber.", art_set->name);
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

void LoadArtSetFromTable(gArtSet* art_set, const char* file) {
    if (ResourceExists(file)) {
        StringTable* t = LoadStringTable(file);
        int rows = GetStringTableCount(t);
        Picture* prev = NULL;
        for (int i = 0; i < rows; i++) {
            Picture* picture = (Picture*)operator new(sizeof(Picture), "gArt");
            picture->u0 = atof(GetStringTableEntry(t, i, 0));
            picture->v0 = atof(GetStringTableEntry(t, i, 1));
            picture->u1 = atof(GetStringTableEntry(t, i, 2));
            picture->v1 = atof(GetStringTableEntry(t, i, 3));
            picture->width = atof(GetStringTableEntry(t, i, 4));
            picture->height = atof(GetStringTableEntry(t, i, 5));
            if (prev == NULL) {
                art_set->pictures = picture;
            } else {
                prev->next = picture;
            }
            prev = picture;
        }
        ReleaseStringTable(t);
        prev->next = NULL;
    } else {
        GamePanic("gArt: Failed to get (%s) that holds art info. Texture may be absent too.", file);
    }
}

Picture* GetPictureAtIndex(gArtSet* art_set, int idx) {
    if (idx == 0) {
        return art_set->pictures;
    }
    Picture* picture = art_set->pictures;
    int i = 0;
    while (picture != NULL && i <= idx) {
        if (i == idx) {
            return picture;
        }
        picture = picture->next;
        i++;
    }
    return picture;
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

void gArtForget(gArtSet* art_set) {
    if (--art_set->refs <= 0) {
        Picture* picture = art_set->pictures;
        while (picture != NULL) {
            Picture* next = picture->next;
            operator delete(picture);
            picture = next;
        }
        gxForgetTexture(art_set->tex);
        UntrackArtSet(art_set);
        operator delete(art_set);
    }
}

void DrawArtPictureAtPosition(gArtSet* art_set, int idx, f32 x, f32 y, f32 z) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            DrawArtPictureRect(art_set, x, y, z, picture->width, picture->height, idx, -1);
        }
    }
}

void DrawArtPictureRect(gArtSet* art_set, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, int color) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            f32 sw, sh, u0, v0, u1, v1;
            sh = h;
            v1 = picture->v1;
            sw = w;
            u1 = picture->u1;
            v0 = picture->v0;
            u0 = picture->u0;
            s32 tex = art_set->tex;
            const UIContext* cam = GetTopUIContext();
            BeginTexturedDrawWithMatrix(tex, cam);
            u32 draw_color = ApplyTopUIAlpha(color);
            if (!NearZero(cam->scale - 1.0f)) {
                sw = w * cam->scale;
                sh = h * cam->scale;
                x += 0.5f * (w * (1.0f - cam->scale));
                y -= 0.5f * (h * (1.0f - cam->scale));
            }
            DrawRect(draw_color, x, y, z, sw, sh, u0, v0, u1, v1);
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

void DrawCroppedPicture(gArtSet* art_set, int idx, f32 x, f32 y, f32 w, f32 h, f32 left, f32 top, f32 right, f32 bottom,
                 int color) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            f32 sw, sh, vb, ur, vt, ul;
            SetCroppedUV(ul, vt, ur, vb,
                         LerpClamped(picture->u0, picture->u1, left),
                         LerpClamped(picture->v0, picture->v1, top),
                         LerpClamped(picture->u0, picture->u1, right),
                         LerpClamped(picture->v0, picture->v1, bottom));
            s32 tex = art_set->tex;
            sh = h;
            sw = w;
            const UIContext* cam = GetTopUIContext();
            BeginTexturedDrawWithMatrix(tex, cam);
            u32 draw_color = ApplyTopUIAlpha(color);
            if (!NearZero(cam->scale - 1.0f)) {
                sw = w * cam->scale;
                sh = h * cam->scale;
                x += 0.5f * (w * (1.0f - cam->scale));
                y -= 0.5f * (h * (1.0f - cam->scale));
            }
            DrawRect(draw_color, x, y, 0.0f, sw, sh, ul, vt, ur, vb);
        }
    }
}

void DrawRotatedPicture(gArtSet* art_set, int idx, u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 angle) {
    UIXform m;
    UIXform* xform = &m;
    xform->translation.v[0] = x;
    xform->translation.v[1] = y;
    xform->translation.v[2] = z;
    f32 c = cos(angle);
    f32 sn = sin(angle);
    f32 zero = 0.0f;
    xform->basis.x.x = c;
    xform->basis.x.y = sn;
    xform->basis.x.z = zero;
    xform->basis.y.x = -sn;
    xform->basis.y.y = c;
    xform->basis.y.z = zero;
    xform->basis.z.x = zero;
    xform->basis.z.y = zero;
    xform->basis.z.z = 1.0f;
    Picture* picture = GetPictureAtIndex(art_set, idx);
    f32 hw = w / 2.0f;
    f32 hh = h / 2.0f;
    UIVertex vertices[4] __attribute__((aligned(16)));
    SetUIVertex(&vertices[0], color, -hw, hh, zero, picture->u0, picture->v0);
    SetUIVertex(&vertices[1], color, hw, hh, zero, picture->u1, picture->v0);
    SetUIVertex(&vertices[2], color, -hw, -hh, zero, picture->u0, picture->v1);
    SetUIVertex(&vertices[3], color, hw, -hh, zero, picture->u1, picture->v1);
    s32 tex = art_set->tex;
    u16 idx6[6] = {0, 1, 3, 0, 3, 2};
    BeginTexturedDrawWithMatrix(tex, xform);
    mrDrawIndexedColorTriangles(vertices, 4, idx6, 6);
    EndTexturedDraw();
}

void DrawGArtPictureAt(gArtSet* art_set, int idx, f32 x, f32 y, f32 z, f32 w, f32 h, int color) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            f32 u0 = picture->u0;
            f32 v0 = picture->v0;
            f32 u1 = picture->u1;
            f32 v1 = picture->v1;
            Begin2DDraw(art_set->tex);
            u32 draw_color = ApplyTopUIAlpha(color);
            UIVertex vertices[4] __attribute__((aligned(16)));
            vertices[0] = CreateUIVertex(draw_color, x, y, z, u0, v0);
            vertices[1] = CreateUIVertex(draw_color, x + w, y, z, u1, v0);
            vertices[2] = CreateUIVertex(draw_color, x, y - h, z, u0, v1);
            vertices[3] = CreateUIVertex(draw_color, x + w, y - h, z, u1, v1);
            u16 idx6[6] = {0, 1, 3, 0, 3, 2};
            mrDrawIndexedColorTriangles(vertices, 4, idx6, 6);
            EndTexturedDraw();
        }
    }
}

f32 GetPictureWidth(gArtSet* art_set, int idx) {
    if (art_set == NULL) {
        return 0.0f;
    }
    Picture* picture = GetPictureAtIndex(art_set, idx);
    if (picture == NULL) {
        DebugPrint("gArt: width requested on art that's not part of this set(%s, %d)", art_set->name, idx);
        return 0.0f;
    }
    return picture->width;
}

f32 GetArtHeight(gArtSet* art_set, int idx) {
    if (art_set == NULL) {
        return 0.0f;
    }
    Picture* picture = GetPictureAtIndex(art_set, idx);
    if (picture == NULL) {
        DebugPrint("gArt: height requested on art that's not part of this set(%s, %d)", art_set->name, idx);
        return 0.0f;
    }
    return picture->height;
}

int CountArtSetPictures(gArtSet* art_set) {
    if (art_set == NULL) {
        return 0;
    }
    int n = 0;
    for (Picture* picture = art_set->pictures; picture != NULL; picture = picture->next) {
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
        Entry* entry = &entries[count++];
        SafeStrCopy(entry->name, name, 33);
        entry->id = id;
        entry->tex = tex;
    }
}

void DynoTex::Draw(int id, int x, int y, int w, int h) {
    s32 tex = current;
    for (int i = 0; i < count; i++) {
        Entry* entry = &entries[i];
        if (entry->id == id) {
            TouchTexture(entry->tex);
            tex = entry->tex;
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
        u32 draw_color = ApplyTopUIAlpha(-1);
        if (!NearZero(cam->scale - 1.0f)) {
            fx += 0.5f * (fw * (1.0f - cam->scale));
            fy -= 0.5f * (fh * (1.0f - cam->scale));
            fw *= cam->scale;
            fh *= cam->scale;
        }
        DrawRect(draw_color, fx, fy, 0.0f, fw, fh, ul, 0.0f, ur, 1.0f);
        SwapTexLodBias(old);
    }
}
