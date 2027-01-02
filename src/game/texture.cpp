// Keeps the pictures used for drawing and loads sharper versions as needed.
// 1. Share 512 entries among loaded textures and pictures the game draws, such as the course map.
//    File requests reuse a matching key and name, ignoring case. Pictures supplied directly, such as
//    font textures, get separate entries.
// 2. When switching textures, use the sharper image if ready, otherwise the base image. Ground layers
//    use the base image directly. A regular file can stream its .tm0 companion if the read covers at
//    least 16000 bytes including sector padding. The companion doubles both dimensions.
// 3. For each texture used this frame, multiply the sharper image's longest side by the smallest estimated
//    size of a screen pixel on the surface. Smaller products win. Menu art can request extra detail.
//    Try at most one new load per update, with up to two in progress.
// 4. To make room, give back the sharper image's memory and keep the base image available. Release the
//    old graphics object no earlier than two cache frames after its last recorded use. A replacement
//    waits for all the releases it requested before reading into that memory.
// 5. On the last reference, release the graphics object. For a file, also release the file resource.
//    For a font, leave the original picture data with the font.
// Talks to: res, drtex, gndtex, model, mlist, mrender, gart, trackmap, water.
#include "game/mrender.h"
#include "game/drtex.h"
#include <string.h>
#include "game/common.h"
#include "game/ptrint.h"
#include "game/res.h"
#include "game/mem.h"
#include "game/kernel.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/asyncres.h"
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/floatops.h"
#include "game/gndtex.h"
#include "game/stub15.h"


// A tt_texture header ("TEX " resource, version 15).
struct TTHeader {
    u16 w;        // offset 0x0
    u16 h;        // offset 0x2
    s8 lods;      // offset 0x4 (LOD count; drtex mip-maps only above 2)
    u8 format;    // offset 0x5 (low 7 bits: the format, see TexFormat in drtex.h; 0x80: fixed up)
    u8 wrap;      // offset 0x6 (bit 0 S repeat, bit 1 T repeat)
    u8 zmode;     // offset 0x7 (z mode: bit 0 test, bit 1 write; 7 also draws in two passes)
    // Draw-order band for unsorted surfaces (high byte of the node priority); 5 or 6 on most disc textures.
    u8 prio;      // offset 0x8
    // Order within prio's band (low byte); 50 on 2,679 of the 2,733 disc textures.
    u8 prio2;     // offset 0x9
    // Alpha compare reference for drawing; 0 on 2,463 of the 2,733 disc textures, mostly 192, 50 or 200 on the rest.
    u8 alpha_ref;      // offset 0xA
    u8 texFlags;  // offset 0xB (bit 0 desc flag 1, bit 1 linear filtering (else nearest), bit 2 no dst alpha)
    // The "z hint" selects how to blend colours. The high byte weights the new colour and the low byte
    // weights the existing picture. Of 2733 texture files, 1325 use ordinary alpha blending, 1310 use no
    // blending, 69 add to the background and 29 multiply the new colour by its opacity and omit the background.
    // When the game sorts model surfaces by type, blended textures follow unblended ones of the same type.
    u16 zhint;    // offset 0xC
    u8 padE[6];
    // A file offset of the picture until FixupTextureHeader makes it a pointer; 0 for render targets.
    u32 data;     // offset 0x14
};

// One texture table entry (0x4C).

struct TexListEntry {
    // Zero references means the entry is free. Releasing a free entry halts the game. A missing texture
    // (ID -1) needs no release. On the last reference to a file texture, drop any sharper image or
    // cancel its load and release the file resource. Directly supplied data stays with its source, such
    // as the font. Pictures drawn into textures have separate cleanup.
    s32 refs;         // offset 0x0
    // Name the slot is found by; an extraction name is stored as its source texture's name.
    char name[32];    // offset 0x4
    // Second match key with the name; always 0 (every load passes 0, as do render targets).
    s32 key;          // offset 0x24
    GXTex* gx;        // offset 0x28
    // The TEX header; its prio, prio2 and zhint are read for sorting. Freed on the last release unless shared.
    TTHeader* res;    // offset 0x2C
    u8 shared;        // offset 0x30 (resource supplied by the caller)
    // Surface kind of the first load (kMmtUnknown for by-name loads and render targets); its texture and mip 0 use it.
    s32 kind;         // offset 0x34
    f32 pixelSize;    // offset 0x38 (smallest pixel footprint this frame; small means drawn large)
    // Bytes needed to read the sharper image, counting whole 2048-byte sectors at both ends. Zero means
    // no streaming. This includes reads shorter than 16000 bytes after rounding, pictures supplied directly
    // and names beginning with '*' for extraction from a resource set.
    s32 mip0Bytes;    // offset 0x3C
    // The streamed mip 0 texture while resident; BindTexture prefers it over gx.
    GXTex* mip0;      // offset 0x40
    // Cache heap block holding mip 0's pixels while resident.
    void* mip0Mem;    // offset 0x44
    // Binds since the last cache reset; TouchTexture sets 1000000. With 0 the mip 0 streamer scores it a flat 4.
    s32 uses;         // offset 0x48
};

