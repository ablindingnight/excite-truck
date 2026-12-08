// Terrain editor dashboard (0x802B5B18-0x802B8E50): the debug overlay ("tedash.val") for painting the
// track's material and road-opacity maps with .tga brushes, browsing object layers and their densities
// and scales, dumping the world model, and the stats columns other units register. Names are guesses
// apart from the strings.
#include "game/common.h"
#include "game/menu.h"
#include "game/buildquery.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/gart.h"
#include "game/plainvec.h"
#include <string.h>
#include <stddef.h>
#include <stdarg.h>
#include "game/strcopy.h"

// The 2D point class (retail weak __ct__4Vec2Fff): a plain V2 with an (x, y) constructor, arguments read right to left.
class Vec2 : public V2 {
public:
    Vec2(f32 x_, f32 y_) {
        x = x_;
        y = y_;
    }
};

template <class T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

#include "game/vecbase.h"
#include "game/round.h"

template <class T, int N>
struct InlineVec : VecBase<T> {
    InlineVec(void) : VecBase<T>(buf, N) {}
    ~InlineVec(void) {}
    T buf[N];  // offset 0xC
};

struct ObjScale {
    f32 min;   // offset 0x0
    f32 max;   // offset 0x4
    u8 dirty;  // offset 0x8
};

struct ObjItem {
    const char* name;  // offset 0x0
    s32* density;      // offset 0x4
    ObjScale* scale;   // offset 0x8
};

struct World {
    const char* name;  // offset 0x0
    void* layers;      // offset 0x4
    void* objs;        // offset 0x8
};

struct Brush {
    char name[0x20];  // offset 0x0
    u32 w;            // offset 0x20
    u32 h;            // offset 0x24
    u8 data[0x100];   // offset 0x28
};

struct Stat {
    char name[0x20];  // offset 0x0
    u32* value;       // offset 0x20
    u32 peak;         // offset 0x24
};

struct Image {
    u32 w;        // offset 0x0
    u32 h;        // offset 0x4
    u32* pixels;  // offset 0x8
};

struct CursorState {
    s32 op;  // offset 0x0
    s32 x;   // offset 0x4
    s32 y;   // offset 0x8
    u32 flags;  // offset 0xC
    s32 w10;    // offset 0x10
};

struct Cursor {
    CursorState s;        // offset 0x0
    char clicked[0x20];   // offset 0x14
    char hover[0x20];     // offset 0x34
    CursorState prev;     // offset 0x54
};

// A rate limiter on the wall clock: waits period seconds after each Reset (not timer.h's one-shot Timer).
// Name unproven.
struct Cooldown {
    Cooldown(f32 p) {
        last = -100.0f;
        period = p;
    }
    static f32 Now(void);
    int Waiting(void) { return Now() - period < last; }
    void Reset(void) { last = Now(); }
    f32 last;    // offset 0x0
    f32 period;  // offset 0x4
};

class ObjSrc {
public:
    virtual ~ObjSrc(void);
    virtual void* Get(int i);
};

struct DashCmd {
    const char* name;
    int (*pred)(const char* name);
    void (*fn)(const char* name);
};

struct Cmd2 {
    const char* name;
    int (*pred)(const char* name);
    int (*fn)(int d, const char* name);
};

extern "C" {
int SafeSprintf(char* dst, int n, const char* fmt, ...);
int sscanf(const char* s, const char* fmt, ...);
int vsprintf(char* dst, const char* fmt, va_list args);
int strcasecmp(const char* a, const char* b);
int GetMilliseconds(void);  // milliseconds
World* GetUMat(s32 i);
void ExtractTweakersFromLayer(InlineVec<ObjItem, 16>* list, u8** clump, void* objs, s32 layer);
s32 fn_802B3F0C(void* objs);
void UpdateSetPlacer(void* objs);
void ResolveSkagGrids(void* objs);
void SetSkagOwnerFilter(s32 layer);
s32 GetWaterLayer(void);
int HasSwlmap(void);
void SetCurrentGroundSet(void*);  // GroundSet*
s32 GetLayerCount(void* layers);
const char* GetGMatLayerName(void* layers, s32 i);
void MemAllowWhenDisabled(void);
void MemForbidWhenDisabled(void);
u8 IsMemAllowedWhenDisabled(void);
ObjSrc* GetRacingLines(void);
void fn_802A7BDC(int fd, void* obj);
int CreateFileFromName(const char* name);
void FilePrintf(int fd, const char* fmt, ...);
void FileClose(int* fd);
int FindFirstFile(const char* pattern, char* name, int n);
int FileFindNext(int h, char* name, int n);
void FileFindClose(int h);
f32 GetHeightfieldHeight(V3* nrm, f32 x, f32 z);
void LoadMaterialMaps(void);
void SaveRoadOpacityTga(void);
void SetRoadOpacityPixel(s32 x, s32 z, s32 v);
f32 CalculateDashTextWidth(const char* text, f32 scale);
f32 GetDashTextHeight(f32 scale);
void DrawTextElementf(TextElem* e, const char* fmt, ...);
void DrawGartElemBox(GartElem* b, u32 color);
void DrawTextElemDefault(TextElem* e);
void DrawLayoutTextF(ILayout* l, const char* name, const char* fmt, ...);
ILayout* LoadOverlayLayout(const char* name);
void fn_80148F4C(void);
Image* LoadTextureImage(const char* path);
void FreeSimpleTGA(Image* img);
void fn_80204048(V2* a, V2* b);
void fn_8020404C(void);
void fn_80204044(s32 v, f32 x, f32 z);
int PickTerrainAtScreen(V3* out, int a, int b, void* cam, s32 x, s32 y);
void* GetCameraMatrix(void);
void ComputeFanCellMaterial(s16 x, s16 z, s16 size);
int UpdateLayerValueWithLerp(s32 x, s32 z, s32 layer, s32 a, f32 t);
void DrawLineSegment(V3* a, V3* b, u32 color, f32 w);
s32 fn_8026E214(void* fn);
void mrModelUnload(s32 h);
void mrModelDraw(s32 h);
void ResetTransformMatrix(void* m);
void SetRenderCamera(void* m);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void DrawPlayerDashRows(int a);
void FlushDashDrawing(void);
int PollQueuedEvent(CursorState* c);
void __register_global_object(void* obj, void* dtor, void* chain);
}

extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height

inline f32 Cooldown::Now(void) { return (f32)GetMilliseconds() / 1000.0f; }


ModuleTag lbl_8055F9F0;
u32 lbl_8055F9F8 = ARGB(0xFF, 0xFF, 0, 0);
MenuItem lbl_804BE7B8;
u32 lbl_8055F9FC = ARGB(0x7F, 0, 0, 0);
s32 lbl_8055FA00;
extern "C" const f32 lbl_80564C88;
Cooldown gLayerListCooldown(lbl_80564C88);  // layer list
Cooldown gBrushListCooldown(lbl_80564C88);  // brush list
Cooldown gBrushRescanCooldown(5.0f);  // brush rescan
Cooldown gPaintCooldown(0.05f);  // paint rate
s32 gTedashLayer;  // current layer
s32 gTedashBrush;  // current brush
u8 gTedashShowPeaks;   // show peaks
u8 lbl_8055FA31;
bool gTedashShowWorldMap;   // show world map
s32 lbl_8055FA34;
s32 gTedashMode;  // mode
s32 gTedashMaterialIndex;  // world
s32 gTedashObjectLayer;  // object layer
s32 gTedashSelection;  // selected object
ILayout* gTedashLayout;
s16 gTedashDirtyRect[4];  // dirty rect
u8 lbl_8055FA58;
bool lbl_8055FA59;

InlineVec<Brush, 16> gTedashBrushes;
InlineVec<Stat, 32> gTedashStats;
Cursor gTedashCursor;

