// The graphics driver prepares pictures for the Wii to draw, from font sheets
// to the layers of the ground. It also lets the game draw into a texture.
// 1. At graphics startup clear 450 slots. A picture takes the slot its caller gives, or the first free one.
//    Running out is fatal. A file image's data offsets are resolved when it first loads. A paletted one has
//    its indices rearranged into tiles and its palette split into a colour and an opacity table, making two
//    textures that share the indices. Some compressed images carry a separate four-bit opacity image.
// 2. Bind the base picture on texture unit 0 and its optional opacity on 1. Reflections use
//    2 and optionally 4. Lightmaps use 3. Reflections and lightmaps reject palettes. Lightmaps cannot
//    use a second texture for opacity.
// 3. A texture to draw into gets its own buffer. The top left corner of the frame is later copied into it
//    at its size. Ground and road code can also change individual four-bit pixels directly.
// 4. Full release frees the tables and any owned buffer and returns the slot for reuse.
// Talks to: texture, gx, romfont, cenvmap, lweight, roadopac, gndtex.
#include "game/drsurf.h"
#include "game/drtex.h"
#include "game/texstate.h"
#include "game/gx.h"
#include <string.h>
#include "game/common.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/gxtex.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXFrameBuf.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTexture.h>
#include <revolution/OS/OSAddress.h>
#include <revolution/OS/OSCache.h>
#include "game/byteswap.h"
#include "game/strcopy.h"


// GXTexObj: the SDK's.

// GXTlutObj: the SDK's.

// GXCITexFmt: the SDK's.


// What texture.cpp hands over (0x34).






GXTex* gBoundBaseTex;  // bound base texture
GXTex* gBoundEnvMap;  // bound envmap
GXTex* gBoundLightmapTex;  // bound lightmap
GXTex* gRenderTargetTex;  // render target
GXTex* gGxTextureList;  // texture table


// Enables mipmapping for texture descriptors with more than two levels.
static inline u8 MipMapped(s32 n) { return n > 2; }

// Runs but does nothing: would list every occupied slot with its name and size just before the out-of-textures
// stop, but the printing is cut.
void DumpTextureInfo(void) {
    DebugPrint(" === DUMPING TEXTURES ===");
    for (int i = 0; i < 450; i++) {
        GXTex* t = &gGxTextureList[i];
        if (t->used) {
            DebugPrint("%3d: %-32s (%d x %d)", i, t, GXGetTexObjWidth(&t->obj), GXGetTexObjHeight(&t->obj));
        }
    }
}

// Clear and claim the first free slot. Panic if all 450 are taken.
GXTex* AllocateTextureSlot(const char* name) {
    GXTex* t = gGxTextureList;
    for (int i = 0; i < 450; i++, t++) {
        if (!t->used) {
            memset(t, 0, sizeof(GXTex));
            t->used = 1;
            return t;
        }
    }
    DumpTextureInfo();
    GamePanic("dr: out of textures for %s", name);
    return 0;
}

// ReleaseTextureResources and drReleaseTexture mark the texture unused and
// free its heap if present.
void ReleaseTexture(GXTex* t) {
    t->used = 0;
    if (t->heap) {
        MemFreeType1(t->heap);
        t->heap = 0;
    }
}

// True for the formats whose own texels carry alpha; they get render flag 0x100: 0x3, 0x40, 0x41, 0x43, 0x46,
// 0x47, 0x4A and 0x4B. Not 0x44, whose alpha comes from a second texture.
int TextureFormatUsesAlpha(u32 fmt) {
    switch (fmt) {
    case 0x3:
    case kTexC4:
    case kTexC8:
    case kTexCmprAlpha:
    case kTexRGB5A3:
    case kTexRGBA8:
    case kTexIA4:
    case kTexIA8:
        return 1;
    case 0x2:
    case kTexCmpr:
    case kTexCmprI4Alpha:
    case kTexRGB565:
    case kTexI4:
    case kTexI8:
    case 0x4C:
        return 0;
    }
    GamePanic("drgc/tex: 0x%x is unrecognized tex format", fmt);
    return 1;
}

