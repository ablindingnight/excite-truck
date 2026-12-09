// Overlay layouts (0x80144F40-0x80149588): the .val-driven 2D layout sets used by every HUD/overlay -
// text, art and gart (solid box) elements and gart sets, their tabular save format for the in-game
// overlay editor ("OVEdit"), element lookup and the drawing helpers built on them. Names are guesses
// apart from the keys, messages and allocation tags.
#include <stdarg.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/mathutil.h"
#include "game/gart.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/artelemcopy.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/dashhelper.h"

extern "C" {
char* strstr(const char* s, const char* t);
char* strchr(const char* s, int c);
int strcasecmp(const char* a, const char* b);
double atof(const char* s);
int sscanf(const char* s, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);  // debug print
void FilePrintf(void* file, const char* fmt, ...);  // file printf
const char* LocaleUnXlator(char* buf, const char* s);   // quote for saving
int IsWidescreen(void);  // widescreen
int IsLetterbox(void);
s32 GetViewportHeight(void);  // screen height
s32 GetViewportWidth(void);  // screen width
#ifdef __MWERKS__
void DrawFormattedString(f32 scale, f32 x, f32 y, u32 color, int flags, const char* fmt, ...);
void DrawFormattedColoredText(f32 scale, f32 x, f32 y, u32 color, int flags, const char* fmt, ...);
void DrawFormattedTextElement(f32 scale, f32 x, f32 y, u32 color, int flags, const char* fmt, ...);
#else
// PORT: dashhelper's definitions take (color, flags, fmt, scale, x, y, ...); on the PPC the floats travel in FPRs
// whatever their position, on x86 every argument is a stack slot. Same calls, reordered for the definition.
void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void DrawFormattedColoredText(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void DrawFormattedTextElement(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
#define DrawFormattedString(s, x, y, c, f, fmt, ...) (DrawFormattedString)(c, f, fmt, s, x, y, ##__VA_ARGS__)
#define DrawFormattedColoredText(s, x, y, c, f, fmt, ...) (DrawFormattedColoredText)(c, f, fmt, s, x, y, ##__VA_ARGS__)
#define DrawFormattedTextElement(s, x, y, c, f, fmt, ...) (DrawFormattedTextElement)(c, f, fmt, s, x, y, ##__VA_ARGS__)
#endif
}

extern f32 gWidescreenScale;  // widescreen x stretch

struct FlagName {
    const char* name;
    u32 flag;
};

struct TextElem;
struct ArtElem;
struct GartElem;
struct GartSet;
extern "C" {
void ParseTextElem(TextElem* e, ValueNode* n);
void ParseGartSet(GartSet* s, ValueNode* n);
}

// Gart set (0xC): a named art resource.
struct GartSet {
    GartSet(void) {
        name = 0;
        resource = 0;
        handle = 0;
    }
    ~GartSet(void) {
        if (handle) {
            gArtForget(handle);
        }
    }
    void Read(ValueNode* n) { ParseGartSet(this, n); }
    const char* name;      // offset 0x0
    const char* resource;  // offset 0x4
    gArtSet* handle;            // offset 0x8
};

template <typename T>
struct ElemList {
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
};

struct IPoint {
    u8 pad0[0x4];
    s32 x;  // offset 0x4
    s32 y;  // offset 0x8
};

struct Rect {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
    f32 w;  // offset 0x8
    f32 h;  // offset 0xC
};

FlagName gJustNames[] = {
    {"left", 0x1},   {"right", 0x2},    {"center", 0x4}, {"top", 0x8},
    {"middle", 0x10}, {"baseline", 0x20}, {"bottom", 0x40}, {0, 0},
};
u32 lbl_8055E1F8 = ARGB(0xFF, 0xFF, 0, 0);
static MenuItem lbl_8042FBA0;
u32 lbl_8055E1FC = ARGB(0x7F, 0, 0, 0);
f32 gOverlayOffsetX;  // x offset
f32 gOverlayOffsetY;  // y offset
u8 gCenterOverlayElems;   // element positions are centred

static inline void StrCopyN(char* d, int n, const char* s) {
    char* p = d;
    int k = n;
    const char* q = s;
    while ((*p++ = *q++) != 0) {
        if (--k <= 0) {
            p[-1] = 0;
            break;
        }
    }
}

static inline void StrCat(char* d, int n, const char* s) {
    while (*d) {
        n--;
        d++;
    }
    if (n > 0) {
        StrCopyN(d, n, s);
    }
}

#include "game/round.h"

extern "C" {

u32 ParseFlagNames(const char* s, const FlagName* tbl) {
    const FlagName* p = tbl;
    u32 r = 0;
    for (; p->name; p++) {
        if (strstr(s, p->name)) {
            r |= p->flag;
        }
    }
    return r;
}

char* FormatFlagNames(char* buf, int n, u32 flags, const FlagName* tbl) {
    buf[0] = 0;
    for (; tbl->name; tbl++) {
        if ((tbl->flag & flags) == tbl->flag) {
            if (buf[0]) {
                StrCat(buf, n, "_");
            }
            StrCat(buf, n, tbl->name);
        }
    }
    return buf;
}

u8 InterpolateAndClampValue(u32 a, u32 b, f32 t) {
    f32 f = (f32)a + t * ((f32)b - (f32)a);
    int v = Round(f);
    v = v > 0 ? v : 0;
    return v < 0xFF ? v : 0xFF;
}

int CountNamedChildren(ValueTable* t, const char* name) {
    int n = 0;
    int i = 0;
    ValueNode* c;
    for (;;) {
        c = t->GetChild(i);
        if (!c) {
            break;
        }
        if (!strcasecmp(c->GetName(), name)) {
            n++;
        }
        i++;
    }
    return n;
}

extern const f32 kLayoutLeftLimit;
extern const f32 kLayoutWideOffset;

f32 OverlayToScreenX(f32 x, int just) {
    x -= 320.0f;
    if (IsWidescreen() || IsLetterbox()) {
        if (just == 0) {
            if (x < kLayoutLeftLimit) {
                just = 2;
            } else if (x > 180.0f) {
                just = 1;
            } else {
                just = 3;
            }
        }
        switch (just & ~0x20) {
        case 2:
            x -= kLayoutWideOffset;
            break;
        case 1:
            x += kLayoutWideOffset;
            break;
        case 3:
            break;
        }
    }
    x += gOverlayOffsetX;
    return x;
}

extern const f32 kLayoutLeftLimit = -180.0f;
extern const f32 kLayoutWideOffset = 106.0f;


f32 ScaleOverlayWidth(f32 v, u32 flags) {
    if (flags & 0x20) {
        v /= gWidescreenScale;
    }
    return v;
}

f32 OverlayToScreenY(f32 y) { return 240.0f - y + gOverlayOffsetY; }

f32 LayoutXToScreen(f32 x) { return x + 320.0f; }

f32 LayoutYToScreen(f32 y) { return 240.0f - y; }

f32 ParseFraction(ValueNode* n, const char* key) {
    const char* s = n->GetValue(key);
    if (strchr(s, '/')) {
        f64 d = atof(strchr(s, '/') + 1);
        return atof(s) / d;
    }
    return atof(s);
}

void ParseElementPosition(ElemBase* e, ValueNode* n) {
    e->name = n->GetValue("name");
    e->pos.x = n->GetFloat("x");
    e->pos.y = n->GetFloat("y");
    if (gCenterOverlayElems) {
        e->pos.x = LayoutXToScreen(e->pos.x);
        e->pos.y = LayoutYToScreen(e->pos.y);
    }
    e->elemJust = n->GetInt("elem_just", 0);
}

void LoadArtElementDimensions(ArtElem* e, ValueNode* n) {
    ParseElementPosition((ElemBase*)e, n);
    e->w = n->GetFloat("wid");
    e->h = n->GetFloat("hit");
    e->u0 = ParseFraction(n, "u0");
    e->u1 = ParseFraction(n, "u1");
    e->v0 = ParseFraction(n, "v0");
    e->v1 = ParseFraction(n, "v1");
}

u32 ParseColorHexValue(ValueNode* n, const char* key) {
    u32 c;
    if (sscanf(n->GetValue(key), "#%x", &c) != 1) {
        c = 0xFFFFFFFF;
    }
    return c;
}

void ParseGartElem(GartElem* e, ValueNode* n) {
    ParseElementPosition((ElemBase*)e, n);
    e->w = n->GetFloat("wid");
    e->h = n->GetFloat("hit");
    e->color = ParseColorHexValue(n, "color");
}

void ParseTextElem(TextElem* e, ValueNode* n) {
    ParseElementPosition((ElemBase*)e, n);
    e->just = ParseFlagNames(n->GetValue("just"), gJustNames);
    e->scale = n->GetFloat("scale");
    e->color = ParseColorHexValue(n, "color");
    e->defText = n->GetString("default_text", "XXX BADTEXT XXX");
}

void ParseGartSet(GartSet* s, ValueNode* n) {
    s->name = n->GetValue("name");
    s->resource = n->GetValue("resource_name");
    s->handle = gArtGet(s->resource);
}

// One row of the tabular text layout: element i of the list (name unproven).
static inline void WriteElemLine(ElemList<TextElem>* l, int i, char* q, char* just, void* f) {
    TextElem* e = &l->data[i];
    const char* dt = LocaleUnXlator(q, e->defText);
    const char* js = FormatFlagNames(just, 0x40, e->just, gJustNames);
    FilePrintf(f, "\t%5.1f %5.1f %d #%8.8X %4.2f %16.16s %s \"%s\"\r\n", e->pos.x, e->pos.y, e->elemJust, e->color,
                e->scale, js, e->name, dt);
}

void WriteTabularTextLayout(ElemList<TextElem>* l, void* f) {
    char q[0x130];
    TextElem* e;
    char just[0x40];
    int i;
    FilePrintf(f, "tabular text\r\n");
    FilePrintf(f, "\tx y elem_just color scale just name default_text\r\n");
    for (i = 0; i < l->count; i++) {
        WriteElemLine(l, i, q, just, f);
    }
    FilePrintf(f, "end\r\n");
}

void WriteArtElementTable(ElemList<ArtElem>* l, void* f) {
    int i;
    FilePrintf(f, "tabular art\r\n");
    FilePrintf(f, "\tx y wid hit u0 v0 u1 v1 elem_just name\r\n");
    for (i = 0; i < l->count; i++) {
        ArtElem* e = &l->data[i];
        FilePrintf(f, "\t%5.1f %5.1f %5.1f %5.1f %f %f %f %f %d %s\r\n", e->pos.x, e->pos.y, e->w, e->h, e->u0, e->v0,
                    e->u1, e->v1, e->elemJust, e->name);
    }
    FilePrintf(f, "end\r\n");
}

void WriteGartTable(ElemList<GartElem>* l, void* f) {
    int i;
    FilePrintf(f, "tabular gart\r\n");
    FilePrintf(f, "\tx y wid hit color elem_just name\r\n");
    for (i = 0; i < l->count; i++) {
        GartElem* e = &l->data[i];
        FilePrintf(f, "\t%5.1f %5.1f %5.1f %5.1f #%8.8X %d %s\r\n", e->pos.x, e->pos.y, e->w, e->h, e->color,
                    e->elemJust, e->name);
    }
    FilePrintf(f, "end\r\n");
}

void WriteGartSetTable(ElemList<GartSet>* l, void* f) {
    int i;
    FilePrintf(f, "tabular gart_set\r\n");
    FilePrintf(f, "\tresource_name name\r\n");
    for (i = 0; i < l->count; i++) {
        GartSet* s = &l->data[i];
        FilePrintf(f, "\t%s %s\r\n", s->resource, s->name);
    }
    FilePrintf(f, "end\r\n");
}

f32 RemapRange(f32 a, f32 b, f32 c, f32 d, f32 x) {
    f32 t = (x - a) / (b - a);
    return c + t * (d - c);
}

ValPoint ScreenToLayoutPoint(const IPoint* p) {
    ValPoint r;
    f32 x = RemapRange(0.0f, GetViewportWidth(), 0.0f, 640.0f, p->x);
    f32 top = GetViewportHeight() / 2 - 0.75f * GetViewportWidth() / 2.0f;
    f32 y = RemapRange(top, top + 0.75f * GetViewportWidth(), 0.0f, 480.0f, p->y);
    r.x = x;
    r.y = y;
    return r;
}

void SetRectPosition(Rect* r, int n) {
    f32 s = 10.0f;
    r->x = s * n;
    r->y = 0.0f;
    r->h = s;
    r->w = s;
}

void DrawTextElement(const TextElem* e, const char* text) {
    f32 y = OverlayToScreenY(e->pos.y);
    DrawFormattedString(e->scale, OverlayToScreenX(e->pos.x, e->elemJust), y, e->color, e->just, text);
}

void DrawColoredTextElem(const TextElem* e, const char* text) {
    f32 y = OverlayToScreenY(e->pos.y);
    DrawFormattedColoredText(e->scale, OverlayToScreenX(e->pos.x, e->elemJust), y, e->color, e->just, text);
}


static inline const char* LayoutTextFormat() { return "%s"; }

void DrawTextElemString(const TextElem* e, const char* text) {
    f32 y = OverlayToScreenY(e->pos.y);
    DrawFormattedTextElement(e->scale, OverlayToScreenX(e->pos.x, e->elemJust), y, e->color, e->just, LayoutTextFormat(), text);
}

void DrawGartElemPart(const GartElem* e, gArtSet* art, int part) {
    f32 y;
    f32 w;
    w = ScaleOverlayWidth(e->w, e->elemJust);
    y = OverlayToScreenY(e->pos.y);
    DrawArtPictureRect(art, OverlayToScreenX(e->pos.x, e->elemJust), y, 0.0f, w, e->h, part, e->color);
}

}  // extern "C"

extern "C" {
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
char* strrchr(const char* s, int c);
char* strcpy(char* d, const char* s);
size_t strlen(const char* s);
int vsprintf(char* buf, const char* fmt, va_list args);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
s32 CreateFileFromName(const char* name);        // open file for writing
void FileClose(s32* f);                // close file
int PollQueuedEvent(void* ev);               // next mouse event
void BeginTexturedDrawWorld(s32 tex);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
void EndTexturedDraw(void);
f32 CalculateDashTextWidth(const char* text, f32 scale);
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color);
void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawArcSegment(u32 color, int segs, s32 tex, f32 x, f32 y, f32 w, f32 h, f32 start, f32 step, f32 u0, f32 v0,
                 f32 u1, f32 v1);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

template <typename T>
struct DynArray {
    DynArray(int n, const char* tag = "dsa_buf") : a(new (tag) T[n], n) {
        mem = a.data;
    }
    ~DynArray(void) { delete[] mem; }
    T* Add(void) { return &a.data[a.count++]; }
    T* At(int i) { return &a.data[i]; }
    ArrayRef<T> a;  // offset 0x0
    T* mem;         // offset 0xC
};

template <typename T>
void SafeDelete(T*& p);

class IOverlayCmd {
public:
    virtual ~IOverlayCmd(void) {}
    virtual void Draw(void) = 0;
};

namespace { class Layout; }

// Something the overlay editor can drag, click and label.
class EditHandler {
public:
    virtual void Drag(const V2* d, void* target) {}
    virtual u32 HoverColor(void) { return 0xFFFFFFFF; }
    virtual u32 Color(void) { return 0xFF808080; }
    virtual void Click(void) {}
    virtual const char* Label(void) { return 0; }
};

namespace {
extern char kLayoutSave[];
extern char kLayoutBlue[];
extern char kLayoutGreen[];
extern char kLayoutRed[];
extern char kLayoutAlpha[];
extern char kLayoutMove[];
extern char kLayoutResize[];
extern char kLayoutScale[];
extern char kLayoutExtension[5];
}

class LayoutCmd : public EditHandler {
public:
    LayoutCmd(Layout* o);
    virtual void Click(void);
    virtual const char* Label(void) { return kLayoutSave; }
    virtual u32 Color(void) { return 0x40000000; }
    virtual u32 HoverColor(void) { return 0xC0C0C0C0; }
    Layout* owner;  // offset 0x4
};

// Edit handlers: what dragging a layout element's edit rect does.
class MoveHandler : public EditHandler {
public:
    virtual u32 Color(void) { return 0xFF00FF00; }
    virtual void Drag(const V2* d, void* target) {
        ElemBase* e = (ElemBase*)target;
        e->pos.x += d->x;
        e->pos.y += d->y;
    }
    virtual const char* Label(void) { return kLayoutMove; }
};

class ResizeHandler : public EditHandler {
public:
    virtual u32 Color(void) { return 0xFF0000FF; }
    virtual void Drag(const V2* d, void* target) {
        ArtElem* e = (ArtElem*)target;
        e->pos.x += d->x;
        e->pos.y += d->y;
        e->w -= d->x;
        e->h -= d->y;
    }
    virtual const char* Label(void) { return kLayoutResize; }
};

class ScaleHandler : public EditHandler {
public:
    virtual u32 Color(void) { return 0xFFC0D9D9; }
    virtual void Drag(const V2* d, void* target) {
        TextElem* e = (TextElem*)target;
        f32 s = e->scale + 0.01f * d->x;
        s = 5.0f < s ? 5.0f : s;
        e->scale = s > 0.05f ? s : 0.05f;
    }
    virtual const char* Label(void) { return kLayoutScale; }
};

template <typename T>
class ChannelHandler : public EditHandler {
public:
    ChannelHandler(void) { idx = 0; }
    virtual void Click(void) { idx = (idx + 1) % 4; }
    virtual u32 Color(void) {
        u32 colors[4] = {0xFF0000FF, 0xFF00FF00, 0xFFFF0000, 0xFF000000};
        return colors[idx];
    }
    virtual u32 HoverColor(void) { return Color() & 0xFF7F7F7F; }
    virtual void Drag(const V2* d, void* target) {
        u8* c = (u8*)&((T*)target)->color + idx;
        f32 dx = d->x;
        f32 v = dx + *c;
        v = 255.0f < v ? 255.0f : v;
        *c = v > 0.0f ? v : 0.0f;
    }
    virtual const char* Label(void) {
        const char* names[4] = {kLayoutBlue, kLayoutGreen, kLayoutRed, kLayoutAlpha};
        return names[idx];
    }
    s32 idx;  // offset 0x4
};

struct EditRect {
    Rect r;                // offset 0x0
    void* target;          // offset 0x10
    EditHandler* handler;  // offset 0x14
    void Set(int n) { SetRectPosition(&r, n); }
};

template <typename T, int N>
struct FixedList {
    FixedList(void) {
        a.data = storage;
        a.cap = N;
        a.count = 0;
    }
    ~FixedList(void) {}
    int CanAdd(void) const { return a.count + 1 <= a.cap; }
    void Push(T v) {
        T* p = &a.data[a.count++];
        *p = v;
    }
    int IndexOf(T v) {
        int i;
        for (i = 0; i < a.count; i++) {
            if (a.data[i] == v) {
                return i;
            }
        }
        return -1;
    }
    s32 Count(void) const { return a.count; }
    void RemoveAt(int i) {
        if (i >= 0 && i < Count()) {
            int last = Count() - 1;
            if (i != last) {
                a.data[i] = a.data[last];
            }
            a.count--;
        }
    }
    ArrayRef<T> a;  // offset 0x0
    T storage[N];   // offset 0xC
};

struct EditContext {
    EditContext(DynArray<EditRect>* r) {
        hover = 0;
        active = 0;
        rects = r;
    }
    EditRect* HitTest(const ValPoint& p) {
        ElemBase none;
        int i;
        none.pos.x = 0.0f;
        none.pos.y = 0.0f;
        FixedList<EditRect*, 10> hits;
        for (i = 0; i < rects->a.count; i++) {
            EditRect* r = rects->At(i);
            if (r->handler) {
                const ElemBase* o = r->target ? (const ElemBase*)r->target : &none;
                if (p.x >= r->r.x + o->pos.x && p.x < r->r.x + o->pos.x + r->r.w && p.y >= r->r.y + o->pos.y &&
                    p.y < r->r.y + o->pos.y + r->r.h) {
                    hits.Push(r);
                }
            }
        }
        if (hits.a.count >= 1) {
            return hits.a.data[0];
        }
        return 0;
    }
    EditRect* active;           // offset 0x0
    EditRect* hover;            // offset 0x4
    u8 moved;                   // offset 0x8
    DynArray<EditRect>* rects;  // offset 0xC
    f32 lastX;                  // offset 0x10
    f32 lastY;                  // offset 0x14
};

extern "C" void fn_80146BD4(char* d, const char* s, int n, int pad);

extern FixedList<Layout*, 40> gEditorLayouts;

extern "C" void AddEditorLayout(Layout* l);
extern "C" void RemoveLayoutFromContainer(Layout* l);
extern "C" Layout* CheckOverlayLayout(Layout* l);

template <typename T>
DynArray<T>* LoadElems(ValueTable* t, const char* name) {
    int n = CountNamedChildren(t, name);
    DynArray<T>* a = new ("overlay_dsa") DynArray<T>(n);
    int i;
    ValueNode* c;
    for (i = 0;; i++) {
        c = t->GetChild(i);
        if (!c) {
            break;
        }
        if (!strcasecmp(c->GetName(), name)) {
            a->Add()->Read(c);
        }
    }
    return a;
}

namespace { class Layout; }
static inline void LoadLayout(Layout* l);

template <typename T>
T* FindIn(const char* name, DynArray<T>* a) {
    int i;
    for (i = 0; i < a->a.count; i++) {
        if (!strcasecmp(a->a.data[i].name, name)) {
            return &a->a.data[i];
        }
    }
    return 0;
}

extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)

struct MouseEvent {
    s32 type;   // offset 0x0
    s32 x;      // offset 0x4
    s32 y;      // offset 0x8
    u32 flags;  // offset 0xC
    s32 d;      // offset 0x10
};


// Unit-local (unnamed namespace): retail pools the literals of its in-class inline methods (Save, Edit) with the
// unit's other strings, which MWCC only does for inline members of an unnamed-namespace class; those methods are
// compiled after the first vtable batch (TU end) in declaration order, so their strings sit between the batches.
namespace {
class Layout : public ILayout {
public:
    Layout(const char* name) : cmd(this) {
        arts = 0;
        texts = 0;
        garts = 0;
        sets = 0;
        rects = 0;
        ctx = 0;
        editing = 0;
        fn_80146BD4(this->name, name, 0x20, 0);
        table = TryLoadValueTable(name);
        if (table) {
            LoadLayout(this);
        }
        AddEditorLayout(this);
    }
    virtual ~Layout(void);
    virtual TextElem* Find(const char* name) { return FindIn(name, texts); }
    virtual ArtElem* FindArt(const char* name) { return FindIn(name, arts); }
    virtual GartElem* FindBox(const char* name) { return FindIn(name, garts); }
    virtual gArtSet* FindSet(const char* name) {
        GartSet* s = FindIn(name, sets);
        return s ? s->handle : 0;
    }
    virtual void Save(void) {
        s32 f;
        char* base;
        strcpy(strrchr(name, '.'), kLayoutExtension);
        base = name;
        if (strchr(base, '/')) {
            base = strchr(base, '/') + 1;
        }
        f = CreateFileFromName(base);
        if (f != -1) {
            FilePrintf((void*)f, "table info\r\n\tversion\t%d\r\nend\r\n", 1);
            WriteArtElementTable((ElemList<ArtElem>*)arts, (void*)f);
            WriteTabularTextLayout((ElemList<TextElem>*)texts, (void*)f);
            WriteGartTable((ElemList<GartElem>*)garts, (void*)f);
            WriteGartSetTable((ElemList<GartSet>*)sets, (void*)f);
            FilePrintf((void*)f, "end\r\n");
            FileClose(&f);
        }
    }
    static void DrawInfo(const BoxElem* e) {
        QueueColoredRectangle(OverlayToScreenX(e->pos.x, 4), OverlayToScreenY(e->pos.y - 15.0f), 100.0f, 15.0f, 0x40000000);
        DrawFormattedString(0.6f, OverlayToScreenX(e->pos.x, 4), OverlayToScreenY(e->pos.y - 15.0f), -1, 9, "%.0f, %.0f (%.0f, %.0f)",
                    e->pos.x, e->pos.y, e->w, e->h);
    }
    virtual void ToggleEdit(void) { editing = !editing; }
    virtual int IsEditing(void) { return editing; }
    // PROVISIONAL: original ownership/name of the complete Gart drawing operation.
    inline void DrawGartEditor(void) {
        u32 col;
        EditContext* c;
        int i;
        GartElem* g;
        int other;
        for (i = 0; i < garts->a.count; i++) {
            g = &garts->a.data[i];
            c = ctx;
            other = !c->hover || g != c->hover->target;
            if (other) {
                col = (g->color & 0xFFFFFF) | 0x70000000;
            } else {
                col = 0xC0FFFFFF;
            }
            QueueColoredRectangle(OverlayToScreenX(g->pos.x, 4), OverlayToScreenY(g->pos.y), g->w, g->h, col);
            if (c->active && g == c->active->target) {
                DrawInfo(g);
            }
        }
    }
    // PROVISIONAL: original ownership/name of complete actual Art display loop.
    inline void DrawArtEditor(void) {
        ArtElem* a;
        EditContext* c;
        int artIndex;
        u32 col;
        int other;
        for (artIndex = 0; artIndex < arts->a.count; artIndex++) {
            a = &arts->a.data[artIndex];
            c = ctx;
            other = !c->hover || a != c->hover->target;
            col = other ? 0x70FFFFFF : 0xC0FFFFFF;
            QueueColoredRectangle(OverlayToScreenX(a->pos.x, 4), OverlayToScreenY(a->pos.y), a->w, a->h, col);
            if (c->active && a == c->active->target) {
                DrawInfo(a);
            }
        }
    }
    // PROVISIONAL: original ownership/name of complete actual rectangle display loop.
    inline void DrawRectangleEditor(void) {
        const char* label;
        EditRect* selected;
        int i;
        EditContext* c;
        u32 col;
        c = ctx;
        for (i = 0; i < c->rects->a.count; i++) {
            selected = &c->rects->a.data[i];
            if (selected->target && c->active && selected->target == c->active->target) {
                continue;
            }
            if (selected == c->hover) {
                col = selected->handler->HoverColor();
            } else {
                col = selected->handler->Color();
            }
            if (selected->target) {
                QueueColoredRectangle(OverlayToScreenX(((ElemBase*)selected->target)->pos.x + selected->r.x, 4),
                            OverlayToScreenY(((ElemBase*)selected->target)->pos.y + selected->r.y), selected->r.w, selected->r.h, col);
            } else {
                QueueColoredRectangle(OverlayToScreenX(selected->r.x, 4), OverlayToScreenY(selected->r.y), selected->r.w, selected->r.h, col);
            }
            label = selected->handler->Label();
            if (label) {
                if (!selected->target) {
                    DrawFormattedString(0.6f, OverlayToScreenX(selected->r.x, 4), OverlayToScreenY(selected->r.y), -1, 9, LayoutTextFormat(), label);
                } else if (selected == c->hover) {
                    DrawFormattedString(0.6f, OverlayToScreenX(selected->r.x + ((ElemBase*)selected->target)->pos.x, 4),
                                OverlayToScreenY(selected->r.y + ((ElemBase*)selected->target)->pos.y - 10.0f), -1, 12,
                                LayoutTextFormat(), label);
                    QueueColoredRectangle(OverlayToScreenX(20.0f, 4), OverlayToScreenY(60.0f), 150.0f, 15.0f, 0x40000000);
                    DrawFormattedString(0.6f, OverlayToScreenX(20.0f, 4), OverlayToScreenY(60.0f), -1, 9, LayoutTextFormat(),
                                ((ElemBase*)selected->target)->name);
                }
            }
        }
    }
    virtual void Edit(void) {
        EditContext* c;
        if (editing) {
            {
                MouseEvent ev;
                while (PollQueuedEvent(&ev)) {
                    c = ctx;
                    ValPoint t = ScreenToLayoutPoint((IPoint*)&ev);
                    V2 d;
                    ValPoint p = t;
                    if (c->active) {
                        if (ev.flags & 1) {
                            d.x = p.x - c->lastX;
                            d.y = p.y - c->lastY;
                            if (!(FAbs(d.x) <= __float_epsilon[0]) || !(FAbs(d.y) <= __float_epsilon[0])) {
                                c->moved = 1;
                            }
                            c->active->handler->Drag(&d, c->active->target);
                        } else {
                            if (!c->moved && ev.type == 1) {
                                c->active->handler->Click();
                            }
                            c->active = 0;
                        }
                    } else {
                        EditRect* top = c->HitTest(p);
                        c->hover = top;
                        if (top && top->handler && ev.type == 0) {
                            c->active = top;
                            c->moved = 0;
                        }
                    }
                    c->lastX = p.x;
                    c->lastY = p.y;
                }
            }
            DrawRectangleEditor();
            DrawArtEditor();
            DrawGartEditor();
        }
    }
    void BuildEditRects(void);

    bool editing;                  // offset 0x4
    char name[0x23];               // offset 0x5
    ValueTable* table;             // offset 0x28
    DynArray<ArtElem>* arts;       // offset 0x2C
    DynArray<TextElem>* texts;     // offset 0x30
    DynArray<GartElem>* garts;     // offset 0x34
    u8 pad38[0x4];
    DynArray<GartSet>* sets;       // offset 0x3C
    LayoutCmd cmd;                 // offset 0x40
    DynArray<EditRect>* rects;     // offset 0x48
    EditContext* ctx;              // offset 0x4C
};
}  // namespace

static inline void LoadLayout(Layout* l) {
    gCenterOverlayElems = 1;
    if (l->table->HasChild("info")) {
        gCenterOverlayElems = l->table->FindChild("info")->GetInt("version", 1) < 1;
    }
    l->arts = LoadElems<ArtElem>(l->table, "art");
    l->texts = LoadElems<TextElem>(l->table, "text");
    l->garts = LoadElems<GartElem>(l->table, "gart");
    l->sets = LoadElems<GartSet>(l->table, "gart_set");
    l->BuildEditRects();
}


extern "C" {

void AddEditorLayout(Layout* l) {
    if (gEditorLayouts.CanAdd()) {
        gEditorLayouts.Push(l);
    } else {
        DebugPrint("OVEdit: too many layouts!");
    }
}

void RemoveLayoutFromContainer(Layout* l) {
    int i = gEditorLayouts.IndexOf(l);
    if (i >= 0) {
        gEditorLayouts.RemoveAt(i);
    }
}

Layout* LoadOverlayLayout(const char* name) { return CheckOverlayLayout(new ("OverlayLayout") Layout(name)); }

}  // extern "C"


extern "C" {

Layout* CheckOverlayLayout(Layout* l) {
    if (l && !l->table) {
        delete l;
        l = 0;
    }
    return l;
}

}  // extern "C"

template <typename T>
void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

Layout::~Layout(void) {
    RemoveLayoutFromContainer(this);
    if (table) {
        FreeValueTable(table);
        table = 0;
    }
    SafeDelete(ctx);
    SafeDelete(rects);
    SafeDelete(arts);
    SafeDelete(texts);
    SafeDelete(garts);
    SafeDelete(sets);
}


MoveHandler gMoveHandler;
ResizeHandler gResizeHandler;
ScaleHandler gScaleHandler;
ChannelHandler<TextElem> gTextChannelHandler;
ChannelHandler<GartElem> gGartChannelHandler;
FixedList<Layout*, 40> gEditorLayouts;

void Layout::BuildEditRects(void) {
    EditRect* r;
    int na = arts->a.count * 2;
    int nt = texts->a.count * 3;
    int ng = garts->a.count * 3;
    rects = new ("edit_oprects") DynArray<EditRect>(na + nt + ng + 1);
    ctx = new ("EditingContext") EditContext(rects);
    for (int i = 0; i < arts->a.count; i++) {
        r = ctx->rects->Add();
        r->Set(0);
        r->target = &arts->a.data[i];
        r->handler = &gMoveHandler;
        r = ctx->rects->Add();
        r->Set(1);
        r->target = &arts->a.data[i];
        r->handler = &gResizeHandler;
    }
    for (int i = 0; i < texts->a.count; i++) {
        r = ctx->rects->Add();
        r->Set(0);
        r->target = &texts->a.data[i];
        r->handler = &gMoveHandler;
        r = ctx->rects->Add();
        r->Set(1);
        r->target = &texts->a.data[i];
        r->handler = &gScaleHandler;
        r = ctx->rects->Add();
        r->Set(2);
        r->target = &texts->a.data[i];
        r->handler = &gTextChannelHandler;
    }
    for (int i = 0; i < garts->a.count; i++) {
        r = ctx->rects->Add();
        r->Set(0);
        r->target = &garts->a.data[i];
        r->handler = &gMoveHandler;
        r = ctx->rects->Add();
        r->Set(1);
        r->target = &garts->a.data[i];
        r->handler = &gResizeHandler;
        r = ctx->rects->Add();
        r->Set(2);
        r->target = &garts->a.data[i];
        r->handler = &gGartChannelHandler;
    }
    r = ctx->rects->Add();
    r->handler = &cmd;
    r->target = 0;
    r->r.x = 0.0f;
    r->r.y = 0.0f;
    r->r.w = 40.0f;
    r->r.h = 15.0f;
}

extern "C" void fn_80146BD4(char* d, const char* s, int n, int pad) { StrCopyN(d, n, s); }

LayoutCmd::LayoutCmd(Layout* o) { owner = o; }

ILayout::ILayout(void) {}

// Inline (TU-end, after LayoutCmd's table) like the other handler methods; declarations are in retail's emission order.
inline void LayoutCmd::Click(void) { owner->Save(); }

struct TextCmd {
    const char* elem;  // offset 0x0
    const char* text;  // offset 0x4
};

struct GartCmd {
    const char* elem;  // offset 0x0
    const char* art;   // offset 0x4
    s32 idx;           // offset 0x8
};

struct BoxCmd {
    const char* elem;  // offset 0x0
    const char* art;   // offset 0x4
    u32 color;         // offset 0x8
};

// A list of text/gart/box draw commands against a layout, read from a .val node.
class OverlayCmd : public IOverlayCmd {
public:
    BoxCmd* BoxAt(int i);
public:
    OverlayCmd(ILayout* l, ValueNode* n);
    virtual ~OverlayCmd(void) {
        SafeDelete(boxes);
        SafeDelete(garts);
        SafeDelete(texts);
        if (ownsLayout) {
            SafeDelete(layout);
        }
    }
    virtual void Draw(void);

    u8 ownsLayout;              // offset 0x4
    ILayout* layout;            // offset 0x8
    DynArray<TextCmd>* texts;   // offset 0xC
    DynArray<GartCmd>* garts;   // offset 0x10
    DynArray<BoxCmd>* boxes;    // offset 0x14
};

static inline int CountChildAt(ValueNode* n, const char* name) {
    int c = 0;
    int i;
    ValueNode* e;
    for (i = 0;; i++) {
        e = n->GetChildAt(i);
        if (!e) {
            break;
        }
        if (!strcasecmp(e->GetName(), name)) {
            c++;
        }
    }
    return c;
}

// PROVISIONAL: count writes the real caller capacity.
static inline void CountChildInto(ValueNode* n, const char* name, int& c) {
    c = 0;
    int i;
    ValueNode* e;
    for (i = 0;; i++) {
        e = n->GetChildAt(i);
        if (!e) {
            break;
        }
        if (!strcasecmp(e->GetName(), name)) {
            c++;
        }
    }
}

static inline DynArray<BoxCmd>* ReadBoxCmdArray(ValueNode* n, const char* name) {
    int i;
    ValueNode* e;
    int c = CountChildAt(n, name);
    DynArray<BoxCmd>* items = new ("overlaycmd_dsa") DynArray<BoxCmd>(c);
    for (i = 0;; i++) {
        e = n->GetChildAt(i);
        if (!e) {
            break;
        }
        if (!strcasecmp(e->GetName(), name)) {
            BoxCmd* bc = items->Add();
            bc->elem = e->GetValue("elem");
            bc->art = e->GetValue("art");
            bc->color = ParseColorHexValue(e, "color");
        }
    }
    return items;
}

// Art command collection reader; helper name unproven.
static inline DynArray<GartCmd>* ReadGartCmdArray(ValueNode* n, const char* name) {
    int i;
    ValueNode* e;
    int c = CountChildAt(n, name);
    DynArray<GartCmd>* ag = new ("overlaycmd_dsa") DynArray<GartCmd>(c);
    for (i = 0;; i++) {
        e = n->GetChildAt(i);
        if (!e) {
            break;
        }
        if (!strcasecmp(e->GetName(), name)) {
            GartCmd* gc = ag->Add();
            gc->elem = e->GetValue("elem");
            gc->art = e->GetValue("art");
            gc->idx = e->GetIntValue("idx");
        }
    }
    return ag;
}

static inline void ReadCmds(OverlayCmd* o, ValueNode* n) {
    int i;
    int c;
    ValueNode* e;
    const char* name;
    DynArray<TextCmd>* at;
    name = "text_cmd";
    at = (CountChildInto(n, name, c), new ("overlaycmd_dsa") DynArray<TextCmd>(c));
    for (i = 0;; i++) {
        e = n->GetChildAt(i);
        if (!e) {
            break;
        }
        if (!strcasecmp(e->GetName(), name)) {
            TextCmd* tc = at->Add();
            tc->elem = e->GetValue("elem");
            tc->text = e->GetValue("text");
        }
    }
    o->texts = at;
    o->garts = ReadGartCmdArray(n, "gart_cmd");
    o->boxes = ReadBoxCmdArray(n, "box_cmd");
}

inline OverlayCmd::OverlayCmd(ILayout* l, ValueNode* n) {
    ownsLayout = 0;
    layout = l;
    texts = 0;
    garts = 0;
    boxes = 0;
    ReadCmds(this, n);
}

extern "C" OverlayCmd* CreateOverlayLayoutCmd(ILayout* l, ValueNode* n) { return new ("OverlayLayoutCmd") OverlayCmd(l, n); }

extern "C" {

// Stripped by the linker; only its warning string survives in .data.
void fn_ovlayout_DrawTexturedRect(void) { GamePanic("warning: OVDrawTexturedRect is not widescreen-safe"); }

void DrawOverlayQuad(f32 x, f32 y, f32 w, f32 h, u32 color, s32 tex, int just, f32 u0, f32 v0, f32 u1, f32 v1) {
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(4)) {
        AddStripDrawVertex(OverlayToScreenX(x, just), OverlayToScreenY(y), 0.0f, u0, v0, color, 0);
        AddStripDrawVertex(OverlayToScreenX(x + w, just), OverlayToScreenY(y), 0.0f, u1, v0, color, 0);
        AddStripDrawVertex(OverlayToScreenX(x, just), OverlayToScreenY(y + h), 0.0f, u0, v1, color, 1);
        AddStripDrawVertex(OverlayToScreenX(x + w, just), OverlayToScreenY(y + h), 0.0f, u1, v1, color, 1);
        EndStripDraw();
    }
    EndTexturedDraw();
}

f32 GetTextElemWidth(const TextElem* e, const char* text) {
    if (e) {
        if ((u8)*text == 1) {
            text++;
        }
        return CalculateDashTextWidth(text, e->scale);
    }
    return 0.0f;
}

void DrawTextElementf(TextElem* e, const char* fmt, ...) {
    if (e) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElement(e, buf);
    }
}

