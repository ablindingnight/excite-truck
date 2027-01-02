// Race displays, pause screens and replay prompts use layouts that position text and pictures over the game.
// A layout file gives each item a name and a place on a 640 by 480 page. The racing display uses a different
// file for two players. Replay loads a separate layout and can shift the prompts without moving the title.
// Loading returns no layout if the table is missing. Within each kind of item the first matching name wins,
// ignoring case. A label can supply default words. Drawing a picture by name needs both its rectangle
// and the named art set. Other pictures use a section of a texture supplied by the screen.
// The page starts at the top left. Drawing measures from the centre and counts upwards. On a wide screen
// some items move towards the sides. The position of an item and the alignment of its text are separate.
// Tutorial help pages can add drawings while play is paused. The game draws the page's boxes first,
// then pictures and finally text. All these pages use the same layout.
// The game also prepares editing handles when it loads a layout. Unused: the editor would let a user
// move and resize items and ask to save the layout. The controls never switch editing on.
// Talks to: racing, betarace, escape, replay, tutorial, popup, awards, dashhelper, gart, mrender, valtable.
#include "game/mem.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "game/common.h"
#include "game/eventq.h"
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
#include "game/artelem.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/dashhelper.h"
#include "game/lerpv2.h"
#include "game/strcopy.h"
#include "game/round.h"
#include "game/safedelete.h"
#include "game/layoutoffset.h"



struct FlagName {
    const char* name;
    u32 flag;
};

struct TextElem;
struct ArtElem;
struct GartElem;
struct GartSet;