// Sets the filter (nearest when texFlags & 2 is 0), wrap modes, z hint, alpha reference and the flag
// bits from the descriptor.
void InitializeTextureObject(GXTex* t, const GXTexDesc* d) {
    int wrap_s = d->wrap & 1;
    int wrap_t = (d->wrap & 2) >> 1 != 0;
    if (!(d->texFlags & 2)) {
        GXInitTexObjFilter(&t->obj, GX_NEAR, GX_NEAR);
        if (t->hasAlpha) {
            GXInitTexObjFilter(&t->obj2, GX_NEAR, GX_NEAR);
        }
    }
    GXInitTexObjWrapMode(&t->obj, (GXTexWrapMode)wrap_s, (GXTexWrapMode)wrap_t);
    if (t->hasAlpha) {
        GXInitTexObjWrapMode(&t->obj2, (GXTexWrapMode)wrap_s, (GXTexWrapMode)wrap_t);
    }
    t->zhint = d->zhint;
    t->alphaRef = d->alpha_ref;
    t->flags = 0;
    if (d->zmode & 1) {
        t->flags |= 4;
    }
    if (d->zmode & 2) {
        t->flags |= 2;
    }
    if (d->zmode == 7) {
        t->flags |= 8;
    }
    if (d->texFlags & 4) {
        t->flags |= 0x40;
    }
    if (TextureFormatUsesAlpha((u8)d->format)) {
        t->flags |= 0x100;
    }
}

// Packs three 8-bit RGB bytes from rgb into a 16-bit RGB565 value.
static inline u16 To565(const u8* rgb) {
    u16 r = (rgb[0] << 8) & 0xF800;
    u16 g = (rgb[1] << 3) & 0x07E0;
    u16 b = (rgb[2] & 0xF8) >> 3;
    return r | g | b;
}

// Splits a palette into an RGB565 table and an alpha table (alpha in the high byte, for the IA8 TLUT).
void ConvertPaletteTo565Alpha(u16* rgb, u16* alpha, const u32* pal, int n) {
    for (int i = 0; i < n; i++) {
        union {
            u32 word;
            u8 b[4];
        } color;
#ifdef __MWERKS__
        color.word = pal[i];
        u32 alpha_word = color.b[3];
        alpha_word <<= 8;
        rgb[i] = To565(color.b);
        alpha[i] = alpha_word & 0xFF00;
#else
        // PORT: the palette words are little-endian on disc (A, B, G, R in memory) and the Wii's loader reversed
        // them to R, G, B, A; a little-endian host skips that swap, so reverse the word here. GX reads the TLUTs
        // big-endian, so each u16 entry is stored byte-swapped.
        color.word = __builtin_bswap32(pal[i]);
        rgb[i] = __builtin_bswap16(To565(color.b));
        alpha[i] = __builtin_bswap16((u16)(color.b[3] << 8));
#endif
    }
}