extern "C" {

const char* GetResourceTypeName(int i) {
    const char* names[4] = {"Objects", "Advanced", "Material-Map", "Road-Opacity"};
    if (i >= 0 && (u32)i < 4) {
        return names[i];
    }
    return "<unk>";
}

World* GetTedashMaterial(void) { return GetUMat(gTedashMaterialIndex); }

int GetTedashSelectedObject(ObjItem* out) {
    InlineVec<ObjItem, 16> list;
    ExtractTweakersFromLayer(&list, 0, GetTedashMaterial()->objs, gTedashObjectLayer);
    int ok = gTedashSelection >= 0 && gTedashSelection < list.count;
    if (ok) {
        *out = list.data[gTedashSelection];
    }
    return ok;
}

void CycleTedashObjectLayer(int d) {
    do {
        gTedashObjectLayer = (gTedashObjectLayer + d + 7) % 7;
    } while (gTedashObjectLayer >= fn_802B3F0C(GetTedashMaterial()->objs) && gTedashObjectLayer != 6);
}

void TedashObjectsCommand(const char* name) { CycleTedashObjectLayer(1); }

void ChangeTedashMaterial(int d) { gTedashMaterialIndex += d; }

void TedashCurMaterialCommand(const char* name) { ChangeTedashMaterial(1); }

void ToggleClumpFlag(const char* name) {
    bool* clump;
    ExtractTweakersFromLayer(0, (u8**)&clump, GetTedashMaterial()->objs, gTedashObjectLayer);
    *clump = !*clump;
    UpdateSetPlacer(GetTedashMaterial()->objs);
    ResolveSkagGrids(GetTedashMaterial()->objs);
}

int ParsePrefixedInteger(const char* prefix, const char* s) {
    char fmt[0x40];
    int v;
    SafeSprintf(fmt, 0x40, "%s:%%d", prefix);
    if (sscanf(s, fmt, &v) != 1) {
        v = -1;
    }
    return v;
}

int ParseObjectIndex(const char* s) { return ParsePrefixedInteger("object", s); }

int IsObjectItemName(const char* s) { return ParseObjectIndex(s) != -1; }

int CheckLayerChange(const char* s) {
    int i = ParsePrefixedInteger("layer", s);
    int cur = GetWaterLayer();
    int r = 0;
    if (i != -1 && i != cur) {
        r = 1;
    }
    return r;
}

/* Helper unproven: retail creates the pooled 2.0f BEFORE the -100.0f of the functions below, so an unused static
   function with a 2.0f literal was compiled here (dead static functions keep their constants). */
static f32 CellToWorld(f32 c) { return c * 2.0f; }

void LoadLayerData(const char* s) {
    gTedashLayer = ParsePrefixedInteger("layer", s);
    gLayerListCooldown.last = -100.0f;
}

void LoadBrushTexture(const char* s) {
    gTedashBrush = ParsePrefixedInteger("brush", s);
    gBrushListCooldown.last = -100.0f;
}

int IsBrushItemName(const char* s) { return ParsePrefixedInteger("brush", s) != -1; }

void SelectTedashObject(const char* s) { gTedashSelection = ParseObjectIndex(s); }

void NextTedashMode(const char* s) {
    gBrushRescanCooldown.last = -100.0f;
    gTedashMode = (gTedashMode + 1) % 4;
    gTedashBrushes.count = 0;
}

void fn_802B5F24(int fd) {
    MemAllowWhenDisabled();
    for (int i = 0; i < 10; i++) {
        void* obj = GetRacingLines()->Get(0);
        if (!obj) {
            break;
        }
        fn_802A7BDC(fd, obj);
    }
    MemForbidWhenDisabled();
}

static inline f32 GridToWorld(int v, f32 cell) { return (f32)v * cell; }

void SaveWorldModelFile(const char* name) {
    int fd = CreateFileFromName("worldmodel.mml");
    if (fd == -1) {
        return;
    }
    FilePrintf(fd, "surf\r\n");
    FilePrintf(fd, "\ttex worldmap.tex\r\n");
    FilePrintf(fd, "\ttype normal\r\n");
    int n = 0;
    for (int x = -0x200; x <= 0x200; x += 8) {
        for (int z = -0x200; z <= 0x200; z += 8) {
            V3 nrm;
            f32 fx = GridToWorld(x, 2.0f);
            f32 fz = GridToWorld(z, 2.0f);
            f32 h = GetHeightfieldHeight(&nrm, fx, fz);
            f32 u = (f32)(x + 0x200) / 1024.0f;
            f32 v = (f32)(z + 0x200) / 1024.0f;
            FilePrintf(fd, "\tpt %.2f,%.2f,%.2f\r\n", fx, h, fz);
            FilePrintf(fd, "\tuv %.3f, %.3f\r\n", u, v);
            FilePrintf(fd, "\tn %.3f, %.3f, %.3f\r\n", nrm.x, nrm.y, nrm.z);
            if (x > -0x200 && z > -0x200) {
                FilePrintf(fd, "\ttri %d, %d, %d\r\n", n, n - 1, n - 0x81);
                FilePrintf(fd, "\ttri %d, %d, %d\r\n", n - 0x81, n - 1, n - 0x82);
            }
            n++;
        }
    }
    FilePrintf(fd, "end\r\n");
    fn_802B5F24(fd);
    FilePrintf(fd, "end\r\n");
    FileClose(&fd);
}

void TedashGenerateWmap(const char* name) {
    GetUMat(gTedashMaterialIndex);
    MemAllowWhenDisabled();
    MemForbidWhenDisabled();
}

void fn_802B61B8(const char* name) {
    switch (gTedashMode) {
    case 2:
        LoadMaterialMaps();
        break;
    case 3:
        SaveRoadOpacityTga();
        break;
    }
}

void OpenLayerDropdown(const char* name) { gLayerListCooldown.Reset(); }

void OpenBrushDropdown(const char* name) { gBrushListCooldown.Reset(); }

int AreTedashObjectsOn(void) { return gTedashObjectLayer == 7; }

void ToggleTedashObjects(const char* name) { gTedashObjectLayer = gTedashObjectLayer == 7 ? 6 : 7; }

static DashCmd lbl_8034A670[4] = {
    {"layer_dropdown", 0, OpenLayerDropdown},
    {0, CheckLayerChange, OpenLayerDropdown},
    {"brush_dropdown", 0, OpenBrushDropdown},
    {0, IsBrushItemName, OpenBrushDropdown},
};

void RunTedashCommand(TextElem* e) {
    const DashCmd* c = lbl_8034A670;
    for (u32 i = 0; i < 4; i++, c++) {
        if ((c->name && strcmp(c->name, e->name) == 0) || (c->pred && c->pred(e->name))) {
            lbl_8034A670[i].fn(e->name);
            break;
        }
    }
}

static DashCmd gTedashCommands[11] = {
    {"cur_material", 0, TedashCurMaterialCommand},
    {"objects", 0, TedashObjectsCommand},
    {"object_clump", 0, ToggleClumpFlag},
    {"mode_button", 0, NextTedashMode},
    {"generate_wmap", 0, TedashGenerateWmap},
    {"save_matmap", 0, fn_802B61B8},
    {"toggle_objects", 0, ToggleTedashObjects},
    {"dump_world_model", 0, SaveWorldModelFile},
    {0, IsObjectItemName, SelectTedashObject},
    {0, CheckLayerChange, LoadLayerData},
    {0, IsBrushItemName, LoadBrushTexture},
};

void ProcessCommandElement(TextElem* e) {
    const DashCmd* c = gTedashCommands;
    for (u32 i = 0; i < 11; i++, c++) {
        if ((c->name && strcmp(c->name, e->name) == 0) || (c->pred && c->pred(e->name))) {
            gTedashCommands[i].fn(e->name);
            break;
        }
    }
}

int CheckTextElementHover(const TextElem* e, const char* text) {
    f32 w = CalculateDashTextWidth(text, e->scale);
    f32 h = GetDashTextHeight(e->scale);
    u32 just = e->just;
    f32 off;
    f32 x = e->pos.x;
    f32 right = x + w;
    if (just & 1) {
        off = 0.0f;
    } else if (just & 2) {
        off = -w;
    } else {
        off = -w / 2.0f;
    }
    int r = 0;
    int inY = 0;
    int inX = 0;
    if ((f32)gTedashCursor.s.x >= x + off && (f32)gTedashCursor.s.x < right + off) {
        inX = 1;
    }
    if (inX) {
        if ((f32)gTedashCursor.s.y >= e->pos.y) {
            inY = 1;
        }
    }
    if (inY) {
        if ((f32)gTedashCursor.s.y < e->pos.y + h) {
            r = 1;
        }
    }
    return r;
}

void UpdateTextElementColor(TextElem* e, const char* fmt, ...) {
    char buf[0x100];
    va_list args;
    va_start(args, fmt);
    vsprintf(buf, fmt, args);
    e->color = 0xFFD8D8D8;
    Cursor* c = &gTedashCursor;
    if (c->clicked[0]) {
        if (strcasecmp(c->clicked, e->name) == 0) {
            e->color = 0xFFFFFF00;
        }
    } else if (c->hover[0]) {
        if (strcasecmp(c->hover, e->name) == 0) {
            e->color = 0xFFFFFFFF;
        }
    } else if (CheckTextElementHover(e, buf)) {
        {
            const char* src = e->name;
            int left = 0x20;
            char* dst = c->hover;
            while ((*dst++ = *src++) != 0) {
                if (--left <= 0) {
                    dst[-1] = 0;
                    break;
                }
            }
        }
        e->color = 0xFFFFFFFF;
        RunTedashCommand(e);
        if (gTedashCursor.s.op == 0) {
            ProcessCommandElement(e);
            {
                const char* src = e->name;
                int left = 0x20;
                char* dst = gTedashCursor.clicked;
                while ((*dst++ = *src++) != 0) {
                    if (--left <= 0) {
                        dst[-1] = 0;
                        break;
                    }
                }
            }
            gTedashCursor.prev = gTedashCursor.s;
        }
    }
    DrawTextElementf(e, "%s", buf);
}

void UpdateTedashMaterialText(void) {
    World* w = GetTedashMaterial();
    UpdateTextElementColor(gTedashLayout->Find("cur_material"), "Material: %s", w->name);
}

void DrawTedashBox(const char* name) {
    GartElem* b = gTedashLayout->FindBox(name);
    DrawGartElemBox(b, b->color);
}

void UpdateStatsDisplay(void) {
    Stat* s;
    DrawTedashBox("stats_box");
    TextElem* num = gTedashLayout->Find("stats_colnumber");
    TextElem* name = gTedashLayout->Find("stats_colname");
    f32 row = (gTedashLayout->FindBox("stats_col"))->h;
    for (int i = 0; i < gTedashStats.count; i++) {
        s = &gTedashStats.At(i);
        if (s->peak < *s->value) {
            s->peak = *s->value;
        }
        TextElem t = *num;
        t.pos.y += row * (f32)i;
        DrawTextElementf(&t, "%d", gTedashShowPeaks ? s->peak : *s->value);
        TextElem t2 = *name;
        t2.pos.y += row * (f32)i;
        DrawTextElementf(&t2, "%s", s);
    }
}

void GenerateWorldMap(void) {
    UpdateTextElementColor(gTedashLayout->Find("generate_wmap"), "Generate World Map");
    UpdateTextElementColor(gTedashLayout->Find("dump_world_model"), "Generate World Model");
}

const char* GetBrushPath(int mode) {
    switch (mode) {
    case 2:
        return "brush\\";
    case 3:
        return "roadbrush\\";
    case 5:
        return "excavate\\";
    }
    return "";
}

/* Helper name unproven: appends src after dst's text, never writing past size bytes. */
static inline void StrAppend(char* dst, int size, const char* src) {
    char* p = dst;
    int n = size;
    while (*p) {
        n--;
        p++;
    }
    if (n > 0) {
        SafeStrCopy(p, src, n);
    }
}

// PROVISIONAL: channel-maximum helper boundary and value-input ownership are inferred.
static inline u32 IncludeBrushChannel(const u32& maximum, u32 next) { if (maximum > next) next = maximum; return next; }

// PROVISIONAL: image-pixel getter boundary, inputs, row local, and returned-value ownership are inferred.
static inline u32 ReadBrushImagePixel(const Image* image, u32 x, u32 y) { u32 row = image->h - 1 - y; return image->pixels[row * image->w + x]; }

// PROVISIONAL: column-worker inputs/boundary and column-owned borrowed row-counter lifetime are inferred.
static inline void CopyBrushColumn(Brush* b, Image* img, u32 x, u32& y) {
    for (y = 0; y < b->h; y++) {
        u32 px = ReadBrushImagePixel(img, x, y);
        u32 m = (px >> 8) & 0xFF;
        m = IncludeBrushChannel(px & 0xFF, m);
        m = IncludeBrushChannel((px >> 16) & 0xFF, m);
        m = IncludeBrushChannel(px >> 24, m);
        b->data[y * b->w + x] = m;
    }
}

// PROVISIONAL: directory-loop helper boundary, returned-state reference lifetime, and local ownership/order are inferred.
static inline void LoadBrushFiles(char* name, char* path, const char* dir, int h) {
    do {
        Brush* b = &gTedashBrushes.data[gTedashBrushes.count++];
        SafeStrCopy(b->name, name, 0x20);
        if (strchr(b->name, '.')) {
            *strchr(b->name, '.') = 0;
        }
        b->h = 0;
        b->w = 0;
        const u8& on = IsMemAllowedWhenDisabled();
        if (!on) {
            MemAllowWhenDisabled();
        }
        SafeSprintf(path, 0x40, "%s%s", dir, name);
        Image* img = LoadTextureImage(path);
        if (img) {
            b->w = img->w;
            b->h = img->h;
            if (b->w * b->h > 0x100) {
                b->w = b->w > 16 ? 16 : b->w;
                b->h = b->h > 16 ? 16 : b->h;
            }
            for (u32 x = 0; x < b->w; x++) {
                u32 y;
                CopyBrushColumn(b, img, x, y);
            }
            FreeSimpleTGA(img);
        }
        if (!on) {
            MemForbidWhenDisabled();
        }
        if (b->w == 0) {
            StrAppend(b->name, 0x20, "-BAD");
        }
        if (gTedashBrushes.count + 1 > gTedashBrushes.cap) {
            break;
        }
    } while (FileFindNext(h, name, 0x20));
    FileFindClose(h);
}

void RescanBrushes(void) {
    char name[0x20];
    char pat[0x40];
    char path[0x40];
    if (gBrushRescanCooldown.Waiting()) {
        return;
    }
    gBrushRescanCooldown.Reset();
    gTedashBrushes.count = 0;
    const char* dir = GetBrushPath(gTedashMode);
    SafeSprintf(pat, 0x40, "%s*.tga", dir);
    u32 h = FindFirstFile(pat, name, 0x20);
    if (h == -1) {
        return;
    }
    LoadBrushFiles(name, path, dir, h);
}

int IsOutsideTerrainGrid(int x, int z) { return x < -0x200 || x > 0x200 || z < -0x200 || z > 0x200; }

int GetBrushGridSpacing(void) {
    switch (gTedashMode) {
    case 2:
        return 2;
    case 3:
        return 4;
    case 5:
        return 1;
    }
    return 0;
}

s16 GetBrushGridX(s16 base, int i, u32 n) { return base + (i - n / 2) * (s16)GetBrushGridSpacing(); }

s16 GetBrushGridZ(s16 base, int i, u32 n) { return base + (i - n / 2) * (s16)GetBrushGridSpacing(); }


extern const f32 lbl_80564C88;
s32 gTedashBrushScale = 1;  // brush scale (.sdata: defined after the brush-list strings)

// PROVISIONAL: shared-query identity/cut locations and setup-value ownership/order are inferred.
// PROVISIONAL: coordinate/corner record, scalarization and quotient/remainder ownership/order are inferred; source origin is unproven.
struct BrushCellValues { u32 bi; u32 bj; u32 ri; u32 rj; u8 a; };


void ApplyTerrainBrush(V3* pos, Brush* b, void (*cb)(s16, s16, int)) {
    if (b->w == 0) {
        return;
    }
    u32 height;
    s16 signedZ;
    int maskZ;
    // PROVISIONAL: spacing and coordinate temporary ownership is inferred; pooled divisor identity is retail-verified.
    f32 spacing;
    f32 coordinateX = pos->x;
    spacing = 2.0f;
    s16 cx = (s16)Round(coordinateX / spacing) & ~(GetBrushGridSpacing() - 1);
    f32 coordinateZ = pos->z;
    spacing = 2.0f;
    int roundedZ = Round(coordinateZ / spacing);
    maskZ = GetBrushGridSpacing() - 1;
    signedZ = (s16)roundedZ;
    s16 cz;
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        const s32 scale = gTedashBrushScale;
        u32 width = b->w;
        height = b->h;
        u32 nw = scale * width;
        // PROVISIONAL (game/buildquery.h): a second always-true late-folded test (was the BrushRetailPolicy stand-in);
        // what the original tested is unknown.
        BuildKind brush = BuildMode();
        if (brush == kBuildRetail) {
            int mode = gTedashMode;
            // PROVISIONAL: scaled-height input/result ownership is inferred.
            u32 nh = scale * height;
            int alignedZ = signedZ & ~maskZ;
            cz = (s16)alignedZ;
            if (mode == 5) {
                Vec2 a(2.0f * (f32)GetBrushGridX(cx, 0, nw), 2.0f * (f32)GetBrushGridZ(cz, 0, nh));
                Vec2 c(2.0f * (f32)GetBrushGridX(cx, nw - 1, nw), 2.0f * (f32)GetBrushGridZ(cz, nh - 1, nh));
                fn_80204048(&a, &c);
            }
            for (u32 i = 0; i < nw; i++) {
                for (u32 j = 0; j < nh; j++) {
                    s16 gx = GetBrushGridX(cx, i, nw);
                    s16 gz = GetBrushGridX(cz, j, nh);
                    if (IsOutsideTerrainGrid(gx, gz)) {
                        continue;
                    }
                    u32 k = gTedashBrushScale;
                    BrushCellValues cell;
                    u32 quotient = i / k;
                    cell.ri = i - quotient * k;
                    cell.bj = j / k;
                    cell.rj = j - cell.bj * k;
                    cell.bi = i / k;
                    int v;
                    if (!(cell.ri == 0 && cell.rj == 0)) {
                        u32 i1 = cell.bi + 1 < b->w - 1 ? cell.bi + 1 : b->w - 1;
                        u32 j1 = cell.bj + 1 < b->h - 1 ? cell.bj + 1 : b->h - 1;
                        u8 d;
                        f32 tx = (f32)cell.ri / (f32)k;
                        cell.a = b->data[cell.bj * b->w + cell.bi];
                        u8 c = b->data[cell.bj * b->w + i1];
                        d = b->data[j1 * b->w + cell.bi];
                        f32 top = (f32)cell.a + tx * ((f32)c - (f32)cell.a);
                        u8 e = b->data[j1 * b->w + i1];
                        f32 bot = (f32)d + tx * ((f32)e - (f32)d);
                        f32 ty = (f32)cell.rj / (f32)k;
                        v = (int)(top + ty * (bot - top));
                    } else {
                        v = b->data[cell.bj * b->w + cell.bi];
                    }
                    cb(gx, gz, (u8)v);
                }
            }
            if (gTedashMode == 5) {
                fn_8020404C();
            }
        }
    }
}

