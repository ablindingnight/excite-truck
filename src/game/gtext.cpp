#include "game/gart.h"
// gText (0x80231504-0x80234D44): bitmap fonts ("GTEX" files, byte-swapped when built big-endian), a
// font tracker with reference counts, UTF-8 string drawing and measuring, escape sequences that draw
// gArt pictures inline ("esc_seq.val"), outlined text, word-wrapped and vertical text, and a buffer of
// text drawn later in-game. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/blendpair.h"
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

#include "game/arraybase.h"

template <class T, int N>
class FixedArray : public ArrayBase<T> {
public:
    FixedArray(void) {
        this->data = buf;
        this->cap = N;
        this->count = 0;
    }
    T buf[N];  // offset 0xC
};

typedef void (*XformFn)(f32 x, f32 y, f32* ox, f32* oy);
typedef void (*DrawFn)(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);

extern "C" {
int vsprintf(char* buf, const char* fmt, va_list args);
int sprintf(char* buf, const char* fmt, ...);
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, size_t n);
extern "C++" void* operator new(unsigned long size, const char* tag);
extern "C++" void* operator new[](unsigned long size, const char* tag);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal
int ResourceExists(const char* name);       // file exists
void* ResourceGet(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
void ReleaseResource(void* p);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
s32 LoadTextureByName(const char* name, s32 key);
s32 LoadTextureResourceHeader(const char* name, const char* data);
void gxForgetTexture(s32 tex);
void DestroyTextureEntry(s32 tex);

u32 ApplyTopUIAlpha(u32 color);
void SetUIVertex(UIVert* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);


  // width
  // height
void BeginTexturedDrawWithMatrix(s32 tex, const void* m);
void BeginTexturedDrawWorld(s32 tex);
void Begin2DDraw(s32 tex);
void EndTexturedDraw(void);
void fn_802C8DB8(UIVert* v, int nv, const u16* idx, int ni);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int row);
void EndStripDraw(void);
}

