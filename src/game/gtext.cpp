#include "game/gart.h"
// gText (0x80231504-0x80234D44): bitmap fonts ("GTEX" files, byte-swapped when built big-endian), a
// font tracker with reference counts, UTF-8 string drawing and measuring, escape sequences that draw
// gArt pictures inline ("esc_seq.val"), outlined text, word-wrapped and vertical text, and a buffer of
// text drawn later in-game. Names are guesses apart from the strings.
#include "game/common.h"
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
    /* Helper name unproven */
    void Advance() { count++; }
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
void fn_802E30C8(const char* fmt, ...);  // debug print
void fn_802E317C(const char* fmt, ...);  // fatal
int fn_8012C33C(const char* name);       // file exists
void* fn_8012C370(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
void fn_8012C4D8(void* p);
ValueTable* fn_80131810(const char* name);
void fn_80131818(ValueTable* t);
s32 fn_802CAC28(const char* name, s32 key);
s32 LoadTextureResourceHeader(const char* name, const char* data);
void gxForgetTexture(s32 tex);
void fn_802CB228(s32 tex);

u32 fn_80230B9C(u32 color);
void fn_80231380(UIVert* v, u32 color, f32 x, f32 y, f32 z, f32 u, f32 w);


  // width
  // height
void fn_802C8B98(s32 tex, const void* m);
void fn_802C8BD0(s32 tex);
void fn_802C8C04(s32 tex);
void fn_802C8D74(void);
void fn_802C8DB8(UIVert* v, int nv, const u16* idx, int ni);
int fn_802C8DBC(int n);
void fn_802C8E00(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int row);
void fn_802C8E48(void);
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

inline u16 TextShort(u16 v) { return v; }  /* Helper name unproven */

u16 lbl_8055F040 = TextShort(0x100);
u16 lbl_8055F042 = TextShort(0x405);
u16 lbl_8055F044 = TextShort(0x401);
UnkStatic7F lbl_8055F048;
UnkStaticFF00 lbl_8055F04C;
u32 lbl_8055F050;          // the current text colour
IngameText lbl_8055F058;   // the in-game text font and count
FixedArray<EscSeq, 48> lbl_80497F14;
FixedArray<ArtItem, 16> lbl_8049846C;
UnkStaticFF00 lbl_8055F060;  // the outline colour mask
u8 lbl_8055F064;
FontTracker* lbl_8055F068;  // the loaded fonts
TextItem* lbl_8055F06C;     // the in-game text buffer
XformFn lbl_8055F070;       // the screen transform for 3D text
bool lbl_8055F074;          // drawing black text

extern "C" {

void DrawFormattedTextWithEscapes(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);
void RenderTextWithFormatting(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);


void DrawGlyphCharacter(GTextFont* f, u16 c, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
void CalculateTextAlignmentOffset(const char* s, GTextFont* f, f32* x, f32* y, int align, f32 scale, f32 xs);
void fn_80233DD8(GTextFont* f, u32 color);
void fn_80233E34(GTextFont* f, const UIXform* m, u32 color);
void fn_80233E80(GTextFont* f, u32 color);
void fn_80233EBC(void);
void DrawGlyphQuad(GTextFont* f, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);

void fn_802344CC(const char* s, u32 color, int align, int wide, f32 x, f32 y, f32 scale);
void RenderTextWithOutline(void);

int fn_80231504(int) { return 0; }

int fn_8023150C(const char* name) {
    for (int i = 0; i < lbl_8055F068->count; i++) {
        if (strcasecmp(lbl_8055F068->e[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void RegisterFontEntry(GTextFont* f, const char* name) {
    FontEntry* e = &lbl_8055F068->e[lbl_8055F068->count++];
    e->font = f;
    e->refs = 1;
    e->name = (char*)operator new[](0x40, "font name");
    strcpy(e->name, name);
}

int ReleaseFontEntry(int idx) {
    FontEntry* e = &lbl_8055F068->e[idx];
    if (--e->refs < 1) {
        gxForgetTexture(e->font->tex);
        fn_8012C4D8(e->font);
        operator delete[](e->name);
        lbl_8055F068->e[idx] = lbl_8055F068->e[--lbl_8055F068->count];
        return 1;
    }
    return 0;
}

int fn_802316A4(GTextFont* f) {
    FontEntry* e = lbl_8055F068->e;
    for (int i = 0; i < lbl_8055F068->count; e++, i++) {
        if (e->font == f) {
            return ReleaseFontEntry(i);
        }
    }
    fn_802E30C8("gText: I don't remember the font %p I was asked to forget", f);
    return 0;
}

void fn_80231714(u32* color) {}

u32 fn_80231718(u32 c) {
    u32 m = lbl_8055F060.value;
    return (c & 0xFF000000) | (((m >> 16) & 0xFF) << 16) | (((m >> 8) & 0xFF) << 8) | (m & 0xFF);
}

GTextFont* LoadOutlineFont(const char* name) {
    char buf[24];
    sprintf(buf, "_ol_%s", name);
    if (fn_8012C33C(buf)) {
        return fn_80232578(buf);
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
static inline ArtItem* ItemAt(int off) {
    return (ArtItem*)((u8*)lbl_8049846C.data + off);
}

void DrawUiArtItems(const UIXform* m) {
    int off;
    int i = 0;
    off = 0;
    for (; i < lbl_8049846C.count; off += sizeof(lbl_8049846C.data[0]), i++) {
        ArtItem* it = ItemAt(off);
        EscSeq* e = &lbl_80497F14.data[it->esc];
        u32 color = e->takeColor ? it->color : fn_80230B9C((it->color & 0xFF000000) | 0xFFFFFF);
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
            // ints travel in separate registers, so it reaches fn_802354A0(s, x, y, z, w, h, idx, color) unchanged).
            ((void (*)(gArtSet*, f32, f32, f32, int, u32, f32, f32))fn_802354A0)(e->art, p.x - 0.5f * (k * it->w - it->w),
                p.y + 0.5f * (k * it->h - it->h), p.z, e->artIdx, color, k * it->w, k * it->h);
#else
            /* PORT: MWCC path keeps retail's argument order (registers), see the comment above */
            fn_802354A0(e->art, p.x - 0.5f * (k * it->w - it->w), p.y + 0.5f * (k * it->h - it->h), p.z, k * it->w, k * it->h, e->artIdx, color);
#endif
        } else {
            if (m) {
                fn_802C8B98(lbl_80497F14.data[it->esc].tex, m);
            } else {
                fn_802C8B98(lbl_80497F14.data[it->esc].tex, GetTopUIContext());
            }
            fn_802C8DBC(4);
            f32 x0 = it->x;
            f32 y0 = it->y;
            f32 x1 = x0 + it->w;
            f32 y1 = y0 - it->h;
            fn_802C8E00(x0, y0, it->z, 0.0f, 0.0f, color, 0);
            fn_802C8E00(x1, y0, it->z, 1.0f, 0.0f, color, 0);
            fn_802C8E00(x0, y1, it->z, 0.0f, 1.0f, color, 1);
            fn_802C8E00(x1, y1, it->z, 1.0f, 1.0f, color, 1);
            fn_802C8E48();
            fn_802C8D74();
        }
    }
    lbl_8049846C.count = 0;
}

void fn_80231ADC(void) { lbl_8049846C.count = 0; }

static inline const char* EName(const EscSeq* e) { return e->name; }

static inline f32 AddTextOffset(f32 position, f32 offset) { return position + offset; }

static inline int EscDraw(const char* s, f32 x, f32 y, f32 z, f32 h, u32 color, f32* adv) {
    if (*s == '\\') {
        ArtItem* it;
        for (int i = 0; i < lbl_80497F14.count; i++) {
            EscSeq* e = &lbl_80497F14.data[i];
            if (strncasecmp(s + 1, EName(e), strlen(lbl_80497F14.data[i].name)) == 0) {
                it = &lbl_8049846C.data[lbl_8049846C.count++];
                f32 post = 0.0f;
                it->esc = i;
                if (e->art) {
                    f32 k = h / GetArtHeight(e->art, e->artIdx);
                    it->h = h * e->scale;
                    it->w = (k * e->scale) * fn_80235EF0(e->art, e->artIdx);
                    post = e->scale * (e->postspace * k);
                } else {
                    it->w = h * e->scale;
                    it->h = h * e->scale;
                }
                it->x = x;
                const f32 dy = 0.5f * (it->h - h);
                it->y = AddTextOffset(y + h, dy);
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

/* Helper name unproven */
static inline int EscDrawT(const char* s, f32 x, f32 y, f32 z, f32 h, u32 color, f32* adv) {
    if (*s == '\\') {
        ArtItem* it;
        for (int i = 0; i < lbl_80497F14.count; i++) {
            EscSeq* e = &lbl_80497F14.data[i];
            if (strncasecmp(s + 1, EName(e), strlen(lbl_80497F14.data[i].name)) == 0) {
                it = &lbl_8049846C.data[lbl_8049846C.count++];
                f32 post = 0.0f;
                it->esc = i;
                if (e->art) {
                    f32 k = h / GetArtHeight(e->art, e->artIdx);
                    it->h = h * e->scale;
                    it->w = (k * e->scale) * fn_80235EF0(e->art, e->artIdx);
                    post = e->scale * (e->postspace * k);
                } else {
                    it->w = h * e->scale;
                    it->h = h * e->scale;
                }
                it->x = x;
                it->y = y + 0.5f * (it->h - h);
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

static inline const char* EscName(const int& i) { return lbl_80497F14.data[i].name; }

static inline EscSeq* GetEscapeEntry(int i) { return &lbl_80497F14.data[i]; }

static inline int EscAdv(const char* const& s, f32 h, double& adv, EscSeq*& e) {
    if (*s == '\\') {
        int i;
        for (i = 0; i < lbl_80497F14.count; i++) {
            const char* const& name = lbl_80497F14.data[i].name;
            if (strncasecmp(s + 1, name, strlen(name)) == 0) {
                e = GetEscapeEntry(i);
                if (e->art) {
                    f32 k = h / GetArtHeight(e->art, e->artIdx);
                    const f32 width = fn_80235EF0(e->art, e->artIdx);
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
        int skip = EscDraw(p, x, y, z, h, lbl_8055F050, &adv);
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
void fn_80232040(const char* s, GTextFont* f, u32 color, int align, const UIXform* m, f32 x, f32 y, f32 scale, f32 z,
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
            cc = fn_80231718(cc);
        }
        if (m) {
            fn_80233E34(ff, m, cc);
        } else {
            fn_80233DD8(ff, cc);
        }
        lbl_8055B9A8(str, ff, px, py, z, lh, scale * GetTopUIContext()->scale, xs, spacing);
        fn_80233EBC();
        if (outline) {
            fn_80231ADC();
        } else {
            DrawUiArtItems(m);
        }
        passes--;
    }
}

void InitializeFontSystem(void) {
    if (lbl_8055F068) {
        fn_802E317C("Font system already loaded! (gTextBegin() called twice)");
    }
    lbl_8055F068 = (FontTracker*)operator new(sizeof(FontTracker), "gtext:fontTracker");
    memset(lbl_8055F068, 0, sizeof(FontTracker));
}

void LoadEscapeSequenceData(void) {
    EscSeq* e;
    ValueTable* t;
    ValueNode* n;
    int i;
    lbl_80497F14.count = 0;
    t = fn_80131810("esc_seq.val");
    if (t) {
        for (i = 0; (n = t->GetChild(i)) != NULL; i++) {
            if (strcasecmp(n->GetName(), "esc_seq") == 0) {
                e = &lbl_80497F14.data[lbl_80497F14.count++];
                e->name = n->GetValue("seq");
                if (n->Has("art") && n->Has("art_idx")) {
                    e->art = fn_8023512C(n->GetValue("art"));
                    e->artIdx = n->GetIntValue("art_idx");
                    e->postspace = n->GetFloat("art_postspace", 0.0f);
                    e->tex = -1;
                } else {
                    e->art = NULL;
                    e->artIdx = 0;
                    e->postspace = 0.0f;
                    e->tex = fn_802CAC28(n->GetValue("tex"), 0);
                }
                e->scale = n->GetFloat("scale", 1.0f);
                e->takeColor = n->GetBool("take_color", 0);
            }
        }
        fn_80131818(t);
    }
}

void fn_8023243C(void) {
    for (int i = 0; i < lbl_80497F14.count; i++) {
        if (lbl_80497F14.data[i].art) {
            fn_80235380(lbl_80497F14.data[i].art);
        }
        if (lbl_80497F14.data[i].tex != -1) {
            gxForgetTexture(lbl_80497F14.data[i].tex);
        }
    }
    lbl_80497F14.count = 0;
}

void fn_802324D8(void) {
    for (int i = 0; i < lbl_8055F068->count; i++) {
        FontEntry* e = &lbl_8055F068->e[i];
        fn_802E30C8("gText: font %s gone but not forgotten", e->name);
        fn_802CB228(e->font->tex);
        fn_8012C4D8(e->font);
        operator delete[](e->name);
    }
    operator delete(lbl_8055F068);
    lbl_8055F068 = NULL;
}

GTextFont* fn_80232578(const char* name) {
    int idx = fn_8023150C(name);
    if (idx >= 0) {
        FontEntry* e = &lbl_8055F068->e[idx];
        e->refs++;
        e->font->outline = LoadOutlineFont(name);
        return e->font;
    }
    u8 ok = 0;
    u8 swapped = 0;
    u32 size = 0;
    u32 version;
    GTextFont* f = (GTextFont*)fn_8012C370(name, 'GTEX', &version, &size, &ok, &swapped);
    if (f != NULL) {
        if (version != 8) {
            fn_802E317C("gText: Font \"%s\" has bad version %d", name, version);
        }
        if (!ok) {
            fn_802E317C("Duplicate fonts allocated (%s).  Why? How? Arrrrrrggggg.", name);
        }
    } else {
        fn_802E30C8("gText: Null font %s!", name);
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
        fn_802E317C("gText: Texture name %s is longer than %d, it's %d", tex, 16, strlen(tex));
    }
    s32 t = LoadTextureResourceHeader(tex, f->texName);
    if (t == -1) {
        fn_802E30C8("gText: Failed to extract texture with font- returning NULL font.");
        return NULL;
    }
    f->tex = t;
    f->outline = LoadOutlineFont(name);
    RegisterFontEntry(f, name);
    return f;
}

void fn_802328D4(GTextFont* f) {
    if (f->outline && fn_802316A4(f->outline)) {
        f->outline = NULL;
    }
    fn_802316A4(f);
}

void SetInputMask(u32 mask) { lbl_8055F060.value = mask; }

void fn_80232930(void) { lbl_8055F060.value = lbl_8055F04C.value; }

static inline int EscWidth(const char* s, const int& i, f32& h, double& adv) {
    EscSeq* e;
    if ((s8)s[i] == '\\') {
        for (int j = 0; j < lbl_80497F14.count; j++) {
            if (strncasecmp(s + i + 1, lbl_80497F14.data[j].name, strlen(lbl_80497F14.data[j].name)) == 0) {
                e = &lbl_80497F14.data[j];
                if (e->art) {
                    h /= (GetArtHeight(e->art, e->artIdx));
                    f32 wd = fn_80235EF0(e->art, e->artIdx);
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

int fn_80232B70(GTextFont* f) { return f->height; }

int fn_80232B78(GTextFont* f) { return f->b5; }

void fn_80232B80(XformFn fn) {
    lbl_8055F070 = fn;
    lbl_8055B9A8 = (fn == NULL) ? RenderTextWithFormatting : DrawFormattedTextWithEscapes;
}

void DrawColoredText(const char* text, GTextFont* f, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        fn_80232040(text, f, c, align, NULL, x, y, scale, z, xs, 0.0f);
    }
}

void fn_80232C50(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 scale, f32 width, f32 z,
                 f32 xs) {
    u32 c = color;
    f32 spacing = width - scale * CalculateTextWidth(f, text, xs);
    spacing /= strlen(text);
    fn_80231714(&c);
    if (*text) {
        fn_80232040(text, f, c, align, NULL, x, y, scale, z, xs, spacing);
    }
}

void fn_80232D3C(const char* text, GTextFont* f, u32 color, int align, const UIXform* m, f32 x, f32 y, f32 scale,
                 f32 z, f32 xs) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        fn_80232040(text, f, c, align, m, x, y, scale, z, xs, 0.0f);
    }
}

/* Helper name unproven: resets the pen, the character index and the colour for one pass; the boundary is needed (in place: DrawTextWithOutline 100 -> 98.52) */
static inline f32 RestartLine(f32 x0, int& i, u32& cc, u32 c) {
    f32 px;
    px = x0;
    i = 0;
    cc = c;
    return px;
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
            GTextFont* ff;
            u32 cc;
            px = RestartLine(x0, i, cc, c);
            ff = f;
            if (passes == 2) {
                ff = f->outline;
                cc = fn_80231718(cc);
            }
            fn_80233E80(ff, cc);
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

void fn_80233010(const char* text, GTextFont* f, u32 color, int align, int ingame, f32 x, f32 y, f32 maxw, f32 scale,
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
        f32 yy = y - line++ * (scale * fn_80232B70(f));
        if (!ingame) {
            DrawColoredText(buf, f, x, yy, color, align, scale, z, xs);
        } else {
            fn_802344CC(buf, color, align, 0, x, yy, scale);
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
            x += Mul(f->height * scale, 0.5f);
        }
        int i;
        for (int passes = (f->outline != NULL) + 1; passes > 0; passes--) {
            y = y0;
            i = 0;
            GTextFont* ff = f;
            u32 cc = color;
            if (passes == 2) {
                ff = f->outline;
                cc = fn_80231718(cc);
            }
            fn_80233DD8(ff, cc);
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



void fn_802335F0(const char* text, GTextFont* f, f32 x, f32 y) { fn_80233600(text, f, -1, 9, x, y, 0.0f); }

void fn_80233600(const char* text, GTextFont* f, u32 color, int align, f32 x, f32 y, f32 z) {
    u32 c = color;
    fn_80231714(&c);
    if (*text) {
        fn_80232040(text, f, c, align, NULL, x, y, 1.0f, z, 1.0f, 0.0f);
    }
}

void fn_802336AC(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, z);
    vsprintf(buf, fmt, ap);
    fn_80233600(buf, f, color, align, x, y, z);
}

void PrintFormattedText(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, f, x, y, color, align, scale, z, xs);
}

// PROVISIONAL-GTEXT-CROSSCLASS-SOURCE-ORDER: register-class sequences and last fixed vararg unchanged; original order unproven.
void fn_8023389C(GTextFont* f, f32 x, f32 y, f32 z, u32 color, int align, const UIXform* m, const char* fmt,
                 f32 scale, f32 xs, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, xs);
    vsprintf(buf, fmt, ap);
    fn_80232D3C(buf, f, color, align, m, x, y, scale, z, xs);
}

void fn_802339A8(GTextFont* f, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...) {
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
        fn_80231380(&v[0], color, x0, y0, z, f->glyphs[c].u0, f->glyphs[c].v0);
        fn_80231380(&v[1], color, x1, y0, z, f->glyphs[c].u1, f->glyphs[c].v0);
        fn_80231380(&v[2], color, x0, y1, z, f->glyphs[c].u0, f->glyphs[c].v1);
        fn_80231380(&v[3], color, x1, y1, z, f->glyphs[c].u1, f->glyphs[c].v1);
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
        *x -= Mul(scale * CalculateTextWidth(f, s, xs), 0.5f);
    }
    f32 cs = GetTopUIContext()->scale;
    if (align & 8) {
        *y -= cs * (f->height * scale);
    } else if (align & 0x20) {
        *y -= cs * (f->b6 * scale);
    } else if (align & 0x10) {
        *y -= Mul(cs * (f->height * scale), 0.5f);
    }
}

void fn_80233DD8(GTextFont* f, u32 color) {
    UIContext* ctx = GetTopUIContext();
    lbl_8055F050 = fn_80230B9C(color);
    fn_802C8B98(f->tex, ctx);
}

void fn_80233E34(GTextFont* f, const UIXform* m, u32 color) {
    lbl_8055F050 = fn_80230B9C(color);
    fn_802C8B98(f->tex, m);
}

void fn_80233E80(GTextFont* f, u32 color) {
    lbl_8055F050 = fn_80230B9C(color);
    fn_802C8C04(f->tex);
}

void fn_80233EBC(void) { fn_802C8D74(); }

void DrawGlyphQuad(GTextFont* f, int c, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    if (c != ' ') {
        u32 color = lbl_8055F050;
        UIVert v[4];
        fn_80231380(&v[0], color, x0, y0, z0, f->glyphs[c].u0, f->glyphs[c].v1);
        fn_80231380(&v[1], color, x1, y0, z0, f->glyphs[c].u0, f->glyphs[c].v0);
        fn_80231380(&v[2], color, x0, y1, z1, f->glyphs[c].u1, f->glyphs[c].v1);
        fn_80231380(&v[3], color, x1, y1, z1, f->glyphs[c].u1, f->glyphs[c].v0);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        fn_802C8DB8(v, 4, idx, 6);
    }
}

f32 CalculateTextRenderWidth(int idx) {
    f32 w = 0.0f;
    f32 gaps = 0.0f;
    int i = 0;
    GTextFont* f = lbl_8055F058.font;
    const char* s = lbl_8055F06C[idx].text;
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
    w *= lbl_8055F06C[idx].scale;
    gaps *= lbl_8055F06C[idx].xs;
    return w + gaps;
}

void AdjustTextAlignment(int idx, int align) {
    GTextFont* f = lbl_8055F058.font;
    f32 scale = lbl_8055F06C[idx].scale;
    f32 xs = lbl_8055F06C[idx].xs;
    if (align & 1) {
        const char* next;
        const char* p = lbl_8055F06C[idx].text;
        u16 c = DecodeUTF8(p, &next, *reinterpret_cast<const u8*>(p));
        lbl_8055F06C[idx].x -= xs * f->glyphs[c].pre;
    } else if (align & 2) {
        lbl_8055F06C[idx].x -= CalculateTextRenderWidth(idx);
    } else if (align & 4) {
        lbl_8055F06C[idx].x -= Mul(CalculateTextRenderWidth(idx), 0.5f);
    }
    if (align & 8) {
        lbl_8055F06C[idx].y -= f->height * scale;
    } else if (align & 0x20) {
        lbl_8055F06C[idx].y -= f->b6 * scale;
    } else if (align & 0x10) {
        lbl_8055F06C[idx].y -= f->height * scale / 2.0f;
    }
}

GTextFont* LoadTextFont(const char* font) {
    lbl_8055F06C = (TextItem*)operator new[](0x60 * sizeof(TextItem), "gText ingame buffer");
    lbl_8055F058.font = fn_80232578(font);
    lbl_8055F058.count = 0;
    return lbl_8055F058.font;
}

void fn_80234470(void) {
    fn_802328D4(lbl_8055F058.font);
    lbl_8055F058.font = NULL;
    operator delete[](lbl_8055F06C);
    lbl_8055F06C = NULL;
}

int fn_802344B0(void) { return lbl_8055F06C != NULL; }

void fn_802344C4(u8 v) { lbl_8055F064 = v; }

void fn_802344CC(const char* s, u32 color, int align, int wide, f32 x, f32 y, f32 scale) {
    u32 c;
    const char* str = s;
    c = color;
    fn_80232024(&str, &c);
    if (lbl_8055F058.count >= 0x60) {
        RenderTextWithOutline();
    }
    strncpy(lbl_8055F06C[lbl_8055F058.count].text, str, 0x40);
    lbl_8055F06C[lbl_8055F058.count].text[0x3F] = 0;
    lbl_8055F06C[lbl_8055F058.count].color = c;
    lbl_8055F06C[lbl_8055F058.count].masked = fn_80231718(c);
    lbl_8055F06C[lbl_8055F058.count].x = x;
    lbl_8055F06C[lbl_8055F058.count].y = y;
    lbl_8055F06C[lbl_8055F058.count].scale = scale;
    int& count = lbl_8055F058.count;
    if (wide) {
        lbl_8055F06C[count].xs = 0.45f * scale;
    } else {
        lbl_8055F06C[count].xs = scale;
    }
    AdjustTextAlignment(count, align);
    lbl_8055F058.Advance();
}

int fn_80234654(void) {
    TextItem* it = lbl_8055F06C;
    int n = lbl_8055F058.count;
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
    for (passes = (lbl_8055F058.font->outline != NULL) + 1; passes > 0; passes--) {
        if (passes == 2) {
            state.f = lbl_8055F058.font->outline;
        } else {
            state.f = lbl_8055F058.font;
        }
        fn_802C8BD0(state.f->tex);
        int n = fn_80234654() * 4;
        if (n > 0 && fn_802C8DBC(n)) {
            for (i = 0; i < lbl_8055F058.count; i++) {
                it = &lbl_8055F06C[i];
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
                strlen(ItemText(lbl_8055F06C, i));
                j = 0;
                while (lbl_8055F06C[i].text[j]) {
                    f32 adv = h;
                    int skip = EscDrawT(lbl_8055F06C[i].text + j, x, y1, 0.0f, h, *state.cp, &adv);
                    if (skip > 0) {
                        j += skip;
                        x += adv;
                        continue;
                    }
                    u16 c = DecodeUTF8WithLength(lbl_8055F06C[i].text + j, state.len);
                    x += it->xs * state.f->glyphs[c].pre;
                    f32 x1 = x + it->scale * state.f->glyphs[c].width;
                    if (c != ' ') {
                        fn_802C8E00(x, y1, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v0, *state.cp, 0);
                        fn_802C8E00(x1, y1, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v0, *state.cp, 0);
                        fn_802C8E00(x, y0, 0.0f, state.f->glyphs[c].u0, state.f->glyphs[c].v1, *state.cp, 1);
                        fn_802C8E00(x1, y0, 0.0f, state.f->glyphs[c].u1, state.f->glyphs[c].v1, *state.cp, 1);
                    }
                    j += state.len;
                    x += it->scale * state.f->glyphs[c].width;
                    x += it->xs * state.f->glyphs[c].post;
                }
            }
            fn_802C8E48();
        }
        fn_802C8D74();
        if (passes == 2) {
            fn_80231ADC();
        } else {
            DrawUiArtItems(NULL);
        }
    }
    lbl_8055F058.count = 0;
}

void fn_80234AEC(void) { lbl_8055F058.count = 0; }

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
    fn_802E317C("gTextPrintfIntoCanvas: WTF is wrong with you? gxCanvas is so 1997.");
}

}  // extern "C"