// Centre of cell c in world units.
static inline f32 CellCentre(int c, f32 scale) { return lbl_80564C88 + (f32)c * scale; }

void DrawBrushCellLine(int x, int z, int v, u32 color, f32 h) {
    V3 p;
    p.x = CellCentre(x, 2.0f);
    p.y = 0.0f;
    p.z = CellCentre(z, 2.0f);
    p.y = 0.5f + GetHeightfieldHeight(0, p.x, p.z);
    V3 q = p;
    p.y += h;
    f32 w = lbl_80564C88 * (f32)(s16)GetBrushGridSpacing();
    if (v == 0) {
        color = 0xFF000000;
        v = 0x20;
    }
    DrawLineSegment(&p, &q, (color & 0xFFFFFF) | (v << 24), w);
}

const f32 lbl_80564C88 = 2.0f;

void DrawBrushCell(s16 x, s16 z, int v) { DrawBrushCellLine(x, z, v, 0xFFFFFFFF, 0.2f); }

void RefreshPaintedFanCells(void) {
    if (gTedashMode != 2) {
        return;
    }
    for (s16 s = 4; s <= 0x40; s *= 2) {
        for (s16 x = s - 0x200; x < 0x200; x += s * 2) {
            for (s16 z = s - 0x200; z < 0x200; z += s * 2) {
                if (x - s <= gTedashDirtyRect[1] && x + s >= gTedashDirtyRect[0] && z - s <= gTedashDirtyRect[3] &&
                    z + s >= gTedashDirtyRect[2]) {
                    ComputeFanCellMaterial(x, z, s);
                }
            }
        }
    }
}