template <bool HasFirstByte>
static inline u16 DecodeUTF8Impl(const char* s, const char** next, const u8* first) {
    const u8& b = HasFirstByte ? *first : reinterpret_cast<const u8*>(s)[0];
    const char* n;
    u16 r;
    if ((b & 0xF0) == 0xE0) {
        r = ((b & 0xF) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        n = s + 3;
    } else if ((b & 0xE0) == 0xC0) {
        n = s + 2;
        r = ((b & 0x1F) << 6) | ((u8)s[1] & ~0xC0);
    } else {
        r = b & 0x7F;
        n = s + 1;
    }
    *next = n;
    return r;
}

static inline u16 DecodeUTF8(const char* s, const char** next, const u8& b) {
    return DecodeUTF8Impl<true>(s, next, &b);
}

static inline u16 DecodeUTF8(const char* s, const char** next) {
    return DecodeUTF8Impl<false>(s, next, NULL);
}

static inline const char* ReadUTF8(const char* s, u16* c) {
    u8 b = s[0];
    if ((b & 0xF0) == 0xE0) {
        *c = ((b & 0xF) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        return s + 3;
    }
    if ((b & 0xE0) == 0xC0) {
        *c = ((b & 0x1F) << 6) | ((u8)s[1] & ~0xC0);
        return s + 2;
    }
    *c = b & 0x7F;
    return s + 1;
}


class UnkStaticFF00 {
public:
    UnkStaticFF00(void) { value = 0xFF000000; }
    u32 value;
};

static inline void SwapUV(Glyph* g) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian file data is already native (see byteswap.h)
#endif
    u8* b = (u8*)&g->u0;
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

ModuleTag lbl_8055F038;

static const u16 lbl_8055F040 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055F042 = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055F044 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
UnkStatic7F lbl_8055F048;
UnkStaticFF00 lbl_8055F04C;
u32 lbl_8055F050;          // the current text colour
IngameText gIngameText;   // the in-game text font and count
FixedArray<EscSeq, 48> gTextEscapeSequences;
FixedArray<ArtItem, 16> lbl_8049846C;
UnkStaticFF00 lbl_8055F060;  // the outline colour mask
u8 lbl_8055F064;
FontTracker* gFontTrackerPtr;  // the loaded fonts
TextItem* gIngameTextBuffer;     // the in-game text buffer
XformFn lbl_8055F070;       // the screen transform for 3D text
bool lbl_8055F074;          // drawing black text

extern "C" {

void DrawFormattedTextWithEscapes(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);
void RenderTextWithFormatting(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);


void DrawGlyphCharacter(GTextFont* f, u16 c, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
void CalculateTextAlignmentOffset(const char* s, GTextFont* f, f32* x, f32* y, int align, f32 scale, f32 xs);
void BeginFontUi(GTextFont* f, u32 color);
void BindGTextFont(GTextFont* f, const UIXform* m, u32 color);
void BeginFontWorld(GTextFont* f, u32 color);
void fn_80233EBC(void);
void DrawGlyphQuad(GTextFont* f, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);

void QueueText(const char* s, u32 color, int align, int wide, f32 x, f32 y, f32 scale);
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

void RegisterFontEntry(GTextFont* f, const char* name) {
    FontEntry* e = &gFontTrackerPtr->e[gFontTrackerPtr->count++];
    e->font = f;
    e->refs = 1;
    e->name = (char*)operator new[](0x40, "font name");
    strcpy(e->name, name);
}

int ReleaseFontEntry(int idx) {
    FontEntry* e = &gFontTrackerPtr->e[idx];
    if (--e->refs < 1) {
        gxForgetTexture(e->font->tex);
        ReleaseResource(e->font);
        operator delete[](e->name);
        gFontTrackerPtr->e[idx] = gFontTrackerPtr->e[--gFontTrackerPtr->count];
        return 1;
    }
    return 0;
}

int ForgetFontEntry(GTextFont* f) {
    FontEntry* e = gFontTrackerPtr->e;
    for (int i = 0; i < gFontTrackerPtr->count; e++, i++) {
        if (e->font == f) {
            return ReleaseFontEntry(i);
        }
    }
    DebugPrint("gText: I don't remember the font %p I was asked to forget", f);
    return 0;
}

void fn_80231714(u32* color) {}

u32 ApplyOutlineColor(u32 c) {
    u32 m = lbl_8055F060.value;
    return ARGB(c >> 24, m >> 16, m >> 8, m);
}

GTextFont* LoadOutlineFont(const char* name) {
    char buf[24];
    sprintf(buf, "_ol_%s", name);
    if (ResourceExists(buf)) {
        return gTextGetFont(buf);
    }
    return NULL;
}


static inline void XformVec(const UIXform* m, const VecP* in, VecP* out) {
    if (out == in) {
        f32 x = Dot3(in->x, m->basis.m[0][0], in->y, m->basis.m[1][0], in->z, m->basis.m[2][0]);
        f32 y = Dot3(in->x, m->basis.m[0][1], in->y, m->basis.m[1][1], in->z, m->basis.m[2][1]);
        f32 z = Dot3(in->x, m->basis.m[0][2], in->y, m->basis.m[1][2], in->z, m->basis.m[2][2]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->basis.m[0][0], in->y, m->basis.m[1][0], in->z, m->basis.m[2][0]);
        out->y = Dot3(in->x, m->basis.m[0][1], in->y, m->basis.m[1][1], in->z, m->basis.m[2][1]);
        out->z = Dot3(in->x, m->basis.m[0][2], in->y, m->basis.m[1][2], in->z, m->basis.m[2][2]);
    }
}

}


extern "C" {

/* Helper name unproven */
static inline ArtItem* ItemAt(int i) {
    return &lbl_8049846C.data[i];
}

void DrawUiArtItems(const UIXform* m) {
    for (int i = 0; i < lbl_8049846C.count; i++) {
        ArtItem* it = ItemAt(i);
        EscSeq* e = &gTextEscapeSequences.data[it->esc];
        u32 color = e->takeColor ? it->color : ApplyTopUIAlpha((it->color & 0xFF000000) | 0xFFFFFF);
        if (e->art) {
            VecP p;
            p.Set(it->x, it->y, it->z);
            if (m) {
                XformVec(m, &p, &p);
                p.x += m->translation.v[0];
                p.y += m->translation.v[1];
                p.z += m->translation.v[2];
            }
            f32 s = GetTopUIContext()->scale;
            s = (s > 0.001f) ? s : 0.001f;
            f32 k = 1.0f / s;
#ifdef __MWERKS__
            // Retail calls gArt's draw with the position before idx (this unit's own prototype; on PowerPC the floats and
            // ints travel in separate registers, so it reaches DrawArtPictureRect(s, x, y, z, w, h, idx, color) unchanged).
            ((void (*)(gArtSet*, f32, f32, f32, int, u32, f32, f32))DrawArtPictureRect)(e->art, p.x - 0.5f * (k * it->w - it->w),
                p.y + 0.5f * (k * it->h - it->h), p.z, e->artIdx, color, k * it->w, k * it->h);
#else
            /* PORT: MWCC path keeps retail's argument order (registers), see the comment above */
            DrawArtPictureRect(e->art, p.x - 0.5f * (k * it->w - it->w), p.y + 0.5f * (k * it->h - it->h), p.z, k * it->w, k * it->h, e->artIdx, color);
#endif
        } else {
            if (m) {
                BeginTexturedDrawWithMatrix(gTextEscapeSequences.data[it->esc].tex, m);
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
    lbl_8049846C.count = 0;
}

void ClearEscArtQueue(void) { lbl_8049846C.count = 0; }

static inline const char* EName(const EscSeq* e) { return e->name; }

static inline int EscDraw(const char* s, f32 x, f32 y, f32 z, f32 h, u32 color, f32* adv) {
    if (*s == '\\') {
        ArtItem* it;
        for (int i = 0; i < gTextEscapeSequences.count; i++) {
            EscSeq* e = &gTextEscapeSequences.data[i];
            if (strncasecmp(s + 1, EName(e), strlen(gTextEscapeSequences.data[i].name)) == 0) {
                it = &lbl_8049846C.data[lbl_8049846C.count++];
                f32 post = 0.0f;
                it->esc = i;
                if (e->art) {
                    f32 k = h / GetArtHeight(e->art, e->artIdx);
                    it->h = h * e->scale;
                    it->w = (k * e->scale) * GetPictureWidth(e->art, e->artIdx);
                    post = e->scale * (e->postspace * k);
                } else {
                    it->w = h * e->scale;
                    it->h = h * e->scale;
                }
                it->x = x;
                const f32 dy = 0.5f * (it->h - h);
                it->y = y + dy;
                it->z = z;
                it->color = color;
                if (adv) {
                    *adv = it->w + post;
                }
                return strlen(e->name) + 1;
            }
        }
    }
    return 0;
}

static inline const char* EscName(const int& i) { return gTextEscapeSequences.data[i].name; }

static inline EscSeq* GetEscapeEntry(int i) { return &gTextEscapeSequences.data[i]; }

static inline int EscAdv(const char* const& s, f32 h, double& adv, EscSeq*& e) {
    if (*s == '\\') {
        int i;
        for (i = 0; i < gTextEscapeSequences.count; i++) {
            const char* const& name = gTextEscapeSequences.data[i].name;
            if (strncasecmp(s + 1, name, strlen(name)) == 0) {
                e = GetEscapeEntry(i);
                if (e->art) {
                    f32 k = h / GetArtHeight(e->art, e->artIdx);
                    const f32 width = GetPictureWidth(e->art, e->artIdx);
                    const f32 assetScale = e->scale;
                    const f32 postspace = e->postspace;
                    adv = assetScale * (k * width) + assetScale * (postspace * k);
                } else {
                    adv = h * e->scale;
                }
                return strlen(EscName(i)) + 1;
            }
        }
    }
    return 0;
}

void DrawFormattedTextWithEscapes(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* p = s;
    strlen(p);
    while (*p) {
        EscSeq* e;
        double adv = h;
        int skip = EscAdv(p, h, adv, e);
        if (skip > 0) {
            p += skip;
            x += (f32)adv;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(p, &next, *reinterpret_cast<const u8*>(p));
        Glyph* g = &f->glyphs[c];
        x += xs * (scale * g->pre);
        p += next - p;
        f32 tx, ty;
        if (lbl_8055F074) {
            lbl_8055F070(x - 2.0f, 2.0f + y, &tx, &ty);
            tx += 2.0f;
            ty -= 2.0f;
        } else {
            lbl_8055F070(x, y, &tx, &ty);
        }
        DrawGlyphCharacter(f, c, tx, ty + h, tx + scale * f->glyphs[c].width, ty, z);
        x += scale * f->glyphs[c].width;
        x += spacing + xs * (scale * f->glyphs[c].post);
    }
}

void RenderTextWithFormatting(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* p = s;
    strlen(p);
    while (*p) {
        f32 adv = h;
        int skip = EscDraw(p, x, y + h, z, h, lbl_8055F050, &adv);
        if (skip > 0) {
            p += skip;
            x += adv;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(p, &next, *reinterpret_cast<const u8*>(p));
        Glyph* g = &f->glyphs[c];
        x += xs * (scale * g->pre);
        p += next - p;
        DrawGlyphCharacter(f, c, x, y + h, x + scale * g->width, y, z);
        x += scale * f->glyphs[c].width;
        x += spacing + xs * (scale * f->glyphs[c].post);
    }
}

void fn_80232024(const char** s, u32* color) {
    const char* p = *s;
    if ((u8)*p == 1) {
        *s = p + 1;
    }
}

DrawFn lbl_8055B9A8 = RenderTextWithFormatting;
void DrawOutlinedText(const char* s, GTextFont* f, u32 color, int align, const UIXform* m, f32 x, f32 y, f32 scale, f32 z,
                 f32 xs, f32 spacing) {
    u32 c;
    f32 py;
    f32 px;
    const char* str;
    int passes;
    str = s;
    px = x;
    py = y;
    c = color;
    lbl_8055F074 = color == 0xFF000000;
    fn_80232024(&str, &c);
    passes = 1;
    if (f->outline) {
        passes = 2;
    }
    f32 lh = f->height * scale * GetTopUIContext()->scale;
    CalculateTextAlignmentOffset(str, f, &px, &py, align, scale, xs);
    while (passes > 0) {
        const bool outline = passes == 2;
        GTextFont* ff = f;
        u32 cc = c;
        if (outline) {
            ff = f->outline;
            cc = ApplyOutlineColor(cc);
        }
        if (m) {
            BindGTextFont(ff, m, cc);
        } else {
            BeginFontUi(ff, cc);
        }
        lbl_8055B9A8(str, ff, px, py, z, lh, scale * GetTopUIContext()->scale, xs, spacing);
        fn_80233EBC();
        if (outline) {
            ClearEscArtQueue();
        } else {
            DrawUiArtItems(m);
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
    EscSeq* e;
    ValueTable* t;
    ValueNode* n;
    int i;
    gTextEscapeSequences.count = 0;
    t = TryLoadValueTable("esc_seq.val");
    if (t) {
        for (i = 0; (n = t->GetChild(i)) != NULL; i++) {
            if (strcasecmp(n->GetName(), "esc_seq") == 0) {
                e = &gTextEscapeSequences.data[gTextEscapeSequences.count++];
                e->name = n->GetValue("seq");
                if (n->Has("art") && n->Has("art_idx")) {
                    e->art = gArtGet(n->GetValue("art"));
                    e->artIdx = n->GetIntValue("art_idx");
                    e->postspace = n->GetFloat("art_postspace", 0.0f);
                    e->tex = -1;
                } else {
                    e->art = NULL;
                    e->artIdx = 0;
                    e->postspace = 0.0f;
                    e->tex = LoadTextureByName(n->GetValue("tex"), 0);
                }
                e->scale = n->GetFloat("scale", 1.0f);
                e->takeColor = n->GetBool("take_color", 0);
            }
        }
        FreeValueTable(t);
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
        FontEntry* e = &gFontTrackerPtr->e[i];
        DebugPrint("gText: font %s gone but not forgotten", e->name);
        DestroyTextureEntry(e->font->tex);
        ReleaseResource(e->font);
        operator delete[](e->name);
    }
    operator delete(gFontTrackerPtr);
    gFontTrackerPtr = NULL;
}

GTextFont* gTextGetFont(const char* name) {
    int idx = FindFontEntryByName(name);
    if (idx >= 0) {
        FontEntry* e = &gFontTrackerPtr->e[idx];
        e->refs++;
        e->font->outline = LoadOutlineFont(name);
        return e->font;
    }
    u8 ok = 0;
    u8 swapped = 0;
    u32 size = 0;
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
        SwapWordV(&f->unk14);
        SwapWordV(&f->glyphs);
        SwapWordV(&f->texName);
        f->glyphs = (Glyph*)((u8*)f->glyphs + (u32)f);
        f->texName = (char*)((u8*)f->texName + (u32)f);
        for (int i = 0; i < f->count; i++) {
            SwapUV(&f->glyphs[i]);
            SwapWordV(&f->glyphs[i].pre);
            SwapWordV(&f->glyphs[i].post);
            SwapWordV(&f->glyphs[i].width);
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

void ReleaseGTextFont(GTextFont* f) {
    if (f->outline && ForgetFontEntry(f->outline)) {
        f->outline = NULL;
    }
    ForgetFontEntry(f);
}

void SetInputMask(u32 mask) { lbl_8055F060.value = mask; }

void SetDefaultOutlineColor(void) { lbl_8055F060.value = lbl_8055F04C.value; }

static inline int EscWidth(const char* s, const int& i, f32& h, double& adv) {
    EscSeq* e;
    if ((s8)s[i] == '\\') {
        for (int j = 0; j < gTextEscapeSequences.count; j++) {
            if (strncasecmp(s + i + 1, gTextEscapeSequences.data[j].name, strlen(gTextEscapeSequences.data[j].name)) == 0) {
                e = &gTextEscapeSequences.data[j];
                if (e->art) {
                    h /= (GetArtHeight(e->art, e->artIdx));
                    f32 wd = GetPictureWidth(e->art, e->artIdx);
                    adv = e->scale * (h * wd) + e->scale * (e->postspace * h);
                } else {
                    adv = h * e->scale;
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

f32 CalculateTextWidth(GTextFont* f, const char* s, f32 xs) {
    f32 h;
    f32 w;
    f32 gaps;
    if (s == NULL) {
        return 0.0f;
    }
    int i;
    w = 0.0f;
    gaps = 0.0f;
    i = 0;
    strlen(s);
    while (s[i]) {
        GTextAdv adv;
        adv.v = (f32)f->height;
        h = f->height;
        int skip = EscWidth(s, i, h, adv.v);
        if (skip) {
            i += skip;
            w += (f32)adv.v;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(s + i, &next);
        Glyph* g = &f->glyphs[c];
        w += g->width;
        i += next - (s + i);
        gaps = (g->pre + g->post) + gaps;
    }
    gaps *= xs;
    return (w + gaps) * GetTopUIContext()->scale;
}

int GetGTextFontHeight(GTextFont* f) { return f->height; }

int fn_80232B78(GTextFont* f) { return f->b5; }

void SetTextTransform(XformFn fn) {
    lbl_8055F070 = fn;
    lbl_8055B9A8 = (fn == NULL) ? RenderTextWithFormatting : DrawFormattedTextWithEscapes;
}

void DrawColoredText(const char* text, GTextFont* f, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        DrawOutlinedText(text, f, c, align, NULL, x, y, scale, z, xs, 0.0f);
    }
}

void DrawTextJustified(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 scale, f32 width, f32 z,
                 f32 xs) {
    u32 c = color;
    f32 spacing = width - scale * CalculateTextWidth(f, text, xs);
    spacing /= strlen(text);
    fn_80231714(&c);
    if (*text) {
        DrawOutlinedText(text, f, c, align, NULL, x, y, scale, z, xs, spacing);
    }
}

void DrawGTextXform(const char* text, GTextFont* f, u32 color, int align, const UIXform* m, f32 x, f32 y, f32 scale,
                 f32 z, f32 xs) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        DrawOutlinedText(text, f, c, align, m, x, y, scale, z, xs, 0.0f);
    }
}

void DrawTextWithOutline(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 scale, f32 z, f32 xs) {
    int i;
    u32 c;
    f32 py;
    f32 px = x;
    py = y;
    c = color;
    fn_80231714(&c);
    if (*text) {
        f32 lh;
        int passes;
        lh = f->height * scale * GetTopUIContext()->unk34;
        CalculateTextAlignmentOffset(text, f, &px, &py, align, scale, xs);
        f32 x0 = px;
        strlen(text);
        for (passes = (f->outline != NULL) + 1; passes > 0; passes--) {
            u32 cc = c;
            GTextFont* ff = f;
            px = x0;
            i = 0;
            if (passes == 2) {
                ff = f->outline;
                cc = ApplyOutlineColor(c);
            }
            BeginFontWorld(ff, cc);
            while (text[i]) {
                u16 ch;
                const char* next;
                Glyph* g;
                next = text + i;
                ch = DecodeUTF8(next, &next, *reinterpret_cast<const u8*>(next));
                g = &ff->glyphs[ch];
                px += (scale * g->pre) * xs;
                DrawGlyphCharacter(ff, ch, px, py - lh, px + scale * ff->glyphs[ch].width, py, z);
                px += scale * ff->glyphs[ch].width;
                px += xs * (scale * ff->glyphs[ch].post);
                i += next - (text + i);
            }
            fn_80233EBC();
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

void DrawWrappedText(const char* text, GTextFont* f, u32 color, int align, int ingame, f32 x, f32 y, f32 maxw, f32 scale,
                 f32 z, f32 xs) {
    const char* p = text;
    int line = 0;
    strlen(p);
    char buf[0x200];
    while (*p) {
        const char* start = p;
        memset(buf, 0, sizeof(buf));
        int n = 0;
        while (scale * CalculateTextWidth(f, buf, xs) < maxw && *p && *p != '\n' && *p != '|') {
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
        f32 yy = y - line++ * (scale * GetGTextFontHeight(f));
        if (!ingame) {
            DrawColoredText(buf, f, x, yy, color, align, scale, z, xs);
        } else {
            QueueText(buf, color, align, 0, x, yy, scale);
        }
    }
}

#pragma push
#pragma opt_dead_assignments off  // Retain the initial UTF-8 scan for the alignment pass, as in retail.
void DrawTextWithOutlineAndAlignment(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 scale, f32 z) {
    fn_80231714(&color);
    f32 y0 = y;
    strlen(text);
    if (*text) {
        f32 lh = f->height * scale;
        const char* next;
        DecodeUTF8(text, &next);
        f32 w;
        if (align & 1) {
            w = 0.0f;
        } else if (align & 2) {
            w = CalculateTextWidth(f, text, 1.0f);
        } else if (align & 4) {
            w = CalculateTextWidth(f, text, 1.0f);
        }
        if (align & 8) {
            x += f->height * scale;
        } else if (align & 0x20) {
            x += f->b6 * scale;
        } else if (align & 0x10) {
            x += f->height * scale / 2.0f;
        }
        int i;
        for (int passes = (f->outline != NULL) + 1; passes > 0; passes--) {
            y = y0;
            i = 0;
            GTextFont* ff = f;
            u32 cc = color;
            if (passes == 2) {
                ff = f->outline;
                cc = ApplyOutlineColor(cc);
            }
            BeginFontUi(ff, cc);
            while (text[i]) {
                const char* nx;
                const char* p = text + i;
                u16 ch = DecodeUTF8(p, &nx, *reinterpret_cast<const u8*>(p));
                Glyph* g = &ff->glyphs[ch];
                y -= scale * g->pre;
                DrawGlyphQuad(ff, ch, x, y, z, x + lh, y - scale * g->width, z);
                i += nx - (text + i);
                y -= scale * (ff->glyphs[ch].width + ff->glyphs[ch].post);
            }
            fn_80233EBC();
        }
    }
}
#pragma pop



void fn_802335F0(const char* text, GTextFont* f, f32 x, f32 y) { DrawTextScaled1(text, f, -1, 9, x, y, 0.0f); }

void DrawTextScaled1(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 z) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        DrawOutlinedText(text, f, c, align, NULL, x, y, 1.0f, z, 1.0f, 0.0f);
    }
}

void PrintfGText(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, z);
    vsprintf(buf, fmt, ap);
    DrawTextScaled1(buf, f, color, align, x, y, z);
}

void PrintFormattedText(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, f, x, y, color, align, scale, z, xs);
}

// PROVISIONAL-GTEXT-CROSSCLASS-SOURCE-ORDER: register-class sequences and last fixed vararg unchanged; original order unproven.
void PrintfGTextXform(GTextFont* f, f32 x, f32 y, f32 z, u32 color, int align, const UIXform* m, const char* fmt,
                 f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawGTextXform(buf, f, color, align, m, x, y, scale, z, xs);
}

void DrawOutlinedTextF(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawTextWithOutline(buf, f, color, align, x, y, scale, z, xs);
}

void DrawGlyphCharacter(GTextFont* f, u16 c, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    if (c != ' ') {
        u32 color = lbl_8055F050;
        UIVert v[4];
        SetUIVertex(&v[0], color, x0, y0, z, f->glyphs[c].u0, f->glyphs[c].v0);
        SetUIVertex(&v[1], color, x1, y0, z, f->glyphs[c].u1, f->glyphs[c].v0);
        SetUIVertex(&v[2], color, x0, y1, z, f->glyphs[c].u0, f->glyphs[c].v1);
        SetUIVertex(&v[3], color, x1, y1, z, f->glyphs[c].u1, f->glyphs[c].v1);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        fn_802C8DB8(v, 4, idx, 6);
    }
}

void CalculateTextAlignmentOffset(const char* s, GTextFont* f, f32* x, f32* y, int align, f32 scale, f32 xs) {
    if (align & 1) {
        const char* next;
        u16 c = DecodeUTF8(s, &next, *reinterpret_cast<const u8*>(s));
        *x -= f->glyphs[c].pre;
    } else if (align & 2) {
        *x -= scale * CalculateTextWidth(f, s, xs);
    } else if (align & 4) {
        *x -= scale * CalculateTextWidth(f, s, xs) / 2.0f;
    }
    f32 cs = GetTopUIContext()->scale;
    if (align & 8) {
        *y -= cs * (f->height * scale);
    } else if (align & 0x20) {
        *y -= cs * (f->b6 * scale);
    } else if (align & 0x10) {
        *y -= cs * (f->height * scale) / 2.0f;
    }
}

void BeginFontUi(GTextFont* f, u32 color) {
    UIContext* ctx = GetTopUIContext();
    lbl_8055F050 = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(f->tex, ctx);
}

void BindGTextFont(GTextFont* f, const UIXform* m, u32 color) {
    lbl_8055F050 = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(f->tex, m);
}

void BeginFontWorld(GTextFont* f, u32 color) {
    lbl_8055F050 = ApplyTopUIAlpha(color);
    Begin2DDraw(f->tex);
}

void fn_80233EBC(void) { EndTexturedDraw(); }

void DrawGlyphQuad(GTextFont* f, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    if (c != ' ') {
        u32 color = lbl_8055F050;
        UIVert v[4];
        SetUIVertex(&v[0], color, x0, y0, z0, f->glyphs[c].u0, f->glyphs[c].v1);
        SetUIVertex(&v[1], color, x1, y0, z0, f->glyphs[c].u0, f->glyphs[c].v0);
        SetUIVertex(&v[2], color, x0, y1, z1, f->glyphs[c].u1, f->glyphs[c].v1);
        SetUIVertex(&v[3], color, x1, y1, z1, f->glyphs[c].u1, f->glyphs[c].v0);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        fn_802C8DB8(v, 4, idx, 6);
    }
}

f32 CalculateTextRenderWidth(int idx) {
    f32 w = 0.0f;
    f32 gaps = 0.0f;
    int i = 0;
    GTextFont* f = gIngameText.font;
    const char* s = gIngameTextBuffer[idx].text;
    strlen(s);
    while (s[i]) {
        GTextAdv adv;
        adv.v = (f32)f->height;
        f32 h = f->height;
        int skip = EscWidth(s, i, h, adv.v);
        if (skip) {
            i += skip;
            w += (f32)adv.v;
            continue;
        }
        const char* next;
        u16 c = DecodeUTF8(s + i, &next);
        Glyph* g = &f->glyphs[c];
        i += next - (s + i);
        w += g->width;
        gaps += g->pre + g->post;
    }
    w *= gIngameTextBuffer[idx].scale;
    gaps *= gIngameTextBuffer[idx].xs;
    return w + gaps;
}

void AdjustTextAlignment(int idx, int align) {
    GTextFont* f = gIngameText.font;
    f32 scale = gIngameTextBuffer[idx].scale;
    f32 xs = gIngameTextBuffer[idx].xs;
    if (align & 1) {
        const char* next;
        const char* p = gIngameTextBuffer[idx].text;
        u16 c = DecodeUTF8(p, &next, *reinterpret_cast<const u8*>(p));
        gIngameTextBuffer[idx].x -= xs * f->glyphs[c].pre;
    } else if (align & 2) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx);
    } else if (align & 4) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx) / 2.0f;
    }
    if (align & 8) {
        gIngameTextBuffer[idx].y -= f->height * scale;
    } else if (align & 0x20) {
        gIngameTextBuffer[idx].y -= f->b6 * scale;
    } else if (align & 0x10) {
        gIngameTextBuffer[idx].y -= f->height * scale / 2.0f;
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

void fn_802344C4(u8 v) { lbl_8055F064 = v; }

void QueueText(const char* s, u32 color, int align, int wide, f32 x, f32 y, f32 scale) {
    u32 c;
    const char* str = s;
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
    TextItem* it = gIngameTextBuffer;
    int n = gIngameText.count;
    int total = 0;
    for (int i = 0; i < n; it++, i++) {
        total += strlen(it->text);
    }
    return total;
}

/* Helper name unproven */
static inline const char* ItemText(TextItem* const& items, const int& idx) { return items[idx].text; }

/* Helper name unproven */
static inline u16 DecodeUTF8WithLength(const char* p, int& len) {
    const char* next;
    u16 c = DecodeUTF8(p, &next);
    len = next - p;
    return c;
}

void RenderTextWithOutline(void) {
    struct DrawState {
        GTextFont* f;
        u32* cp;
        int len;
    } state;
    TextItem* it;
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
                it = &gIngameTextBuffer[i];
                f32 h = state.f->height * it->scale;
                f32 y1;
                f32 y0 = it->y;
                y1 = h + y0;
                int j;
                if (passes == 2) {
                    state.cp = &it->masked;
                } else {
                    state.cp = &it->color;
                }
                f32 x = it->x;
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
                    x += it->xs * state.f->glyphs[c].pre;
                    f32 x1 = x + it->scale * state.f->glyphs[c].width;
                    if (c != ' ') {
                        AddStripDrawVertex(x, y1, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v0, *state.cp, 0);
                        AddStripDrawVertex(x1, y1, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v0, *state.cp, 0);
                        AddStripDrawVertex(x, y0, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v1, *state.cp, 1);
                        AddStripDrawVertex(x1, y0, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v1, *state.cp, 1);
                    }
                    j += state.len;
                    x += it->scale * state.f->glyphs[c].width;
                    x += it->xs * state.f->glyphs[c].post;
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

void DrawTextFormatted(GTextStyle* st, const char* fmt, f32 x, f32 y, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, y);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, st->font, x, y, st->color, st->align, st->scale, 1.0f, st->xs);
}

// Unused (the canvas path was removed): MWCC drops the function and keeps its string.
static void gTextPrintfIntoCanvas(void) {
    GamePanic("gTextPrintfIntoCanvas: WTF is wrong with you? gxCanvas is so 1997.");
}

}  // extern "C"