// Makes a 4-bit (formats 0 and 0x40) or 8-bit paletted texture with two TLUTs, a colour one (RGB565) and an alpha one
// (IA8), and two texture objects that use them.
GXTex* CreateTextureWithPalette(const GXTexDesc* d, const char* name) {
    int ci4 = d->format == 0 || d->format == kTexC4;
    GXTex* t = d->user ? d->user : AllocateTextureSlot(name);
    SafeStrCopy(t->name, name, 32);
    int n = ci4 ? 16 : 256;
    u32* pal = d->data->pal;
    SetMemAlignment(0x20);  // 32-byte request, already covered by the 64-byte heap alignment
    t->lut = new ("lut_data") u16[n];
    SetMemAlignment(0x20);
    t->lut2 = new ("alpha_lut_data") u16[n];
    t->hasAlpha = 1;
    t->srcPal = pal;
    t->lutSize = n * 2;
    ConvertPaletteTo565Alpha(t->lut, t->lut2, pal, n);
    DCFlushRange(t->lut, t->lutSize);
    GXInitTlutObj(&t->tlut, t->lut, GX_TL_RGB565, (u16)n);
    t->lut2Size = n * 2;
    DCFlushRange(t->lut2, (u32)(n * 2));
    GXInitTlutObj(&t->tlut2, t->lut2, GX_TL_IA8, (u16)n);
    s32 w = d->w;
    s32 h = d->h;
    GXGetTexBufferSize((u16)w, (u16)h, (u32)(ci4 ? GX_TF_C4 : GX_TF_C8), GX_FALSE, 1);
    TexImage* img = d->data;
    t->data = img->tex;
    t->dataSize = w * h / (ci4 ? 2 : 1);
    DCFlushRange(t->data, t->dataSize);
    GXInitTexObjCI(&t->obj, img->tex, (u16)w, (u16)h, (GXTexFmt)(ci4 ? GX_TF_C4 : GX_TF_C8), GX_REPEAT, GX_REPEAT,
                   GX_FALSE, 0);
    GXInitTexObjCI(&t->obj2, img->tex, (u16)w, (u16)h, (GXTexFmt)(ci4 ? GX_TF_C4 : GX_TF_C8), GX_REPEAT, GX_REPEAT,
                   GX_FALSE, 1);
    GXInvalidateTexAll();
    InitializeTextureObject(t, d);
    return t;
}

// Allocates a buffer for the game to draw into (mode 3) and returns a single-level texture.
// Input format 3 gives RGBA8 (GX format 6) and 2 gives RGB565 (GX format 4).
// Unused: this converter would also accept 0x47 for RGBA8 and 0x45 for RGB565. No shipped texture uses
// either code. The caller would route 0x45 elsewhere. Mipmaps would require more than two levels.
GXTex* CreateTextureFromDescriptor(const GXTexDesc* d, const char* name) {
    int fmt = -1;
    if (d->format == kTexRGBA8 || d->format == 3) {
        fmt = 6;
    } else if (d->format == kTexRGB565 || d->format == 2) {
        fmt = 4;
    } else {
        GamePanic("gx: can't create raw texture %s in format 0x%x", name, d->format);
    }
    GXTex* t = d->user ? d->user : AllocateTextureSlot(name);
    SafeStrCopy(t->name, name, 32);
    s32 w = d->w;
    s32 h = d->h;
    t->lut = 0;
    t->lut2 = 0;
    t->hasAlpha = 0;
    u32 size = GXGetTexBufferSize((u16)w, (u16)h, (u32)fmt, GX_FALSE, 1);
    void* data;
    if (d->mode == 3) {
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);
        data = MemAlloc("gc:rendertarget", size);
        t->heap = data;
    } else {
        data = d->data->tex;
    }
    t->data = data;
    t->dataSize = (fmt == 6 ? 4 : 2) * (w * h);
    DCFlushRange(t->data, t->dataSize);
    int mip = MipMapped(d->lods);
    GXInitTexObj(&t->obj, data, (u16)w, (u16)h, (GXTexFmt)fmt, GX_REPEAT, GX_REPEAT, (GXBool)mip);
    if (mip) {
        GXInitTexObjLOD(&t->obj, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, (f32)(d->lods - 1), -0.7f, GX_TRUE, GX_TRUE,
                        GX_ANISO_1);
    }
    GXInvalidateTexAll();
    InitializeTextureObject(t, d);
    return t;
}