// Gart set (0xC): a named art resource.
struct GartSet {
    // Starts a layout art set with no name, resource or handle.
    GartSet(void) {
        name = 0;
        resource = 0;
        handle = 0;
    }
    // Calls gArtForget only if this set holds a nonzero handle.
    ~GartSet(void) {
        if (handle) {
            gArtForget(handle);
        }
    }
    // Reads a gart_set entry's name and resource name and gets the art set handle.
    void Read(ValueNode* node) { Parse(node); }
    void Parse(ValueNode* node);
    const char* name;      // offset 0x0
    // The entry's "resource_name", loaded with gArtGet.
    const char* resource;  // offset 0x4
    gArtSet* handle;            // offset 0x8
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
// Set while a layout file loads: its positions are in centred units (no info table, or info version below 1).
u8 gLayoutFileCentered;

// Appends src onto dest within the remaining buffer capacity for
// FormatFlagNames, skipping the copy if no room remains.
static inline void StrCat(char* dest, int capacity, const char* src) {
    while (*dest) {
        capacity--;
        dest++;
    }
    if (capacity > 0) {
        SafeStrCopy(dest, src, capacity);
    }
}

// ORs the flag of each table name that occurs in the text.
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

// Writes the names of each table entry whose flag bits are all set in flags, joined by "_".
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

// Interpolates from a to b using t, rounds the result and clamps it to a byte.
u8 InterpolateAndClampValue(u32 a, u32 b, f32 t) {
    f32 f = a + t * ((f32)b - (f32)a);
    return ClampByte(Round(f));
}

// Counts the children of the table whose name matches name, ignoring case.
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

// On a 640 by 480 page, the centre is 320 units from the left and 240 from the top. Subtract 320
// from the page's horizontal position to measure rightwards from the centre. For height above the
// centre, take 240 minus the distance from the top. Apply the drawing offsets last.
// On a wide screen, shift items anchored to the left or right 106 layout units towards that side.
// For automatic placement, use the distance from the left edge before the shift. Move left below
// 140 units and right above 500. Leave the region from 140 through 500 and other fixed positions alone.
// The width option leaves explicit anchors intact but prevents automatic placement from picking a side.
// Text alignment is independent of placement. Unused: letterbox would use the same shifts.
f32 OverlayToScreenX(f32 x, int elem_just) {
    x -= 320.0f;
    if (IsWidescreen() || IsLetterbox()) {
        if (elem_just == 0) {
            if (x < kLayoutLeftLimit) {
                elem_just = 2;
            } else if (x > 180.0f) {
                elem_just = 1;
            } else {
                elem_just = 3;
            }
        }
        switch (elem_just & ~0x20) {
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


// Divide the width by the widescreen scale when requested. The crash flash sets its own width
// before drawing a solid rectangle, so this calculation does not widen the flash a second time.
f32 ScaleOverlayWidth(f32 width, u32 elem_just) {
    if (elem_just & 0x20) {
        width /= gWidescreenScale;
    }
    return width;
}

// Subtracts layout Y from 240 and adds the current vertical drawing offset.
f32 OverlayToScreenY(f32 y) { return 240.0f - y + gOverlayOffsetY; }

// Unused: would add 320 layout units to convert an old horizontal position measured from the centre.
f32 CenteredToLayoutX(f32 x) { return x + 320.0f; }

// Unused: would subtract an old upward position from 240 to count down from the top of the page.
f32 CenteredToLayoutY(f32 y) { return 240.0f - y; }

// Reads the key's value as a number, or as "a/b" a fraction.
f32 ParseFraction(ValueNode* node, const char* key) {
    const char* text = node->GetValue(key);
    if (strchr(text, '/')) {
        f64 denominator = atof(strchr(text, '/') + 1);
        return atof(text) / denominator;
    }
    return atof(text);
}

// Read the name, position and horizontal placement. Unused: for a file without an information
// section or with a version below one, the game would convert positions measured from the centre
// to distances from the top left.
void ParseElementPosition(ElemBase* elem, ValueNode* node) {
    elem->name = node->GetValue("name");
    elem->pos.x = node->GetFloat("x");
    elem->pos.y = node->GetFloat("y");
    if (gLayoutFileCentered) {
        elem->pos.x = CenteredToLayoutX(elem->pos.x);
        elem->pos.y = CenteredToLayoutY(elem->pos.y);
    }
    elem->elemJust = node->GetInt("elem_just", 0);
}

// Reads an art element's position, size (wid, hit) and texture coordinates (u0, u1, v0, v1; fractions allowed).
void ArtElem::LoadElementDimensions(ValueNode* node) {
    ParseElementPosition(this, node);
    w = node->GetFloat("wid");
    h = node->GetFloat("hit");
    u0 = ParseFraction(node, "u0");
    u1 = ParseFraction(node, "u1");
    v0 = ParseFraction(node, "v0");
    v1 = ParseFraction(node, "v1");
}

// Reads a "#" hex number (written with 8 digits, so alpha included) as the color, or 0xFFFFFFFF when it does not parse.
u32 ParseColorHexValue(ValueNode* node, const char* key) {
    u32 color;
    if (sscanf(node->GetValue(key), "#%x", &color) != 1) {
        color = 0xFFFFFFFF;
    }
    return color;
}

// Reads a gart element's position, size and color.
void GartElem::Parse(ValueNode* node) {
    ParseElementPosition(this, node);
    w = node->GetFloat("wid");
    h = node->GetFloat("hit");
    color = ParseColorHexValue(node, "color");
}

// Reads a text element's position, justification, scale, color and default text.
void TextElem::Parse(ValueNode* node) {
    ParseElementPosition(this, node);
    just = ParseFlagNames(node->GetValue("just"), gJustNames);
    scale = node->GetFloat("scale");
    color = ParseColorHexValue(node, "color");
    defText = node->GetString("default_text", "XXX BADTEXT XXX");
}

// Reads the set's name and resource name and loads the art.
void GartSet::Parse(ValueNode* node) {
    name = node->GetValue("name");
    resource = node->GetValue("resource_name");
    handle = gArtGet(resource);
}

// Unused: would prepare a row of text settings. Converting the default words back to a language key
// would stop the game before the row could be written.
static inline void WriteElemLine(SimpleArray<TextElem>* elements, int i, char* text_buf, char* just, int file) {
    TextElem* elem = &elements->data[i];
    const char* default_text = LocaleUnXlator(text_buf, elem->defText);
    const char* just_names = FormatFlagNames(just, 0x40, elem->just, gJustNames);
    FilePrintf(file, "\t%5.1f %5.1f %d #%8.8X %4.2f %16.16s %s \"%s\"\r\n", elem->pos.x, elem->pos.y, elem->elemJust,
               elem->color, elem->scale, just_names, elem->name, default_text);
}

// Unused: would start a table of text settings and try to write one row per label.
void WriteTabularTextLayout(SimpleArray<TextElem>* elements, int file) {
    char text_buf[0x130];
    char just[0x40];
    int i;
    FilePrintf(file, "tabular text\r\n");
    FilePrintf(file, "\tx y elem_just color scale just name default_text\r\n");
    for (i = 0; i < elements->count; i++) {
        WriteElemLine(elements, i, text_buf, just, file);
    }
    FilePrintf(file, "end\r\n");
}

// Unused: would write each picture's position, size, texture coordinates, placement and name.
void WriteArtElementTable(SimpleArray<ArtElem>* elements, int file) {
    int i;
    FilePrintf(file, "tabular art\r\n");
    FilePrintf(file, "\tx y wid hit u0 v0 u1 v1 elem_just name\r\n");
    for (i = 0; i < elements->count; i++) {
        ArtElem* elem = &elements->data[i];
        FilePrintf(file, "\t%5.1f %5.1f %5.1f %5.1f %f %f %f %f %d %s\r\n", elem->pos.x, elem->pos.y, elem->w, elem->h,
                   elem->u0, elem->v0, elem->u1, elem->v1, elem->elemJust, elem->name);
    }
    FilePrintf(file, "end\r\n");
}

// Unused: would write the position, size, colour, placement and name of each picture box.
void WriteGartTable(SimpleArray<GartElem>* elements, int file) {
    int i;
    FilePrintf(file, "tabular gart\r\n");
    FilePrintf(file, "\tx y wid hit color elem_just name\r\n");
    for (i = 0; i < elements->count; i++) {
        GartElem* elem = &elements->data[i];
        FilePrintf(file, "\t%5.1f %5.1f %5.1f %5.1f #%8.8X %d %s\r\n", elem->pos.x, elem->pos.y, elem->w, elem->h,
                   elem->color, elem->elemJust, elem->name);
    }
    FilePrintf(file, "end\r\n");
}

// Unused: would list the resource file and layout name for each art set.
void WriteGartSetTable(SimpleArray<GartSet>* elements, int file) {
    int i;
    FilePrintf(file, "tabular gart_set\r\n");
    FilePrintf(file, "\tresource_name name\r\n");
    for (i = 0; i < elements->count; i++) {
        GartSet* gart_set = &elements->data[i];
        FilePrintf(file, "\t%s %s\r\n", gart_set->resource, gart_set->name);
    }
    FilePrintf(file, "end\r\n");
}

// Unused overlay editor helper. Maps a to c and b to d without clamping or checking for a zero input span.
f32 RemapRange(f32 a, f32 b, f32 c, f32 d, f32 x) {
    return Lerp(c, d, InvLerp(a, b, x));
}

// Unused: would map the pointer to the 640 by 480 page using a vertically centred 4:3 area as wide
// as the view. Points outside that area would stay outside the page.
ValPoint ScreenToLayoutPoint(const CursorState* screen_point) {
    f32 x = RemapRange(0.0f, GetViewportWidth(), 0.0f, 640.0f, screen_point->x);
    f32 top = GetViewportHeight() / 2 - 0.75f * GetViewportWidth() / 2.0f;
    f32 y = RemapRange(top, top + 0.75f * GetViewportWidth(), 0.0f, 480.0f, screen_point->y);
    ValPoint r;
    r.x = x;
    r.y = y;
    return r;
}

// Places a 10 by 10 handle rectangle at x = 10 * the handle number.
void SetRectPosition(Rect* r, int handle_index) {
    f32 s = 10.0f;
    r->x = s * handle_index;
    r->y = 0.0f;
    r->h = s;
    r->w = s;
}

// Draws the text at the element's position, scale, color and justification. The text is used as the printf
// format, so a % in it is read; only DrawDigitText passes "%s".
void TextElem::DrawElement(const char* text) const {
    f32 y = OverlayToScreenY(pos.y);
    DrawFormattedString(scale, color, just, OverlayToScreenX(pos.x,
                        elemJust), y, text);
}

// Draws the text at the element's position, color and justification in the big text font, at once and at the element's
// scale (DrawElement queues it at 11/15 of the scale). The text is used as the printf format, as in DrawElement.
void TextElem::DrawBigText(const char* text) const {
    f32 y = OverlayToScreenY(pos.y);
    DrawFormattedColoredText(scale, color, just, OverlayToScreenX(pos.x,
                             elemJust), y, text);
}

// Draws the text at the element's position in the digit font, at the element's scale; nothing without that font.
void TextElem::DrawDigitText(const char* text) const {
    f32 y = OverlayToScreenY(pos.y);
    DrawFormattedTextElement(scale, color, just, OverlayToScreenX(pos.x,
                             elemJust), y, "%s", text);
}

// Draws the art part at screen coordinates with adjusted width, original height and the element's color.
void DrawGartElemPart(const GartElem* elem, gArtSet* art, int part) {
    DrawArtPictureRect(art, OverlayToScreenX(elem->pos.x, elem->elemJust), OverlayToScreenY(elem->pos.y), 0.0f,
                       ScaleOverlayWidth(elem->w, elem->elemJust), elem->h, part, elem->color);
}



namespace { class Layout; }

// Something the overlay editor can drag, click and label.
class EditHandler {
public:
    // Unused editor drag default. Dragging the Save control would leave the layout unchanged.
    virtual void Drag(const V2* d, ElemBase* target) {}
    // Unused editor hover default. Supplies opaque white for move, resize and scale handles.
    virtual u32 HoverColor(void) { return 0xFFFFFFFF; }
    // Unused default handle color. All installed layout editor handlers override this gray value.
    virtual u32 Color(void) { return 0xFF808080; }
    // Unused editor click default. A click without a drag would do nothing on move, resize or scale handles.
    virtual void Click(void) {}
    // Unused default label. Returns null to skip text, but all installed editor handlers supply labels.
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

class SaveButton : public EditHandler {
public:
    SaveButton(Layout* layout);
    virtual void Click(void);
    // Unused editor label for the Save control. Its rectangle has no element target.
    virtual const char* Label(void) { return kLayoutSave; }
    // Unused editor color for the Save control when the cursor is away. Returns 0x40000000.
    virtual u32 Color(void) { return 0x40000000; }
    // Unused editor hover color for the Save control. Returns 0xC0C0C0C0.
    virtual u32 HoverColor(void) { return 0xC0C0C0C0; }
    Layout* owner;  // offset 0x4
};

// Edit handlers: what dragging a layout element's edit rect does.
class MoveHandler : public EditHandler {
public:
    // Unused editor color for the move handle on art, text and gart elements. Returns 0xFF00FF00.
    virtual u32 Color(void) { return 0xFF00FF00; }
    // Unused layout editor drag. Adds the delta to the target element's x and y coordinates.
    virtual void Drag(const V2* drag_delta, ElemBase* target) {
        target->pos.x += drag_delta->x;
        target->pos.y += drag_delta->y;
    }
    // Unused editor label for the handle that moves an element in X and Y.
    virtual const char* Label(void) { return kLayoutMove; }
};

class ResizeHandler : public EditHandler {
public:
    // Unused editor color for the resize handle on art and gart elements. Returns 0xFF0000FF.
    virtual u32 Color(void) { return 0xFF0000FF; }
    // Unused: dragging the upper left corner would move it while keeping the lower right corner in place.
    virtual void Drag(const V2* drag_delta, ElemBase* target) {
        ArtElem* art_elem = (ArtElem*)target;
        art_elem->pos.x += drag_delta->x;
        art_elem->pos.y += drag_delta->y;
        art_elem->w -= drag_delta->x;
        art_elem->h -= drag_delta->y;
    }
    // Unused editor label for the handle that moves an art corner and adjusts width and height.
    virtual const char* Label(void) { return kLayoutResize; }
};

class ScaleHandler : public EditHandler {
public:
    // Unused editor color for the text scale handle. Returns 0xFFC0D9D9.
    virtual u32 Color(void) { return 0xFFC0D9D9; }
    // Unused: dragging right would add 0.01 to the text scale per layout unit. The limits are 0.05 and 5.
    virtual void Drag(const V2* drag_delta, ElemBase* target) {
        TextElem* text_elem = (TextElem*)target;
        f32 scale = text_elem->scale + 0.01f * drag_delta->x;
        scale = MinF(5.0f, scale);
        text_elem->scale = MaxF(scale, 0.05f);
    }
    // Unused editor label for the handle that changes text scale with horizontal movement.
    virtual const char* Label(void) { return kLayoutScale; }
};

// Unused: a click would advance to the next colour label. On Wii, dragging under Blue would change
// opacity, Green would change red, Red would change green and Alpha would change blue.
// Text labels share one selection and picture boxes share another.
template <typename T>
class ChannelHandler : public EditHandler {
public:
    // Starts each shared channel handler at index zero, labeled Blue in the unused layout editor.
    ChannelHandler(void) { idx = 0; }
    // Unused editor click. Cycles the channel index through the labels Blue, Green, Red and Alpha.
    virtual void Click(void) { idx = (idx + 1) % 4; }
    // Returns the unused editor's channel color by index in blue, green, red, black order.
    virtual u32 Color(void) {
        u32 colors[4] = {0xFF0000FF, 0xFF00FF00, 0xFFFF0000, 0xFF000000};
        return colors[idx];
    }
    // Unused editor hover color. Clears the high bit of each of the three low bytes of the channel color.
    virtual u32 HoverColor(void) { return Color() & 0xFF7F7F7F; }
    // Unused: each unit dragged right would add one to the selected colour or opacity level.
    // Dragging left would subtract one per unit. The level would stay between 0 and 255.
    virtual void Drag(const V2* drag_delta, ElemBase* target) {
        u8* channel = (u8*)&((T*)target)->color + idx;
        f32 dx = drag_delta->x;
        f32 v = dx + *channel;
        v = MinF(255.0f, v);
        *channel = MaxF(v, 0.0f);
    }
    // Returns the unused editor's channel label by index in Blue, Green, Red, Alpha order.
    virtual const char* Label(void) {
        const char* names[4] = {kLayoutBlue, kLayoutGreen, kLayoutRed, kLayoutAlpha};
        return names[idx];
    }
    // Byte of the element's colour that Drag changes; 0 is alpha (see above).
    s32 idx;  // offset 0x4
};

struct EditRect {
    Rect r;                // offset 0x0
    // The element the rectangle moves with; 0 for one fixed on screen.
    ElemBase* target;      // offset 0x10
    EditHandler* handler;  // offset 0x14
    // Places a 10 by 10 edit handle at X equal to ten times its index and Y zero when loading a layout.
    void Set(int handle_index) { SetRectPosition(&r, handle_index); }
};

struct EditContext {
    // Keeps the supplied rectangle array and starts with no hovered or active rectangle.
    EditContext(DynamicSimpleArray<EditRect>* r) {
        hover = 0;
        active = 0;
        rects = r;
    }
    // Unused: would return the first handle under the pointer in list order. The top and left edges count.
    // Positions are relative to the item, or to the page origin for Save.
    EditRect* HitTest(const ValPoint& point) {
        ElemBase none;
        int i;
        none.pos.x = 0.0f;
        none.pos.y = 0.0f;
        FixedSimpleArray<EditRect*, 10> hits;
        for (i = 0; i < rects->count; i++) {
            EditRect* edit_rect = rects->At(i);
            if (edit_rect->handler) {
                const ElemBase* target_elem = edit_rect->target ? edit_rect->target : &none;
                if (point.x >= edit_rect->r.x + target_elem->pos.x &&
                    point.x < edit_rect->r.x + target_elem->pos.x + edit_rect->r.w &&
                    point.y >= edit_rect->r.y + target_elem->pos.y &&
                    point.y < edit_rect->r.y + target_elem->pos.y + edit_rect->r.h) {
                    hits.Push(edit_rect);
                }
            }
        }
        if (hits.count >= 1) {
            return hits[0];
        }
        return 0;
    }
    EditRect* active;           // offset 0x0
    EditRect* hover;            // offset 0x4
    // Set once a press drags; a release without it is a click.
    u8 moved;                   // offset 0x8
    DynamicSimpleArray<EditRect>* rects;  // offset 0xC
    f32 lastX;                  // offset 0x10
    f32 lastY;                  // offset 0x14
};

void copy_overlay_layout_name(char* dest, const char* src, int capacity, int pad);

extern FixedSimpleArray<Layout*, 40> gEditorLayouts;

Layout* CheckOverlayLayout(Layout* layout);

// Makes an array of T (allocated as "overlay_dsa") with room for each child of the table called name, and Reads each
// such child into a new element, in order.
template <typename T>
DynamicSimpleArray<T>* LoadElems(ValueTable* table, const char* name) {
    int n = CountNamedChildren(table, name);
    DynamicSimpleArray<T>* a = new ("overlay_dsa") DynamicSimpleArray<T>(n);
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

// Find the first layout entry with the requested name, ignoring case. Give the caller no entry if none matches.
template <typename T>
T* FindIn(const char* name, DynamicSimpleArray<T>* a) {
    int i;
    for (i = 0; i < a->count; i++) {
        if (!strcasecmp(a->data[i].name, name)) {
            return &a->data[i];
        }
    }
    return 0;
}




namespace {
class Layout : public ILayout {
public:
    // Load the layout table and, on success, its text, pictures, art sets and editing handles.
    // Even a failed load tries to join the editor list before the game discards the empty layout.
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
            gLayoutFileCentered = 1;
            if (table->HasChild("info")) {
                gLayoutFileCentered = table->FindChild("info")->GetInt("version", 1) < 1;
            }
            arts = LoadElems<ArtElem>(table, "art");
            texts = LoadElems<TextElem>(table, "text");
            garts = LoadElems<GartElem>(table, "gart");
            sets = LoadElems<GartSet>(table, "gart_set");
            BuildEditRects();
        }
        AddEditor();
    }
    virtual ~Layout(void);
    // Returns the first text element whose name matches without regard to case, or null if absent.
    virtual TextElem* Find(const char* name) { return FindIn(name, texts); }
    // Looks up an art element by name without regard to case. The first match wins and a miss returns null.
    virtual ArtElem* FindArt(const char* name) { return FindIn(name, arts); }
    // Returns the first case-insensitive match in the gart element list, or null on a miss.
    virtual GartElem* FindGart(const char* name) { return FindIn(name, garts); }
    // Returns the first matching art set handle by name, ignoring case, or null if no set matches.
    virtual gArtSet* FindSet(const char* name) {
        GartSet* gart_set = FindIn(name, sets);
        return gart_set ? gart_set->handle : 0;
    }
    // Unused: would change the layout's extension to .txt and try to create a file. The game cannot
    // create a file at that location, so saving would stop before converting any text.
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
            WriteArtElementTable(arts, file);
            WriteTabularTextLayout(texts, file);
            WriteGartTable(garts, file);
            WriteGartSetTable(sets, file);
            FilePrintf(file, "end\r\n");
            FileClose(&file);
        }
    }
    // Queues X, Y, width and height above the box with no decimals. The 100 by 15 background needs queue space.
    static void DrawInfo(const BoxElem* elem) {
        QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y - 15.0f), 100.0f, 15.0f,
                              0x40000000);
        DrawFormattedString(0.6f, -1, 9, OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y - 15.0f),
                            "%.0f, %.0f (%.0f, %.0f)", elem->pos.x, elem->pos.y, elem->w, elem->h);
    }
    // Unused: would switch editing on or off for this layout, keeping the same active handle
    // and leaving the layout unchanged.
    virtual void ToggleEdit(void) { editing = !editing; }
    // Unused terrain dashboard query. A clear edit flag lets the dashboard poll its own cursor.
    virtual int IsEditing(void) { return editing; }
    // Unused: would show picture boxes in their own colours at 112 out of 255 opacity.
    // Pointing at a box's handle would turn that box white at 192 out of 255 opacity.
    // Editing a box would show its position and size.
    inline void DrawGartEditor(void) {
        u32 col;
        EditContext* edit_context;
        int i;
        GartElem* elem;
        int other;
        for (i = 0; i < garts->count; i++) {
            elem = &garts->data[i];
            edit_context = ctx;
            other = !edit_context->hover || elem != edit_context->hover->target;
            if (other) {
                col = (elem->color & 0xFFFFFF) | 0x70000000;
            } else {
                col = 0xC0FFFFFF;
            }
            QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y), elem->w, elem->h,
                                  col);
            if (edit_context->active && elem == edit_context->active->target) {
                DrawInfo(elem);
            }
        }
    }
    // Unused: would mark texture areas with white rectangles. Pointing at a handle would make
    // its rectangle more opaque. Editing an area would show its position and size.
    inline void DrawArtEditor(void) {
        ArtElem* elem;
        EditContext* edit_context;
        int artIndex;
        u32 col;
        int other;
        for (artIndex = 0; artIndex < arts->count; artIndex++) {
            elem = &arts->data[artIndex];
            edit_context = ctx;
            other = !edit_context->hover || elem != edit_context->hover->target;
            col = other ? 0x70FFFFFF : 0xC0FFFFFF;
            QueueColoredRectangle(OverlayToScreenX(elem->pos.x, 4), OverlayToScreenY(elem->pos.y), elem->w, elem->h,
                                  col);
            if (edit_context->active && elem == edit_context->active->target) {
                DrawInfo(elem);
            }
        }
    }
    // Unused: would draw handles except those on the item being edited. Pointing to a handle would
    // show its label and the item's name. The Save label would remain visible.
    inline void DrawRectangleEditor(void) {
        const char* label;
        EditRect* edit_rect;
        int i;
        EditContext* edit_context;
        u32 col;
        edit_context = ctx;
        for (i = 0; i < edit_context->rects->count; i++) {
            edit_rect = &edit_context->rects->data[i];
            if (edit_rect->target && edit_context->active && edit_rect->target == edit_context->active->target) {
                continue;
            }
            if (edit_rect == edit_context->hover) {
                col = edit_rect->handler->HoverColor();
            } else {
                col = edit_rect->handler->Color();
            }
            if (edit_rect->target) {
                QueueColoredRectangle(OverlayToScreenX(edit_rect->target->pos.x + edit_rect->r.x, 4),
                                      OverlayToScreenY(edit_rect->target->pos.y + edit_rect->r.y), edit_rect->r.w,
                                      edit_rect->r.h, col);
            } else {
                QueueColoredRectangle(OverlayToScreenX(edit_rect->r.x, 4), OverlayToScreenY(edit_rect->r.y),
                                      edit_rect->r.w, edit_rect->r.h, col);
            }
            label = edit_rect->handler->Label();
            if (label) {
                if (!edit_rect->target) {
                    DrawFormattedString(0.6f, -1, 9, OverlayToScreenX(edit_rect->r.x, 4),
                                        OverlayToScreenY(edit_rect->r.y), "%s", label);
                } else if (edit_rect == edit_context->hover) {
                    DrawFormattedString(0.6f, -1, 12,
                                        OverlayToScreenX(edit_rect->r.x + edit_rect->target->pos.x, 4),
                                        OverlayToScreenY(edit_rect->r.y + edit_rect->target->pos.y - 10.0f),
                                        "%s", label);
                    QueueColoredRectangle(OverlayToScreenX(20.0f, 4), OverlayToScreenY(60.0f), 150.0f, 15.0f,
                                          0x40000000);
                    DrawFormattedString(0.6f, -1, 9, OverlayToScreenX(20.0f, 4), OverlayToScreenY(60.0f),
                                        "%s", edit_rect->target->name);
                }
            }
        }
    }
    // Runs but does nothing: the racing display and the single-player crash gauge check for editing,
    // but editing stays off. The editor would otherwise process clicks and drags and draw its tools.
    virtual void Edit(void) {
        EditContext* edit_context;
        if (editing) {
            CursorState ev;
            while (PollQueuedEvent(&ev)) {
                edit_context = ctx;
                ValPoint t = ScreenToLayoutPoint(&ev);
                V2 drag_delta;
                ValPoint p = t;
                if (edit_context->active) {
                    if (ev.flags & 1) {
                        drag_delta.x = p.x - edit_context->lastX;
                        drag_delta.y = p.y - edit_context->lastY;
                        if (!(FAbs(drag_delta.x) <= FLT_EPSILON) ||
                            !(FAbs(drag_delta.y) <= FLT_EPSILON)) {
                            edit_context->moved = 1;
                        }
                        edit_context->active->handler->Drag(&drag_delta, edit_context->active->target);
                    } else {
                        if (!edit_context->moved && ev.op == 1) {
                            edit_context->active->handler->Click();
                        }
                        edit_context->active = 0;
                    }
                } else {
                    EditRect* top = edit_context->HitTest(p);
                    edit_context->hover = top;
                    if (top && top->handler && ev.op == 0) {
                        edit_context->active = top;
                        edit_context->moved = 0;
                    }
                }
                edit_context->lastX = p.x;
                edit_context->lastY = p.y;
            }
            DrawRectangleEditor();
            DrawArtEditor();
            DrawGartEditor();
        }
    }
    void BuildEditRects(void);
    void AddEditor(void);
    void RemoveFromContainer(void);

    // Edit mode; only the terrain editor (never entered) and zone's 'e' key, unmapped, toggle it.
    bool editing;                  // offset 0x4
    // The layout's file name; Save replaces its extension.
    char name[0x23];               // offset 0x5
    // 0 when the file did not load.
    ValueTable* table;             // offset 0x28
    // The table's "art", "text" and "gart" entries.
    DynamicSimpleArray<ArtElem>* arts;       // offset 0x2C
    DynamicSimpleArray<TextElem>* texts;     // offset 0x30
    DynamicSimpleArray<GartElem>* garts;     // offset 0x34
    u8 pad38[0x4];
    // The table's "gart_set" entries.
    DynamicSimpleArray<GartSet>* sets;       // offset 0x3C
    // The editor's Save button.
    SaveButton cmd;                // offset 0x40
    // Editor handles and drag state: built with the layout, used only in edit mode.
    DynamicSimpleArray<EditRect>* rects;     // offset 0x48
    EditContext* ctx;              // offset 0x4C
};
}  // namespace