void PaintBrushCell(s16 x, s16 z, int v) {
    switch (gTedashMode) {
    case 2:
        if (v) {
            if (UpdateLayerValueWithLerp(x, z, gTedashLayer, 0xFF, (f32)(u32)v / 255.0f)) {
                gTedashDirtyRect[0] = gTedashDirtyRect[0] < x ? gTedashDirtyRect[0] : x;
                gTedashDirtyRect[1] = gTedashDirtyRect[1] > x ? gTedashDirtyRect[1] : x;
                gTedashDirtyRect[2] = gTedashDirtyRect[2] < z ? gTedashDirtyRect[2] : z;
                gTedashDirtyRect[3] = gTedashDirtyRect[3] > z ? gTedashDirtyRect[3] : z;
            } else {
                DrawBrushCellLine(x, z, v, 0xFFFF0000, 3.0f);
            }
        }
        break;
    case 3:
        SetRoadOpacityPixel(x, z, v);
        break;
    case 5: {
        f32 fx = GridToWorld(x, 2.0f);
        f32 fz = GridToWorld(z, 2.0f);
        fn_80204044(v, fx, fz);
        break;
    }
    }
}

int TryStartPaint(const V3* hit) {
    int r = 0;
    if (!gPaintCooldown.Waiting()) {
        gPaintCooldown.Reset();
        r = 1;
    }
    return r;
}

