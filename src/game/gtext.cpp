#include <stdio.h>
#include "game/vecmul.h"
#include "game/gart.h"
// gText (0x80231504-0x80234D44): bitmap fonts ("GTEX" files, byte-swapped when built big-endian), a
// font tracker with reference counts, UTF-8 string drawing and measuring, escape sequences that draw
// gArt pictures inline ("esc_seq.val"), outlined text, word-wrapped and vertical text, and a buffer of
// text drawn later in-game. Names are guesses apart from the strings.
// Talks to: gart, texture, res, uidraw, mrender; used by every menu and HUD screen.
#include "game/common.h"
#include "game/res.h"
#include "game/uidraw.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/halfblack.h"
#include "game/gtext.h"
#include <stdarg.h>
#include <string.h>

struct gArtSet;

struct Glyph {
    f32 pre;    // offset 0x0
    f32 width;  // offset 0x4
    f32 post;   // offset 0x8
    f32 u0;     // offset 0xC
    f32 v0;     // offset 0x10
    f32 u1;     // offset 0x14
    f32 v1;     // offset 0x18
};


struct FontEntry {
    GTextFont* font;  // offset 0x0
    char* name;  // offset 0x4
    int refs;    // offset 0x8
};

struct FontTracker {
    FontEntry e[30];  // offset 0x0
    int count;        // offset 0x168
};

struct EscSeq {
    const char* name;  // offset 0x0
    f32 scale;         // offset 0x4
    s32 tex;           // offset 0x8
    gArtSet* art;      // offset 0xC
    int artIdx;        // offset 0x10
    u8 takeColor;      // offset 0x14
    f32 postspace;     // offset 0x18
};

struct ArtItem {
    int esc;    // offset 0x0
    f32 x;      // offset 0x4
    f32 y;      // offset 0x8
    f32 z;      // offset 0xC
    f32 h;      // offset 0x10
    f32 w;      // offset 0x14
    u32 color;  // offset 0x18
};

struct TextItem {
    char text[0x40];  // offset 0x0
    f32 x;            // offset 0x40
    f32 y;            // offset 0x44
    u32 color;        // offset 0x48
    u32 masked;       // offset 0x4C
    f32 scale;        // offset 0x50
    f32 xs;           // offset 0x54
};

struct IngameText {
    GTextFont* font;  // offset 0x0
    int count;   // offset 0x4
};

#include "game/uicontext.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"


struct UIVert {
    f32 data[6];
};

#include "game/fixedarray.h"

typedef void (*XformFn)(f32 x, f32 y, f32* ox, f32* oy);
typedef void (*DrawFn)(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);

extern "C" {
extern "C++" void* operator new(unsigned long size, const char* tag);
extern "C++" void* operator new[](unsigned long size, const char* tag);
s32 LoadTextureResourceHeader(const char* name, const char* data);

void SetUIVertex(UIVert* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);


  // width
  // height
void BeginTexturedDrawWithMatrix(s32 tex, const void* m);
void BeginTexturedDrawWorld(s32 tex);
void Begin2DDraw(s32 tex);
void EndTexturedDraw(void);
void mrDrawIndexedColorTriangles(UIVert* v, int nv, const u16* idx, int ni);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int row);
void EndStripDraw(void);
}

static inline u16 DecodeUTF8(const char* text, const char** next) {
    const u8 b = *(const u8*)text;
    const char* n;
    u16 r;
    if ((b & 0xF0) == 0xE0) {
        r = ((b & 0xF) << 12) | ((text[1] & 0x3F) << 6) | (text[2] & 0x3F);
        n = text + 3;
    } else if ((b & 0xE0) == 0xC0) {
        n = text + 2;
        r = ((b & 0x1F) << 6) | ((u8)text[1] & ~0xC0);
    } else {
        r = b & 0x7F;
        n = text + 1;
    }
    *next = n;
    return r;
}

static inline u16 DecodeUTF8WithLength(const char* text, int& len) {
    const char* next;
    u16 c = DecodeUTF8(text, &next);
    len = next - text;
    return c;
}


static inline void SwapUV(Glyph* glyph) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian file data is already native (see byteswap.h)
#endif
    u8* b = (u8*)&glyph->u0;
    u8 t;
    t = b[0];
    b[0] = b[3];
    b[3] = t;
    t = b[1];
    b[1] = b[2];
    b[2] = t;
    t = b[4];
    b[4] = b[7];
    b[7] = t;
    t = b[5];
    b[5] = b[6];
    b[6] = t;
    t = b[8];
    b[8] = b[11];
    b[11] = t;
    t = b[9];
    b[9] = b[10];
    b[10] = t;
    t = b[12];
    b[12] = b[15];
    b[15] = t;
    t = b[13];
    b[13] = b[14];
    b[14] = t;
}