// Keep the layout on the editor list if there is room. A full list of 40 leaves the new layout unlisted.
void Layout::AddEditor(void) {
    if (gEditorLayouts.HasRoom()) {
        gEditorLayouts.Push(this);
    } else {
        DebugPrint("OVEdit: too many layouts!");
    }
}

// Remove the layout from the editor list if it was added.
void Layout::RemoveFromContainer(void) {
    int i = gEditorLayouts.Find(this);
    if (i >= 0) {
        gEditorLayouts.RemoveAt(i);
    }
}

// Builds an overlay layout and deletes it if its value table did not load, returning null on failure.
ILayout* LoadOverlayLayout(const char* name) { return CheckOverlayLayout(new ("OverlayLayout") Layout(name)); }


// Deletes the layout and gives NULL when it has no table.
Layout* CheckOverlayLayout(Layout* layout) {
    if (layout && !layout->table) {
        delete layout;
        layout = 0;
    }
    return layout;
}

// Removes it from the editor's list and frees the table, the edit context, the rects and its other arrays.
Layout::~Layout(void) {
    RemoveFromContainer();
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
FixedSimpleArray<Layout*, 40> gEditorLayouts;

// Prepare editing handles even though editing stays off. Pictures get Move and Resize, text gets Move,
// Scale and a colour selector, and picture boxes get Move, Resize and a colour selector.
// The Save button comes last and covers 40 by 15 layout units at the top left.
void Layout::BuildEditRects(void) {
    EditRect* edit_rect;
    int art_rect_count = arts->count * 2;
    int text_rect_count = texts->count * 3;
    int gart_rect_count = garts->count * 3;
    rects = new ("edit_oprects") DynamicSimpleArray<EditRect>(art_rect_count + text_rect_count + gart_rect_count + 1);
    ctx = new ("EditingContext") EditContext(rects);
    for (int i = 0; i < arts->count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &arts->data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &arts->data[i];
        edit_rect->handler = &gResizeHandler;
    }
    for (int i = 0; i < texts->count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &texts->data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &texts->data[i];
        edit_rect->handler = &gScaleHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(2);
        edit_rect->target = &texts->data[i];
        edit_rect->handler = &gTextChannelHandler;
    }
    for (int i = 0; i < garts->count; i++) {
        edit_rect = ctx->rects->Add();
        edit_rect->Set(0);
        edit_rect->target = &garts->data[i];
        edit_rect->handler = &gMoveHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(1);
        edit_rect->target = &garts->data[i];
        edit_rect->handler = &gResizeHandler;
        edit_rect = ctx->rects->Add();
        edit_rect->Set(2);
        edit_rect->target = &garts->data[i];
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

// Copies the overlay layout name with SafeStrCopy using the supplied capacity and ignores pad.
void copy_overlay_layout_name(char* dest, const char* src, int capacity, int pad) {
    SafeStrCopy(dest, src, capacity);
}

// Stores the enclosing layout for its Save button, even when the editor stays closed.
SaveButton::SaveButton(Layout* layout) { owner = layout; }

// Adds no setup before the concrete layout initializes its Save button and element arrays.
ILayout::ILayout(void) {}

// Unused: a click would ask this layout to save. The game cannot create the output file.
inline void SaveButton::Click(void) { owner->Save(); }

struct TextCmd {
    // elem is the layout element to draw at, text the string printed there.
    const char* elem;  // offset 0x0
    const char* text;  // offset 0x4
};

struct GartCmd {
    // A gart element, and part idx of the gart_set art to draw in it.
    const char* elem;  // offset 0x0
    const char* art;   // offset 0x4
    s32 idx;           // offset 0x8
};

struct BoxCmd {
    // A gart element, the gart_set art and the colour of the box drawn.
    const char* elem;  // offset 0x0
    const char* art;   // offset 0x4
    u32 color;         // offset 0x8
};

// A list of text/gart/box draw commands against a layout, read from a .val node.
namespace {
class OverlayCmd : public IOverlayCmd {
public:
    OverlayCmd(ILayout* l, ValueNode* n);
    // Free the page's lists of text, pictures and boxes. Tutorial has already released the shared layout.
    virtual ~OverlayCmd(void) {
        SafeDelete(boxes);
        SafeDelete(garts);
        SafeDelete(texts);
        if (ownsLayout) {
            SafeDelete(layout);
        }
    }
    virtual void Draw(void);

    // Always 0, so the destructor never deletes layout.
    u8 ownsLayout;              // offset 0x4
    ILayout* layout;            // offset 0x8
    // The node's "text_cmd", "gart_cmd" and "box_cmd" entries.
    DynamicSimpleArray<TextCmd>* texts;   // offset 0xC
    DynamicSimpleArray<GartCmd>* garts;   // offset 0x10
    DynamicSimpleArray<BoxCmd>* boxes;    // offset 0x14
};
}  // namespace

// Counts the children of node, reached with GetChildAt, whose name matches name, ignoring case.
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

// One record of each command list, read from its table.
static inline void ReadCmd(TextCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->text = node->GetValue("text");
}

// Reads the element name, art name and integer index from a gart_cmd node.
static inline void ReadCmd(GartCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->art = node->GetValue("art");
    command->idx = node->GetIntValue("idx");
}

// Reads the element and art names and parses the box color as hex, defaulting to 0xFFFFFFFF on a failed scan.
static inline void ReadCmd(BoxCmd* command, ValueNode* node) {
    command->elem = node->GetValue("elem");
    command->art = node->GetValue("art");
    command->color = ParseColorHexValue(node, "color");
}

// The list of a node's children called `name`, one record per child.
template <class T>
static inline DynamicSimpleArray<T>* ReadCommandArray(ValueNode* node, const char* name) {
    int i;
    ValueNode* child;
    int command_count = CountChildAt(node, name);
    DynamicSimpleArray<T>* items = new ("overlaycmd_dsa") DynamicSimpleArray<T>(command_count);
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


// Prepare a Tutorial help page's drawing instructions. Keep separate lists for text, pictures and boxes.
// Pages share the Tutorial layout, so discarding the instructions does not delete that layout.
inline OverlayCmd::OverlayCmd(ILayout* source_layout, ValueNode* node) {
    ownsLayout = 0;
    layout = source_layout;
    texts = 0;
    garts = 0;
    boxes = 0;
    texts = ReadCommandArray<TextCmd>(node, "text_cmd");
    garts = ReadCommandArray<GartCmd>(node, "gart_cmd");
    boxes = ReadCommandArray<BoxCmd>(node, "box_cmd");
}

// Creates an overlay command from the description without taking ownership of the supplied layout.
IOverlayCmd* CreateOverlayLayoutCmd(ILayout* layout, ValueNode* desc) {
    return new ("OverlayLayoutCmd") OverlayCmd(layout, desc);
}

// Stripped by the linker; only its warning string survives in .data, and gives the name. The signature is the
// stand-in's own; the real one is not known.
void OVDrawTexturedRect(void) { GamePanic("warning: OVDrawTexturedRect is not widescreen-safe"); }

// Draws a textured rectangle (tex) of size w by h at (x, y), with the given colour, justification just and corner
// texture coordinates (u0, v0) to (u1, v1), as a 4 vertex strip placed with OverlayToScreenX and OverlayToScreenY.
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

// Measure the words at the label's scale, ignoring a leading control byte with value one.
// Return zero width for a missing label.
f32 GetTextElemWidth(const TextElem* item, const char* text) {
    if (item) {
        if ((u8)*text == 1) {
            text++;
        }
        return CalculateDashTextWidth(text, item->scale);
    }
    return 0.0f;
}

// Formats into the 0x200-byte buffer, then panics when the result is 0x200 characters or longer: too late to stop
// the overrun, since vsprintf has already written past the buffer.
static inline void FormatOverlayText(char* buf, const char* fmt, va_list args) {
    vsprintf(buf, fmt, args);
    if (strlen(buf) >= 0x200) {
        GamePanic("ovedit: oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
    }
}

// Formats the text like printf and draws it with DrawElement; does nothing if item is 0. Panics when the result
// is 0x200 characters or longer.
void DrawTextElementf(TextElem* item, const char* fmt, ...) {
    if (item) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        FormatOverlayText(buf, fmt, args);
        va_end(args);
        item->DrawElement(buf);
    }
}

// Formats the text like printf and draws it with DrawBigText; does nothing if text_elem is 0. Panics when the
// result is 0x200 characters or longer.
void DrawColoredTextElementf(TextElem* text_elem, const char* fmt, ...) {
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        FormatOverlayText(buf, fmt, args);
        va_end(args);
        text_elem->DrawBigText(buf);
    }
}

// Find a label by name and draw the formatted words in its place. Skip a missing label.
// The game stops if the formatted text reaches 512 bytes. It checks the length after formatting.
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...) {
    TextElem* text_elem = layout->Find(name);
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        FormatOverlayText(buf, fmt, args);
        va_end(args);
        text_elem->DrawElement(buf);
    }
}

// Formats the text like printf and draws it with DrawDigitText (the digit font); does nothing if item is 0.
// Panics when the result is 0x200 characters or longer.
void PrintTextElem(TextElem* item, const char* fmt, ...) {
    if (item) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        FormatOverlayText(buf, fmt, args);
        va_end(args);
        item->DrawDigitText(buf);
    }
}

