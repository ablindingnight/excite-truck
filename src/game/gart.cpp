// Draws pictures for menus, race displays and credits. Several pictures can share one texture.
// Each row of the matching .tab file gives a picture's edges in the texture and its usual width
// and height. Row order determines the picture numbers, starting at zero.
// If the requested art is missing, the game substitutes ugly_x.art before checking whether
// that set of pictures is already open. Names match regardless of case.
// A missing picture table would stop the game. Opening the same set again reuses its pictures.
// The game frees the pictures on the last close. The texture stays loaded while other users still need it.
// Unused: shutdown would close any remaining sets, but the title screen loop never returns to that code.
// Ordinary menu pictures can be resized or cropped. The game applies the current menu opacity
// and scales each picture about its centre. Invalid picture numbers skip ordinary draws. Rotation needs a valid number
// and uses the given colour. Truck and start/finish icons turn about their centres on the map. The ring marker stays
// upright, as does the credits text. Fire and smoke start at random angles in the credits. Only smoke spins.
// Course previews use a separate list of textures. The game draws the first texture matching
// the event number and draws nothing if no texture matches. The cup screen flips the preview map
// horizontally for mirrored courses. Versus leaves its previews unflipped.
// Talks to: uidraw, uictx, res, texture, mrender, trackmap, credits, evpath, multievt, widgets, dynotex.h.
#include "game/mem.h"
#include <stdlib.h>
#include "game/gart.h"
#include "game/common.h"
#include "game/floatops.h"
#include "game/mrender.h"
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
#include "game/strcat.h"
#include "game/uivertex.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
// A set of named textures, one of which is drawn at a time.
#include "game/dynotex.h"
#include "game/strtab.h"

struct StringTable;


// Whether x is within FLT_EPSILON of 0.
static inline int NearZero(f32 x) {
    if (FAbs(x) <= FLT_EPSILON) {
        return 1;
    }
    return 0;
}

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
    // The .art file it was loaded from; FindArtSetByName shares loaded sets by it.
    char name[0x80];     // offset 0x0
    int refs;            // offset 0x80
    // Texture loaded from the .art file; the picture table is the .tab of the same name.
    s32 tex;             // offset 0x84
    // One per row of the .tab table, in order.
    Picture* pictures;   // offset 0x88
};

// Unit-local (port ODR: other units define a different TrackNode).
namespace {
struct TrackNode {
    gArtSet* set;     // offset 0x0
    TrackNode* next;  // offset 0x4
};
}  // namespace




// Draws the quad (x, y) to (x + w, y - h) and ends the textured draw its caller began (DrawPicturePart, DynoTex::Draw).
static inline void DrawRect(u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u0, f32 v0, f32 u1, f32 v1) {
    TVtx vertices[4] ALIGN(16);
    vertices[0] = CreateUIVertex(color, x, y, z, u0, v0);
    vertices[1] = CreateUIVertex(color, x + w, y, z, u1, v0);
    vertices[2] = CreateUIVertex(color, x, y - h, z, u0, v1);
    vertices[3] = CreateUIVertex(color, x + w, y - h, z, u1, v1);
    u16 idx[6] = {0, 1, 3, 0, 3, 2};
    mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    EndTexturedDraw();
}

TrackNode* gArtSetTrackerList;  // the open art sets

// Appends the set to the list of open sets.
void TrackArtSet(gArtSet* art_set) {
    if (art_set) {
        TrackNode* n = gArtSetTrackerList;
        if (n == NULL) {
            gArtSetTrackerList = new ("gArt tracker") TrackNode;
            gArtSetTrackerList->set = art_set;
            gArtSetTrackerList->next = NULL;
        } else {
            while (n->next != NULL) {
                n = n->next;
            }
            TrackNode* t = new ("gArt tracker") TrackNode;
            n->next = t;
            t->set = art_set;
            t->next = NULL;
        }
    }
}

// Removes the set from the list of open sets and frees its node. The set must be on the list: the loop reads each
// node's set before its null test, so the panic cannot run.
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
    delete n;
}

// The open set with that name (ignoring case), or NULL.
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