namespace {

// A streaming load of one mip0 (0x18).
struct MipLoad {
    // The .tm0 stream being read; null once the load completes or is cancelled.
    AsyncResource* res; // offset 0x0
    // Texture list slot the mip 0 is for.
    s32 tex;            // offset 0x4
    // Cache heap block the stream reads into; becomes the slot's mip0Mem when done.
    void* mem;          // offset 0x8
    // Texture handle reserved for the mip 0, filled by LoadTextureMip0 when the read completes.
    GXTex* gx;          // offset 0xC
    s32 wait;           // offset 0x10 (-1 loading, else discards still pending)
    // Next in the cache's active or free list of loads (2 in the pool).
    MipLoad* next;      // offset 0x14
};

// A mip0 discarded but kept until the GPU is done with it (0x14).
struct MipDiscard {
    // The texture list entry's name, for LogTextureEvent, which is empty.
    const char* name;   // offset 0x0
    // The mip 0 texture taken off the entry, released once frame comes.
    GXTex* gx;          // offset 0x4
    // Cache frame at which gx may be released: the slot's last-seen frame + 2, for the GPU to finish.
    s32 frame;          // offset 0x8
    // A load given the memory freed here; it starts reading only once each gx it waits on is released (wait counts).
    MipLoad* load;      // offset 0xC
    // Next in the cache's pending or free list of discards (10 in the pool).
    MipDiscard* next;   // offset 0x10
};

// Takes a node out of a list; the name is in its error text.
template <class T>
void unlink_node(T** list, T* node) {
    int found = 0;
    T* cursor;
    while ((cursor = *list) != 0) {
        if (cursor == node) {
            *list = node->next;
            node->next = 0;
            found = 1;
            break;
        }
        list = &cursor->next;
    }
    if (!found) {
        GamePanic("tex:unlink_node: can't find node!");
    }
}

// Moves a node from one list to the front of another.
template <class T>
void move_node(T** to, T** from, T* node) {
    unlink_node(from, node);
    node->next = *to;
    *to = node;
}

struct MipSlot {
    // Unused mip slot helper. Would store the texture index that the cache constructor writes directly.
    void Init(s32 i) { tex = i; }
    // The texture list index; slot i always holds i.
    s32 tex;         // offset 0x0
    s32 state;       // offset 0x4 (0 none, 1 loading, 2 resident)
    // Mip 0 largest side * smallest pixel footprint - 1, or 4 when unused; lower is wanted more.
    f32 score;       // offset 0x8
    // Cache frame when last ranked while resident; discards wait until this + 2.
    s32 frame;       // offset 0xC
    // Next in the resident list, kept highest score first.
    MipSlot* next;   // offset 0x10
};

struct MipHeap {
    // The 0x177000-byte block in MEM2 that heap manages.
    void* mem;          // offset 0x0
    // Allocator over mem with 0x80 alignment, made inactive so a failed Alloc returns 0.
    SimpleHeap* heap;   // offset 0x4
    // 0x177000; never read.
    s32 size;           // offset 0x8
    // Only zeroed by the cache constructor; nothing reads it.
    s32 unkC;           // offset 0xC
    // Only zeroed by the cache constructor, like unkC.
    s32 unk10;          // offset 0x10
    // Only zeroed by the cache constructor, like unkC and unk10.
    s32 unk14;          // offset 0x14
};

struct TexCache {
    TexCache(void);
    // Releases the texture load and discard pools, then frees the mip
    // heap and its backing memory and clears the mip size.
    ~TexCache(void) {
        delete[] loadPool;
        delete[] discardPool;
        heapRef = 0;
        delete mip.heap;
        delete[] (u8*)mip.mem;
        mip.mem = 0;
        mip.heap = 0;
        mip.size = 0;
    }

    // Loads in flight: from OpenMip0Stream until completed or cancelled.
    MipLoad* loads;          // offset 0x0
    // Free load records; none free stops StartBestMipLoad and makes HasFreeMipLoads 0.
    MipLoad* freeLoads;      // offset 0x4
    // The 2 load records, made once.
    MipLoad* loadPool;       // offset 0x8
    // Mip 0s queued for release, each with its frame.
    MipDiscard* discards;    // offset 0xC
    // Free discard records; with none free a discard is refused.
    MipDiscard* freeDiscards; // offset 0x10
    // The 10 discard records, made once.
    MipDiscard* discardPool; // offset 0x14
    // Mip 0 bytes loaded so far; nothing reads it.
    s32 loadedBytes;         // offset 0x18
    // GetMilliseconds every 256th ResetTextureCacheStats; nothing reads it.
    u32 startTime;           // offset 0x1C
    MipHeap mip;             // offset 0x20
    // Returns the allocator for the texture cache's highest-resolution mip data.
    SimpleHeap* Heap(void) const { return heapRef->heap; }
    // Points at mip; Heap() goes through it.
    MipHeap* heapRef;        // offset 0x38
    // One per texture list entry, by index.
    MipSlot slots[512];      // offset 0x3C
    // Resident mip 0s ranked this frame, highest score (least wanted) first; StartMipLoad evicts from its head.
    MipSlot* resident;       // offset 0x283C
    // Residents scoring below best, cut off the list so they are not evicted; never read.
    MipSlot* cut;            // offset 0x2840
    // Lowest-scoring slot with no mip 0 and a score under 0.75; loaded next, then marked loading.
    MipSlot* best;           // offset 0x2844
    // Counts UpdateTextureCache calls; discards are due by it.
    s32 frame;               // offset 0x2848
};


}  // namespace


TexListEntry* gTextureList;
s32 gNullTexture;     // null texture
s32 gBoundTexture;     // bound texture
TexCache* gTextureCache;
extern f32 gTextureSizeScale;

const char* gNullTextureName = "null.tex";
s32 gLightMapTexture = -1;  // lightmap

void InitTexCache(void);
void DestroyTextureCache(void);
void UnloadTextureMip(s32 id);
void DropTextureRef(s32 id);
TexListEntry* AllocTexListEntry(void);
TTHeader* CreateTextureHeader(int w, int h, u8 lods, u8 format, u16 zhint, u8 zmode);
void ReleaseTexResources(GXTex* gx);
void LogTextureEvent(const char* name, const char* what);

// Unused: the reconstructed check for bits per pixel would reject every format as unknown and halt the game.
int TexBitsPerTexel(int fmt) {
    GamePanic("texture: get_bits_per_texel: unknown tex type %d", fmt);
    return 0;
}

// Allocates the 512 texture entries ("texlist"), starts the mip0 cache, then loads "null.tex" (panics if it fails) and
// "gclmap.tex", binding the latter as the lightmap when it loads.
void InitializeTextureList(void) {
    gTextureList = new ("texlist") TexListEntry[512];
    InitTexCache();
    for (int i = 0; i < 512; i++) {
        memset(&gTextureList[i], 0, sizeof(TexListEntry));
    }
    gBoundTexture = -2;
    gNullTexture = LoadTextureByName(gNullTextureName, 0);
    if (gNullTexture == -1) {
        GamePanic("texture: could not load %s!!", gNullTextureName);
    }
    gLightMapTexture = LoadTextureByName("gclmap.tex", 0);
    if (gLightMapTexture != -1) {
        DebugPrint("texture: loaded lightmap");
        BindLightmapTexture(gTextureList[gLightMapTexture].gx);
    } else {
        DebugPrint("texture: can't load lightmap (pre-genesis)");
    }
}

// Forgets the lightmap (when loaded) and null textures, panics if any entry still has references, then destroys the
// mip0 cache and deletes the texture entry array.
void ReleaseTextureList(void) {
    if (gLightMapTexture != -1) {
        gxForgetTexture(gLightMapTexture);
        gLightMapTexture = -1;
    }
    gxForgetTexture(gNullTexture);
    gNullTexture = -1;
    for (int i = 0; i < 512; i++) {
        if (gTextureList[i].refs) {
            GamePanic("gxTexture: texture %d (%s) still in use", i, gTextureList[i].name);
        }
    }
    DestroyTextureCache();
    delete[] gTextureList;
    gTextureList = 0;
}