// Finds the text element called name in the layout and draws the printf style text with DrawDigitText (the digit
// font); does nothing if there is none. Panics when the result is 0x200 characters or longer.
void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...) {
    TextElem* text_elem = layout->Find(name);
    if (text_elem) {
        va_list args;
        char buf[0x200];
        va_start(args, fmt);
        FormatOverlayText(buf, fmt, args);
        va_end(args);
        text_elem->DrawDigitText(buf);
    }
}

// Draws the text element with its own default text if the element is present.
void DrawTextElemDefault(TextElem* item) {
    if (item) {
        item->DrawElement(item->defText);
    }
}

// If art is given, draws it as a textured rectangle (tex) with its own texture coordinates and the given colour, at its
// position and size with its justification elemJust (the width through ScaleOverlayWidth).
void DrawArtElem(const ArtElem* art, u32 color, s32 tex) {
    if (art) {
        BeginTexturedDrawWorld(tex);
        if (BeginStripDraw(4)) {
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust), OverlayToScreenY(art->pos.y), 0.0f, art->u0,
                               art->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust) + ScaleOverlayWidth(art->w, art->elemJust),
                               OverlayToScreenY(art->pos.y), 0.0f, art->u1, art->v0, color, 0);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust), OverlayToScreenY(art->pos.y + art->h), 0.0f,
                               art->u0, art->v1, color, 1);
            AddStripDrawVertex(OverlayToScreenX(art->pos.x, art->elemJust) + ScaleOverlayWidth(art->w, art->elemJust),
                               OverlayToScreenY(art->pos.y + art->h), 0.0f, art->u1, art->v1, color, 1);
            EndStripDraw();
        }
        EndTexturedDraw();
    }
}

