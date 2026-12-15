// Overlay layouts (0x80144F40-0x80149588): the .val-driven 2D layout sets used by every HUD/overlay -
// text, art and gart (solid box) elements and gart sets, their tabular save format for the in-game
// overlay editor ("OVEdit"), element lookup and the drawing helpers built on them. Names are guesses
// apart from the keys, messages and allocation tags.
// Talks to: gart, dashhelper, locale, mrender, file; used by betarace, racing, escape, awards and more.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "game/common.h"
#include "game/file.h"
#include "game/ovlayout.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/gart.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/artelemcopy.h"
#include "game/v2.h"
#include "game/arrayref.h"
#include "game/dashhelper.h"

extern "C" {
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
void ParseTextElem(TextElem* text_elem, ValueNode* node);
void ParseGartSet(GartSet* gart_set, ValueNode* node);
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
    void Read(ValueNode* node) { ParseGartSet(this, node); }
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
f32 gOverlayOffsetX;  // x offset
f32 gOverlayOffsetY;  // y offset
u8 gCenterOverlayElems;   // element positions are centred

static inline void StrCopyN(char* dest, int capacity, const char* src) {
    char* write_ptr = dest;
    int k = capacity;
    const char* read_ptr = src;
    while ((*write_ptr++ = *read_ptr++) != 0) {
        if (--k <= 0) {
            write_ptr[-1] = 0;
            break;
        }
    }
}

static inline void StrCat(char* dest, int capacity, const char* src) {
    while (*dest) {
        capacity--;
        dest++;
    }
    if (capacity > 0) {
        StrCopyN(dest, capacity, src);
    }
}

#include "game/round.h"
#include "game/safedelete.h"

extern "C" {

u32 ParseFlagNames(const char* text, const FlagName* tbl) {
    const FlagName* flag_name = tbl;
    u32 flags = 0;
    for (; flag_name->name; flag_name++) {
        if (strstr(text, flag_name->name)) {
            flags |= flag_name->flag;
        }
    }
    return flags;
}

char* FormatFlagNames(char* buf, int capacity, u32 flags, const FlagName* tbl) {
    buf[0] = 0;
    for (; tbl->name; tbl++) {
        if ((tbl->flag & flags) == tbl->flag) {
            if (buf[0]) {
                StrCat(buf, capacity, "_");
            }
            StrCat(buf, capacity, tbl->name);
        }
    }
    return buf;
}

u8 InterpolateAndClampValue(u32 a, u32 b, f32 t) {
    f32 f = (f32)a + t * ((f32)b - (f32)a);
    return ClampByte(Round(f));
}

int CountNamedChildren(ValueTable* table, const char* name) {
    int n = 0;
    int i = 0;
    ValueNode* node;
    for (;;) {
        node = table->GetChild(i);
        if (!node) {
            break;
        }
        if (!strcasecmp(node->GetName(), name)) {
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


f32 ScaleOverlayWidth(f32 width, u32 flags) {
    if (flags & 0x20) {
        width /= gWidescreenScale;
    }
    return width;
}

f32 OverlayToScreenY(f32 y) { return 240.0f - y + gOverlayOffsetY; }

f32 LayoutXToScreen(f32 x) { return x + 320.0f; }

f32 LayoutYToScreen(f32 y) { return 240.0f - y; }

f32 ParseFraction(ValueNode* node, const char* key) {
    const char* text = node->GetValue(key);
    if (strchr(text, '/')) {
        f64 denominator = atof(strchr(text, '/') + 1);
        return atof(text) / denominator;
    }
    return atof(text);
}

void ParseElementPosition(ElemBase* elem, ValueNode* node) {
    elem->name = node->GetValue("name");
    elem->pos.x = node->GetFloat("x");
    elem->pos.y = node->GetFloat("y");
    if (gCenterOverlayElems) {
        elem->pos.x = LayoutXToScreen(elem->pos.x);
        elem->pos.y = LayoutYToScreen(elem->pos.y);
    }
    elem->elemJust = node->GetInt("elem_just", 0);
}

void LoadArtElementDimensions(ArtElem* art_elem, ValueNode* node) {
    ParseElementPosition((ElemBase*)art_elem, node);
    art_elem->w = node->GetFloat("wid");
    art_elem->h = node->GetFloat("hit");
    art_elem->u0 = ParseFraction(node, "u0");
    art_elem->u1 = ParseFraction(node, "u1");
    art_elem->v0 = ParseFraction(node, "v0");
    art_elem->v1 = ParseFraction(node, "v1");
}

u32 ParseColorHexValue(ValueNode* node, const char* key) {
    u32 color;
    if (sscanf(node->GetValue(key), "#%x", &color) != 1) {
        color = 0xFFFFFFFF;
    }
    return color;
}

void ParseGartElem(GartElem* elem, ValueNode* node) {
    ParseElementPosition((ElemBase*)elem, node);
    elem->w = node->GetFloat("wid");
    elem->h = node->GetFloat("hit");
    elem->color = ParseColorHexValue(node, "color");
}

void ParseTextElem(TextElem* text_elem, ValueNode* node) {
    ParseElementPosition((ElemBase*)text_elem, node);
    text_elem->just = ParseFlagNames(node->GetValue("just"), gJustNames);
    text_elem->scale = node->GetFloat("scale");
    text_elem->color = ParseColorHexValue(node, "color");
    text_elem->defText = node->GetString("default_text", "XXX BADTEXT XXX");
}

void ParseGartSet(GartSet* gart_set, ValueNode* node) {
    gart_set->name = node->GetValue("name");
    gart_set->resource = node->GetValue("resource_name");
    gart_set->handle = gArtGet(gart_set->resource);
}

// One row of the tabular text layout: element i of the list (name unproven).
static inline void WriteElemLine(ElemList<TextElem>* elements, int i, char* text_buf, char* just, int file) {
    TextElem* elem = &elements->data[i];
    const char* default_text = LocaleUnXlator(text_buf, elem->defText);
    const char* just_names = FormatFlagNames(just, 0x40, elem->just, gJustNames);
    FilePrintf(file, "\t%5.1f %5.1f %d #%8.8X %4.2f %16.16s %s \"%s\"\r\n", elem->pos.x, elem->pos.y, elem->elemJust, elem->color,
                elem->scale, just_names, elem->name, default_text);
}

void WriteTabularTextLayout(ElemList<TextElem>* elements, int file) {
    char text_buf[0x130];
    TextElem* e;
    char just[0x40];
    int i;
    FilePrintf(file, "tabular text\r\n");
    FilePrintf(file, "\tx y elem_just color scale just name default_text\r\n");
    for (i = 0; i < elements->count; i++) {
        WriteElemLine(elements, i, text_buf, just, file);
    }
    FilePrintf(file, "end\r\n");
}

void WriteArtElementTable(ElemList<ArtElem>* elements, int file) {
    int i;
    FilePrintf(file, "tabular art\r\n");
    FilePrintf(file, "\tx y wid hit u0 v0 u1 v1 elem_just name\r\n");
    for (i = 0; i < elements->count; i++) {
        ArtElem* elem = &elements->data[i];
        FilePrintf(file, "\t%5.1f %5.1f %5.1f %5.1f %f %f %f %f %d %s\r\n", elem->pos.x, elem->pos.y, elem->w, elem->h, elem->u0, elem->v0,
                    elem->u1, elem->v1, elem->elemJust, elem->name);
    }
    FilePrintf(file, "end\r\n");
}

void WriteGartTable(ElemList<GartElem>* elements, int file) {
    int i;
    FilePrintf(file, "tabular gart\r\n");
    FilePrintf(file, "\tx y wid hit color elem_just name\r\n");
    for (i = 0; i < elements->count; i++) {
        GartElem* elem = &elements->data[i];
        FilePrintf(file, "\t%5.1f %5.1f %5.1f %5.1f #%8.8X %d %s\r\n", elem->pos.x, elem->pos.y, elem->w, elem->h, elem->color,
                    elem->elemJust, elem->name);
    }
    FilePrintf(file, "end\r\n");
}

void WriteGartSetTable(ElemList<GartSet>* elements, int file) {
    int i;
    FilePrintf(file, "tabular gart_set\r\n");
    FilePrintf(file, "\tresource_name name\r\n");
    for (i = 0; i < elements->count; i++) {
        GartSet* gart_set = &elements->data[i];
        FilePrintf(file, "\t%s %s\r\n", gart_set->resource, gart_set->name);
    }
    FilePrintf(file, "end\r\n");
}

f32 RemapRange(f32 a, f32 b, f32 c, f32 d, f32 x) {
    return Lerp(c, d, InvLerp(a, b, x));
}

ValPoint ScreenToLayoutPoint(const IPoint* screen_point) {
    ValPoint r;
    f32 x = RemapRange(0.0f, GetViewportWidth(), 0.0f, 640.0f, screen_point->x);
    f32 top = GetViewportHeight() / 2 - 0.75f * GetViewportWidth() / 2.0f;
    f32 y = RemapRange(top, top + 0.75f * GetViewportWidth(), 0.0f, 480.0f, screen_point->y);
    r.x = x;
    r.y = y;
    return r;
}

void SetRectPosition(Rect* r, int handle_index) {
    f32 s = 10.0f;
    r->x = s * handle_index;
    r->y = 0.0f;
    r->h = s;
    r->w = s;
}

void DrawTextElement(const TextElem* text_elem, const char* text) {
    f32 y = OverlayToScreenY(text_elem->pos.y);
    DrawFormattedString(text_elem->scale, OverlayToScreenX(text_elem->pos.x, text_elem->elemJust), y, text_elem->color, text_elem->just, text);
}

void DrawColoredTextElem(const TextElem* text_elem, const char* text) {
    f32 y = OverlayToScreenY(text_elem->pos.y);
    DrawFormattedColoredText(text_elem->scale, OverlayToScreenX(text_elem->pos.x, text_elem->elemJust), y, text_elem->color, text_elem->just, text);
}


static inline const char* LayoutTextFormat() { return "%s"; }

void DrawTextElemString(const TextElem* text_elem, const char* text) {
    f32 y = OverlayToScreenY(text_elem->pos.y);
    DrawFormattedTextElement(text_elem->scale, OverlayToScreenX(text_elem->pos.x, text_elem->elemJust), y, text_elem->color, text_elem->just, LayoutTextFormat(), text);
}

void DrawGartElemPart(const GartElem* elem, gArtSet* art, int part) {
    f32 y;
    f32 w;
    w = ScaleOverlayWidth(elem->w, elem->elemJust);
    y = OverlayToScreenY(elem->pos.y);
    DrawArtPictureRect(art, OverlayToScreenX(elem->pos.x, elem->elemJust), y, 0.0f, w, elem->h, part, elem->color);
}

}  // extern "C"

extern "C" {
int PollQueuedEvent(void* ev);               // next mouse event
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
    virtual void Drag(const V2* drag_delta, void* target) {
        ElemBase* elem = (ElemBase*)target;
        elem->pos.x += drag_delta->x;
        elem->pos.y += drag_delta->y;
    }
    virtual const char* Label(void) { return kLayoutMove; }
};

class ResizeHandler : public EditHandler {
public:
    virtual u32 Color(void) { return 0xFF0000FF; }
    virtual void Drag(const V2* drag_delta, void* target) {
        ArtElem* art_elem = (ArtElem*)target;
        art_elem->pos.x += drag_delta->x;
        art_elem->pos.y += drag_delta->y;
        art_elem->w -= drag_delta->x;
        art_elem->h -= drag_delta->y;
    }
    virtual const char* Label(void) { return kLayoutResize; }
};

class ScaleHandler : public EditHandler {
public:
    virtual u32 Color(void) { return 0xFFC0D9D9; }
    virtual void Drag(const V2* drag_delta, void* target) {
        TextElem* text_elem = (TextElem*)target;
        f32 scale = text_elem->scale + 0.01f * drag_delta->x;
        scale = 5.0f < scale ? 5.0f : scale;
        text_elem->scale = scale > 0.05f ? scale : 0.05f;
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
    virtual void Drag(const V2* drag_delta, void* target) {
        u8* channel = (u8*)&((T*)target)->color + idx;
        f32 dx = drag_delta->x;
        f32 v = dx + *channel;
        v = 255.0f < v ? 255.0f : v;
        *channel = v > 0.0f ? v : 0.0f;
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
    void Set(int handle_index) { SetRectPosition(&r, handle_index); }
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
    s32 Count(void) const { return a.count; }
    ArrayRef<T> a;  // offset 0x0
    T storage[N];   // offset 0xC
};

struct EditContext {
    EditContext(DynArray<EditRect>* r) {
        hover = 0;
        active = 0;
        rects = r;
    }
    EditRect* HitTest(const ValPoint& point) {
        ElemBase none;
        int i;
        none.pos.x = 0.0f;
        none.pos.y = 0.0f;
        FixedList<EditRect*, 10> hits;
        for (i = 0; i < rects->a.count; i++) {
            EditRect* edit_rect = rects->At(i);
            if (edit_rect->handler) {
                const ElemBase* target_elem = edit_rect->target ? (const ElemBase*)edit_rect->target : &none;
                if (point.x >= edit_rect->r.x + target_elem->pos.x && point.x < edit_rect->r.x + target_elem->pos.x + edit_rect->r.w && point.y >= edit_rect->r.y + target_elem->pos.y &&
                    point.y < edit_rect->r.y + target_elem->pos.y + edit_rect->r.h) {
                    hits.Push(edit_rect);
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

extern "C" void copy_overlay_layout_name(char* dest, const char* src, int capacity, int pad);

extern FixedList<Layout*, 40> gEditorLayouts;

extern "C" void AddEditorLayout(Layout* layout);
extern "C" void RemoveLayoutFromContainer(Layout* layout);
extern "C" Layout* CheckOverlayLayout(Layout* layout);

template <typename T>
DynArray<T>* LoadElems(ValueTable* table, const char* name) {
    int n = CountNamedChildren(table, name);
    DynArray<T>* a = new ("overlay_dsa") DynArray<T>(n);
    int i;
    ValueNode* node;
    for (i = 0;; i++) {
        node = table->GetChild(i);
        if (!node) {
            break;
        }
        if (!strcasecmp(node->GetName(), name)) {
            a->Add()->Read(node);
        }
    }
    return a;
}

namespace { class Layout; }
static inline void LoadLayout(Layout* layout);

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
        copy_overlay_layout_name(this->name, name, 0x20, 0);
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
        GartSet* gart_set = FindIn(name, sets);
        return gart_set ? gart_set->handle : 0;
    }
    virtual void Save(void) {
        int file;
        char* base;
        strcpy(strrchr(name, '.'), kLayoutExtension);
        base = name;
        if (strchr(base, '/')) {
            base = strchr(base, '/') + 1;
        }
        file = CreateFileFromName(base);
        if (file != -1) {
            FilePrintf(file, "table info\r\n\tversion\t%d\r\nend\r\n", 1);
            WriteArtElementTable((ElemList<ArtElem>*)arts, file);
            WriteTabularTextLayout((ElemList<TextElem>*)texts, file);
            WriteGartTable((ElemList<GartElem>*)garts, file);
            WriteGartSetTable((ElemList<GartSet>*)sets, file);
            FilePrintf(file, "end\r\n");
            FileClose(&file);
        }
    }
    static void DrawInfo(const BoxElem* elem) {
        QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y - 15.0f), 100.0f, 15.0f, 0x40000000);
        DrawFormattedString(0.6f, OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y - 15.0f), -1, 9, "%.0f, %.0f (%.0f, %.0f)",
                    elem->pos.x, elem->pos.y, elem->w, elem->h);
    }
    virtual void ToggleEdit(void) { editing = !editing; }
    virtual int IsEditing(void) { return editing; }
    // PROVISIONAL: original ownership/name of the complete Gart drawing operation.
    inline void DrawGartEditor(void) {
        u32 col;
        EditContext* edit_context;
        int i;
        GartElem* elem;
        int other;
        for (i = 0; i < garts->a.count; i++) {
            elem = &garts->a.data[i];
            edit_context = ctx;
            other = !edit_context->hover || elem != edit_context->hover->target;
            if (other) {
                col = (elem->color & 0xFFFFFF) | 0x70000000;
            } else {
                col = 0xC0FFFFFF;
            }
            QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y), elem->w, elem->h, col);
            if (edit_context->active && elem == edit_context->active->target) {
                DrawInfo(elem);
            }
        }
    }
    // PROVISIONAL: original ownership/name of complete actual Art display loop.
    inline void DrawArtEditor(void) {
        ArtElem* elem;
        EditContext* edit_context;
        int artIndex;
        u32 col;
        int other;
        for (artIndex = 0; artIndex < arts->a.count; artIndex++) {
            elem = &arts->a.data[artIndex];
            edit_context = ctx;
            other = !edit_context->hover || elem != edit_context->hover->target;
            col = other ? 0x70FFFFFF : 0xC0FFFFFF;
            QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y), elem->w, elem->h, col);
            if (edit_context->active && elem == edit_context->active->target) {
                DrawInfo(elem);
            }
        }
    }
    // PROVISIONAL: original ownership/name of complete actual rectangle display loop.
    inline void DrawRectangleEditor(void) {
        const char* label;
        EditRect* selected;
        int i;
        EditContext* edit_context;
        u32 col;
        edit_context = ctx;
        for (i = 0; i < edit_context->rects->a.count; i++) {
            selected = &edit_context->rects->a.data[i];
            if (selected->target && edit_context->active && selected->target == edit_context->active->target) {
                continue;
            }
            if (selected == edit_context->hover) {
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
                } else if (selected == edit_context->hover) {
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
        EditContext* edit_context;
        if (editing) {
            {
                MouseEvent ev;
                while (PollQueuedEvent(&ev)) {
                    edit_context = ctx;
                    ValPoint t = ScreenToLayoutPoint((IPoint*)&ev);
                    V2 drag_delta;
                    ValPoint p = t;
                    if (edit_context->active) {
                        if (ev.flags & 1) {
                            drag_delta.x = p.x - edit_context->lastX;
                            drag_delta.y = p.y - edit_context->lastY;
                            if (!(FAbs(drag_delta.x) <= __float_epsilon[0]) || !(FAbs(drag_delta.y) <= __float_epsilon[0])) {
                                edit_context->moved = 1;
                            }
                            edit_context->active->handler->Drag(&drag_delta, edit_context->active->target);
                        } else {
                            if (!edit_context->moved && ev.type == 1) {
                                edit_context->active->handler->Click();
                            }
                            edit_context->active = 0;
                        }
                    } else {
                        EditRect* top = edit_context->HitTest(p);
                        edit_context->hover = top;
                        if (top && top->handler && ev.type == 0) {
                            edit_context->active = top;
                            edit_context->moved = 0;
                        }
                    }
                    edit_context->lastX = p.x;
                    edit_context->lastY = p.y;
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

static inline void LoadLayout(Layout* layout) {
    gCenterOverlayElems = 1;
    if (layout->table->HasChild("info")) {
        gCenterOverlayElems = layout->table->FindChild("info")->GetInt("version", 1) < 1;
    }
    layout->arts = LoadElems<ArtElem>(layout->table, "art");
    layout->texts = LoadElems<TextElem>(layout->table, "text");
    layout->garts = LoadElems<GartElem>(layout->table, "gart");
    layout->sets = LoadElems<GartSet>(layout->table, "gart_set");
    layout->BuildEditRects();
}


extern "C" {

void AddEditorLayout(Layout* layout) {
    if (gEditorLayouts.CanAdd()) {
        gEditorLayouts.Push(layout);
    } else {
        DebugPrint("OVEdit: too many layouts!");
    }
}

void RemoveLayoutFromContainer(Layout* layout) {
    int i = gEditorLayouts.a.Find(layout);
    if (i >= 0) {
        gEditorLayouts.a.RemoveAt(i);
    }
}

Layout* LoadOverlayLayout(const char* name) { return CheckOverlayLayout(new ("OverlayLayout") Layout(name)); }

}  // extern "C"


extern "C" {

Layout* CheckOverlayLayout(Layout* layout) {
    if (layout && !layout->table) {
        delete layout;
        layout = 0;
    }
    return layout;
}

}  // extern "C"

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
    EditRect* edit_rect;
    int art_rect_count = arts->a.count * 2;
    int text_rect_count = texts->a.count * 3;
    int gart_rect_count = garts->a.count * 3;
    rects = new ("edit_oprects") DynArray<EditRect>(art_rect_count + text_rect_count + gart_rect_count + 1);
    ctx = new ("EditingContext") EditContext(rects);
    for (int i = 0; i < arts->a.count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &arts->a.data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &arts->a.data[i];
        edit_rect->handler = &gResizeHandler;
    }
    for (int i = 0; i < texts->a.count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &texts->a.data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &texts->a.data[i];
        edit_rect->handler = &gScaleHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(2);
        edit_rect->target = &texts->a.data[i];
        edit_rect->handler = &gTextChannelHandler;
    }
    for (int i = 0; i < garts->a.count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &garts->a.data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &garts->a.data[i];
        edit_rect->handler = &gResizeHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(2);
        edit_rect->target = &garts->a.data[i];
        edit_rect->handler = &gGartChannelHandler;
    }
    edit_rect = ctx->rects->Add();
    edit_rect->handler = &cmd;
    edit_rect->target = 0;
    edit_rect->r.x = 0.0f;
    edit_rect->r.y = 0.0f;
    edit_rect->r.w = 40.0f;
    edit_rect->r.h = 15.0f;
}

extern "C" void copy_overlay_layout_name(char* dest, const char* src, int capacity, int pad) { StrCopyN(dest, capacity, src); }

LayoutCmd::LayoutCmd(Layout* layout) { owner = layout; }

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

static inline int CountChildAt(ValueNode* node, const char* name) {
    int child_count = 0;
    int i;
    ValueNode* child;
    for (i = 0;; i++) {
        child = node->GetChildAt(i);
        if (!child) {
            break;
        }
        if (!strcasecmp(child->GetName(), name)) {
            child_count++;
        }
    }
    return child_count;
}

// One record of each command list, read from its table (helper names unproven).
static inline void ReadCmd(TextCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->text = node->GetValue("text");
}

static inline void ReadCmd(GartCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->art = node->GetValue("art");
    command->idx = node->GetIntValue("idx");
}

static inline void ReadCmd(BoxCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->art = node->GetValue("art");
    command->color = ParseColorHexValue(node, "color");
}

// The list of a node's children called `name`, one record per child.
template <class T>
static inline DynArray<T>* ReadCommandArray(ValueNode* node, const char* name) {
    int i;
    ValueNode* child;
    int command_count = CountChildAt(node, name);
    DynArray<T>* items = new ("overlaycmd_dsa") DynArray<T>(command_count);
    for (i = 0;; i++) {
        child = node->GetChildAt(i);
        if (!child) {
            break;
        }
        if (!strcasecmp(child->GetName(), name)) {
            ReadCmd(items->Add(), child);
        }
    }
    return items;
}

static inline void ReadCmds(OverlayCmd* command, ValueNode* node) {
    command->texts = ReadCommandArray<TextCmd>(node, "text_cmd");
    command->garts = ReadCommandArray<GartCmd>(node, "gart_cmd");
    command->boxes = ReadCommandArray<BoxCmd>(node, "box_cmd");
}

inline OverlayCmd::OverlayCmd(ILayout* source_layout, ValueNode* node) {
    ownsLayout = 0;
    layout = source_layout;
    texts = 0;
    garts = 0;
    boxes = 0;
    ReadCmds(this, node);
}

extern "C" OverlayCmd* CreateOverlayLayoutCmd(ILayout* layout, ValueNode* desc) { return new ("OverlayLayoutCmd") OverlayCmd(layout, desc); }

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

f32 GetTextElemWidth(const TextElem* item, const char* text) {
    if (item) {
        if ((u8)*text == 1) {
            text++;
        }
        return CalculateDashTextWidth(text, item->scale);
    }
    return 0.0f;
}

void DrawTextElementf(TextElem* item, const char* fmt, ...) {
    if (item) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElement(item, buf);
    }
}

void DrawColoredTextElementf(TextElem* text_elem, const char* fmt, ...) {
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawColoredTextElem(text_elem, buf);
    }
}

void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...) {
    TextElem* text_elem = layout->Find(name);
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElement(text_elem, buf);
    }
}

void PrintTextElem(TextElem* item, const char* fmt, ...) {
    if (item) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElemString(item, buf);
    }
}

void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...) {
    TextElem* text_elem = layout->Find(name);
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x200) {
            GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElemString(text_elem, buf);
    }
}

void DrawTextElemDefault(TextElem* item) {
    if (item) {
        DrawTextElement(item, item->defText);
    }
}

void DrawArtElem(const ArtElem* art, u32 color, s32 tex) {
    if (art) {
        BeginTexturedDrawWorld(tex);
        if (BeginStripDraw(4)) {
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust), OverlayToScreenY(art->pos.y), 0.0f, art->u0, art->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust) + ScaleOverlayWidth(art->w, art->elemJust), OverlayToScreenY(art->pos.y), 0.0f, art->u1, art->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust), OverlayToScreenY(art->pos.y + art->h), 0.0f, art->u0, art->v1, color, 1);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust) + ScaleOverlayWidth(art->w, art->elemJust), OverlayToScreenY(art->pos.y + art->h), 0.0f, art->u1, art->v1, color, 1);
            EndStripDraw();
        }
        EndTexturedDraw();
    }
}