// Makes a GX I4, I8, IA4, IA8, RGB565 or RGB5A3 texture (formats 0x48-0x4B, 0x45, 0x46) over d->data->tex,
// mip-mapped when lods > 2; other formats panic.
GXTex* create_generic_texture(const GXTexDesc* d, const char* name) {
    int fmt = -1;
    int bits = -1;
    switch (d->format) {
    case kTexI4:
        bits = 4;
        fmt = 0;
        break;
    case kTexI8:
        bits = 8;
        fmt = 1;
        break;
    case kTexIA4:
        bits = 8;
        fmt = 2;
        break;
    case kTexIA8:
        bits = 16;
        fmt = 3;
        break;
    case kTexRGB565:
        bits = 16;
        fmt = 4;
        break;
    case kTexRGB5A3:
        bits = 16;
        fmt = 5;
        break;
    default:
        GamePanic("create_generic_texture: unhandled type %x", d->format);
        break;
    }
    GXTex* t = d->user ? d->user : AllocateTextureSlot(name);
    SafeStrCopy(t->name, name, 32);
    s32 w = d->w;
    s32 h = d->h;
    t->lut = 0;
    t->lut2 = 0;
    t->hasAlpha = 0;
    void* data = d->data->tex;
    t->data = data;
    // 8 * pixels / bits per pixel, as in the game: 4 times the real size for I4 and a quarter for 16-bit formats.
    t->dataSize = (w * h * 8) / bits;
    DCFlushRange(data, t->dataSize);
    int mip = MipMapped(d->lods);
    GXInitTexObj(&t->obj, data, (u16)w, (u16)h, (GXTexFmt)fmt, GX_REPEAT, GX_REPEAT, (GXBool)mip);
    s32 lods = d->lods;
    if (mip && strcasecmp(t->name, "gen_waterd.tex") == 0) {
        DebugPrint("tex: hacking mips for %s", t);
        lods = 4;
    }
    if (mip) {
        GXInitTexObjLOD(&t->obj, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, (f32)(lods - 1), -0.7f, GX_TRUE, GX_TRUE, GX_ANISO_1);
    }
    GXInvalidateTexAll();
    InitializeTextureObject(t, d);
    return t;
}

// CI4 indices and I4 intensities both occupy one nibble per texel.
static inline int Packed4Bytes(int texels) { return texels / 2; }

// Swaps the nibbles of each byte and the palette words, then rearranges the rows into 8 by 8 tiles of 32 bytes.
void SwizzlePal4Texture(GXTexDesc* d, const char*) {
    s32 w = d->w;
    u8* tex;
    s32 h = d->h;
    TexImage* img = d->data;
    tex = img->tex;
    int i;
    u8* pixel_byte = tex;
    for (i = 0; i < Packed4Bytes(w * h); i++) {
        u8 indices = *pixel_byte;
        *pixel_byte = indices >> 4 | indices << 4;
        pixel_byte++;
    }
    SwapWords(img->pal, 16);
    int row = w / 2;
    SetMemAlignment(0x20);
    u8* tmp = new ("tmp_tx8") u8[row * h];
    memcpy(tmp, tex, row * h);
    // Copied into GX 8x8 CI4 tiles. y and x are this function's locals (as inline locals they were coloured first).
    const u8* src = tmp;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < Packed4Bytes(w); x++) {
            tex[((y / 8) * (row / 4) + x / 4) * 32 + (y % 8) * 4 + x % 4] = src[y * row + x];
        }
    }
    delete[] tmp;
}

// Swaps the palette words and rearranges the rows into 8 by 4 tiles of 32 bytes.
void SwizzlePal8Texture(GXTexDesc* d, const char*) {
    TexImage* img = d->data;
    int w = d->w;
    int h = d->h;
    u8* tex = img->tex;
    SwapWords(img->pal, 256);
    SetMemAlignment(0x20);
    u8* tmp = new ("pal8_tmp") u8[w * h];
    memcpy(tmp, tex, w * h);
    // Swizzle linear 8-bit paletted texels into 8x4 GX tiles.
    const u8* src = tmp;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            tex[((y / 4) * (w / 8) + x / 8) * 32 + (y % 4) * 8 + x % 8] = src[y * w + x];
        }
    }
    delete[] tmp;
}