// With both the named Gart element and art handle, the draw request passes the part
// to DrawArtPictureRect, which skips a missing picture.
void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part) {
    GartElem* b = layout->FindGart(box);
    gArtSet* art = layout->FindSet(set);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

// Looks up the named Gart element and draws the supplied art part only if both the element and art are present.
void DrawLayoutArt(ILayout* layout, const char* box, gArtSet* art, int part) {
    GartElem* b = layout->FindGart(box);
    if (b && art) {
        DrawGartElemPart(b, art, part);
    }
}

// Finds the named art set and draws the requested part only if both the set and the supplied item are present.
void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int part) {
    gArtSet* art = layout->FindSet(set);
    if (item && art) {
        DrawGartElemPart(item, art, part);
    }
}


// Unused layout helper. Returns a V2 with x and y unchanged.
static inline V2 MakeLayoutPoint(f32 x, f32 y) {
    V2 p = {x, y};
    return p;
}


// Format the words and draw them as the label moves, changes size and changes colour towards the target.
// Keep the first label's alignment and placement rules. The length check stops the game at 512 bytes.
void TextElem::DrawBlendedElement(const TextElem* item, f32 t, const char* fmt, ...) const {
    va_list args;
    char buf[0x200];
    TextElem blended_elem;
    va_start(args, fmt);
    FormatOverlayText(buf, fmt, args);
    va_end(args);
    blended_elem.InterpolateElement(this, item, t);
    DrawTextElementf(&blended_elem, "%s", buf);
}