// Reads the .tab file: one row a picture, with the columns u0, v0, u1, v1, width and height. A missing file is a fatal
// error. The table needs at least one row: the last picture's next is cleared after the loop.
void LoadArtSetFromTable(gArtSet* art_set, const char* file) {
    if (ResourceExists(file)) {
        StringTable* t = LoadStringTable(file);
        int rows = GetStringTableCount(t);
        Picture* prev = NULL;
        for (int i = 0; i < rows; i++) {
            Picture* picture = new ("gArt") Picture;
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

// Picture number idx of the set's list (the first for 0 or less); NULL past the end.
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

// Calls GamePanic if any tracked art set is still open at UI startup.
void gArtStartCheck(void) {
    if (gArtSetTrackerList) {
        GamePanic("gArt started twice. (tracker != NULL)");
    }
}

// Forgets all remaining art sets. DebugPrint receives their names but produces no output.
void HandleArtCleanup(void) {
    if (gArtSetTrackerList) {
        DebugPrint("gArt: Doing some cleanup that you should've done yourself:");
    }
    while (gArtSetTrackerList) {
        DebugPrint("gArt:\t removing %s (call gArtForget next time)", gArtSetTrackerList->set->name);
        gArtForget(gArtSetTrackerList->set);
    }
}

// Opens the art set name (a texture such as x.art, whose pictures come from x.tab), counting a reference; a resource
// that does not exist falls back to ugly_x.art.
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
    s = new ("gArtSet") gArtSet;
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

// Drops a reference; at 0 it frees the pictures and the texture and removes the set from the list.
void gArtForget(gArtSet* art_set) {
    if (--art_set->refs <= 0) {
        Picture* picture = art_set->pictures;
        while (picture != NULL) {
            Picture* next = picture->next;
            delete picture;
            picture = next;
        }
        gxForgetTexture(art_set->tex);
        UntrackArtSet(art_set);
        delete art_set;
    }
}

// Draws picture idx at (x, y, z) at its own size.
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

// Draws one part of the sheet (corners u0, v0 to u1, v1) at the top context's scale.
inline void DrawPicturePart(gArtSet* art_set, int color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 u0, f32 v0, f32 u1,
                            f32 v1) {
    s32 tex = art_set->tex;
    const UIContext* cam = GetTopUIContext();
    BeginTexturedDrawWithMatrix(tex, &cam->xf);
    u32 draw_color = ApplyTopUIAlpha(color);
    if (!NearZero(cam->scale - 1.0f)) {
        x += 0.5f * (w * (1.0f - cam->scale));
        y -= 0.5f * (h * (1.0f - cam->scale));
        w *= cam->scale;
        h *= cam->scale;
    }
    DrawRect(draw_color, x, y, z, w, h, u0, v0, u1, v1);
}

// Draws picture idx into a w by h rectangle from (x, y) to (x + w, y - h), under the top UI context's transform,
// scale and alpha (the rectangle holds only at scale 1).
void DrawArtPictureRect(gArtSet* art_set, f32 x, f32 y, f32 z, f32 w, f32 h, int idx, int color) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            DrawPicturePart(art_set, color, x, y, z, w, h, picture->u0, picture->v0, picture->u1,
                            picture->v1);
        }
    }
}


// Draws only the part of picture idx between the fractions left, top, right and bottom of its texture rectangle, into
// a w by h rectangle at (x, y), under the top UI context like DrawArtPictureRect.
void DrawCroppedPicture(gArtSet* art_set, int idx, f32 x, f32 y, f32 w, f32 h, f32 left, f32 top, f32 right, f32 bottom,
                 int color) {
    if (idx >= 0) {
        Picture* picture = GetPictureAtIndex(art_set, idx);
        if (picture == NULL) {
            DebugPrint("gArt: Picture #%d not found in gArtSet %s", idx, art_set->name);
        } else {
            DrawPicturePart(art_set, color, x, y, 0.0f, w, h, LerpClamped(picture->u0, picture->u1, left),
                            LerpClamped(picture->v0, picture->v1, top), LerpClamped(picture->u0, picture->u1, right),
                            LerpClamped(picture->v0, picture->v1, bottom));
        }
    }
}

// Draws picture idx as a w by h quad centred at (x, y, z) and turned by angle about z.
void DrawRotatedPicture(gArtSet* art_set, int idx, u32 color, f32 x, f32 y, f32 z, f32 w, f32 h, f32 angle) {
    ValMatrix m;
    m.pos.x = x;
    m.pos.y = y;
    m.pos.z = z;
    m.rot.SetRotZ(angle);
    f32 zero = 0.0f;
    Picture* picture = GetPictureAtIndex(art_set, idx);
    f32 hw = w / 2.0f;
    f32 hh = h / 2.0f;
    TVtx vertices[4] ALIGN(16);
    SetUIVertex(&vertices[0], color, -hw, hh, zero, picture->u0, picture->v0);
    SetUIVertex(&vertices[1], color, hw, hh, zero, picture->u1, picture->v0);
    SetUIVertex(&vertices[2], color, -hw, -hh, zero, picture->u0, picture->v1);
    SetUIVertex(&vertices[3], color, hw, -hh, zero, picture->u1, picture->v1);
    s32 tex = art_set->tex;
    u16 idx6[6] = {0, 1, 3, 0, 3, 2};
    BeginTexturedDrawWithMatrix(tex, &m);
    mrDrawIndexedColorTriangles(vertices, 4, idx6, 6);
    EndTexturedDraw();
}

// Draws picture idx into a w by h rectangle from (x, y) to (x + w, y - h) with the UI alpha applied.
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
            TVtx vertices[4] ALIGN(16);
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

// The picture's width; 0 for no set or a missing picture (with a debug message).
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

// The height of picture idx in art_set; 0 for no set or a missing picture (with a debug message).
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

// The number of pictures in the set; 0 for no set.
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

// Makes room for max entries, none used yet, with no current texture (-2); keeps the flip flag.
DynoTex::DynoTex(int max, int flip) {
    this->max = max;
    entries = new ("dynotex") Entry[max];
    count = 0;
    current = -2;
    this->flip = flip;
}

// Forgets each entry's texture and the current one (if any) and frees the entries.
DynoTex::~DynoTex(void) {
    for (int i = 0; i < count; i++) {
        gxForgetTexture(entries[i].tex);
    }
    delete[] entries;
    max = 0;
    count = 0;
    if (current != -2) {
        gxForgetTexture(current);
    }
}

// Loads the texture name under id when that resource exists.
void DynoTex::Add(int id, const char* name) {
    if (ResourceExists(name)) {
        s32 tex = LoadTextureByName(name, 0);
        Entry* entry = &entries[count++];
        SafeStrCopy(entry->name, name, 33);
        entry->id = id;
        entry->tex = tex;
    }
}

// Draws the texture of the first entry with that id (else the current texture; nothing when there is no current one)
// into a w by h rectangle at (x, y), under the top UI context, mirrored when flip is set, with the texture LOD bias at
// -10 for the draw.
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
        BeginTexturedDrawWithMatrix(tex, &cam->xf);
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