void DrawColoredTextElementf(TextElem* e, const char* fmt, ...) {
    if (e) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawColoredTextElem(e, buf);
    }
}

void DrawLayoutTextF(ILayout* l, const char* name, const char* fmt, ...) {
    TextElem* e = l->Find(name);
    if (e) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElement(e, buf);
    }
}

void PrintTextElem(TextElem* e, const char* fmt, ...) {
    if (e) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElemString(e, buf);
    }
}

void PrintLayoutText(ILayout* l, const char* name, const char* fmt, ...) {
    TextElem* e = l->Find(name);
    if (e) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElemString(e, buf);
    }
}

void DrawTextElemDefault(TextElem* e) {
    if (e) {
        DrawTextElement(e, e->defText);
    }
}

void DrawArtElem(const ArtElem* e, u32 color, s32 tex) {
    if (e) {
        BeginTexturedDrawWorld(tex);
        if (BeginStripDraw(4)) {
            AddStripDrawVertex(OverlayToScreenX(e->pos.x, e->elemJust), OverlayToScreenY(e->pos.y), 0.0f, e->u0, e->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(e->pos.x, e->elemJust) + ScaleOverlayWidth(e->w, e->elemJust), OverlayToScreenY(e->pos.y), 0.0f, e->u1, e->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(e->pos.x, e->elemJust), OverlayToScreenY(e->pos.y + e->h), 0.0f, e->u0, e->v1, color, 1);
            AddStripDrawVertex(OverlayToScreenX(e->pos.x, e->elemJust) + ScaleOverlayWidth(e->w, e->elemJust), OverlayToScreenY(e->pos.y + e->h), 0.0f, e->u1, e->v1, color, 1);
            EndStripDraw();
        }
        EndTexturedDraw();
    }
}