void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part) {
    GartElem* b = layout->FindBox(box);
    gArtSet* art = layout->FindSet(set);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

void DrawLayoutArt(ILayout* layout, const char* box, gArtSet* art, int part) {
    GartElem* b = layout->FindBox(box);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int part) {
    gArtSet* art = layout->FindSet(set);
    if (item && art) {
        DrawGartElemPart(item, art, part);
    }
}


static inline V2 MakeLayoutPoint(f32 x, f32 y) {
    V2 p = {x, y};
    return p;
}

static inline V2 LayLerpV2(const V2& a, const V2& b, f32 t) { /* Helper name unproven */
    return MakeLayoutPoint(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

void InterpolateTextElement(TextElem* out, const TextElem* from, const TextElem* to, f32 t);
void InterpolateArtElement(ArtElem* out, const ArtElem* from, const ArtElem* to, f32 t);

void DrawBlendedTextElement(const TextElem* orig, const TextElem* item, const char* fmt, f32 t, ...) {
    va_list args;
    char buf[0x200];
    TextElem blended_elem;
    va_start(args, t);
    vsprintf(buf, fmt, args);
    va_end(args);
    if (strlen(buf) >= 0x200) {
        GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
    }
    InterpolateTextElement(&blended_elem, orig, item, t);
    DrawTextElementf(&blended_elem, LayoutTextFormat(), buf);
}

void DrawBlendedColoredTextElement(const TextElem* orig, const TextElem* item, const char* fmt, f32 t, ...) {
    va_list args;
    char buf[0x200];
    TextElem blended_elem;
    va_start(args, t);
    vsprintf(buf, fmt, args);
    va_end(args);
    if (strlen(buf) >= 0x200) {
        GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
    }
    InterpolateTextElement(&blended_elem, orig, item, t);
    DrawColoredTextElementf(&blended_elem, LayoutTextFormat(), buf);
}

void DrawLerpedArtElem(const ArtElem* from, const ArtElem* to, u32 c0, u32 c1, s32 tex, f32 t) {
    ArtElem blended_elem;
    InterpolateArtElement(&blended_elem, from, to, t);
    DrawArtElem(&blended_elem, LerpPackedColor(c0, c1, t), tex);
}

u32 LerpPackedColor(u32 a, u32 b, f32 t) {
    u8 c0 = InterpolateAndClampValue(a & 0xFF, b & 0xFF, t);
    u8 c1 = InterpolateAndClampValue((a >> 8) & 0xFF, (b >> 8) & 0xFF, t);
    u8 c2 = InterpolateAndClampValue((a >> 16) & 0xFF, (b >> 16) & 0xFF, t);
    u8 c3 = InterpolateAndClampValue(a >> 24, b >> 24, t);
    return ARGB(c3, c2, c1, c0);
}


void InterpolateTextElement(TextElem* out, const TextElem* from, const TextElem* to, f32 t) {
    V2 position = LayLerpV2(from->pos, to->pos, t);
    f32 scale = Lerp(from->scale, to->scale, t);
    *out = *from;
    out->pos = position;
    out->scale = scale;
    out->color = LerpPackedColor(from->color, to->color, t);
}

void InterpolateArtElement(ArtElem* out, const ArtElem* from, const ArtElem* to, f32 t) {
    V2 position = LayLerpV2(from->pos, to->pos, t);
    *out = *from;
    out->pos = position;
    out->u0 = Lerp(from->u0, to->u0, t);
    out->u1 = Lerp(from->u1, to->u1, t);
    out->v0 = Lerp(from->v0, to->v0, t);
    out->v1 = Lerp(from->v1, to->v1, t);
    out->w = Lerp(from->w, to->w, t);
    out->h = Lerp(from->h, to->h, t);
}

void ScaleArtElemAroundCenter(ArtElem* art_elem, f32 scale) {
    f32 cx = art_elem->pos.x + art_elem->w / 2.0f;
    f32 cy = art_elem->pos.y + art_elem->h / 2.0f;
    art_elem->w *= scale;
    art_elem->h *= scale;
    art_elem->pos.x = cx - art_elem->w / 2.0f;
    art_elem->pos.y = cy - art_elem->h / 2.0f;
}

void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1) {
    DrawArcSegment(color, segs, tex, OverlayToScreenX(x, 0), OverlayToScreenY(y), w, h, start, step, u0, v0, u1, v1);
}

void DrawGartElemBox(const GartElem* elem, u32 color) {
    f32 w = ScaleOverlayWidth(elem->w, elem->elemJust);
    DrawNiceBox(color, OverlayToScreenX(elem->pos.x, elem->elemJust), OverlayToScreenY(elem->pos.y), w, elem->h);
}

void DrawOverlayBox(const GartElem* elem, u32 color, gArtSet* art) {
    f32 w = ScaleOverlayWidth(elem->w, elem->elemJust);
    DrawNineSliceBox(color, OverlayToScreenX(elem->pos.x, elem->elemJust), OverlayToScreenY(elem->pos.y), w, elem->h, art);
}

void DrawGartElemSolid(const GartElem* elem) {
    DrawOverlayQuad(elem->pos.x, elem->pos.y, elem->w, elem->h, elem->color, -1, elem->elemJust, 0.0f, 0.0f, 0.0f, 0.0f);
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

extern "C" void OvEditModeDraw(void) {}

extern "C" int OvEditModeKey(int key) { return 0; }

extern "C" void OvEditModeUpdate(void) {}

extern "C" void OvEditModeEnter(void) {}

extern "C" void OvEditModeLeave(void) {}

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