// Makes a compressed (GX_TF_CMPR) texture over d->data->tex in d->user or a new slot, mip-mapped when lods > 2.
GXTex* CreateCmprTexture(const GXTexDesc* d, const char* name) {
    GXTex* t = d->user ? d->user : AllocateTextureSlot(name);
    SafeStrCopy(t->name, name, 32);
    s32 w = d->w;
    s32 h = d->h;
    t->lut = 0;
    t->lut2 = 0;
    GXGetTexBufferSize((u16)w, (u16)h, 14, GX_FALSE, 1);
    void* data = d->data->tex;
    t->data = data;
    t->dataSize = w * h / 2;
    DCFlushRange(data, t->dataSize);
    int mip = MipMapped(d->lods);
    GXInitTexObj(&t->obj, data, (u16)w, (u16)h, GX_TF_CMPR, GX_REPEAT, GX_REPEAT, (GXBool)mip);
    if (mip) {
        GXInitTexObjLOD(&t->obj, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, (f32)(d->lods - 1), -0.7f, GX_TRUE, GX_TRUE,
                        GX_ANISO_1);
    }
    GXInvalidateTexAll();
    InitializeTextureObject(t, d);
    return t;
}

// Makes the compressed texture (CreateCmprTexture) plus obj2, an I4 texture over d->data->alpha, and
// reapplies InitializeTextureObject so obj2 gets the filter and wrap too (drCreateTexture uses it for 0x11 and 0x44).
GXTex* InitializeTextureWithAlpha(const GXTexDesc* d, const char* name) {
    GXTex* t = CreateCmprTexture(d, name);
    s32 w = d->w;
    s32 h = d->h;
    t->hasAlpha = 1;
    GXGetTexBufferSize((u16)w, (u16)h, 14, GX_FALSE, 1);
    u8* alpha = d->data->alpha;
    DCFlushRange(alpha, Packed4Bytes(w * h));
    int mip = MipMapped(d->lods);
    GXInitTexObj(&t->obj2, alpha, (u16)w, (u16)h, GX_TF_I4, GX_REPEAT, GX_REPEAT, (GXBool)mip);
    if (mip) {
        GXInitTexObjLOD(&t->obj2, GX_LIN_MIP_LIN, GX_LINEAR, 0.0f, (f32)(d->lods - 1), -0.7f, GX_FALSE, GX_TRUE,
                        GX_ANISO_1);
    }
    InitializeTextureObject(t, d);
    return t;
}

// Allocates and clears the 450 texture slots and forgets the bound textures.
void InitializeTextureArray(void) {
    gRenderTargetTex = 0;
    gBoundLightmapTex = 0;
    gBoundEnvMap = 0;
    gBoundBaseTex = 0;
    gGxTextureList = (GXTex*)new ("texture_list") u8[450 * sizeof(GXTex)];
    for (int i = 0; i < 450; i++) {
        memset(&gGxTextureList[i], 0, sizeof(GXTex));
    }
}

// Deletes the texture slot array as a byte buffer and clears gGxTextureList.
void FreeTextureMemory(void) {
    delete[] (u8*)gGxTextureList;
    gGxTextureList = 0;
}

// The three offsets at the start of a texture image, in their stored order: palette, texels, alpha.
enum TexPlane { kPlanePal, kPlaneTex, kPlaneAlpha, kPlaneCount };

// Calls SwapWord on the plane slot, then turns a nonzero offset into a pointer relative to img.
static inline void Fix(u8** p, TexImage* img) {
    SwapWord(p);
    if (*p) {
        *p = (u8*)img + (u32)*p;
    }
}