void DrawLayoutArtByName(ILayout* l, const char* box, const char* set, int part) {
    GartElem* b = l->FindBox(box);
    gArtSet* art = l->FindSet(set);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

void DrawLayoutArt(ILayout* l, const char* box, gArtSet* art, int part) {
    GartElem* b = l->FindBox(box);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

void DrawLayoutArtPart(ILayout* l, GartElem* b, const char* set, int part) {
    gArtSet* art = l->FindSet(set);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}


static inline V2 MakeLayoutPoint(f32 x, f32 y) {
    V2 p = {x, y};
    return p;
}

static inline V2 LayLerpV2(const V2& a, const V2& b, f32 t) { /* Helper name unproven */
    return MakeLayoutPoint(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

void InterpolateTextElement(TextElem* out, const TextElem* a, const TextElem* b, f32 t);
void InterpolateArtElement(ArtElem* out, const ArtElem* a, const ArtElem* b, f32 t);
u32 LerpPackedColor(u32 a, u32 b, f32 t);

void DrawBlendedTextElement(const TextElem* a, const TextElem* b, const char* fmt, f32 t, ...) {
    va_list args;
    char buf[0x200];
    TextElem e;
    va_start(args, t);
    vsprintf(buf, fmt, args);
    va_end(args);
    if (strlen(buf) >= 0x200) {
        GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
    }
    InterpolateTextElement(&e, a, b, t);
    DrawTextElementf(&e, LayoutTextFormat(), buf);
}

void DrawBlendedColoredTextElement(const TextElem* a, const TextElem* b, const char* fmt, f32 t, ...) {
    va_list args;
    char buf[0x200];
    TextElem e;
    va_start(args, t);
    vsprintf(buf, fmt, args);
    va_end(args);
    if (strlen(buf) >= 0x200) {
        GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
    }
    InterpolateTextElement(&e, a, b, t);
    DrawColoredTextElementf(&e, LayoutTextFormat(), buf);
}

void DrawLerpedArtElem(const ArtElem* a, const ArtElem* b, u32 c0, u32 c1, s32 tex, f32 t) {
    ArtElem e;
    InterpolateArtElement(&e, a, b, t);
    DrawArtElem(&e, LerpPackedColor(c0, c1, t), tex);
}

u32 LerpPackedColor(u32 a, u32 b, f32 t) {
    u8 c0 = InterpolateAndClampValue(a & 0xFF, b & 0xFF, t);
    u8 c1 = InterpolateAndClampValue((a >> 8) & 0xFF, (b >> 8) & 0xFF, t);
    u8 c2 = InterpolateAndClampValue((a >> 16) & 0xFF, (b >> 16) & 0xFF, t);
    u8 c3 = InterpolateAndClampValue(a >> 24, b >> 24, t);
    return ARGB(c3, c2, c1, c0);
}


void InterpolateTextElement(TextElem* out, const TextElem* a, const TextElem* b, f32 t) {
    V2 p = LayLerpV2(a->pos, b->pos, t);
    f32 s = Lerp(a->scale, b->scale, t);
    *out = *a;
    out->pos = p;
    out->scale = s;
    out->color = LerpPackedColor(a->color, b->color, t);
}

void InterpolateArtElement(ArtElem* out, const ArtElem* a, const ArtElem* b, f32 t) {
    V2 p = LayLerpV2(a->pos, b->pos, t);
    *out = *a;
    out->pos = p;
    out->u0 = Lerp(a->u0, b->u0, t);
    out->u1 = Lerp(a->u1, b->u1, t);
    out->v0 = Lerp(a->v0, b->v0, t);
    out->v1 = Lerp(a->v1, b->v1, t);
    out->w = Lerp(a->w, b->w, t);
    out->h = Lerp(a->h, b->h, t);
}

void ScaleArtElemAroundCenter(ArtElem* e, f32 s) {
    f32 cx = e->pos.x + e->w / 2.0f;
    f32 cy = e->pos.y + e->h / 2.0f;
    e->w *= s;
    e->h *= s;
    e->pos.x = cx - e->w / 2.0f;
    e->pos.y = cy - e->h / 2.0f;
}

void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1) {
    DrawArcSegment(color, segs, tex, OverlayToScreenX(x, 0), OverlayToScreenY(y), w, h, start, step, u0, v0, u1, v1);
}

void DrawGartElemBox(const GartElem* e, u32 color) {
    f32 w = ScaleOverlayWidth(e->w, e->elemJust);
    DrawNiceBox(color, OverlayToScreenX(e->pos.x, e->elemJust), OverlayToScreenY(e->pos.y), w, e->h);
}

void DrawOverlayBox(const GartElem* e, u32 color, gArtSet* art) {
    f32 w = ScaleOverlayWidth(e->w, e->elemJust);
    DrawNineSliceBox(color, OverlayToScreenX(e->pos.x, e->elemJust), OverlayToScreenY(e->pos.y), w, e->h, art);
}

void DrawGartElemSolid(const GartElem* e) {
    DrawOverlayQuad(e->pos.x, e->pos.y, e->w, e->h, e->color, -1, e->elemJust, 0.0f, 0.0f, 0.0f, 0.0f);
}

void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, int just) {
    if (ox) {
        *ox = OverlayToScreenX(x, just);
    }
    if (oy) {
        *oy = OverlayToScreenY(y);
    }
}

}  // extern "C"

#include "game/layoutoffset.h"

LayoutOffset::LayoutOffset(f32 dx, f32 dy) {
    ox = gOverlayOffsetX;
    oy = gOverlayOffsetY;
    gOverlayOffsetX = gOverlayOffsetX + dx;
    gOverlayOffsetY = gOverlayOffsetY + dy;
}

LayoutOffset::~LayoutOffset(void) {
    gOverlayOffsetX = ox;
    gOverlayOffsetY = oy;
}

extern "C" void fn_80148218(void) {}

extern "C" int fn_8014821C(int key) { return 0; }

extern "C" void fn_80148224(void) {}

extern "C" void fn_80148228(void) {}

extern "C" void fn_8014822C(void) {}

inline BoxCmd* OverlayCmd::BoxAt(int i) {
    return &boxes->a.data[i];
}

inline void OverlayCmd::Draw(void) {
    BoxCmd* c;
    int i;
    if (!layout) {
        return;
    }
    for (i = 0; i < boxes->a.count; i++) {
        c = BoxAt(i);
        gArtSet* art = layout->FindSet(c->art);
        GartElem* b = layout->FindBox(c->elem);
        if (b && art) {
            DrawOverlayBox(b, c->color, art);
        }
    }
    for (i = 0; i < garts->a.count; i++) {
        GartCmd* c = &garts->a.data[i];
        DrawLayoutArtByName(layout, c->elem, c->art, c->idx);
    }
    for (i = 0; i < texts->a.count; i++) {
        TextCmd* c = &texts->a.data[i];
        DrawLayoutTextF(layout, c->elem, LayoutTextFormat(), c->text);
    }
}


namespace {
char kLayoutSave[] = "Save";char kLayoutExtension[5] = ".txt";

char kLayoutBlue[] = "Blue";
char kLayoutGreen[] = "Green";
char kLayoutRed[] = "Red";
char kLayoutAlpha[] = "Alpha";
char kLayoutMove[] = "Move";
char kLayoutResize[] = "Resize";
char kLayoutScale[] = "Scale";
}

