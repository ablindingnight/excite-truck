// Draw and measure bitmap text for menus, loading screens and the racing display.
// Text can include button pictures and other symbols.
// 1. Share fonts with the same name, ignoring case. Load the letters' texture from the font
//    file. Count each use of the font and its matching outline font, if any. When finished,
//    release the outline first. Free each font and its texture when nobody still uses them.
// 2. Measure a horizontal line from the letter widths, spacing, room taken by pictures
//    and current interface scale. Read one-, two- and three-byte UTF-8 characters.
//    A backslash followed by a name in esc_seq.val can insert a picture from an art set
//    or a separate texture.
// 3. Draw outlines when available, then letters, then each inserted picture once.
//    Vertical menu text runs down the column without replacing names with pictures.
// 4. Draw wrapped loading tips immediately. Save wrapped dashboard text for later drawing,
//    up to 96 lines of 63 bytes each. If another line arrives when all 96 are waiting,
//    draw and clear the waiting lines before adding the new one.
// Talks to: uidraw, dashhelper, loading, uitext, gart, res, texture, mrender.
#include "game/mem.h"
#include "game/floatval.h"
#include "game/vec3_inl.h"

struct TTHeader;
#include <stdio.h>
#include "game/vecmul.h"
#include "game/gart.h"
#include "game/common.h"
#include "game/mrender.h"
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
    // Advance: pre gap, the glyph's width, post gap, times the text scale (gaps also times xs).
    f32 pre;    // offset 0x0
    f32 width;  // offset 0x4
    f32 post;   // offset 0x8
    // u0, v0, u1, v1: the glyph's rectangle on the font texture.
    f32 u0;     // offset 0xC
    f32 v0;     // offset 0x10
    f32 u1;     // offset 0x14
    f32 v1;     // offset 0x18
};

struct FontEntry {
    GTextFont* font;  // offset 0x0
    // 64-byte copy of the name, matched ignoring case by FindFontEntryByName.
    char* name;  // offset 0x4
    int refs;    // offset 0x8
};

struct FontTracker {
    // The loaded fonts; a released one is replaced by the last.
    FontEntry e[30];  // offset 0x0
    int count;        // offset 0x168
};

struct EscSeq {
    // Sequence name after the backslash: "seq" of an esc_seq node in esc_seq.val.
    const char* name;  // offset 0x0
    // "scale" (default 1): the picture's height in text heights.
    f32 scale;         // offset 0x4
    // "tex" texture drawn as a square; -1 for an "art" sequence.
    s32 tex;           // offset 0x8
    // "art" set; NULL for a "tex" sequence.
    gArtSet* art;      // offset 0xC
    // "art_idx": the picture in art.
    int artIdx;        // offset 0x10
    // "take_color": drawn in the text colour, else white with its alpha.
    u8 takeColor;      // offset 0x14
    // "art_postspace" (default 0): extra advance after art, in art table units.
    f32 postspace;     // offset 0x18

    // Returns the escape name matched after a backslash when measuring text or drawing inline art.
    const char* Name(void) const { return name; }
};

struct ArtItem {
    // Which sequence: index into gTextEscapeSequences.
    int esc;    // offset 0x0
    // Left and top of the picture, centred on the text line; w and h its size.
    f32 x;      // offset 0x4
    f32 y;      // offset 0x8
    f32 z;      // offset 0xC
    f32 h;      // offset 0x10
    f32 w;      // offset 0x14
    u32 color;  // offset 0x18
};

struct TextItem {
    // The queued string, cut to 63 bytes.
    char text[0x40];  // offset 0x0
    // Left and bottom of the line, after alignment.
    f32 x;            // offset 0x40
    f32 y;            // offset 0x44
    u32 color;        // offset 0x48
    // ApplyOutlineColor(color), for the outline font pass.
    u32 outlineColor; // offset 0x4C
    // Glyph size as a multiple of the font's.
    f32 scale;        // offset 0x50
    // Scale of the glyphs' pre and post gaps: scale, or 0.45 * scale with QueueText's wide.
    f32 xs;           // offset 0x54
};

struct IngameText {
    GTextFont* font;  // offset 0x0
    // Items queued, at most 96; FlushIngameText empties the queue.
    int count;   // offset 0x4
};

#include "game/uicontext.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/uivertex.h"
#include "game/mathutil.h"

#include "game/simplearray.h"

typedef void (*DrawFn)(const char* s, GTextFont* f, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);


// Decodes one character of UTF-8 (1 to 3 bytes) and gives where the next starts.
static inline u16 DecodeUTF8(const char* text, const char** next) {
    const u8* bytes = (const u8*)text;
    const u8 lead_byte = *bytes;
    const char* next_char;
    u16 codepoint;
    if ((lead_byte & 0xF0) == 0xE0) {
        codepoint = ((lead_byte & 0xF) << 12) | ((bytes[1] & 0x3F) << 6) | (bytes[2] & 0x3F);
        next_char = text + 3;
    } else if ((lead_byte & 0xE0) == 0xC0) {
        next_char = text + 2;
        codepoint = ((lead_byte & 0x1F) << 6) | (bytes[1] & ~0xC0);
    } else {
        codepoint = lead_byte & 0x7F;
        next_char = text + 1;
    }
    *next = next_char;
    return codepoint;
}

// The same, giving the length of the character in bytes.
static inline u16 DecodeUTF8WithLength(const char* text, int& len) {
    const char* next;
    u16 codepoint = DecodeUTF8(text, &next);
    len = next - text;
    return codepoint;
}