// Returns the texture list entry's GX texture pointer without substituting a streamed top mip.
GXTex* GetGxTexture(s32 id) { return gTextureList[id].gx; }

// name.ext -> name.tm0
char* StripExtensionAndAddTm0(char* dst, int capacity, const char* name) {
    SafeStrCopy(dst, name, capacity);
    char* dot = strrchr(dst, '.');
    *dot = 0;
    const char* ext = ".tm0";
    char* write_ptr = dst;
    while (*write_ptr) {
        capacity--;
        write_ptr++;
    }
    if (capacity > 0) {
        SafeStrCopy(write_ptr, ext, capacity);
    }
    return dst;
}

const char* gMip0Name = "mip-0";

// Returns the Span of the texture's ".tm0" resource (found by swapping the name's extension), or 0 when there is none.
s32 GetMip0Bytes(const char* name) {
    char buf[32];
    u32 ver;
    s32 span = 0;
    StripExtensionAndAddTm0(buf, 32, name);
    AsyncResource* stream = ResourceGetStream(buf, 'TEX ', &ver);
    if (stream) {
        span = stream->Span();
        DeleteAsyncResource(stream);
    }
    return span;
}

// A model material's type (MSurf::type, also the texture kind); GetMaterialTypeName returns the MMT_* names.
enum MaterialType {
    kMmtBaseLayer = 0,
    kMmtUntexturedBaseLayer = 1,
    kMmtBaseLayerWithSimpleSpecular = 2,
    kMmtChrome = 3,
    kMmtEnvLayer = 4,
    kMmtDecalLayer = 5,
    kMmtDecalEnvLayer = 6,
    kMmtZWrite = 7,
    kMmtGlass = 8,
    kMmtGlassEnvLayer = 9,
    kMmtGlassDecal = 10,
    kMmtGlassDecalEnvLayer = 11,
    kMmtDirtLayer = 12,
    kMmtInvalid = 13,
    kMmtUnknown = 14
};

// Prepare the picture dimensions, levels of detail, wrapping, depth settings, blending, opacity threshold,
// texture options and pixel address. Omit the mark that says the format is ready. Include how to create
// the texture and any graphics object reserved for the picture.
// Runs but does nothing: a separate copy of the lowest texture option combined with settings for simple
// highlights and decals goes unread. The graphics driver still uses the original texture options.
void InitializeTextureDescriptor(GXTexDesc* desc, const TTHeader* header, s32 mode, UPtrInt gx, s32 kind) {
    memset(desc, 0, sizeof(GXTexDesc));
    desc->flags = header->texFlags & 1;
    desc->format = header->format & 0x7F;
    desc->zmode = header->zmode;
    desc->wrap = header->wrap;
    desc->zhint = header->zhint;
    desc->texFlags = header->texFlags;
    desc->alpha_ref = header->alpha_ref;
    desc->mode = mode;
    desc->lods = header->lods;
    desc->w = header->w;
    desc->h = header->h;
    desc->data = (struct TexImage*)header->data;
    desc->user = (struct GXTex*)gx;
    if (kind == kMmtBaseLayerWithSimpleSpecular) {
        desc->flags |= 1;
    } else if (kind == kMmtDecalEnvLayer) {
        desc->flags |= 2;
    } else if (kind == kMmtDecalLayer) {
        desc->flags |= 4;
    }
}

// Creates the GX texture with mode 3 when render_target is 1 and mode 1 otherwise.
GXTex* CreateSceneTexture(const TTHeader* header, const char* name, int render_target, UPtrInt data, s32 kind) {
    GXTexDesc desc;
    if (!IsOutsideScene() && name != gMip0Name) {
        DebugPrint("texture: create %s in scene", name);
    }
    InitializeTextureDescriptor(&desc, header, render_target == 1 ? 3 : 1, data, kind);
    return drCreateTexture(&desc, name);
}

// Once per header (flag 0x80 not yet set): byte-swaps data, w, h and zhint, turns data from an offset into a pointer,
// calls SwizzlePalettedTexture on a descriptor built from it, and sets flag 0x80.
void FixupTextureHeader(TTHeader* header, const char* name, UPtrInt data, s32 kind) {
    if (!(header->format & 0x80)) {
        GXTexDesc desc;
        SwapWord(&header->data);
        SwapHalf(&header->w);
        SwapHalf(&header->h);
        SwapHalf(&header->zhint);
        header->data = (u32)((u8*)header + header->data);  // offset -> pointer
        InitializeTextureDescriptor(&desc, header, 0, data, kind);
        SwizzlePalettedTexture(&desc, name);
        header->format |= 0x80;
    }
}

// Gets the "TEX " resource called name; panics if it is not 128-byte aligned or its version is not 15, fixes up the
// header on its first fetch since it was loaded, and returns it (null when there is no such resource).
TTHeader* LoadTextureHeader(const char* name, s32 kind) {
    u32 ver;
    s32 size;
    bool first = 0;
    bool swapped = 0;
    TTHeader* h = (TTHeader*)ResourceGet(name, 'TEX ', &ver, &size, &first, &swapped);
    if (h) {
        if ((UPtrInt)h & 0x7F) {
            GamePanic("tt_texture(%s) misaligned (0x%x)", name, h);
        }
        if (ver != 15) {
            GamePanic("tt_texture(%s) bad version (%d)", name, ver);
        }
        if (swapped) {
            FixupTextureHeader(h, name, 0, kind);
        }
    }
    return h;
}

// Unused: this would return a diagnostic name for a material type.
const char* GetMaterialTypeName(u32 type) {
    switch (type) {
    case kMmtBaseLayer:
        return "MMT_BASELAYER";
    case kMmtBaseLayerWithSimpleSpecular:
        return "MMT_BASELAYER_WITH_SIMPLE_SPECULAR";
    case kMmtChrome:
        return "MMT_CHROME";
    case kMmtEnvLayer:
        return "MMT_ENVLAYER";
    case kMmtDecalLayer:
        return "MMT_DECAL_LAYER";
    case kMmtDecalEnvLayer:
        return "MMT_DECAL_ENVLAYER";
    case kMmtZWrite:
        return "MMT_ZWRITE";
    case kMmtGlass:
        return "MMT_GLASS";
    case kMmtGlassEnvLayer:
        return "MMT_GLASS_ENVLAYER";
    case kMmtGlassDecal:
        return "MMT_GLASS_DECAL";
    case kMmtGlassDecalEnvLayer:
        return "MMT_GLASS_DECAL_ENVLAYER";
    case kMmtDirtLayer:
        return "MMT_DIRT_LAYER";
    case kMmtInvalid:
        return "MMT_INVALID";
    case kMmtUntexturedBaseLayer:
        return "MMT_UNTEXTURED_BASELAYER";
    case kMmtUnknown:
        return "MMT_UNKNOWN";
    }
    return "<unknown>";
}