// Resolve all three plane offsets for every image passed here. Only indexed images
// also need their palettes byte-swapped and their pixels rearranged into tiles.
void SwizzlePalettedTexture(GXTexDesc* d, const char* name) {
    TexImage* img = d->data;
    TexPlane first = kPlanePal, last = kPlaneCount;
    for (int i = first; i < last; i++) {
        Fix((u8**)img + i, img);
    }
    u32 fmt = d->format;
    if (fmt == 0x40 || fmt == 0) {
        SwizzlePal4Texture(d, name);
    } else if (fmt == 0x41 || fmt == 1) {
        SwizzlePal8Texture(d, name);
    }
}

void FlushTextureData(GXTex* t);

// Creates the GX texture for d by its format (generic, paletted, compressed, compressed with alpha or raw; others
// panic), then calls FlushTextureData.
GXTex* drCreateTexture(const GXTexDesc* d, const char* name) {
    GXTex* t = 0;
    switch (d->format) {
    case kTexRGB565:
    case kTexRGB5A3:
    case kTexI4:
    case kTexI8:
    case kTexIA4:
    case kTexIA8:
        t = create_generic_texture(d, name);
        break;
    case 0:
    case 1:
    case kTexC4:
    case kTexC8:
        t = CreateTextureWithPalette(d, name);
        break;
    case 0x10:
    case 0x17:
    case kTexCmpr:
    case kTexCmprAlpha:
        t = CreateCmprTexture(d, name);
        break;
    case 0x11:
    case kTexCmprI4Alpha:
        t = InitializeTextureWithAlpha(d, name);
        break;
    case 2:
    case 3:
    case kTexRGBA8:
        t = CreateTextureFromDescriptor(d, name);
        break;
    default:
        GamePanic("drCreateTexture: unknown type 0x%x (%s)", d->format, name);
        break;
    }
    FlushTextureData(t);
    return t;
}

// If a base or ground bind used it in a frame the graphics chip has not finished, wait for the chip.
// Free the palettes, any owned buffer and the slot. Forget matching base, reflection and lightmap
// bindings. A selected render target stays selected.
void ReleaseTextureResources(GXTex* t) {
    if (t->uses && gLastFinishedFrame - t->lastFrame >= (u32)-0x100) {
        WaitGxFrame();
    }
    if (t->lut) {
        delete[] t->lut;
    }
    if (t->lut2) {
        delete[] t->lut2;
    }
    ReleaseTexture(t);
    if (gBoundBaseTex == t) {
        gBoundBaseTex = 0;
    }
    if (gBoundEnvMap == t) {
        gBoundEnvMap = 0;
    }
    if (gBoundLightmapTex == t) {
        gBoundLightmapTex = 0;
    }
}

// Checks whether any of the 450 GX texture slots is free for StartMipLoad.
int HasFreeTextureSlot(void) {
    for (int i = 0; i < 450; i++) {
        if (!gGxTextureList[i].used) {
            return 1;
        }
    }
    return 0;
}

// Claims and clears the first free GX slot for a mip-zero stream. Panics if all 450 slots are in use.
GXTex* LoadTextureHandle(void) { return AllocateTextureSlot("handle"); }

// Returns a cancelled mip load's GX slot to the free pool and frees its texture heap if present.
void drReleaseTexture(GXTex* t) { ReleaseTexture(t); }

// Binds a base texture to TEXMAP0 (and its alpha companion to TEXMAP1), loading the TLUTs 0 and 1, and sets the blend
// mode and alpha reference from it.
void LoadTextureObject(GXTex* t, int unused) {
    ResetVertexFormatState();
    gBoundBaseTex = t;
    SetGxRenderFlags(t->flags | (gGxRenderFlags & ~0x14E));
    SetBlendMode(t->zhint);
    gGxAlphaRef = t->alphaRef;
    if (t->lut) {
        GXLoadTlut(&t->tlut, 0);
    }
    GXLoadTexObj(&t->obj, GX_TEXMAP0);
    if (t->hasAlpha) {
        if (t->lut2) {
            GXLoadTlut(&t->tlut2, 1);
        }
        GXLoadTexObj(&t->obj2, GX_TEXMAP1);
    }
    t->lastFrame = gGxFrame;
    t->uses++;
    gGxTexState.base2 = t->hasAlpha;
}