// Format and draw large coloured text, blending the position, scale and colour towards the second
// label while keeping the first label's alignment and placement rules. The game stops if the
// formatted text reaches 512 bytes.
void TextElem::DrawBlendedColoredElement(const TextElem* item, f32 t, const char* fmt, ...) const {
    va_list args;
    char buf[0x200];
    TextElem blended_elem;
    va_start(args, fmt);
    FormatOverlayText(buf, fmt, args);
    va_end(args);
    blended_elem.InterpolateElement(this, item, t);
    DrawColoredTextElementf(&blended_elem, "%s", buf);
}

// Blends this element toward the target and draws the result with the interpolated color and supplied texture.
void ArtElem::DrawLerped(const ArtElem* to, u32 c0, u32 c1, s32 tex, f32 t) const {
    ArtElem blended_elem;
    blended_elem.InterpolateElement(this, to, t);
    DrawArtElem(&blended_elem, LerpPackedColor(c0, c1, t), tex);
}

// Interpolates the four ARGB channels separately, rounds and clamps each to a byte and repacks the result.
u32 LerpPackedColor(u32 a, u32 b, f32 t) {
    return ARGB(InterpolateAndClampValue(a >> 24, b >> 24, t),
                InterpolateAndClampValue((a >> 16) & 0xFF, (b >> 16) & 0xFF, t),  // red starts at bit 16
                InterpolateAndClampValue((a >> 8) & 0xFF, (b >> 8) & 0xFF, t),  // green starts at bit 8
                InterpolateAndClampValue(a & 0xFF, b & 0xFF, t));
}