// Reuse a picture with a matching name and key even if the materials differ.
// Unused: refusing the material match would still reuse the picture but would turn off streaming
// for that entry and mark its material type as unknown.
int CanShareCachedTextureKind(const char* name, s32 kind, s32 cur) { return 1; }

// Tests for a leading asterisk. Such names use the text after the first slash as the texture name.
int IsSpecialTextureName(const char* name) { return *name == '*'; }

// A forward slash lets a path exceed the usual 15-character name limit. The 31-character limit still applies.
int HasPathSlash(const char* name) { return strchr(name, '/') != 0; }

// For names beginning with '*', the texture loader uses the part
// after the first slash. Other names pass through unchanged.
const char* GetTextureExtractName(const char* name) {
    if (IsSpecialTextureName(name)) {
        const char* separator = strchr(name, '/');
        if (!separator) {
            GamePanic("texture: bad extraction name %s", name);
        }
        return separator + 1;
    }
    return name;
}

// Check the name length first. The limit is 15 bytes, or 31 for names beginning with '*' or containing
// '/'. Longer names halt the game. Use white.tex for an empty untextured base layer. Return -1 for
// other empty names or names starting with a dot or hash.
// For a file, add a reference to the first live entry with the same key and name, ignoring case.
// For names starting with '*', compare and store the part after the first slash. A missing slash
// halts the game. On a miss try the named file, then badtex.tex. Return -1 if both reads fail.
// A picture supplied directly skips reuse and both reads. Either kind of new picture needs a free
// entry or the game halts. Return the texture ID on success.
s32 LoadTextureFile(const char* name, s32 key, TTHeader* res, s32 kind) {
    if (strlen(name) >= 16 && !IsSpecialTextureName(name) && !HasPathSlash(name)) {
        GamePanic("texture: \"%s\" is too long (%d >= %d)", name, strlen(name), 16);
    }
    if (strlen(name) >= 32) {
        GamePanic("texture: \"%s\" is really too long (%d >= %d)", name, strlen(name), 32);
    }
    if (*name == 0 && kind == kMmtUntexturedBaseLayer) {
        name = "white.tex";
    }
    bool shared = res != 0;
    if (*name == 0 || *name == '.' || *name == '#') {
        return -1;
    }
    // Keep the first free slot and reuse a name and key match only if res is null
    int slot = -1;
    int i;
    for (i = 0; i < 512; i++) {  // texture list capacity
        TexListEntry* t = &gTextureList[i];
        if (t->refs > 0) {
            if (strcasecmp(t->name, GetTextureExtractName(name)) == 0 && t->key == key && !shared) {
                if (!CanShareCachedTextureKind(name, kind, gTextureList[i].kind)) {
                    DebugPrint("texture: disabling caching on %s", name);
                    gTextureList[i].mip0Bytes = 0;
                    gTextureList[i].kind = kMmtUnknown;
                }
                t->refs++;
                return i;
            }
        } else if (slot < 0) {
            slot = i;
        }
    }
    if (slot < 0) {
        GamePanic("Out of textures (%s)", name);
    }
    if (!shared) {
        res = LoadTextureHeader(name, kind);
        if (!res) {
            DebugPrint("texture: missing texture %s", name);
            res = LoadTextureHeader("badtex.tex", kMmtUnknown);
        }
    } else {
        FixupTextureHeader(res, name, 0, kind);
    }
    if (!res) {
        return -1;
    }
    TexListEntry* t = &gTextureList[slot];
    t->shared = shared;
    t->refs = 1;
    t->uses = 0;
    t->key = key;
    // Keep mip 0 sizes of 16000 bytes or more only for unshared, ordinary textures
    if (!IsSpecialTextureName(name)) {
        SafeStrCopy(t->name, name, 32);
        s32 span = shared ? 0 : GetMip0Bytes(name);
        t->mip0Bytes = span;
        if (span < 16000) {
            t->mip0Bytes = 0;
        }
    } else {
        DebugPrint("texture: WARNING: extraction texture %s", name);
        const char* src = GetTextureExtractName(name);
        SafeStrCopy(t->name, src, 32);
        t->mip0Bytes = 0;
    }
    t->mip0 = 0;
    t->mip0Mem = 0;
    t->res = res;
    t->kind = kind;
    t->gx = CreateSceneTexture(res, name, 0, 0, kind);
    gBoundTexture = -2;
    return slot;
}

// Loads a texture by name and key with no header and kind unknown. A matching entry gains a reference.
s32 LoadTextureByName(const char* name, s32 key) { return LoadTextureFile(name, key, 0, kMmtUnknown); }

// Loads a texture with a supplied header and key zero. A non-null header bypasses reuse of an existing entry.
s32 LoadTextureResourceHeader(const char* name, TTHeader* res) { return LoadTextureFile(name, 0, res, kMmtUnknown); }

// Loads a texture with key zero and the surface type. An unnamed untextured base layer uses white.tex.
s32 LoadTextureKind(const char* name, s32 kind) { return LoadTextureFile(name, 0, 0, kind); }

// Drops one reference to texture id (-1 is ignored; panics if the entry has none). A shared entry goes through
// DropTextureRef; otherwise at 0 references with a header it unloads the mip0, releases the resource and GX texture.
void gxForgetTexture(s32 id) {
    if (id == -1) {
        return;
    }
    if (id >= 0 && id < 512 && gTextureList[id].refs <= 0) {
        GamePanic("gxForgetTexture: \"%s\" refcount = %d", gTextureList[id].name, gTextureList[id].refs);
    }
    TexListEntry* entry = &gTextureList[id];
    if (entry->shared) {
        DropTextureRef(id);
        return;
    }
    if (--entry->refs == 0 && entry->res) {
        UnloadTextureMip(id);
        ReleaseResource(entry->res);
        entry->res = 0;
        ReleaseTextureResources(entry->gx);
    }
}