void UpdateTerrainPainting(void) {
    u8 was = lbl_8055FA58;
    lbl_8055FA58 = 0;
    if (gTedashCursor.hover[0] == 0 && gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
        V3 hit;
        if (PickTerrainAtScreen(&hit, 0, 0, GetCameraMatrix(), gTedashCursor.s.x, gTedashCursor.s.y)) {
            if ((gTedashCursor.s.flags & 1) && (gTedashCursor.s.op == 0 || was)) {
                lbl_8055FA58 = 1;
                if (TryStartPaint(&hit)) {
                    gTedashDirtyRect[0] = 0x400;
                    gTedashDirtyRect[2] = 0x400;
                    gTedashDirtyRect[3] = -0x400;
                    gTedashDirtyRect[1] = -0x400;
                    ApplyTerrainBrush(&hit, &gTedashBrushes.data[gTedashBrush], PaintBrushCell);
                    RefreshPaintedFanCells();
                }
            } else if (!(gTedashCursor.s.flags & 2)) {
                ApplyTerrainBrush(&hit, &gTedashBrushes.data[gTedashBrush], DrawBrushCell);
            }
        }
    }
}

void UpdateObjectVisibility(const char* label) {
    UpdateTextElementColor(gTedashLayout->Find("save_matmap"), label);
    const char* t = AreTedashObjectsOn() ? "Objects On" : "Objects Off";
    UpdateTextElementColor(gTedashLayout->Find("toggle_objects"), t);
}

// PROVISIONAL: copy-helper ownership and spelling. Retail copies these two
// position words as bits. The portable path preserves the same representation.
static inline void CopyBrushPosition(V2* dst, const V2* src) {
#if defined(__MWERKS__)
    u32* d = (u32*)dst;
    const u32* s = (const u32*)src;
    u32 x = *s++;
    u32 y = *s;
    *d++ = x;
    *d = y;
#else
    memcpy(dst, src, sizeof(*dst));
#endif
}

void UpdateBrushSelector(void) {
    f32 row = (gTedashLayout->FindBox("matmap_col"))->h;
    const TextElem* src = gTedashLayout->Find("brush_col");
    TextElem t;
    t.name = src->name;
    CopyBrushPosition(&t.pos, &src->pos);
    t.elemJust = src->elemJust;
    t.scale = src->scale;
    t.just = src->just;
    t.color = src->color;
    t.defText = src->defText;
    char nm[0x20];
    UpdateTextElementColor(gTedashLayout->Find("brush_dropdown"), "Brushes");
    if (gBrushListCooldown.Waiting()) {
        RescanBrushes();
        if (gTedashBrushes.count > 0) {
            for (int i = 0; i < gTedashBrushes.count; i++) {
                SafeSprintf(nm, 0x20, "brush:%d", i);
                t.name = nm;
                UpdateTextElementColor(&t, "%s", &gTedashBrushes.data[i]);
                t.pos.y += row;
            }
        } else {
            DrawTextElementf(&t, "No Brushes");
        }
    } else {
        const char* s = "<no brush>";
        if (gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
            s = gTedashBrushes.data[gTedashBrush].name;
        }
        DrawTextElementf(&t, "%s", s);
    }
}

void PopulateLayerDropdown(void) {
    f32 row = (gTedashLayout->FindBox("matmap_col"))->h;
    UpdateTextElementColor(gTedashLayout->Find("layer_dropdown"), "Layers");
    TextElem t = *gTedashLayout->Find("layer_col");
    char nm[0x20];
    if (gLayerListCooldown.Waiting()) {
        void* layers = GetTedashMaterial()->layers;
        if (GetLayerCount(layers) > 0) {
            for (int i = 0; i < GetLayerCount(layers); i++) {
                SafeSprintf(nm, 0x20, "layer:%d", i);
                t.name = nm;
                UpdateTextElementColor(&t, "%s", GetGMatLayerName(layers, i));
                t.pos.y += row;
            }
        } else {
            DrawTextElementf(&t, "No Layers");
        }
    } else {
        DrawTextElementf(&t, "%s", GetGMatLayerName(GetTedashMaterial()->layers, gTedashLayer));
    }
}