// Binds an environment map to TEXMAP2 (alpha companion to TEXMAP4); a paletted one is a fatal error.
void LoadEnvironmentMapTexture(GXTex* t) {
    gBoundEnvMap = t;
    if (t->lut) {
        GamePanic("dr: envmap with lut data disallowed (%s)", t);
    }
    GXLoadTexObj(&t->obj, GX_TEXMAP2);
    if (t->hasAlpha) {
        GXLoadTexObj(&t->obj2, GX_TEXMAP4);
    }
    gGxTexState.env_has_alpha = t->hasAlpha;
}

// On GX reset, reloads a bound environment map on unit 2 and its separate alpha texture, if present, on unit 4.
void drReloadEnvMap(void) { LoadEnvironmentMapTexture(gBoundEnvMap); }

// Clamp both axes and bind on unit 3. A separate opacity texture or a palette is fatal.
void BindLightmapTexture(GXTex* t) {
    gBoundLightmapTex = t;
    if (t->hasAlpha) {
        GamePanic("dr: lightmap with alpha channel disallowed (%s)", t);
    }
    if (t->lut) {
        GamePanic("dr: lightmap with lut data disallowed (%s)", t);
    }
    GXInitTexObjWrapMode(&t->obj, GX_CLAMP, GX_CLAMP);
    GXLoadTexObj(&t->obj, GX_TEXMAP3);
}

// Flushes the texture data and tables from the cache (redoing the palette conversion) and invalidates the GX texture
// cache.
void FlushTextureData(GXTex* t) {
    if (t->data && t->dataSize) {
        DCFlushRange(t->data, t->dataSize);
    }
    if (t->lut && t->lutSize) {
        ConvertPaletteTo565Alpha(t->lut, t->lut2, t->srcPal, GXGetTlutObjNumEntries(&t->tlut));
        DCFlushRange(t->lut, t->lutSize);
    }
    if (t->lut2) {
        DCFlushRange(t->lut2, t->lut2Size);
    }
    GXInvalidateTexAll();
}

// Always gives SwapTexLodBias zero as the old bias. No texture setting is read.
f32 drGetTextureLodBias(void) { return 0.0f; }

// Updates GX draw state before saving the texture for the next EFB copy.
void SetRenderTargetTexture(GXTex* t) {
    UpdateGxDrawState();
    gRenderTargetTex = t;
}

// Copies the frame buffer into the render target texture, then forgets the target.
void CopyEfbToRenderTarget(void) {
    UpdateGxDrawState();
    GXTexObj* texture_obj = &gRenderTargetTex->obj;
    int w = GXGetTexObjWidth(texture_obj);
    int h = GXGetTexObjHeight(texture_obj);
    GXSetTexCopySrc(0, 0, (u16)w, (u16)h);
    GXSetTexCopyDst((u16)w, (u16)h, GXGetTexObjFmt(texture_obj), GX_FALSE);
    GXSetZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);
    GXCopyTex(GXGetTexObjData(texture_obj), GX_TRUE);
    gRenderTargetTex = 0;
    DirtyAllGxState();
}

// Returns the current base texture pointer for layer zero when ground drawing begins.
GXTex* GetBoundBaseTexture(void) { return gBoundBaseTex; }

// One pixel of the blend: each of the four channels is (a * ka + b * kb) / 256.
static inline u32 BlendPixel(const u32* pa, const u32* pb, u32 ka, u32 kb) {
    // Blend four 8-bit channels of two packed pixels using weights ka and kb.
    u32 out = 0;
    u32 cb;
    u32 ca;
    ca = *pa;
    cb = *pb;
    for (int c = 0; c < 4; c++) {
        out |= (((ca & 0xFF) * ka + (cb & 0xFF) * kb) >> 8) << (c * 8);
        ca >>= 8;
        cb >>= 8;
    }
    return out;
}