// Swaps the glyph's four texture coordinates from the file's byte order (nothing on the PC build).
static inline void SwapUV(Glyph* glyph) {
#if !defined(__MWERKS__) && !defined(GAME_FILE_DATA_NEEDS_SWAP)
    return;  // PC: the little-endian file data is already native (see byteswap.h)
#endif
    SwapWords(&glyph->u0, 4);
}

u32 gDefaultOutlineColor = ARGB(0xFF, 0, 0, 0);
u32 gTextColor;          // the current text colour
IngameText gIngameText;   // the in-game text font and count
FixedSimpleArray<EscSeq, 48> gTextEscapeSequences;
FixedSimpleArray<ArtItem, 16> gEscArtQueue;
u32 gOutlineColor = ARGB(0xFF, 0, 0, 0);  // the outline colour
u8 gGTextDrawing;
FontTracker* gFontTrackerPtr;  // the loaded fonts
TextItem* gIngameTextBuffer;     // the in-game text buffer
// When set, moves each glyph's place before it is drawn (SetTextTransform; the thank-you screen's drift).
XformFn gTextWarpFn;
// Set when the text is opaque black (0xFF000000), the drop-shadow colour: the warp is then read at the text's own
// place, so the shadow keeps its offset.
bool gDrawingTextShadow;

void DrawWarpedTextRun(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);
void DrawTextRun(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing);

void DrawGlyphCharacter(GTextFont* font, u16 codepoint, f32 x0, f32 y0, f32 x1, f32 y1, f32 z);
void CalculateTextAlignmentOffset(const char* text, GTextFont* font, f32* x, f32* y, int align, f32 scale, f32 xs);
void BeginFontUi(GTextFont* font, u32 color);
void BeginFontXform(GTextFont* font, const ValMatrix* xform, u32 color);
void BeginFont2D(GTextFont* font, u32 color);
void EndGTextDraw(void);
void DrawGlyphQuad(GTextFont* font, int codepoint, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1);


// DrawActiveGameMode calls this around the track music draw. Both calls return zero and change no text state.
int SwapTextDrawState(int) { return 0; }