void UpdateRoadOpacityPage(void) {
    UpdateObjectVisibility("Save Road-Opacity Map");
    UpdateBrushSelector();
}

void SaveMaterialMaps(void) {
    UpdateObjectVisibility("Save Material Maps");
    UpdateBrushSelector();
    PopulateLayerDropdown();
}

#pragma push
#pragma opt_loop_invariants off
void UpdateObjectStatistics(void) {
    if (gTedashObjectLayer == 6) {
        UpdateTextElementColor(gTedashLayout->Find("objects"), "All Objects");
        return;
    }
    World* w = GetTedashMaterial();
    InlineVec<ObjItem, 16> list;
    u8* clump = 0;
    ExtractTweakersFromLayer(&list, &clump, w->objs, gTedashObjectLayer);
    const char* cl = "Dispersed";
    if (*clump) {
        cl = "Clumpy";
    }
    UpdateTextElementColor(gTedashLayout->Find("object_clump"), "%s", cl);
    TextElem num = *gTedashLayout->Find("objcolnumber");
    TextElem name = *gTedashLayout->Find("objcolname");
    f32 row = (gTedashLayout->FindBox("stats_col"))->h;
    char nm[0x20];
    for (int i = 0; i < list.count; i++) {
        ObjItem* it = &list.data[i];
        SafeSprintf(nm, 0x20, "object:%d", i);
        TextElem t = num;
        t.name = nm;
        t.pos.y += row * (f32)i;
        UpdateTextElementColor(&t, "%d", *it->density);
        TextElem t2 = name;
        t2.name = nm;
        t2.pos.y += row * (f32)i;
        UpdateTextElementColor(&t2, "%s", it->name);
    }
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        DrawTedashBox("object_box");
        DrawTextElemDefault(gTedashLayout->Find("scale_title"));
        DrawLayoutTextF(gTedashLayout, "obj_name", "%s", it.name);
        UpdateTextElementColor(gTedashLayout->Find("obj_scale_min"), "%.2f", it.scale->min);
        UpdateTextElementColor(gTedashLayout->Find("obj_scale_max"), "%.2f", it.scale->max);
    }
    UpdateTextElementColor(gTedashLayout->Find("objects"), "Object layer: %d", gTedashObjectLayer + 1);
}
#pragma pop

int AdjustItemDensity(int d, const char* s) {
    int changed = 0;
    int idx = ParseObjectIndex(s);
    World* w = GetTedashMaterial();
    InlineVec<ObjItem, 16> list;
    ExtractTweakersFromLayer(&list, 0, w->objs, gTedashObjectLayer);
    int v;
    s32* dp = list.data[idx].density;
    v = *dp + d / 2;
    int c = v > 0 ? v : 0;
    if (*dp != (c < 0x80 ? c : 0x80)) {
        c = v > 0 ? v : 0;
        *dp = c < 0x80 ? c : 0x80;
        UpdateSetPlacer(w->objs);
        ResolveSkagGrids(w->objs);
        changed = 1;
    }
    return changed;
}

f32 fn_802B822C(int d) { return 0.05f * (f32)d; }

int AdjustObjScaleMin(int d, const char* s) {
    ObjScale* sc;
    int changed;
    f32 v;
    f32 n;
    changed = 0;
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        sc = it.scale;
        v = sc->max;
        n = sc->min + fn_802B822C(d);
        v = v < n ? v : n;
        v = v > 0.05f ? v : 0.05f;
        if (v != sc->min) {
            sc->min = v;
            it.scale->dirty = 1;
            changed = 1;
        }
    }
    return changed;
}

int AdjustObjScaleMax(int d, const char* s) {
    ObjScale* sc;
    f32 lo;
    int changed = 0;
    f32 v = 10.0f;
    ObjItem it;
    if (GetTedashSelectedObject(&it)) {
        sc = it.scale;
        lo = sc->min;
        f32 n = sc->max + fn_802B822C(d);
        v = v < n ? v : n;
        v = v > lo ? v : lo;
        if (v != sc->max) {
            sc->max = v;
            it.scale->dirty = 1;
            changed = 1;
        }
    }
    return changed;
}

static Cmd2 lbl_8034A95C[3] = {
    {0, IsObjectItemName, AdjustItemDensity},
    {"obj_scale_min", 0, AdjustObjScaleMin},
    {"obj_scale_max", 0, AdjustObjScaleMax},
};

void HandleTedashDrag(void) {
    if (!gTedashCursor.clicked[0]) {
        return;
    }
    int d = gTedashCursor.s.x - gTedashCursor.prev.x;
    if (!d) {
        return;
    }
    const Cmd2* m = lbl_8034A95C;
    for (u32 i = 0; i < 3; i++, m++) {
        if ((m->name && strcmp(m->name, gTedashCursor.clicked) == 0) || (m->pred && m->pred(gTedashCursor.clicked))) {
            if (lbl_8034A95C[i].fn(d, gTedashCursor.clicked)) {
                gTedashCursor.prev = gTedashCursor.s;
            }
            break;
        }
    }
}

void ScaleCursorTo640x480(CursorState* c) {
    c->x = c->x * 640 / gScreenWidth;
    c->y = c->y * 480 / gScreenHeight;
}

#pragma push
#pragma opt_strength_reduction off  /* Pragma unproven: helps but not exact (PRAGMA_AUDIT_2026-11-15) */
// PROVISIONAL: worker/input shape, next-column return, destination byte view, first-use immutable pointer, and local ownership/order are inferred.
struct BrushNextColumn { u32 value; };
static inline BrushNextColumn NextBrushColumn(u32 x) { BrushNextColumn v = { x + 1 }; return v; }