// Writes a mix of the texel data of a and b into dst, a byte at a time: (a * (256 - k) + b * k) >> 8 with k = 256 *
// t, over width * height / 2 words (it expects 16-bit textures).
void BlendTextures(GXTex* dst, GXTex* a, GXTex* b, f32 t) {
    u32* dst_pixel;
    u32* first_pixel;
    u32* second_pixel;
    int w;
    int n;
    int h;
    w = GXGetTexObjWidth(&dst->obj);
    h = GXGetTexObjHeight(&dst->obj);
    n = h * w * 16 / 32;
    dst_pixel = (u32*)OSPhysicalToUncached((u32)GXGetTexObjData(&dst->obj));
    first_pixel = (u32*)OSPhysicalToUncached((u32)GXGetTexObjData(&a->obj));
    second_pixel = (u32*)OSPhysicalToUncached((u32)GXGetTexObjData(&b->obj));
    u32 second_weight = (u32)(256.0f * t);
    u32 first_weight = 0x100 - second_weight;
    for (int i = 0; i < n; i++) {
        *dst_pixel++ = BlendPixel(first_pixel++, second_pixel++, first_weight, second_weight);
    }
}

// Writes one texel of an I4 texture (format 0): the low byte of color, high nibble.
void SetTexturePixelI4(GXTex* t, int x, int y, u32 color) {
    int w;
    int fmt = GXGetTexObjFmt(&t->obj);
    w = GXGetTexObjWidth(&t->obj);
    GXGetTexObjHeight(&t->obj);
    u8* data = (u8*)OSPhysicalToUncached((u32)GXGetTexObjData(&t->obj));
    if (fmt == 0) {
        u8* pixel_byte = data + (x / 8 + (y / 8) * (w / 8)) * 32 + ((y % 8) * 8 + x % 8) * 4 / 8;
        u8 intensity = color;
        if (x & 1) {
            *pixel_byte = (*pixel_byte & 0xF0) | (intensity >> 4);
        } else {
            *pixel_byte = (*pixel_byte & 0xF) | (intensity & 0xF0);
        }
    }
}

// Reads one texel of an I4 (format 0) or RGBA8 (format 6) texture as a packed 32 bit value; other formats give 0.
u32 ReadTexturePixel(GXTex* t, int x, int y) {
    int fmt = GXGetTexObjFmt(&t->obj);
    int w = GXGetTexObjWidth(&t->obj);
    GXGetTexObjHeight(&t->obj);
    u8* data = (u8*)OSPhysicalToUncached((u32)GXGetTexObjData(&t->obj));
    if (fmt == 0) {
        u8* pixel_ptr = data + (x / 8 + (y / 8) * (w / 8)) * 32 + ((y % 8) * 8 + x % 8) * 4 / 8;
        u32 v = (x & 1) == 0 ? *pixel_ptr >> 4 & 0xF : *pixel_ptr & 0xF;
        u32 c = v | v << 4;
        return c | c << 8 | c << 16 | c << 24;
    }
    if (fmt == 6) {
        u8* blk = data + (x / 4 + (y / 4) * (w / 4)) * 64;
        int off = ((y % 4) * 4 + x % 4) * 16 / 8;
        u16* pixel_ptr = (u16*)(blk + off);
#ifdef __MWERKS__
        return pixel_ptr[0] << 16 | pixel_ptr[16];
#else  // PORT: the texel bytes are A R, then G B 32 bytes later, in any byte order
        const u8* b = (const u8*)pixel_ptr;
        return (u32)b[0] << 24 | b[1] << 16 | b[0x20] << 8 | b[0x21];
#endif
    }
    return 0;
}