// The index of the tracked font of that name (case ignored), or -1.
int FindFontEntryByName(const char* name) {
    for (int i = 0; i < gFontTrackerPtr->count; i++) {
        if (strcasecmp(gFontTrackerPtr->e[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

// Adds the font to the font tracker with 1 reference and a copy of its name.
void RegisterFontEntry(GTextFont* font, const char* name) {
    FontEntry* entry = &gFontTrackerPtr->e[gFontTrackerPtr->count++];
    entry->font = font;
    entry->refs = 1;
    entry->name = new ("font name") char[0x40];
    strcpy(entry->name, name);
}

// Drops a reference; when none are left the font's texture is forgotten, its resource released, its name freed and
// the entry replaced by the last one (returns 1); otherwise returns 0.
int ReleaseFontEntry(int idx) {
    FontEntry* entry = &gFontTrackerPtr->e[idx];
    if (--entry->refs < 1) {
        gxForgetTexture(entry->font->tex);
        ReleaseResource(entry->font);
        delete[] entry->name;
        gFontTrackerPtr->e[idx] = gFontTrackerPtr->e[--gFontTrackerPtr->count];
        return 1;
    }
    return 0;
}

// Releases the tracked font entry. An unknown font goes to silent DebugPrint and returns 0.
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

// Does nothing.
void ApplyTextColorOverride(u32* color) {}

// Combines the input alpha with the RGB channels of the current outline color.
u32 ApplyOutlineColor(u32 color) {
    u32 outline_color = gOutlineColor;
    return ARGB(color >> 24, outline_color >> 16, outline_color >> 8, outline_color);
}

// Loads the outline font "_ol_" + name when that resource exists, else NULL.
GTextFont* LoadOutlineFont(const char* name) {
    char buf[24];
    sprintf(buf, "_ol_%s", name);
    if (ResourceExists(buf)) {
        return gTextGetFont(buf);
    }
    return NULL;
}

// Draws the queued escape-sequence pictures (art scaled by 1 / the top UI context's scale, or a textured quad) under
// xform when given, then empties the queue.
void DrawEscArtQueue(const ValMatrix* xform) {
    for (int i = 0; i < gEscArtQueue.count; i++) {
        ArtItem* art_item = &gEscArtQueue[i];
        EscSeq* escape = &gTextEscapeSequences[art_item->esc];
        u32 color = escape->takeColor ? art_item->color : ApplyTopUIAlpha((art_item->color & 0xFF000000) | 0xFFFFFF);
        if (escape->art) {
            ValVec3 p;
            p.Set(art_item->x, art_item->y, art_item->z);
            if (xform) {
                MulVecM(&p, &p, &xform->rot);
                AddVec3(&p, p, xform->pos);
            }
            f32 context_scale = GetTopUIContext()->scale;
            context_scale = MaxF(context_scale, 0.001f);
            f32 inv_scale = 1.0f / context_scale;
            DrawArtPictureRect(escape->art, p.x - 0.5f * (inv_scale * art_item->w - art_item->w),
                               p.y + 0.5f * (inv_scale * art_item->h - art_item->h), p.z, inv_scale * art_item->w,
                               inv_scale * art_item->h, escape->artIdx, color);
        } else {
            if (xform) {
                BeginTexturedDrawWithMatrix(gTextEscapeSequences.data[art_item->esc].tex, xform);
            } else {
                BeginTexturedDrawWithMatrix(gTextEscapeSequences.data[art_item->esc].tex, &GetTopUIContext()->xf);
            }
            BeginStripDraw(4);
            f32 x0 = art_item->x;
            f32 y0 = art_item->y;
            f32 x1 = x0 + art_item->w;
            f32 y1 = y0 - art_item->h;
            AddStripDrawVertex(x0, y0, art_item->z, 0.0f, 0.0f, color, 0);
            AddStripDrawVertex(x1, y0, art_item->z, 1.0f, 0.0f, color, 0);
            AddStripDrawVertex(x0, y1, art_item->z, 0.0f, 1.0f, color, 1);
            AddStripDrawVertex(x1, y1, art_item->z, 1.0f, 1.0f, color, 1);
            EndStripDraw();
            EndTexturedDraw();
        }
    }
    gEscArtQueue.count = 0;
}

// Discards inline art queued by the outline pass so only the main text pass draws it.
void ClearEscArtQueue(void) { gEscArtQueue.count = 0; }

// If text starts with '\' and a known escape name, queues its picture h times its scale tall at x, y, z (centred
// on h), sets *adv and returns the escape's length; else 0.
static inline int EscDraw(const char* text, f32 x, f32 y, f32 z, f32 h, u32 color, f32* adv) {
    if (*text == '\\') {
        ArtItem* art_item;
        for (int i = 0; i < gTextEscapeSequences.count; i++) {
            EscSeq* escape = &gTextEscapeSequences[i];
            if (strncasecmp(text + 1, escape->Name(), strlen(gTextEscapeSequences[i].Name())) == 0) {
                art_item = gEscArtQueue.Add();
                f32 post = 0.0f;
                art_item->esc = i;
                if (escape->art) {
                    f32 art_scale = h / GetArtHeight(escape->art, escape->artIdx);
                    art_item->h = h * escape->scale;
                    art_item->w = (art_scale * escape->scale) * GetPictureWidth(escape->art, escape->artIdx);
                    post = escape->scale * (escape->postspace * art_scale);
                } else {
                    art_item->w = h * escape->scale;
                    art_item->h = h * escape->scale;
                }
                art_item->x = x;
                const f32 dy = 0.5f * (art_item->h - h);
                art_item->y = y + dy;
                art_item->z = z;
                art_item->color = color;
                if (adv) {
                    *adv = art_item->w + post;
                }
                return strlen(escape->Name()) + 1;
            }
        }
    }
    return 0;
}

// When the text starts with a backslash and a known escape sequence name, gives its advance (art: the picture's width
// and post space scaled to the height h; otherwise h times its scale) and the length of the sequence; else 0.
static inline int EscAdv(const char*& text, f32 h, FloatVal& adv) {
    EscSeq* escape;
    if (*text == '\\') {
        s32 i;
        for (i = 0; i < gTextEscapeSequences.count; i++) {
            if (strncasecmp(text + 1, gTextEscapeSequences[i].Name(), strlen(gTextEscapeSequences[i].Name())) == 0) {
                escape = gTextEscapeSequences.At(i);
                if (escape->art) {
                    f32 art_scale = h / GetArtHeight(escape->art, escape->artIdx);
                    const f32 width = GetPictureWidth(escape->art, escape->artIdx);
                    const f32 assetScale = escape->scale;
                    const f32 postspace = escape->postspace;
                    adv = assetScale * (art_scale * width) + assetScale * (postspace * art_scale);
                } else {
                    adv = h * escape->scale;
                }
                return strlen(gTextEscapeSequences.data[i].name) + 1;
            }
        }
    }
    return 0;
}

// DrawOutlinedText calls this via gTextDrawFn while a text warp is active,
// passing each UTF-8 glyph position through gTextWarpFn before drawing.
void DrawWarpedTextRun(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* text_cursor = text;
    strlen(text_cursor);
    while (*text_cursor) {
        FloatVal adv = h;
        int skip = EscAdv(text_cursor, h, adv);
        if (skip > 0) {
            text_cursor += skip;
            x += adv;
            continue;
        }
        const char* next;
        u16 codepoint = DecodeUTF8(text_cursor, &next);
        Glyph* glyph = &font->glyphs[codepoint];
        x += xs * (scale * glyph->pre);
        text_cursor += next - text_cursor;
        f32 tx, ty;
        if (gDrawingTextShadow) {
            gTextWarpFn(x - 2.0f, 2.0f + y, &tx, &ty);
            tx += 2.0f;
            ty -= 2.0f;
        } else {
            gTextWarpFn(x, y, &tx, &ty);
        }
        DrawGlyphCharacter(font, codepoint, tx, ty + h, tx + scale * font->glyphs[codepoint].width, ty, z);
        x += scale * font->glyphs[codepoint].width;
        x += spacing + xs * (scale * font->glyphs[codepoint].post);
    }
}

// DrawOutlinedText uses this run when no transform is set. Each escape
// supplies its own advance, and ordinary UTF-8 characters use glyph spacing.
void DrawTextRun(const char* text, GTextFont* font, f32 x, f32 y, f32 z, f32 h, f32 scale, f32 xs, f32 spacing) {
    const char* text_cursor = text;
    strlen(text_cursor);
    while (*text_cursor) {
        f32 adv = h;
        int skip = EscDraw(text_cursor, x, y + h, z, h, gTextColor, &adv);
        if (skip > 0) {
            text_cursor += skip;
            x += adv;
            continue;
        }
        int length;
        u16 codepoint = DecodeUTF8WithLength(text_cursor, length);
        Glyph* glyph = &font->glyphs[codepoint];
        x += xs * (scale * glyph->pre);
        text_cursor += length;
        DrawGlyphCharacter(font, codepoint, x, y + h, x + scale * glyph->width, y, z);
        x += scale * font->glyphs[codepoint].width;
        x += spacing + xs * (scale * font->glyphs[codepoint].post);
    }
}

// Skips the byte-1 mark that starts each lang.lng string; color is not used.
void SkipTextControlPrefix(const char** text, u32* color) {
    const char* text_start = *text;
    if ((u8)*text_start == 1) {
        *text = text_start + 1;
    }
}

DrawFn gTextDrawFn = DrawTextRun;
// DrawColoredText, DrawTextJustified, DrawGTextXform and DrawTextScaled1 share this pass.
// It draws the optional outline first and leaves embedded art for the main pass.
void DrawOutlinedText(const char* text, GTextFont* font, u32 color, int align, const ValMatrix* xform, f32 x, f32 y,
                      f32 scale, f32 z, f32 xs, f32 spacing) {
    u32 text_color;
    f32 py;
    f32 px;
    const char* str;
    int passes;
    str = text;
    px = x;
    py = y;
    text_color = color;
    gDrawingTextShadow = color == 0xFF000000;
    SkipTextControlPrefix(&str, &text_color);
    passes = 1;
    if (font->outline) {
        passes = 2;
    }
    f32 line_height = font->height * scale * GetTopUIContext()->scale;
    CalculateTextAlignmentOffset(str, font, &px, &py, align, scale, xs);
    while (passes > 0) {
        const bool outline = passes == 2;
        GTextFont* pass_font = font;
        u32 pass_color = text_color;
        if (outline) {
            pass_font = font->outline;
            pass_color = ApplyOutlineColor(pass_color);
        }
        if (xform) {
            BeginFontXform(pass_font, xform, pass_color);
        } else {
            BeginFontUi(pass_font, pass_color);
        }
        gTextDrawFn(str, pass_font, px, py, z, line_height, scale * GetTopUIContext()->scale, xs, spacing);
        EndGTextDraw();
        if (outline) {
            ClearEscArtQueue();
        } else {
            DrawEscArtQueue(xform);
        }
        passes--;
    }
}

// Creates the cleared font tracker; calling it twice is fatal.
void gTextBegin(void) {
    if (gFontTrackerPtr) {
        GamePanic("Font system already loaded! (gTextBegin() called twice)");
    }
    gFontTrackerPtr = new ("gtext:fontTracker") FontTracker;
    memset(gFontTrackerPtr, 0, sizeof(FontTracker));
}

// Empties the escape list, then fills it from "esc_seq.val" when that loads: each "esc_seq" gives a "seq" name, art
// or a "tex" texture, a scale and "take_color".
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
                escape = gTextEscapeSequences.Add();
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

// Frees the art and texture of each escape sequence and empties the list.
void FreeEscSequences(void) {
    for (int i = 0; i < gTextEscapeSequences.count; i++) {
        if (gTextEscapeSequences[i].art) {
            gArtForget(gTextEscapeSequences[i].art);
        }
        if (gTextEscapeSequences[i].tex != -1) {
            gxForgetTexture(gTextEscapeSequences[i].tex);
        }
    }
    gTextEscapeSequences.count = 0;
}

// Reports each font still in the tracker ("gone but not forgotten"), releases them and deletes the tracker.
void FreeFontTracker(void) {
    for (int i = 0; i < gFontTrackerPtr->count; i++) {
        FontEntry* entry = &gFontTrackerPtr->e[i];
        DebugPrint("gText: font %s gone but not forgotten", entry->name);
        DestroyTextureEntry(entry->font->tex);
        ReleaseResource(entry->font);
        delete[] entry->name;
    }
    delete gFontTrackerPtr;
    gFontTrackerPtr = NULL;
}

// Returns the font called name, adding a reference when it is tracked; else loads its 'GTEX' resource, texture and
// outline font and tracks it (NULL when the resource or its texture is missing).
GTextFont* gTextGetFont(const char* name) {
    int idx = FindFontEntryByName(name);
    if (idx >= 0) {
        FontEntry* entry = &gFontTrackerPtr->e[idx];
        entry->refs++;
        entry->font->outline = LoadOutlineFont(name);
        return entry->font;
    }
    bool first = 0;
    bool swapped = 0;
    s32 size = 0;
    u32 version;
    GTextFont* f = (GTextFont*)ResourceGet(name, 'GTEX', &version, &size, &first, &swapped);
    if (f != NULL) {
        if (version != 8) {
            GamePanic("gText: Font \"%s\" has bad version %d", name, version);
        }
        if (!first) {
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
        SwapWord(&f->texHeader);
        f->glyphs = (Glyph*)((u8*)f->glyphs + (u32)f);
        f->texHeader = (TTHeader*)((u8*)f->texHeader + (u32)f);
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
    s32 texture = LoadTextureResourceHeader(tex, f->texHeader);
    if (texture == -1) {
        DebugPrint("gText: Failed to extract texture with font- returning NULL font.");
        return NULL;
    }
    f->tex = texture;
    f->outline = LoadOutlineFont(name);
    RegisterFontEntry(f, name);
    return f;
}

// Forgets the font's outline font (when it has one) and the font.
void ReleaseGTextFont(GTextFont* font) {
    if (font->outline && ForgetFontEntry(font->outline)) {
        font->outline = NULL;
    }
    ForgetFontEntry(font);
}

// Sets outline RGB for immediate draws and newly queued text. The text color supplies alpha.
void SetOutlineColor(u32 color) { gOutlineColor = color; }

// Resets the outline to the default black after a temporary color change.
void SetDefaultOutlineColor(void) { gOutlineColor = gDefaultOutlineColor; }

// Like EscAdv, for the text at index i: gives the escape's advance in adv and returns its length, else 0.
static inline int EscWidth(const char* text, int& i, f32 h, FloatVal& adv) {
    EscSeq* escape;
    if (text[i] == '\\') {
        for (s32 j = 0; j < gTextEscapeSequences.count; j++) {
            if (strncasecmp(text + i + 1, gTextEscapeSequences[j].Name(), strlen(gTextEscapeSequences[j].Name())) ==
                0) {
                escape = gTextEscapeSequences.At(j);
                if (escape->art) {
                    h /= (GetArtHeight(escape->art, escape->artIdx));
                    f32 art_width = GetPictureWidth(escape->art, escape->artIdx);
                    adv = escape->scale * (h * art_width) + escape->scale * (escape->postspace * h);
                } else {
                    adv = h * escape->scale;
                }
                return strlen(gTextEscapeSequences.data[j].name) + 1;
            }
        }
    }
    return 0;
}

// Width of text in font: glyph widths and escape advances plus xs times the glyphs' pre/post gaps, all times the
// top UI context's scale; 0 for NULL text.
f32 CalculateTextWidth(GTextFont* font, const char* text, f32 xs) {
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
        FloatVal adv = (f32)font->height;
        int skip = EscWidth(text, i, font->height, adv);
        if (skip) {
            i += skip;
            w += adv;
            continue;
        }
        const char* next;
        u16 codepoint = DecodeUTF8(text + i, &next);
        Glyph* glyph = &font->glyphs[codepoint];
        w += glyph->width;
        i += next - (text + i);
        gaps = (glyph->pre + glyph->post) + gaps;
    }
    gaps *= xs;
    return (w + gaps) * GetTopUIContext()->scale;
}

// Returns the font's unscaled height for text layout and sizing.
int GetGTextFontHeight(GTextFont* font) { return font->height; }

// Unused. Baseline alignment would read the font ascent for style bounds and height, but no US style selects it.
int GetGTextFontAscent(GTextFont* font) { return font->ascent; }

// Stores the text transform and selects warped drawing, or normal drawing for a null transform.
void SetTextTransform(XformFn fn) {
    gTextWarpFn = fn;
    gTextDrawFn = (fn == NULL) ? DrawTextRun : DrawWarpedTextRun;
}

// Draws the text (not empty) with the font in the color, outlined when the font has an outline font.
void DrawColoredText(const char* text, GTextFont* font, f32 x, f32 y, u32 color, int align, f32 scale, f32 z, f32 xs) {
    u32 text_color = color;
    ApplyTextColorOverride(&text_color);
    if (*text) {
        DrawOutlinedText(text, font, text_color, align, NULL, x, y, scale, z, xs, 0.0f);
    }
}

// Divides the difference between the target and scaled text widths
// by the byte count. DrawOutlinedText uses the result as spacing.
void DrawTextJustified(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 width,
                       f32 z, f32 xs) {
    u32 text_color = color;
    f32 spacing = width - scale * CalculateTextWidth(font, text, xs);
    spacing /= strlen(text);
    ApplyTextColorOverride(&text_color);
    if (*text) {
        DrawOutlinedText(text, font, text_color, align, NULL, x, y, scale, z, xs, spacing);
    }
}

// Applies the colour override for PrintfGTextXform and draws nonempty text with the supplied transform.
void DrawGTextXform(const char* text, GTextFont* font, u32 color, int align, const ValMatrix* xform, f32 x, f32 y,
                    f32 scale, f32 z, f32 xs) {
    u32 text_color = color;
    ApplyTextColorOverride(&text_color);
    if (*text) {
        DrawOutlinedText(text, font, text_color, align, xform, x, y, scale, z, xs, 0.0f);
    }
}

// Aligns and draws the UTF-8 line from PrintfGText2D, with an extra pass
// if the font has an outline.
void DrawText2D(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 z, f32 xs) {
    int i;
    u32 text_color;
    f32 py;
    f32 px = x;
    py = y;
    text_color = color;
    ApplyTextColorOverride(&text_color);
    if (*text) {
        f32 line_height;
        int passes;
        line_height = font->height * scale * GetTopUIContext()->height_scale;
        CalculateTextAlignmentOffset(text, font, &px, &py, align, scale, xs);
        f32 x0 = px;
        strlen(text);
        for (passes = (font->outline != NULL) + 1; passes > 0; passes--) {
            u32 pass_color = text_color;
            GTextFont* pass_font = font;
            px = x0;
            i = 0;
            if (passes == 2) {
                pass_font = font->outline;
                pass_color = ApplyOutlineColor(text_color);
            }
            BeginFont2D(pass_font, pass_color);
            while (text[i]) {
                u16 codepoint;
                const char* next;
                Glyph* glyph;
                next = text + i;
                codepoint = DecodeUTF8(next, &next);
                glyph = &pass_font->glyphs[codepoint];
                px += (scale * glyph->pre) * xs;
                DrawGlyphCharacter(pass_font, codepoint, px, py - line_height,
                                   px + scale * pass_font->glyphs[codepoint].width, py, z);
                px += scale * pass_font->glyphs[codepoint].width;
                px += xs * (scale * pass_font->glyphs[codepoint].post);
                i += next - (text + i);
            }
            EndGTextDraw();
        }
    }
}

// Check the width before adding each character. A newline or vertical bar ends the line.
// If the line reaches the width limit with more text to come, break at a space when
// possible. With no space, keep the characters already copied, even if the last one
// took the line past the limit. Change carets to spaces only after choosing the break.
// Draw loading tips immediately and save dashboard lines for later drawing.
void DrawWrappedText(const char* text, GTextFont* font, u32 color, int align, int ingame, f32 x, f32 y, f32 maxw,
                     f32 scale, f32 z, f32 xs) {
    const char* text_cursor = text;
    int line = 0;
    strlen(text_cursor);
    char buf[0x200];
    while (*text_cursor) {
        const char* start = text_cursor;
        memset(buf, 0, sizeof(buf));
        int n = 0;
        while (scale * CalculateTextWidth(font, buf, xs) < maxw && *text_cursor && *text_cursor != '\n' &&
               *text_cursor != '|') {
            const char* next = NextTextGlyph(text_cursor);
            int len = next - text_cursor;
            for (int j = 0; j < len; j++) {
                buf[n++] = *text_cursor++;
            }
        }
        const char* save = text_cursor;
        int saven = n;
        if (*text_cursor) {
            while (*text_cursor != ' ' && text_cursor != start && *text_cursor != '\n' && *text_cursor != '|') {
                text_cursor--;
                n--;
            }
        }
        if (text_cursor == start) {
            text_cursor = save;
            n = saven;
        }
        buf[n] = 0;
        if (*text_cursor == ' ' || *text_cursor == '\n' || *text_cursor == '|') {
            text_cursor++;
        }
        for (int k = 0; k < n; k++) {
            if (buf[k] == '^') {
                buf[k] = ' ';
            }
        }
        f32 line_y = y - line++ * (scale * GetGTextFontHeight(font));
        if (!ingame) {
            DrawColoredText(buf, font, x, line_y, color, align, scale, z, xs);
        } else {
            QueueText(buf, color, align, 0, x, line_y, scale);
        }
    }
}

// DrawMarqueeText uses this for vertical text. Each glyph advances down
// the column, with a separate outline pass when the font has one.
void DrawVerticalText(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 scale, f32 z) {
    ApplyTextColorOverride(&color);
    f32 y0 = y;
    strlen(text);
    if (*text) {
        f32 line_height = font->height * scale;
        const char* next;
        u16 first = DecodeUTF8(text, &next);
        f32 w;  // worked out as in CalculateTextAlignmentOffset, but the game never uses it here
        if (align & 1) {
            w = font->glyphs[first].pre;
        } else if (align & 2) {
            w = CalculateTextWidth(font, text, 1.0f);
        } else if (align & 4) {
            w = CalculateTextWidth(font, text, 1.0f);
        }
        if (align & 8) {
            x += font->height * scale;
        } else if (align & 0x20) {
            x += font->descent * scale;
        } else if (align & 0x10) {
            x += font->height * scale / 2.0f;
        }
        int i;
        for (int passes = (font->outline != NULL) + 1; passes > 0; passes--) {
            y = y0;
            i = 0;
            GTextFont* pass_font = font;
            u32 pass_color = color;
            if (passes == 2) {
                pass_font = font->outline;
                pass_color = ApplyOutlineColor(pass_color);
            }
            BeginFontUi(pass_font, pass_color);
            while (text[i]) {
                int length;
                u16 codepoint = DecodeUTF8WithLength(text + i, length);
                Glyph* glyph = &pass_font->glyphs[codepoint];
                y -= scale * glyph->pre;
                DrawGlyphQuad(pass_font, codepoint, x, y, z, x + line_height, y - scale * glyph->width, z);
                y -= scale * (pass_font->glyphs[codepoint].width + pass_font->glyphs[codepoint].post);
                i += length;
            }
            EndGTextDraw();
        }
    }
}

// Unused. No dialog host call reaches ShowMsg, which would draw progress dots in white at scale 1 and depth zero.
void gTextDraw(const char* text, GTextFont* font, f32 x, f32 y) { DrawTextScaled1(text, font, -1, 9, x, y, 0.0f); }

// Draws the text (not empty) at scale 1 in the color, outlined when the font has an outline font.
void DrawTextScaled1(const char* text, GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z) {
    u32 text_color = color;
    ApplyTextColorOverride(&text_color);
    if (*text) {
        DrawOutlinedText(text, font, text_color, align, NULL, x, y, 1.0f, z, 1.0f, 0.0f);
    }
}

// Formats text with unchecked vsprintf (127 bytes plus a terminator fit) and draws it at scale
// 1.
void PrintfGText(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, const char* fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    DrawTextScaled1(buf, font, color, align, x, y, z);
}

// Formats text for the centred dash labels in a 128-byte buffer and passes it to DrawColoredText.
void PrintFormattedText(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt,
                        ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    DrawColoredText(buf, font, x, y, color, align, scale, z, xs);
}

// Formats text with unchecked vsprintf (127 bytes plus a terminator fit) and draws it under
// xform.
void PrintfGTextXform(GTextFont* font, f32 x, f32 y, f32 z, u32 color, int align, const ValMatrix* xform, f32 scale,
                      f32 xs, const char* fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    DrawGTextXform(buf, font, color, align, xform, x, y, scale, z, xs);
}

// Formats the label for DrawCarPlaceTags in a 128-byte buffer and sends it to DrawText2D.
void PrintfGText2D(GTextFont* font, u32 color, int align, f32 x, f32 y, f32 z, f32 scale, f32 xs, const char* fmt,
                   ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    DrawText2D(buf, font, color, align, x, y, scale, z, xs);
}

// Draws one glyph as a quad in the current text color; nothing for a space.
void DrawGlyphCharacter(GTextFont* font, u16 codepoint, f32 x0, f32 y0, f32 x1, f32 y1, f32 z) {
    if (codepoint != ' ') {
        u32 color = gTextColor;
        TVtx vertices[4];
        SetUIVertex(&vertices[0], color, x0, y0, z, font->glyphs[codepoint].u0, font->glyphs[codepoint].v0);
        SetUIVertex(&vertices[1], color, x1, y0, z, font->glyphs[codepoint].u1, font->glyphs[codepoint].v0);
        SetUIVertex(&vertices[2], color, x0, y1, z, font->glyphs[codepoint].u0, font->glyphs[codepoint].v1);
        SetUIVertex(&vertices[3], color, x1, y1, z, font->glyphs[codepoint].u1, font->glyphs[codepoint].v1);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    }
}

// Moves x and y for the alignment flags: x by the first glyph's pre (1), the text width (2) or half of it (4); y, times
// the UI context scale, by the font height (8, top), its descent (0x20, baseline) or half the height (0x10).
void CalculateTextAlignmentOffset(const char* text, GTextFont* font, f32* x, f32* y, int align, f32 scale, f32 xs) {
    if (align & 1) {
        const char* next;
        u16 codepoint = DecodeUTF8(text, &next);
        *x -= font->glyphs[codepoint].pre;
    } else if (align & 2) {
        *x -= scale * CalculateTextWidth(font, text, xs);
    } else if (align & 4) {
        *x -= scale * CalculateTextWidth(font, text, xs) / 2.0f;
    }
    f32 context_scale = GetTopUIContext()->scale;
    if (align & 8) {
        *y -= context_scale * (font->height * scale);
    } else if (align & 0x20) {
        *y -= context_scale * (font->descent * scale);
    } else if (align & 0x10) {
        *y -= context_scale * (font->height * scale) / 2.0f;
    }
}

// Takes the color (with the top UI alpha) as the text color and starts drawing with the font's texture.
void BeginFontUi(GTextFont* font, u32 color) {
    UIContext* ctx = GetTopUIContext();
    gTextColor = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(font->tex, &ctx->xf);
}

// Applies top UI alpha and starts the font draw with the frame's light set, or set 0 if the table is full.
void BeginFontXform(GTextFont* font, const ValMatrix* xform, u32 color) {
    gTextColor = ApplyTopUIAlpha(color);
    BeginTexturedDrawWithMatrix(font->tex, xform);
}

// Applies the top UI alpha to the text color and starts a 2D draw with the font texture.
void BeginFont2D(GTextFont* font, u32 color) {
    gTextColor = ApplyTopUIAlpha(color);
    Begin2DDraw(font->tex);
}

// Ends the textured pass after an immediate text run, including each outline or vertical text pass.
void EndGTextDraw(void) { EndTexturedDraw(); }

// Draws one glyph turned a quarter turn, for vertical text (u runs along y, v along x), with z0 along its y0 edge and
// z1 along its y1 edge, in the current text color; nothing for a space.
void DrawGlyphQuad(GTextFont* font, int codepoint, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1) {
    if (codepoint != ' ') {
        u32 color = gTextColor;
        TVtx vertices[4];
        SetUIVertex(&vertices[0], color, x0, y0, z0, font->glyphs[codepoint].u0, font->glyphs[codepoint].v1);
        SetUIVertex(&vertices[1], color, x1, y0, z0, font->glyphs[codepoint].u0, font->glyphs[codepoint].v0);
        SetUIVertex(&vertices[2], color, x0, y1, z1, font->glyphs[codepoint].u1, font->glyphs[codepoint].v1);
        SetUIVertex(&vertices[3], color, x1, y1, z1, font->glyphs[codepoint].u1, font->glyphs[codepoint].v0);
        u16 idx[6] = {0, 1, 3, 0, 3, 2};
        mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
    }
}

// Width of queued text idx in the in-game font: glyph widths and escape advances times its scale, plus its xs times
// the glyphs' pre/post gaps.
f32 CalculateTextRenderWidth(int idx) {
    f32 w = 0.0f;
    f32 gaps = 0.0f;
    int i = 0;
    GTextFont* font = gIngameText.font;
    const char* s = gIngameTextBuffer[idx].text;
    strlen(s);
    while (s[i]) {
        FloatVal adv = (f32)font->height;
        int skip = EscWidth(s, i, font->height, adv);
        if (skip) {
            i += skip;
            w += adv;
            continue;
        }
        const char* next;
        u16 codepoint = DecodeUTF8(s + i, &next);
        Glyph* glyph = &font->glyphs[codepoint];
        i += next - (s + i);
        w += glyph->width;
        gaps += glyph->pre + glyph->post;
    }
    w *= gIngameTextBuffer[idx].scale;
    gaps *= gIngameTextBuffer[idx].xs;
    return w + gaps;
}

// Moves the queued text's x and y for the alignment flags like CalculateTextAlignmentOffset, with differences: flag 1
// scales the first glyph's pre by the text's xs, and neither the width nor the y moves have the UI context scale.
void AdjustTextAlignment(int idx, int align) {
    GTextFont* font = gIngameText.font;
    f32 scale = gIngameTextBuffer[idx].scale;
    f32 xs = gIngameTextBuffer[idx].xs;
    if (align & 1) {
        const char* next;
        const char* p = gIngameTextBuffer[idx].text;
        u16 codepoint = DecodeUTF8(p, &next);
        gIngameTextBuffer[idx].x -= xs * font->glyphs[codepoint].pre;
    } else if (align & 2) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx);
    } else if (align & 4) {
        gIngameTextBuffer[idx].x -= CalculateTextRenderWidth(idx) / 2.0f;
    }
    if (align & 8) {
        gIngameTextBuffer[idx].y -= font->height * scale;
    } else if (align & 0x20) {
        gIngameTextBuffer[idx].y -= font->descent * scale;
    } else if (align & 0x10) {
        gIngameTextBuffer[idx].y -= font->height * scale / 2.0f;
    }
}

// Allocates the in-game text buffer (0x60 items) and loads the named font as the in-game text font, with no text yet;
// returns the font.
GTextFont* InitIngameText(const char* font) {
    gIngameTextBuffer = new ("gText ingame buffer") TextItem[0x60];
    gIngameText.font = gTextGetFont(font);
    gIngameText.count = 0;
    return gIngameText.font;
}

// Releases the in-game text font and frees its buffer.
void FreeIngameText(void) {
    ReleaseGTextFont(gIngameText.font);
    gIngameText.font = NULL;
    delete[] gIngameTextBuffer;
    gIngameTextBuffer = NULL;
}

// Checks for allocated text storage, even when the queue contains no strings.
int HasTextBuffer(void) { return gIngameTextBuffer != NULL; }

// Records UI text begin and end in a flag that nothing reads in this build.
void SetGTextDrawing(u8 drawing) { gGTextDrawing = drawing; }

// Queues text for the in-game text pass (drawing the queue first when it is full): up to 63 bytes with its colour,
// outline colour, x, y and scale, aligned by align.
void QueueText(const char* text, u32 color, int align, int wide, f32 x, f32 y, f32 scale) {
    u32 text_color;
    const char* str = text;
    text_color = color;
    SkipTextControlPrefix(&str, &text_color);
    if (gIngameText.count >= 0x60) {
        FlushIngameText();
    }
    strncpy(gIngameTextBuffer[gIngameText.count].text, str, 0x40);
    gIngameTextBuffer[gIngameText.count].text[0x3F] = 0;
    gIngameTextBuffer[gIngameText.count].color = text_color;
    gIngameTextBuffer[gIngameText.count].outlineColor = ApplyOutlineColor(text_color);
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

// The total number of bytes of the queued texts (strlen, so multi-byte UTF-8 characters count more than once); it is
// used as a vertex budget.
int GetQueuedTextLength(void) {
    TextItem* item = gIngameTextBuffer;
    int n = gIngameText.count;
    int total = 0;
    for (int i = 0; i < n; item++, i++) {
        total += strlen(item->text);
    }
    return total;
}

// Returns a queued string for strlen. The flush ignores the result and scans the bytes directly.
static inline const char* ItemText(TextItem*& items, int idx) { return items[idx].text; }

// Draws and empties the in-game text queue (QueueText when it is full, FlushDashDrawing, EndUITextDraw): first in
// the font's outline font, if it has one, with each item's outline colour, then in the font with its colour. Escape
// pictures are drawn once: ClearEscArtQueue drops the outline pass's, DrawEscArtQueue draws the main pass's.
void FlushIngameText(void) {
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
                    state.cp = &item->outlineColor;
                } else {
                    state.cp = &item->color;
                }
                f32 x = item->x;
                strlen(ItemText(gIngameTextBuffer, i));
                j = 0;
                // Handle escapes before decoding and advance over spaces without drawing them
                while (gIngameTextBuffer[i].text[j]) {
                    f32 adv = h;
                    int skip = EscDraw(gIngameTextBuffer[i].text + j, x, y1, 0.0f, h, *state.cp, &adv);
                    if (skip > 0) {
                        j += skip;
                        x += adv;
                        continue;
                    }
                    u16 codepoint = DecodeUTF8WithLength(gIngameTextBuffer[i].text + j, state.len);
                    x += item->xs * state.f->glyphs[codepoint].pre;
                    f32 x1 = x + item->scale * state.f->glyphs[codepoint].width;
                    if (codepoint != ' ') {
                        AddStripDrawVertex(x, y1, 0.0f, state.f->glyphs[codepoint].u0, state.f->glyphs[codepoint].v0,
                                           *state.cp, 0);
                        AddStripDrawVertex(x1, y1, 0.0f, state.f->glyphs[codepoint].u1, state.f->glyphs[codepoint].v0,
                                           *state.cp, 0);
                        AddStripDrawVertex(x, y0, 0.0f, state.f->glyphs[codepoint].u0, state.f->glyphs[codepoint].v1,
                                           *state.cp, 1);
                        AddStripDrawVertex(x1, y0, 0.0f, state.f->glyphs[codepoint].u1, state.f->glyphs[codepoint].v1,
                                           *state.cp, 1);
                    }
                    j += state.len;
                    x += item->scale * state.f->glyphs[codepoint].width;
                    x += item->xs * state.f->glyphs[codepoint].post;
                }
            }
            EndStripDraw();
        }
        EndTexturedDraw();
        if (passes == 2) {
            ClearEscArtQueue();
        } else {
            DrawEscArtQueue(NULL);
        }
    }
    gIngameText.count = 0;
}

// Drops queued dashboard text without drawing it or freeing the text buffer.
void ClearIngameText(void) { gIngameText.count = 0; }

// Formats text with unchecked vsprintf (127 bytes plus a terminator fit) and draws it with the
// style's font, colour, alignment, scale and gap scale, at z 1.
void DrawTextFormatted(GTextStyle* style, f32 x, f32 y, const char* fmt, ...) {
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    vsprintf(buf, fmt, ap);
    style->Draw(buf, x, y, 1.0f);
}

// Unused (the canvas path was removed): the linker strips the function, while the object keeps its string.
static void gTextPrintfIntoCanvas(void) {
    GamePanic("gTextPrintfIntoCanvas: WTF is wrong with you? gxCanvas is so 1997.");
}