// DrawBlendedElement copies the first text element and blends position, scale and color.
void TextElem::InterpolateElement(const TextElem* from, const TextElem* to, f32 t) {
    V2 position = LerpV2(from->pos, to->pos, t);
    f32 newScale = Lerp(from->scale, to->scale, t);
    *this = *from;
    pos = position;
    scale = newScale;
    color = LerpPackedColor(from->color, to->color, t);
}

// Copies from, then blends its position, texture coordinates and size toward to by t.
void ArtElem::InterpolateElement(const ArtElem* from, const ArtElem* to, f32 t) {
    *this = *from;
    pos = LerpV2(from->pos, to->pos, t);
    u0 = Lerp(from->u0, to->u0, t);
    u1 = Lerp(from->u1, to->u1, t);
    v0 = Lerp(from->v0, to->v0, t);
    v1 = Lerp(from->v1, to->v1, t);
    w = Lerp(from->w, to->w, t);
    h = Lerp(from->h, to->h, t);
}

// DrawStunts and DrawBonus resize the art without moving its center.
void ArtElem::ScaleAroundCenter(f32 scale) {
    f32 cx = pos.x + w / 2.0f;
    f32 cy = pos.y + h / 2.0f;
    w *= scale;
    h *= scale;
    pos.x = cx - w / 2.0f;
    pos.y = cy - h / 2.0f;
}