u32 gDefaultOutlineColor = ARGB(0xFF, 0, 0, 0);
u32 gTextColor;          // the current text colour
IngameText gIngameText;   // the in-game text font and count
FixedArray<EscSeq, 48> gTextEscapeSequences;
FixedArray<ArtItem, 16> gUiArtItems;
u32 gOutlineColor = ARGB(0xFF, 0, 0, 0);  // the outline colour
u8 gGTextDrawing;
FontTracker* gFontTrackerPtr;  // the loaded fonts
TextItem* gIngameTextBuffer;     // the in-game text buffer
XformFn gText3DTransform;       // the screen transform for 3D text
bool gDrawingBlackText;          // drawing black text

extern "C" {

void DrawFormattedTextWithEscapes(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);
void RenderTextWithFormatting(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);


void DrawGlyphCharacter(GTextFont* font, u16 c, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
void CalculateTextAlignmentOffset(const char* text, GTextFont* font, f32* x, f32* y, int align, f32 scale, f32 xs);
void BeginFontUi(GTextFont* font, u32 color);
void BindGTextFont(GTextFont* font, const UIXform* xform, u32 color);
void BeginFontWorld(GTextFont* font, u32 color);
void EndGTextDraw(void);
void DrawGlyphQuad(GTextFont* font, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);

void QueueText(const char* text, u32 color, int align, int wide, f32 x, f32 y, f32 scale);
void RenderTextWithOutline(void);

int fn_80231504(int) { return 0; }

int FindFontEntryByName(const char* name) {
    for (int i = 0; i < gFontTrackerPtr->count; i++) {
        if (strcasecmp(gFontTrackerPtr->e[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void RegisterFontEntry(GTextFont* font, const char* name) {
    FontEntry* entry = &gFontTrackerPtr->e[gFontTrackerPtr->count++];
    entry->font = font;
    entry->refs = 1;
    entry->name = (char*)operator new[](0x40, "font name");
    strcpy(entry->name, name);
}

int ReleaseFontEntry(int idx) {
    FontEntry* entry = &gFontTrackerPtr->e[idx];
    if (--entry->refs < 1) {
        gxForgetTexture(entry->font->tex);
        ReleaseResource(entry->font);
        operator delete[](entry->name);
        gFontTrackerPtr->e[idx] = gFontTrackerPtr->e[--gFontTrackerPtr->count];
        return 1;
    }
    return 0;
}

int ForgetFontEntry(GTextFont* font) {
    FontEntry* entry = gFontTrackerPtr->e;
    for (int i = 0; i < gFontTrackerPtr->count; entry++, i++) {
        if (entry->font == font) {
            return ReleaseFontEntry(i);
        }
    }
    DebugPrint("gText: I don't remember the font %p I was asked to forget", font);
    return 0;
}

void ApplyTextColorOverride(u32* color) {}

u32 ApplyOutlineColor(u32 color) {
    u32 m = gOutlineColor;
    return ARGB(color >> 24, m >> 16, m >> 8, m);
}

GTextFont* LoadOutlineFont(const char* name) {
    char buf[24];
    sprintf(buf, "_ol_%s", name);
    if (ResourceExists(buf)) {
        return gTextGetFont(buf);
    }
    return NULL;
}


}


extern "C" {

/* Helper name unproven */
static inline ArtItem* ItemAt(int i) {
    return &gUiArtItems.data[i];
}

void DrawUiArtItems(const UIXform* xform) {
    for (int i = 0; i < gUiArtItems.count; i++) {
        ArtItem* it = ItemAt(i);
        EscSeq* escape = &gTextEscapeSequences.data[it->esc];
        u32 color = escape->takeColor ? it->color : ApplyTopUIAlpha((it->color & 0xFF000000) | 0xFFFFFF);
        if (escape->art) {
            VecP p;
            p.Set(it->x, it->y, it->z);
            if (xform) {
                MulVecM(&p, &p, &xform->basis);
                p.x += xform->translation.v[0];
                p.y += xform->translation.v[1];
                p.z += xform->translation.v[2];
            }
            f32 s = GetTopUIContext()->scale;
            s = (s > 0.001f) ? s : 0.001f;
            f32 k = 1.0f / s;
#ifdef __MWERKS__
            // Retail calls gArt's draw with the position before idx (this unit's own prototype; on PowerPC the floats and
            // ints travel in separate registers, so it reaches DrawArtPictureRect(s, x, y, z, w, h, idx, color) unchanged).
            ((void (*)(gArtSet*, f32, f32, f32, int, u32, f32, f32))DrawArtPictureRect)(escape->art, p.x - 0.5f * (k * it->w - it->w),
                p.y + 0.5f * (k * it->h - it->h), p.z, escape->artIdx, color, k * it->w, k * it->h);
#else
            /* PORT: MWCC path keeps retail's argument order (registers), see the comment above */
            DrawArtPictureRect(escape->art, p.x - 0.5f * (k * it->w - it->w), p.y + 0.5f * (k * it->h - it->h), p.z, k * it->w, k * it->h, escape->artIdx, color);
#endif
        } else {
            if (xform) {
                BeginTexturedDrawWithMatrix(gTextEscapeSequences.data[it->esc].tex, xform);
            } else {
                BeginTexturedDrawWithMatrix(gTextEscapeSequences.data[it->esc].tex, GetTopUIContext());
            }
            BeginStripDraw(4);
            f32 x0 = it->x;
            f32 y0 = it->y;
            f32 x1 = x0 + it->w;
            f32 y1 = y0 - it->h;
            AddStripDrawVertex(x0, y0, it->z, 0.0f, 0.0f, color, 0);
            AddStripDrawVertex(x1, y0, it->z, 1.0f, 0.0f, color, 0);
            AddStripDrawVertex(x0, y1, it->z, 0.0f, 1.0f, color, 1);
            AddStripDrawVertex(x1, y1, it->z, 1.0f, 1.0f, color, 1);
            EndStripDraw();
            EndTexturedDraw();
        }
    }
    gUiArtItems.count = 0;
}

void ClearEscArtQueue(void) { gUiArtItems.count = 0; }

static inline const char* EName(const EscSeq* escape) { return escape->name; }

static inline int EscDraw(const char* text, f32 x, f32 y, f32 z, f32 h, u32 color, f32* adv) {
    if (*text == '\\') {
        ArtItem* it;
        for (int i = 0; i < gTextEscapeSequences.count; i++) {
            EscSeq* escape = &gTextEscapeSequences.data[i];
            if (strncasecmp(text + 1, EName(escape), strlen(gTextEscapeSequences.data[i].name)) == 0) {
                it = &gUiArtItems.data[gUiArtItems.count++];
                f32 post = 0.0f;
                it->esc = i;
                if (escape->art) {
                    f32 k = h / GetArtHeight(escape->art, escape->artIdx);
                    it->h = h * escape->scale;
                    it->w = (k * escape->scale) * GetPictureWidth(escape->art, escape->artIdx);
                    post = escape->scale * (escape->postspace * k);
                } else {
                    it->w = h * escape->scale;
                    it->h = h * escape->scale;
                }
                it->x = x;
                const f32 dy = 0.5f * (it->h - h);
                it->y = y + dy;
                it->z = z;
                it->color = color;
                if (adv) {
                    *adv = it->w + post;
                }
                return strlen(escape->name) + 1;
            }
        }
    }
    return 0;
}

static inline const char* EscName(const int& i) { return gTextEscapeSequences.data[i].name; }

static inline EscSeq* GetEscapeEntry(int i) { return &gTextEscapeSequences.data[i]; }

static inline int EscAdv(const char* const& text, f32 h, double& adv, EscSeq*& escape) {
    if (*text == '\\') {
        int i;
        for (i = 0; i < gTextEscapeSequences.count; i++) {
            if (strncasecmp(text + 1, gTextEscapeSequences.data[i].name, strlen(gTextEscapeSequences.data[i].name)) == 0) {
                escape = GetEscapeEntry(i);
                if (escape->art) {
                    f32 k = h / GetArtHeight(escape->art, escape->artIdx);
                    const f32 width = GetPictureWidth(escape->art, escape->artIdx);
                    const f32 assetScale = escape->scale;
                    const f32 postspace = escape->postspace;
                    adv = assetScale * (k * width) + assetScale * (postspace * k);
                } else {
                    adv = h * escape->scale;
                }
                return strlen(EscName(i)) + 1;
            }
        }
    }
    return 0;
}

void DrawFormattedTextWithEscapes(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* p = text;
    strlen(p);
    while (*p) {
        EscSeq* escape;
        double adv = h;
        int skip = EscAdv(p, h, adv, escape);
        if (skip > 0) {
            p += skip;
            x += (f32)adv;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(p, &next);
        Glyph* glyph = &font->glyphs[c];
        x += xs * (scale * glyph->pre);
        p += next - p;
        f32 tx, ty;
        if (gDrawingBlackText) {
            gText3DTransform(x - 2.0f, 2.0f + y, &tx, &ty);
            tx += 2.0f;
            ty -= 2.0f;
        } else {
            gText3DTransform(x, y, &tx, &ty);
        }
        DrawGlyphCharacter(font, c, tx, ty + h, tx + scale * font->glyphs[c].width, ty, z);
        x += scale * font->glyphs[c].width;
        x += spacing + xs * (scale * font->glyphs[c].post);
    }
}

void RenderTextWithFormatting(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* p = text;
    strlen(p);
    while (*p) {
        f32 adv = h;
        int skip = EscDraw(p, x, y + h, z, h, gTextColor, &adv);
        if (skip > 0) {
            p += skip;
            x += adv;
            continue;
        }
        int length;
        u16 c = DecodeUTF8WithLength(p, length);
        Glyph* glyph = &font->glyphs[c];
        x += xs * (scale * glyph->pre);
        p += length;
        DrawGlyphCharacter(font, c, x, y + h, x + scale * glyph->width, y, z);
        x += scale * font->glyphs[c].width;
        x += spacing + xs * (scale * font->glyphs[c].post);
    }
}

void fn_80232024(const char** text, u32* color) {
    const char* p = *text;
    if ((u8)*p == 1) {
        *text = p + 1;
    }
}

DrawFn gTextDrawFn = RenderTextWithFormatting;
void DrawOutlinedText(const char* text, GTextFont* font, u32 color, int align, const UIXform* xform, f32 x, f32 y, f32 scale, f32 z,
                 f32 xs, f32 spacing) {
    u32 c;
    f32 py;
    f32 px;
    const char* str;
    int passes;
    str = text;
    px = x;
    py = y;
    c = color;
    gDrawingBlackText = color == 0xFF000000;
    fn_80232024(&str, &c);
    passes = 1;
    if (font->outline) {
        passes = 2;
    }
    f32 lh = font->height * scale * GetTopUIContext()->scale;
    CalculateTextAlignmentOffset(str, font, &px, &py, align, scale, xs);
    while (passes > 0) {
        const bool outline = passes == 2;
        GTextFont* ff = font;
        u32 cc = c;
        if (outline) {
            ff = font->outline;
            cc = ApplyOutlineColor(cc);
        }
        if (xform) {
            BindGTextFont(ff, xform, cc);
        } else {
            BeginFontUi(ff, cc);
        }
        gTextDrawFn(str, ff, px, py, z, lh, scale * GetTopUIContext()->scale, xs, spacing);
        EndGTextDraw();
        if (outline) {
            ClearEscArtQueue();
        } else {
            DrawUiArtItems(xform);
        }
        passes--;
    }
}

void InitializeFontSystem(void) {
    if (gFontTrackerPtr) {
        GamePanic("Font system already loaded! (gTextBegin() called twice)");
    }
    gFontTrackerPtr = (FontTracker*)operator new(sizeof(FontTracker), "gtext:fontTracker");
    memset(gFontTrackerPtr, 0, sizeof(FontTracker));
}

void LoadEscapeSequenceData(void) {
    EscSeq* escape;
    ValueTable* table;
    ValueNode* node;
    int i;
    gTextEscapeSequences.count = 0;
    table = TryLoadValueTable("esc_seq.val");
    if (table) {
        for (i = 0; (node = table->GetChild(i)) != NULL; i++) {
            if (strcasecmp(node->GetName(), "esc_seq") == 0) {
                escape = &gTextEscapeSequences.data[gTextEscapeSequences.count++];
                escape->name = node->GetValue("seq");
                if (node->Has("art") && node->Has("art_idx")) {
                    escape->art = gArtGet(node->GetValue("art"));
                    escape->artIdx = node->GetIntValue("art_idx");
                    escape->postspace = node->GetFloat("art_postspace", 0.0f);
                    escape->tex = -1;
                } else {
                    escape->art = NULL;
                    escape->artIdx = 0;
                    escape->postspace = 0.0f;
                    escape->tex = LoadTextureByName(node->GetValue("tex"), 0);
                }
                escape->scale = node->GetFloat("scale", 1.0f);
                escape->takeColor = node->GetBool("take_color", 0);
            }
        }
        FreeValueTable(table);
    }
}

void FreeEscSequences(void) {
    for (int i = 0; i < gTextEscapeSequences.count; i++) {
        if (gTextEscapeSequences.data[i].art) {
            gArtForget(gTextEscapeSequences.data[i].art);
        }
        if (gTextEscapeSequences.data[i].tex != -1) {
            gxForgetTexture(gTextEscapeSequences.data[i].tex);
        }
    }
    gTextEscapeSequences.count = 0;
}

void FreeFontTracker(void) {
    for (int i = 0; i < gFontTrackerPtr->count; i++) {
        FontEntry* entry = &gFontTrackerPtr->e[i];
        DebugPrint("gText: font %s gone but not forgotten", entry->name);
        DestroyTextureEntry(entry->font->tex);
        ReleaseResource(entry->font);
        operator delete[](entry->name);
    }
    operator delete(gFontTrackerPtr);
    gFontTrackerPtr = NULL;
}

GTextFont* gTextGetFont(const char* name) {
    int idx = FindFontEntryByName(name);
    if (idx >= 0) {
        FontEntry* entry = &gFontTrackerPtr->e[idx];
        entry->refs++;
        entry->font->outline = LoadOutlineFont(name);
        return entry->font;
    }
    bool ok = 0;
    bool swapped = 0;
    s32 size = 0;
    u32 version;
    GTextFont* f = (GTextFont*)ResourceGet(name, 'GTEX', &version, &size, &ok, &swapped);
    if (f != NULL) {
        if (version != 8) {
            GamePanic("gText: Font \"%s\" has bad version %d", name, version);
        }
        if (!ok) {
            GamePanic("Duplicate fonts allocated (%s).  Why? How? Arrrrrrggggg.", name);
        }
    } else {
        DebugPrint("gText: Null font %s!", name);
        return NULL;
    }
    if (swapped) {
        SwapHalf(&f->count);
        SwapWord(&f->unk14);
        SwapWord(&f->glyphs);
        SwapWord(&f->texName);
        f->glyphs = (Glyph*)((u8*)f->glyphs + (u32)f);
        f->texName = (char*)((u8*)f->texName + (u32)f);
        for (int i = 0; i < f->count; i++) {
            SwapUV(&f->glyphs[i]);
            SwapWord(&f->glyphs[i].pre);
            SwapWord(&f->glyphs[i].post);
            SwapWord(&f->glyphs[i].width);
        }
    }
    char tex[24];
    strncpy(tex, name, 11);
    tex[11] = 0;
    strcat(tex, ".tex");
    if (strlen(tex) > 16) {
        GamePanic("gText: Texture name %s is longer than %d, it's %d", tex, 16, strlen(tex));
    }
    s32 t = LoadTextureResourceHeader(tex, f->texName);
    if (t == -1) {
        DebugPrint("gText: Failed to extract texture with font- returning NULL font.");
        return NULL;
    }
    f->tex = t;
    f->outline = LoadOutlineFont(name);
    RegisterFontEntry(f, name);
    return f;
}

void ReleaseGTextFont(GTextFont* font) {
    if (font->outline && ForgetFontEntry(font->outline)) {
        font->outline = NULL;
    }
    ForgetFontEntry(font);
}

void SetOutlineColor(u32 mask) { gOutlineColor = mask; }

void SetDefaultOutlineColor(void) { gOutlineColor = gDefaultOutlineColor; }

static inline int EscWidth(const char* text, const int& i, f32& h, double& adv) {
    EscSeq* escape;
    if ((s8)text[i] == '\\') {
        for (int j = 0; j < gTextEscapeSequences.count; j++) {
            if (strncasecmp(text + i + 1, gTextEscapeSequences.data[j].name, strlen(gTextEscapeSequences.data[j].name)) == 0) {
                escape = GetEscapeEntry(j);
                if (escape->art) {
                    h /= (GetArtHeight(escape->art, escape->artIdx));
                    f32 wd = GetPictureWidth(escape->art, escape->artIdx);
                    adv = escape->scale * (h * wd) + escape->scale * (escape->postspace * h);
                } else {
                    adv = h * escape->scale;
                }
                return strlen(EscName(j)) + 1;
            }
        }
    }
    return 0;
}

/* Helper name unproven */
struct GTextAdv {
    double v;
};

f32 CalculateTextWidth(GTextFont* font, const char* text, f32 xs) {
    f32 h;
    f32 w;
    f32 gaps;
    if (text == NULL) {
        return 0.0f;
    }
    int i;
    w = 0.0f;
    gaps = 0.0f;
    i = 0;
    strlen(text);
    while (text[i]) {
        GTextAdv adv;
        adv.v = (f32)font->height;
        h = font->height;
        int skip = EscWidth(text, i, h, adv.v);
        if (skip) {
            i += skip;
            w += (f32)adv.v;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(text + i, &next);
        Glyph* glyph = &font->glyphs[c];
        w += glyph->width;
        i += next - (text + i);
        gaps = (glyph->pre + glyph->post) + gaps;
    }
    gaps *= xs;
    return (w + gaps) * GetTopUIContext()->scale;
}

int GetGTextFontHeight(GTextFont* font) { return font->height; }

int GetGTextFontAscent(GTextFont* font) { return font->ascent; }

void SetTextTransform(XformFn fn) {
    gText3DTransform = fn;
    gTextDrawFn = (fn == NULL) ? RenderTextWithFormatting : DrawFormattedTextWithEscapes;
}

void DrawColoredText(const char* text, GTextFont* font, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs) {
    u32 c = color;
    ApplyTextColorOverride(&c);
    if (*text) {
        DrawOutlinedText(text, font, c, align, NULL, x, y, scale, z, xs, 0.0f);
    }
}

void DrawTextJustified(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 width, f32 z,
                 f32 xs) {
    u32 c = color;
    f32 spacing = width - scale * CalculateTextWidth(font, text, xs);
    spacing /= strlen(text);
    ApplyTextColorOverride(&c);
    if (*text) {
        DrawOutlinedText(text, font, c, align, NULL, x, y, scale, z, xs, spacing);
    }
}

void DrawGTextXform(const char* text, GTextFont* font, u32 color, int align, const UIXform* xform, f32 x, f32 y, f32 scale,
                 f32 z, f32 xs) {
    u32 c = color;
    ApplyTextColorOverride(&c);
    if (*text) {
        DrawOutlinedText(text, font, c, align, xform, x, y, scale, z, xs, 0.0f);
    }
}

void DrawTextWithOutline(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 z, f32 xs) {
    int i;
    u32 c;
    f32 py;
    f32 px = x;
    py = y;
    c = color;
    ApplyTextColorOverride(&c);
    if (*text) {
        f32 lh;
        int passes;
        lh = font->height * scale * GetTopUIContext()->unk34;
        CalculateTextAlignmentOffset(text, font, &px, &py, align, scale, xs);
        f32 x0 = px;
        strlen(text);
        for (passes = (font->outline != NULL) + 1; passes > 0; passes--) {
            u32 cc = c;
            GTextFont* ff = font;
            px = x0;
            i = 0;
            if (passes == 2) {
                ff = font->outline;
                cc = ApplyOutlineColor(c);
            }
            BeginFontWorld(ff, cc);
            while (text[i]) {
                u16 ch;
                const char* next;
                Glyph* glyph;
                next = text + i;
                ch = DecodeUTF8(next, &next);
                glyph = &ff->glyphs[ch];
                px += (scale * glyph->pre) * xs;
                DrawGlyphCharacter(ff, ch, px, py - lh, px + scale * ff->glyphs[ch].width, py, z);
                px += scale * ff->glyphs[ch].width;
                px += xs * (scale * ff->glyphs[ch].post);
                i += next - (text + i);
            }
            EndGTextDraw();
        }
    }
}

// Returns the start of the next UTF-8 character (1-3 byte sequences).
static inline const char* NextGlyph(const char* p) {
    const unsigned char* u = (const unsigned char*)p;
    if ((*u & 0xF0) == 0xE0) return p + 3;
    if ((*u & 0xE0) == 0xC0) return p + 2;
    return p + 1;
}

void DrawWrappedText(const char* text, GTextFont* font, u32 color, int align, int ingame, f32 x, f32 y, f32 maxw, f32 scale,
                 f32 z, f32 xs) {
    const char* p = text;
    int line = 0;
    strlen(p);
    char buf[0x200];
    while (*p) {
        const char* start = p;
        memset(buf, 0, sizeof(buf));
        int n = 0;
        while (scale * CalculateTextWidth(font, buf, xs) < maxw && *p && *p != '\n' && *p != '|') {
            const char* next = NextGlyph(p);
            int len = next - p;
            for (int j = 0; j < len; j++) {
                buf[n++] = *p++;
            }
        }
        const char* save = p;
        int saven = n;
        if (*p) {
            while (*p != ' ' && p != start && *p != '\n' && *p != '|') {
                p--;
                n--;
            }
        }
        if (p == start) {
            p = save;
            n = saven;
        }
        buf[n] = 0;
        if (*p == ' ' || *p == '\n' || *p == '|') {
            p++;
        }
        for (int k = 0; k < n; k++) {
            if (buf[k] == '^') {
                buf[k] = ' ';
            }
        }
        f32 yy = y - line++ * (scale * GetGTextFontHeight(font));
        if (!ingame) {
            DrawColoredText(buf, font, x, yy, color, align, scale, z, xs);
        } else {
            QueueText(buf, color, align, 0, x, yy, scale);
        }
    }
}

#pragma push
#pragma opt_dead_assignments off  // Retain the initial UTF-8 scan for the alignment pass, as in retail.
void DrawTextWithOutlineAndAlignment(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 z) {
    ApplyTextColorOverride(&color);
    f32 y0 = y;
    strlen(text);
    if (*text) {
        f32 lh = font->height * scale;
        const char* next;
        DecodeUTF8(text, &next);
        f32 w;
        if (align & 1) {
            w = 0.0f;
        } else if (align & 2) {
            w = CalculateTextWidth(font, text, 1.0f);
        } else if (align & 4) {
            w = CalculateTextWidth(font, text, 1.0f);
        }
        if (align & 8) {
            x += font->height * scale;
        } else if (align & 0x20) {
            x += font->b6 * scale;
        } else if (align & 0x10) {
            x += font->height * scale / 2.0f;
        }
        int i;
        for (int passes = (font->outline != NULL) + 1; passes > 0; passes--) {
            y = y0;
            i = 0;
            GTextFont* ff = font;
            u32 cc = color;
            if (passes == 2) {
                ff = font->outline;
                cc = ApplyOutlineColor(cc);
            }
            BeginFontUi(ff, cc);
            while (text[i]) {
                const char* nx;
                const char* p = text + i;
                u16 ch = DecodeUTF8(p, &nx);
                Glyph* glyph = &ff->glyphs[ch];
                y -= scale * glyph->pre;
                DrawGlyphQuad(ff, ch, x, y, z, x + lh, y - scale * glyph->width, z);
                i += nx - (text + i);
                y -= scale * (ff->glyphs[ch].width + ff->glyphs[ch].post);
            }
            EndGTextDraw();
        }
    }
}
#pragma pop



void gTextDraw(const char* text, GTextFont* font, f32 x, f32 y) { DrawTextScaled1(text, font, -1, 9, x, y, 0.0f); }

void DrawTextScaled1(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z) {
    u32 c = color;
    ApplyTextColorOverride(&c);
    if (*text) {
        DrawOutlinedText(text, font, c, align, NULL, x, y, 1.0f, z, 1.0f, 0.0f);
    }
}

void PrintfGText(GTextFont* font, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, z);
    vsprintf(buf, fmt, ap);
    DrawTextScaled1(buf, font, color, align, x, y, z);
}

void PrintFormattedText(GTextFont* font, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, font, x, y, color, align, scale, z, xs);
}

// PROVISIONAL-GTEXT-CROSSCLASS-SOURCE-ORDER: register-class sequences and last fixed vararg unchanged; original order unproven.
void PrintfGTextXform(GTextFont* font, f32 x, f32 y, f32 z, u32 color, int align, const UIXform* xform, const char* fmt,
                 f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawGTextXform(buf, font, color, align, xform, x, y, scale, z, xs);
}

void DrawOutlinedTextF(GTextFont* font, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawTextWithOutline(buf, font, color, align, x, y, scale, z, xs);
}

void DrawGlyphCharacter(GTextFont* font, u16 c, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    if (c != ' ') {
        u32 color = gTextColor;
        UIVert v[4];
        SetUIVertex(&v[0], color, x0, y0, z, font->glyphs[c].u0, font->glyphs[c].v0);
        SetUIVertex(&v[1], color, x1, y0, z, font->glyphs[c].u1, font->glyphs[c].v0);
        SetUIVertex(&v[2], color, x0, y1, z, font->glyphs[c].u0, font->glyphs[c].v1);
        SetUIVertex(&v[3], color, x1, y1, z, font->glyphs[c].u1, font->glyphs[c].v1);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        mrDrawIndexedColorTriangles(v, 4, idx, 6);
    }
}

void CalculateTextAlignmentOffset(const char* text, GTextFont* font, f32* x, f32* y, int align, f32 scale, f32 xs) {
    if (align & 1) {
        const char* next;
        u16 c = DecodeUTF8(text, &next);
        *x -= font->glyphs[c].pre;
    } else if (align & 2) {
        *x -= scale * CalculateTextWidth(font, text, xs);
    } else if (align & 4) {
        *x -= scale * CalculateTextWidth(font, text, xs) / 2.0f;
    }
    f32 cs = GetTopUIContext()->scale;
    if (align & 8) {
        *y -= cs * (font->height * scale);
    } else if (align & 0x20) {
        *y -= cs * (font->b6 * scale);
    } else if (align & 0x10) {
        *y -= cs * (font->height * scale) / 2.0f;
    }
}

void BeginFontUi(GTextFont* font, u32 color) {
    UIContext* ctx = GetTopUIContext();
    gTextColor = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(font->tex, ctx);
}

void BindGTextFont(GTextFont* font, const UIXform* xform, u32 color) {
    gTextColor = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(font->tex, xform);
}

void BeginFontWorld(GTextFont* font, u32 color) {
    gTextColor = ApplyTopUIAlpha(color);
    Begin2DDraw(font->tex);
}

void EndGTextDraw(void) { EndTexturedDraw(); }

void DrawGlyphQuad(GTextFont* font, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    if (c != ' ') {
        u32 color = gTextColor;
        UIVert v[4];
        SetUIVertex(&v[0], color, x0, y0, z0, font->glyphs[c].u0, font->glyphs[c].v1);
        SetUIVertex(&v[1], color, x1, y0, z0, font->glyphs[c].u0, font->glyphs[c].v0);
        SetUIVertex(&v[2], color, x0, y1, z1, font->glyphs[c].u1, font->glyphs[c].v1);
        SetUIVertex(&v[3], color, x1, y1, z1, font->glyphs[c].u1, font->glyphs[c].v0);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        mrDrawIndexedColorTriangles(v, 4, idx, 6);
    }
}

f32 CalculateTextRenderWidth(int idx) {
    f32 w = 0.0f;
    f32 gaps = 0.0f;
    int i = 0;
    GTextFont* font = gIngameText.font;
    const char* s = gIngameTextBuffer[idx].text;
    strlen(s);
    while (s[i]) {
        GTextAdv adv;
        adv.v = (f32)font->height;
        f32 h = font->height;
        int skip = EscWidth(s, i, h, adv.v);
        if (skip) {
            i += skip;
            w += (f32)adv.v;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(s + i, &next);
        Glyph* glyph = &font->glyphs[c];
        i += next - (s + i);
        w += glyph->width;
        gaps += glyph->pre + glyph->post;
    }
    w *= gIngameTextBuffer[idx].scale;
    gaps *= gIngameTextBuffer[idx].xs;
    return w + gaps;
}

void AdjustTextAlignment(int idx, int align) {
    GTextFont* font = gIngameText.font;
    f32 scale = gIngameTextBuffer[idx].scale;
    f32 xs = gIngameTextBuffer[idx].xs;
    if (align & 1) {
        const char* next;
        const char* p = gIngameTextBuffer[idx].text;
        u16 c = DecodeUTF8(p, &next);
        gIngameTextBuffer[idx].x -= xs * font->glyphs[c].pre;
    } else if (align & 2) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx);
    } else if (align & 4) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx) / 2.0f;
    }
    if (align & 8) {
        gIngameTextBuffer[idx].y -= font->height * scale;
    } else if (align & 0x20) {
        gIngameTextBuffer[idx].y -= font->b6 * scale;
    } else if (align & 0x10) {
        gIngameTextBuffer[idx].y -= font->height * scale / 2.0f;
    }
}

GTextFont* LoadTextFont(const char* font) {
    gIngameTextBuffer = (TextItem*)operator new[](0x60 * sizeof(TextItem), "gText ingame buffer");
    gIngameText.font = gTextGetFont(font);
    gIngameText.count = 0;
    return gIngameText.font;
}

void FreeTextBuffer(void) {
    ReleaseGTextFont(gIngameText.font);
    gIngameText.font = NULL;
    operator delete[](gIngameTextBuffer);
    gIngameTextBuffer = NULL;
}

int HasTextBuffer(void) { return gIngameTextBuffer != NULL; }

void SetGTextDrawing(u8 drawing) { gGTextDrawing = drawing; }

void QueueText(const char* text, u32 color, int align, int wide, f32 x, f32 y, f32 scale) {
    u32 c;
    const char* str = text;
    c = color;
    fn_80232024(&str, &c);
    if (gIngameText.count >= 0x60) {
        RenderTextWithOutline();
    }
    strncpy(gIngameTextBuffer[gIngameText.count].text, str, 0x40);
    gIngameTextBuffer[gIngameText.count].text[0x3F] = 0;
    gIngameTextBuffer[gIngameText.count].color = c;
    gIngameTextBuffer[gIngameText.count].masked = ApplyOutlineColor(c);
    gIngameTextBuffer[gIngameText.count].x = x;
    gIngameTextBuffer[gIngameText.count].y = y;
    gIngameTextBuffer[gIngameText.count].scale = scale;
    int& count = gIngameText.count;
    if (wide) {
        gIngameTextBuffer[count].xs = 0.45f * scale;
    } else {
        gIngameTextBuffer[count].xs = scale;
    }
    AdjustTextAlignment(count, align);
    gIngameText.count++;
}

int GetQueuedTextLength(void) {
    TextItem* item = gIngameTextBuffer;
    int n = gIngameText.count;
    int total = 0;
    for (int i = 0; i < n; item++, i++) {
        total += strlen(item->text);
    }
    return total;
}

/* Helper name unproven */
static inline const char* ItemText(TextItem* const& items, const int& idx) { return items[idx].text; }

/* Helper name unproven */

void RenderTextWithOutline(void) {
    struct DrawState {
        GTextFont* f;
        u32* cp;
        int len;
    } state;
    TextItem* item;
    int passes;
    int i;
    for (passes = (gIngameText.font->outline != NULL) + 1; passes > 0; passes--) {
        if (passes == 2) {
            state.f = gIngameText.font->outline;
        } else {
            state.f = gIngameText.font;
        }
        BeginTexturedDrawWorld(state.f->tex);
        int n = GetQueuedTextLength() * 4;
        if (n > 0 && BeginStripDraw(n)) {
            for (i = 0; i < gIngameText.count; i++) {
                item = &gIngameTextBuffer[i];
                f32 h = state.f->height * item->scale;
                f32 y1;
                f32 y0 = item->y;
                y1 = h + y0;
                int j;
                if (passes == 2) {
                    state.cp = &item->masked;
                } else {
                    state.cp = &item->color;
                }
                f32 x = item->x;
                strlen(ItemText(gIngameTextBuffer, i));
                j = 0;
                while (gIngameTextBuffer[i].text[j]) {
                    f32 adv = h;
                    int skip = EscDraw(gIngameTextBuffer[i].text + j, x, y1, 0.0f, h, *state.cp, &adv);
                    if (skip > 0) {
                        j += skip;
                        x += adv;
                        continue;
                    }
                    u16 c = DecodeUTF8WithLength(gIngameTextBuffer[i].text + j, state.len);
                    x += item->xs * state.f->glyphs[c].pre;
                    f32 x1 = x + item->scale * state.f->glyphs[c].width;
                    if (c != ' ') {
                        AddStripDrawVertex(x, y1, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v0, *state.cp, 0);
                        AddStripDrawVertex(x1, y1, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v0, *state.cp, 0);
                        AddStripDrawVertex(x, y0, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v1, *state.cp, 1);
                        AddStripDrawVertex(x1, y0, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v1, *state.cp, 1);
                    }
                    j += state.len;
                    x += item->scale * state.f->glyphs[c].width;
                    x += item->xs * state.f->glyphs[c].post;
                }
            }
            EndStripDraw();
        }
        EndTexturedDraw();
        if (passes == 2) {
            ClearEscArtQueue();
        } else {
            DrawUiArtItems(NULL);
        }
    }
    gIngameText.count = 0;
}

void ClearIngameText(void) { gIngameText.count = 0; }

struct GTextStyle {
    GTextFont* font;  // offset 0x0
    u32 color;   // offset 0x4
    int align;   // offset 0x8
    f32 scale;   // offset 0xC
    f32 xs;      // offset 0x10
};

void DrawTextFormatted(GTextStyle* style, const char* fmt, f32 x, f32 y, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, y);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, style->font, x, y, style->color, style->align, style->scale, 1.0f, style->xs);
}

// Unused (the canvas path was removed): MWCC drops the function and keeps its string.
static void gTextPrintfIntoCanvas(void) {
    GamePanic("gTextPrintfIntoCanvas: WTF is wrong with you? gxCanvas is so 1997.");
}

}  // extern "C"