// Drops one reference to texture id (-1 is ignored); at 0 references with a header, sets res to 0 without releasing
// the header, and releases the GX texture.
void DropTextureRef(s32 id) {
    if (id == -1) {
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    if (--entry->refs == 0 && entry->res) {
        entry->res = 0;
        ReleaseTextureResources(entry->gx);
    }
}

// Sets the remembered texture ID to -2 so the next bind of a valid texture cannot be skipped as a repeat.
void ClearBoundTexture(void) { gBoundTexture = -2; }

// Makes texture id the bound one, doing nothing if it already is; -1 binds gNullTexture instead. Counts a use and loads
// the entry's mip0 texture object when it has one, else its GX texture.
void BindTexture(s32 id) {
    if (id == gBoundTexture) {
        return;
    }
    gBoundTexture = id;
    if (id == -1) {
        BindTexture(gNullTexture);
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    entry->uses++;
    if (entry->mip0) {
        LoadTextureObject(entry->mip0, 0);
    } else {
        LoadTextureObject(entry->gx, 0);
    }
}

// Sets the stage's ground texture slot to zero for ID -1, otherwise to the texture's gx value.
void SetGroundLayerTexture(s32 id, int stage) {
    if (id == -1) {
        SetGroundTextureSlot(stage, 0);
    } else {
        SetGroundTextureSlot(stage, gTextureList[id].gx);
    }
}

// Reports whether the ID is in the 512-entry texture list and its slot has a positive reference count.
int IsTextureIdInUse(s32 id) {
    return id >= 0 && id < 512 && gTextureList[id].refs > 0;
}

// CompareTextureNodes gets the name of a referenced texture.
// The -1 sentinel has its own fallback name.
const char* GetTextureName(s32 id) {
    if (id == -1) {
        return "TEXTURE_NULL";
    }
    if (IsTextureIdInUse(id)) {
        return gTextureList[id].name;
    }
    return "(INVALID)";
}

// Copies the name with a 32-byte limit only for IDs in 0..511 with a positive reference count.
void SetTextureName(s32 id, const char* name) {
    if (IsTextureIdInUse(id)) {
        SafeStrCopy(gTextureList[id].name, name, 32);
    }
}

// Writes both resource priorities for texture IDs 0 through 511 with a positive reference count.
void SetTexturePriorities(s32 id, u8 priority, u8 priority2) {
    if (IsTextureIdInUse(id)) {
        gTextureList[id].res->prio = priority;
        gTextureList[id].res->prio2 = priority2;
    }
}

// Returns false for ID -1. Otherwise tests whether the texture resource's zhint differs from kBlendNone.
int HasTextureZHint(s32 id) {
    if (id == -1) {
        return 0;
    }
    u16* z = &gTextureList[id].res->zhint;
    return *z != kBlendNone;
}

// Returns 5 for texture ID -1. Otherwise reads the resource's primary priority directly for sorting.
int GetTexturePriority(s32 id) {
    if (id == -1) {
        return 5;
    }
    return gTextureList[id].res->prio;
}

// Returns 50 for texture ID -1. Otherwise reads the resource's secondary priority, used to break primary ties.
int GetTexturePriority2(s32 id) {
    if (id == -1) {
        return 50;
    }
    return gTextureList[id].res->prio2;
}

// Stripped from the DOL; only its strings remain.
void TexSummary(void) {
    DebugPrint("gxTextureSummary:");
    for (int i = 0; i < 512; i++) {
        if (gTextureList[i].refs) {
            DebugPrint("%16s : %4d", gTextureList[i].name, gTextureList[i].uses);
        }
    }
}

// Returns the first texture entry from index 1 on that has no references; panics when none is free.
TexListEntry* AllocTexListEntry(void) {
    int slot = -1;
    for (int i = 1; i < 512; i++) {
        if (gTextureList[i].refs == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        GamePanic("tex: Out of texture slots");
    }
    return &gTextureList[slot];
}

// Unused: the reconstructed screen grab would halt the game because this way of capturing a picture
// is unsupported.
void TexGrab(void) { GamePanic("gxGrabTexture not supported"); }

// Unused: the opaque screen grab would halt the game for a missing texture (ID -1). Otherwise the
// request would finish without copying any pixels.
void TexGrabOpaque(s32 id) {
    if (id == -1) {
        GamePanic("gxGrabOpaqueTexture: grabbing NULL texture");
    }
}

// Unused: the reconstructed texture copy would halt the game because this copying method is unsupported.
void TexCopy(void) { GamePanic("gxCopyTexture not supported"); }

// Reserve a texture to draw into, with one reference, one level at the requested size and alpha blending.
// Option 1 selects RGBA8 with opacity. Otherwise use RGB565 colour. Start with depth testing
// and writing enabled. Option 0x20 lets every depth pass and 0x40 prevents depth writes. Together
// they disable both, as for the six faces of the sky reflected in water.
// Ignore the third input and return the texture ID.
s32 CreateRenderTargetTexture(int w, int h, int unused, u32 flags) {
    const char* name = "rtarg";
    int z = kBlendAlpha;
    u8 zmode = 3;
    if (flags & 0x20) {
        zmode = 2;
    }
    if (flags & 0x40) {
        zmode &= ~2;
    }
    int fmt = (flags & 1) ? 3 : 2;
    TexListEntry* entry = AllocTexListEntry();
    memset(entry, 0, sizeof(TexListEntry));
    entry->refs = 1;
    entry->key = 0;
    entry->mip0Bytes = 0;
    entry->mip0 = 0;
    entry->mip0Mem = 0;
    entry->kind = kMmtUnknown;
    strcpy(entry->name, name);
    entry->res = CreateTextureHeader(w, h, 1, fmt, z, zmode);
    entry->gx = CreateSceneTexture(entry->res, "<rt>", 1, 0, entry->kind);
    return entry - gTextureList;
}

s32 gCurrentRenderTexture = -2;

// Releases gx resources, deletes res and clears res and refs without testing the reference count.
void DestroyTextureEntry(s32 id) {
    TexListEntry* entry = &gTextureList[id];
    ReleaseTextureResources(entry->gx);
    delete entry->res;
    entry->res = 0;
    entry->refs = 0;
}

// Passes the target's GX texture to an empty begin hook. SetRenderToTexture selects the render target separately.
void BeginRenderTarget(s32 id) { BeginTextureRenderTarget(gTextureList[id].gx); }

// In environment map mode 2, passes the target's GX texture to an empty end hook.
void EndRenderTarget(s32 id) { EndTextureRenderTarget(gTextureList[id].gx); }

// SetRenderToTexture binds the requested texture unless the ID is
// -1 or -2. Both sentinels copy the frame buffer and leave -2 current.
void SetRenderTexture(s32 id) {
    if (id != -1 && id != -2) {
        SetRenderTargetTexture(gTextureList[id].gx);
        gCurrentRenderTexture = id;
    } else {
        CopyEfbToRenderTarget();
        gCurrentRenderTexture = -2;
    }
}

// Allocates ("tt tex") a TTHeader with the given w, h, lods, format, zhint and zmode, and wrap 0, prio 5, prio2 50,
// texFlags 2, data 0 and alpha_ref 0.
TTHeader* CreateTextureHeader(int w, int h, u8 lods, u8 format, u16 zhint, u8 zmode) {
    TTHeader* header = new ("tt tex") TTHeader;
    header->w = w;
    header->h = h;
    header->lods = lods;
    header->format = format;
    header->zhint = zhint;
    header->wrap = 0;
    header->prio = 5;
    header->prio2 = 50;
    header->zmode = zmode;
    header->texFlags = 2;
    header->data = 0;
    header->alpha_ref = 0;
    return header;
}

// Fixes up the mip 0 header and creates a scene texture with the supplied handle and texture kind.
GXTex* LoadTextureMip0(void* res, UPtrInt data, s32 kind) {
    TTHeader* h = (TTHeader*)res;
    FixupTextureHeader(h, "mip0", 0, kind);
    return CreateSceneTexture(h, gMip0Name, 0, data, kind);
}

// Releases the top mip's GX resources on unload or when a queued discard comes due. Clears matching bindings.
void ReleaseTexResources(GXTex* gx) { ReleaseTextureResources(gx); }

// Empty in the shipped game, so every call to it does nothing.
void LogTextureEvent(const char* name, const char* what) {}

u8 gTextureCacheEnabled = 1;    // mip0 streaming on

// RankVisibleTexture uses the longer side of the texture as the
// basis for its size score.
s32 GetTextureMaxDimension(s32 id) {
    TTHeader* header = gTextureList[id].res;
    s32 w = header->w;
    s32 height = header->h;
    if (height > w) {
        return height;
    }
    return w;
}

// Reserve 1536000 bytes in Wii MEM2 for sharper pictures, requesting 128-byte alignment. Let a failed
// memory request give the cache a chance to make room. Allow two loads and ten pending releases, and
// track each of the 512 textures separately. Start at frame zero with the byte count and start time cleared.
inline TexCache::TexCache(void) {
    mip.mem = 0;
    mip.heap = 0;
    mip.unkC = 0;
    mip.unk10 = 0;
    mip.unk14 = 0;
    mip.size = 0x177000;
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    mip.mem = new ("mip0-memory") u8[0x177000];
    mip.heap = new ("mip0-allocator") SimpleHeap(mip.mem, 0x177000, 0x80);
    mip.heap->active = 0;
    heapRef = &mip;
    loadPool = new ("mip0-ic[]") MipLoad[2];
    freeLoads = loadPool;
    loads = 0;
    loadPool[0].next = &loadPool[1];
    loadPool[1].next = 0;
    discardPool = new ("og[]") MipDiscard[10];
    freeDiscards = discardPool;
    discards = 0;
    int i;
    for (i = 0; i < 9; i++) {
        discardPool[i].next = &discardPool[i + 1];
    }
    discardPool[i].next = 0;
    memset(&loadedBytes, 0, sizeof(loadedBytes) + sizeof(startTime));
    best = 0;
    memset(slots, 0, sizeof(slots));
    s32 n = 0;
    i = 0;
    while (n < 512) {
        slots[i].tex = n++;
        i++;
    }
    frame = 0;
}

// Allocates the global texture cache, including its mip heap and load and discard pools.
void InitTexCache(void) {
    gTextureCache = new ("texcache") TexCache;
}



// ReleaseTextureList destroys any texture cache and clears its pointer before deleting the list.
void DestroyTextureCache(void) {
    TexCache* cache = gTextureCache;
    if (cache) {
        cache->~TexCache();
        operator delete(cache);
    }
    gTextureCache = 0;
}

// If a load is cancelled or cannot get memory, detach the load from all the releases it was waiting
// for. Those releases still go ahead but can no longer start that read.
static inline void ForgetMipLoadInDiscards(TexCache* cache, MipLoad* load) {
    for (MipDiscard* discard = cache->discards; discard; discard = discard->next) {
        if (discard->load == load) {
            discard->load = 0;
        }
    }
}

// Finds the first pending mip load for texture id: clears it from the discard records, cancels its stream if still
// reading, releases the stream, GX texture and memory, and returns it to the free loads. Only one load is handled.
static inline void CancelMipLoad(TexCache* cache, s32 id) {
    for (MipLoad* load = cache->loads; load; load = load->next) {
        if (load->tex == id) {
            ForgetMipLoadInDiscards(cache, load);
            if (load->wait == -1) {
                load->res->Cancel();
            }
            DeleteAsyncResource(load->res);
            load->res = 0;
            drReleaseTexture(load->gx);
            load->gx = 0;
            cache->Heap()->Free(load->mem);
            load->mem = 0;
            move_node(&cache->freeLoads, &cache->loads, load);
            break;
        }
    }
}


// Drops texture id's mip0: a resident one (state 2) has its GX texture and memory released, a loading one (state 1)
// has its load cancelled; the slot's state ends at 0.
void UnloadTextureMip(s32 id) {
    TexCache* cache = gTextureCache;
    MipSlot* slot = &cache->slots[id];
    if (slot->state == 2) {
        TexListEntry* entry = &gTextureList[id];
        ReleaseTexResources(entry->mip0);
        entry->mip0 = 0;
        cache->Heap()->Free(entry->mip0Mem);
        entry->mip0Mem = 0;
        LogTextureEvent(entry->name, "quick-unload");
    } else if (slot->state == 1) {
        CancelMipLoad(cache, id);
    }
    slot->state = 0;
}

// Releases each discarded mip0 whose frame has come (at or before frame) and returns its record to the free list; a
// load waiting on it counts down, and when the last wait clears it starts reading the .tm0 into the load's memory.
void ProcessTextureDiscards(TexCache* cache, s32 frame) {
    MipLoad* load;
    MipDiscard* discard = cache->discards;
    while (discard) {
        if (discard->frame <= frame) {
            LogTextureEvent(discard->name, "DISCARDED");
            ReleaseTexResources(discard->gx);
            discard->gx = 0;
            move_node(&cache->freeDiscards, &cache->discards, discard);
            load = discard->load;
            if (load) {
                if (--load->wait == 0) {
                    load->wait = -1;
                    load->res->Load((u8*)load->mem, gTextureList[load->tex].mip0Bytes, 0);
                    LogTextureEvent(gTextureList[load->tex].name, "LOADING");
                }
                discard->load = 0;
            }
            discard = cache->discards;
        } else {
            discard = discard->next;
        }
    }
}

// Sets wait to -1 for polling, starts the mip 0 read into the load buffer and calls LogTextureEvent.
static inline void StartMip0Read(TexCache* cache, MipLoad* load) {
    load->wait = -1;
    load->res->Load((u8*)load->mem, gTextureList[load->tex].mip0Bytes, 0);
    LogTextureEvent(gTextureList[load->tex].name, "LOADING");
}

// Opens the ".tm0" stream for texture id's name into load, with the id and a new GX handle; panics if the stream is
// missing or its version is not 15; moves the load from the free list to the active loads.
static inline void OpenMip0Stream(TexCache* cache, MipLoad* load, s32 id) {
    char buf[32];
    u32 ver;
    load->res = ResourceGetStream(StripExtensionAndAddTm0(buf, 32, gTextureList[id].name), 'TEX ', &ver);
    load->tex = id;
    load->gx = LoadTextureHandle();
    if (!load->res) {
        GamePanic("tex: Can't load %s...how did tm0_bytes get set to nonzero?", buf);
    }
    if (ver != 15) {
        GamePanic("tex: bad tex version on %s (%d != %d)", buf, ver, 15);
    }
    move_node(&cache->loads, &cache->freeLoads, load);
}

// Queues texture id's mip0 for release at frame: takes a free discard record (ok is 0 when there is none), keeps the
// mip0 GX texture and the load that waits on it, moves it to the discard list, and frees the mip0 memory now.
static inline void DiscardMip(TexCache* cache, s32 id, s32 frame, MipLoad* load, int& ok) {
    ok = 0;
    MipDiscard* discard = cache->freeDiscards;
    if (discard) {
        TexListEntry* entry = &gTextureList[id];
        discard->gx = entry->mip0;
        discard->frame = frame;
        discard->load = load;
        discard->name = entry->name;
        move_node(&cache->discards, &cache->freeDiscards, discard);
        entry->mip0 = 0;
        cache->Heap()->Free(entry->mip0Mem);
        entry->mip0Mem = 0;
        ok = 1;
        LogTextureEvent(entry->name, "DISCARDING");
    }
}

// Returns 1 if DiscardMip queued the handle and freed the mip memory, or 0 if no discard slot was free.
static inline int QueueTextureMipDiscard(TexCache* cache, s32 id, s32 frame, MipLoad* load) {
    int ok;
    DiscardMip(cache, id, frame, load, ok);
    return ok;
}

// Slot a scores lower than b: a is wanted more, so b can be evicted for a.
static inline int ScoreLess(const MipSlot* a, const MipSlot* b) { return a->score < b->score; }

// Accept a load once memory, a graphics object and a file stream are reserved. Reading waits until
// the graphics objects for all pictures displaced by this load have been released. If both loads
// are busy, skip the request. If memory runs short, remove eligible sharper images in order until
// there is room or no more can be removed. Releases already scheduled still go ahead if the load fails.
// With no spare graphics object, try to remove just the first eligible image and decline this load.
// While ten releases are pending, this load cannot displace another image.
static inline int StartMipLoad(TexCache* cache, s32 id, MipSlot* victim) {
    int started = 0;
    MipLoad* load = cache->freeLoads;
    if (load) {
        if (HasFreeTextureSlot()) {
            TexListEntry* t = &gTextureList[id];
            load->wait = 0;
            for (;;) {
                load->mem = cache->Heap()->Alloc(t->mip0Bytes);
                if (load->mem || !victim) {
                    break;
                }
                if (!QueueTextureMipDiscard(cache, victim->tex, victim->frame + 2, load)) {
                    break;
                }
                victim->state = 0;
                victim = victim->next;
                load->wait++;
            }
            if (load->mem) {
                OpenMip0Stream(cache, load, id);
                if (load->wait == 0) {
                    StartMip0Read(cache, load);
                }
                started = 1;
            } else {
                ForgetMipLoadInDiscards(cache, load);
                load->wait = 0;
            }
        } else if (victim && gTextureList[victim->tex].mip0Mem) {
            if (QueueTextureMipDiscard(cache, victim->tex, victim->frame + 2, 0)) {
                victim->state = 0;
            }
        }
    }
    return started;
}

// If fewer than two loads are in progress, try the missing image with the lowest qualifying score.
// Keep loaded images with lower scores than the candidate. Images with equal or higher scores may
// give up their space, highest score first.
void StartBestMipLoad(TexCache* cache) {
    if (cache->best && cache->freeLoads) {
        MipSlot* slot;
        MipSlot** resident_link;
        for (resident_link = &cache->resident; (slot = *resident_link) != 0; resident_link = &slot->next) {
            if (ScoreLess(slot, cache->best)) {
                cache->cut = slot;
                *resident_link = 0;
                break;
            }
        }
        if (StartMipLoad(cache, cache->best->tex, cache->resident)) {
            cache->best->state = 1;
        }
    }
}

// Unused: would leave the texture cache's size unchanged and print nothing. Nothing asks for a larger cache.
void TexCacheInflate(s32 kilobytes) { DebugPrint("texcache: won't inflate cache to %dK", kilobytes); }

// Unused: would read a texture's blend setting, then stop the game without printing it. Nothing asks for
// this diagnostic.
void TexZHint(s32 id) {
    DebugPrint("the z hint is %x", gTextureList[id].res->zhint);
    GamePanic("texture.cpp");
}

// Check reads that have begun. For the first completed picture, install the sharper image using
// the reserved graphics object and the texture's stored material type. Keep the picture memory,
// close the stream and make room for another load. Count the bytes read, including sector padding,
// and mark the sharper image as loaded. Check from the start again until no further picture is ready.
void ProcessTextureLoadCompletion(TexCache* cache) {
    for (;;) {
        MipLoad* load;
        s32 done = -2;
        for (load = cache->loads; load; load = load->next) {
            if (load->wait == -1) {
                s32 n;
                TTHeader* header = (TTHeader*)load->res->Poll(&n);
                if (header) {
                    TexListEntry* entry = &gTextureList[load->tex];
                    entry->mip0Mem = load->mem;
                    entry->mip0 = LoadTextureMip0(header, (UPtrInt)load->gx, gTextureList[load->tex].kind);
                    load->gx = 0;
                    DeleteAsyncResource(load->res);
                    load->res = 0;
                    load->mem = 0;
                    move_node(&cache->freeLoads, &cache->loads, load);
                    LogTextureEvent(entry->name, "LOADED");
                    cache->loadedBytes += entry->mip0Bytes;
                    done = load->tex;
                    break;
                }
            }
        }
        if (done == -2) {
            break;
        }
        cache->slots[done].state = 2;
    }
}

// Sets the scale for estimating texture detail from the view width and the tangent of half the field of view.
void SetTextureSizeScale(int w, f32 tanHalfFov) { gTextureSizeScale = 2.0f * tanHalfFov / w; }

// Keeps the smallest pixel footprint seen this frame for texture id: scale * gTextureSizeScale * the larger of 1 and
// dist. Skips -1, a disabled texture cache and textures with no mip0 bytes.
void NoteTextureDrawSize(s32 id, f32 dist, f32 scale) {
    if (id == -1) {
        return;
    }
    TexListEntry* entry = &gTextureList[id];
    if (!gTextureCacheEnabled) {
        return;
    }
    if (!entry->mip0Bytes) {
        return;
    }
    f32 d = MaxF(1.0f, dist);
    f32 v = scale * (gTextureSizeScale * d);
    entry->pixelSize = MinF(entry->pixelSize, v);
}

// For IDs other than -1, calls NoteTextureDrawSize with distance 1 and scale 0.00001, then sets uses to 1000000.
void TouchTexture(s32 id) {
    if (id != -1) {
        NoteTextureDrawSize(id, 1.0f, 0.00001f);
        gTextureList[id].uses = 1000000;
    }
}

// Starts a frame for the texture cache: every entry gets pixelSize 1e12f and 0 uses, best, resident and cut are
// cleared, and every 256th call (the first included) stores startTime from GetMilliseconds.
void ResetTextureCacheStats(void) {
    static s32 frame;
    for (int i = 0; i < 512; i++) {
        gTextureList[i].pixelSize = 1e12f;
        gTextureList[i].uses = 0;
    }
    TexCache* cache = gTextureCache;
    cache->best = 0;
    cache->resident = 0;
    cache->cut = 0;
    if ((frame++ & 0xFF) == 0) {
        cache->startTime = GetMilliseconds();
    }
}

f32 gTextureSizeScale;     // size scale

// Controls top-mip caching. World drawing enables it for up to two views and turns it back on afterward.
void SetTextureCacheEnabled(int on) { gTextureCacheEnabled = on; }

// Unused mode 4 readout. Reports whether the texture cache is enabled for the LOD display.
int IsTextureCacheEnabled(void) { return gTextureCacheEnabled; }

// Returns zero only when the cache exists and has no free mip loads.
int HasFreeMipLoads(void) {
    TexCache* cache = gTextureCache;
    bool full = cache && !cache->freeLoads;
    if (full) {
        return 0;
    }
    return 1;
}


// A sharper image must be absent, with no load in progress and a score below 0.75, to compete for a
// load. The first candidate wins ties. List loaded images separately, highest score first.
static inline void Rank(TexCache* cache, MipSlot* slot, f32 score) {
    if (slot->state == 0 && score < 0.75f && (!cache->best || ScoreLess(slot, cache->best))) {
        cache->best = slot;
    }
    if (slot->state == 2) {
        MipSlot* resident_slot;
        MipSlot** resident_link = &cache->resident;
        while ((resident_slot = *resident_link) != 0) {
            if (ScoreLess(resident_slot, slot)) {
                break;
            }
            resident_link = &resident_slot->next;
        }
        slot->next = resident_slot;
        *resident_link = slot;
    }
}

// Rank textures with references and a sharper image available to stream. Choosing a texture for
// ordinary drawing counts as a use unless already selected. Asking for extra menu detail also counts.
// For a texture used this frame, multiply the sharper image's longest side (twice the base image's
// longest side) by the smallest pixel size estimate this frame, then subtract one. Lower scores get priority.
// Each estimate multiplies the surface scale by the view scale and the distance, taking distances
// below one as one. Without an estimate, the initial large value remains. Record the frame for a
// loaded sharper image used this frame. With no uses this frame, score the texture at four and
// leave its last recorded use unchanged.
static inline void RankVisibleTexture(int i) {
    TexListEntry* entry = &gTextureList[i];
    int stream = entry->mip0Bytes != 0;
    if (entry->refs > 0 && stream) {
        if (entry->uses > 0) {
            f32 dim = (f32)(GetTextureMaxDimension(i) * 2);
            TexCache* cache = gTextureCache;
            MipSlot* slot = &cache->slots[i];
            f32 score = dim * entry->pixelSize - 1.0f;
            slot->score = score;
            if (slot->state == 2) {
                slot->frame = cache->frame;
            }
            Rank(cache, slot, score);
        } else {
            TexCache* cache = gTextureCache;
            MipSlot* slot = &cache->slots[i];
            f32 score = 4.0f;
            slot->score = score;
            Rank(cache, slot, score);
        }
    }
}

// Unused: with caching off at the frame update, the game would try to remove the highest-scoring
// sharper image still loaded. Ten pending releases would prevent removal.
static inline void DiscardOneResident(TexCache* cache, int& ok) {
    for (MipSlot* slot = cache->resident; slot; slot = slot->next) {
        if (slot->state == 2) {
            DiscardMip(cache, slot->tex, slot->frame + 2, 0, ok);
            if (ok) {
                slot->state = 0;
            }
            break;
        }
    }
}

// Rank textures, install completed reads, try the best new load and release discarded pictures whose
// wait has expired. Advance the frame count and clear the current texture choice so the next selection
// checks for a sharper picture again. World drawing turns caching back on before this update.
// Unused: with caching off here, the game would try one extra removal after ranking and still perform
// the remaining steps.
void UpdateTextureCache(void) {
    for (int i = 0; i < 512; i++) {
        RankVisibleTexture(i);
    }
    if (!gTextureCacheEnabled) {
        TexCache* cache = gTextureCache;
        int ok = 0;
        DiscardOneResident(cache, ok);
    }
    TexCache* cache = gTextureCache;
    ProcessTextureLoadCompletion(cache);
    StartBestMipLoad(cache);
    ProcessTextureDiscards(cache, cache->frame);
    cache->frame++;
    gBoundTexture = -2;
}