// Converts the arc position to screen coordinates and draws the segment with the supplied size, angles and UVs.
void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 u1, f32 v1) {
    DrawArcSegment(color, segs, tex, OverlayToScreenX(x, 0), OverlayToScreenY(y), w, h, start, step, u0, v0, u1, v1);
}

// Unused: the terrain tools would draw a box in the supplied colour using the standard box art.
// The width would follow the layout's widescreen setting and the height would stay unchanged.
void GartElem::DrawBox(u32 boxColor) const {
    f32 width = ScaleOverlayWidth(w, elemJust);
    DrawNiceBox(boxColor, OverlayToScreenX(pos.x, elemJust), OverlayToScreenY(pos.y), width, h);
}

// Draws a nine-slice box from the supplied art and color using the element's screen position and adjusted width.
void GartElem::DrawOverlayBox(u32 boxColor, gArtSet* art) const {
    f32 width = ScaleOverlayWidth(w, elemJust);
    DrawNineSliceBox(boxColor, OverlayToScreenX(pos.x, elemJust), OverlayToScreenY(pos.y), width, h, art);
}

// Draws a solid quad using the element's position, dimensions, color and justification with texture id -1.
void GartElem::DrawSolid(void) const {
    DrawOverlayQuad(pos.x, pos.y, w, h, color, -1, elemJust, 0.0f, 0.0f, 0.0f,
                    0.0f);
}

// Converts layout coordinates to screen positions.
// Each output is optional. Justification applies only to X.
void LayoutToScreenPos(f32* ox, f32* oy, f32 x, f32 y, int just) {
    if (ox) {
        *ox = OverlayToScreenX(x, just);
    }
    if (oy) {
        *oy = OverlayToScreenY(y);
    }
}

// Add horizontal and vertical shifts to the current drawing position, then restore both offsets
// when the shift ends. Replay slides the button symbols and labels sideways together, leaving
// the title in place.
LayoutOffset::LayoutOffset(f32 dx, f32 dy) {
    ox = gOverlayOffsetX;
    oy = gOverlayOffsetY;
    gOverlayOffsetX = gOverlayOffsetX + dx;
    gOverlayOffsetY = gOverlayOffsetY + dy;
}

// Restores the two global overlay offsets saved when this LayoutOffset was constructed.
LayoutOffset::~LayoutOffset(void) {
    gOverlayOffsetX = ox;
    gOverlayOffsetY = oy;
}

// Unused: the editor screen would draw nothing.
void OvEditModeDraw(void) {}

// Unused: the editor screen would leave the key unhandled.
int OvEditModeKey(int key) { return 0; }

// Unused: the editor screen would ignore pointer input.
void OvEditModeUpdate(void) {}

// Unused: entering the editor screen would do nothing, so editing would stay off.
void OvEditModeEnter(void) {}

// Unused: leaving the editor screen would neither change nor save any layout.
void OvEditModeLeave(void) {}

// Draw a Tutorial page's boxes first, then its pictures by number and finally its words. Skip the page
// without a layout. Skip a box or picture if its rectangle or art set is missing, and skip text with
// no matching label.
inline void OverlayCmd::Draw(void) {
    BoxCmd* c;
    int i;
    if (!layout) {
        return;
    }
    for (i = 0; i < boxes->count; i++) {
        c = boxes->At(i);
        gArtSet* art = layout->FindSet(c->art);
        GartElem* b = layout->FindGart(c->elem);
        if (b && art) {
            b->DrawOverlayBox(c->color, art);
        }
    }
    for (i = 0; i < garts->count; i++) {
        GartCmd* c = &garts->data[i];
        DrawLayoutArtByName(layout, c->elem, c->art, c->idx);
    }
    for (i = 0; i < texts->count; i++) {
        TextCmd* c = &texts->data[i];
        DrawLayoutTextF(layout, c->elem, "%s", c->text);
    }
}


namespace {
char kLayoutSave[] = "Save";
char kLayoutExtension[5] = ".txt";

char kLayoutBlue[] = "Blue";
char kLayoutGreen[] = "Green";
char kLayoutRed[] = "Red";
char kLayoutAlpha[] = "Alpha";
char kLayoutMove[] = "Move";
char kLayoutResize[] = "Resize";
char kLayoutScale[] = "Scale";
}