static inline void RotateBrushSized(Brush* b, const Brush& tmp, int op, u32 h, u32 w) {
    u8* destination;
    u32 x;
    u32 y;
    int r;
    int l;
    const u8* pixels = tmp.data;
    for (x = 0; x < b->w; x++) {
        BrushNextColumn next = NextBrushColumn(x);
        u32 rowLast = h - x - 1;
        l = rowLast * w;
        destination = (u8*)b + x;
        r = w * next.value - 1;
        for (y = 0; y < b->h; y++) {
            if (op == 6) {
                destination[offsetof(Brush, data) + y * b->w] = pixels[(int)(r - y)];
            } else {
                const u8* const sourceBytes = tmp.data;
                destination[offsetof(Brush, data) + y * b->w] = sourceBytes[(int)(y + l)];
            }
        }
    }
}

void RotateCurrentBrush(int op) {
    if ((u32)(op - 6) > 1) {
        return;
    }
    if (gTedashBrush >= 0 && gTedashBrush < gTedashBrushes.count) {
        Brush* b = &gTedashBrushes.data[gTedashBrush];
        Brush tmp = *b;
        u32 w;
        u32 h;
        h = tmp.h;
        b->w = h;
        w = tmp.w;
        b->h = w;
        RotateBrushSized(b, tmp, op, h, w);
    }
}
#pragma pop

void UpdateTedashCursor(CursorState* in) {
    gTedashCursor.s.op = 8;
    if (in) {
        gTedashCursor.s = *in;
        ScaleCursorTo640x480(&gTedashCursor.s);
        HandleTedashDrag();
        RotateCurrentBrush(gTedashCursor.s.op);
    }
}

void HandleCursorInput(void) {
    if (gTedashLayout->IsEditing() == 0) {
        CursorState c;
        if (PollQueuedEvent(&c)) {
            UpdateTedashCursor(&c);
        } else {
            UpdateTedashCursor(0);
        }
    }
}

void ClearTedashHover(void) {
    gTedashCursor.hover[0] = 0;
    if (gTedashCursor.clicked[0] && !(gTedashCursor.s.flags & 1)) {
        gTedashCursor.clicked[0] = 0;
    }
}

int fn_802B8728(void) { return gTedashCursor.hover[0] == 0; }

void LoadTedashValues(void) {
    gTedashLayout = LoadOverlayLayout("tedash.val");
    gTedashObjectLayer = 6;
    gTedashBrushes.count = 0;
    lbl_8055FA00 = fn_8026E214((void*)fn_802B8728);
    lbl_8055FA34 = -1;
}

void UnloadRaceAssets(void) {
    fn_8026E214((void*)lbl_8055FA00);
    SafeDelete(gTedashLayout);
    if (lbl_8055FA34 != -1) {
        mrModelUnload(lbl_8055FA34);
        lbl_8055FA34 = -1;
    }
    gTedashStats.count = 0;
}

void UpdateTedash(void) {
    if (gTedashLayout) {
        HandleCursorInput();
        SetCurrentGroundSet(GetUMat(gTedashMaterialIndex));
        if (gTedashMode != 1 && gTedashObjectLayer != 6) {
            SetSkagOwnerFilter(gTedashObjectLayer);
        }
    }
}


void UpdateGameModeDisplay(void) {
    u8 m[0x30];
    if (!gTedashLayout) {
        return;
    }
    if ((u32)(gTedashMode - 2) <= 1) {
        UpdateTerrainPainting();
    }
    if (gTedashShowWorldMap && lbl_8055FA34 != -1) {
        mrModelDraw(lbl_8055FA34);
    }
    ResetTransformMatrix(m);
    SetRenderCamera(m);
    SetupCameraProjection(1.0f, 1000.0f, 1.4396f);
    ClearTedashHover();
    UpdateTedashMaterialText();
    if (gTedashMode != 2 && gTedashMode != 3) {
        UpdateStatsDisplay();
    }
    switch (gTedashMode) {
    case 0:
        UpdateObjectStatistics();
        break;
    case 1:
        GenerateWorldMap();
        break;
    case 2:
        SaveMaterialMaps();
        break;
    case 3:
        UpdateRoadOpacityPage();
        break;
    }
    const char* mode = GetResourceTypeName(gTedashMode % 4);
    UpdateTextElementColor(gTedashLayout->Find("mode_button"), mode);
    gTedashLayout->Edit();
    DrawPlayerDashRows(0);
    FlushDashDrawing();
}

// Debug-dash key handler (keys arrive as unsigned codes).
int HandleDebugDashInput(u32 key) {
    ILayout* l = gTedashLayout;
    if (l) {
        switch (key) {
        case 0x125:
        case 0x127:
            if (gTedashMode == 0) {
                CycleTedashObjectLayer(key == 0x125 ? -1 : 1);
            }
            gTedashCursor.s.op = 8;
            gTedashCursor.hover[0] = 0;
            gTedashSelection = -1;
            gTedashCursor.clicked[0] = 0;
            break;
        case 5:
            l->ToggleEdit();
            break;
        case 'e':
            RotateCurrentBrush(6);
            break;
        case 's':
            l->Save();
            break;
        case 'n':
            lbl_8055FA59 = !lbl_8055FA59;
            break;
        case 'w':
            gTedashShowWorldMap = !gTedashShowWorldMap;
            break;
        case 'm':
            break;
        default:
            return 0;
        }
        return 1;
    }
    return 0;
}

void RecordStatValue(const char* name, u32* value) {
    if (HasSwlmap()) {
        return;
    }
    Stat s;
    SafeStrCopy(s.name, name, 0x20);
    s.value = value;
    s.peak = 0;
    gTedashStats.data[gTedashStats.count++] = s;
}

void EnterTedash(void) {
    lbl_8055FA31 = 1;
    gTedashBrushScale = 1;
}

void LeaveTedash(void) { lbl_8055FA31 = 0; }

}  // extern "C"
