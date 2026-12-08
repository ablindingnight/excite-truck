// Textures (0x802CA0E4-0x802CCBC0, texture.cpp): the 512-slot texture table (reference-counted "TEX "
// tt_texture resources by name, render targets, the null and lightmap textures) and the mip0 texture
// cache that streams the full-resolution level of big textures (".tm0") into a 1.5M SimpleHeap by
// on-screen size, discarding the least useful ones a couple of frames later. Names are guesses apart
// from the strings.
#include "game/common.h"
#include "game/blendpair.h"
#include "game/asyncres.h"
#include "game/byteswap.h"
#include "game/strcopy.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

// A tt_texture header ("TEX " resource, version 15).
struct TTHeader {
    u16 w;        // offset 0x0
    u16 h;        // offset 0x2
    s8 fmt;       // offset 0x4
    u8 flags;     // offset 0x5 (0x80: fixed up)
    u8 wrapS;     // offset 0x6
    u8 wrapT;     // offset 0x7
    u8 prio;      // offset 0x8
    u8 prio2;     // offset 0x9
    u8 unkA;      // offset 0xA
    u8 mips;      // offset 0xB
    u16 zhint;    // offset 0xC
    u8 padE[6];
    u32 data;     // offset 0x14
};

// What the GX layer gets to build a texture object (0x34).
struct GXTexDesc {
    s32 format;   // offset 0x0
    s32 mode;     // offset 0x4
    s32 flags;    // offset 0x8
    s32 zhint;    // offset 0xC
    s32 wrapS;    // offset 0x10
    s32 wrapT;    // offset 0x14
    s32 mips;     // offset 0x18
    u8 unk1C;     // offset 0x1C
    s32 fmt;      // offset 0x20
    s32 w;        // offset 0x24
    s32 h;        // offset 0x28
    struct TexImage* data;  // offset 0x2C (relocated TTHeader::data)
    struct GXTex* user;     // offset 0x30
};

struct TexListEntry {
    s32 refs;         // offset 0x0
    char name[32];    // offset 0x4
    s32 key;          // offset 0x24
    void* gx;         // offset 0x28
    TTHeader* res;    // offset 0x2C
    u8 shared;        // offset 0x30 (resource supplied by the caller)
    s32 kind;         // offset 0x34
    f32 size;         // offset 0x38 (smallest on-screen size this frame)
    s32 mip0Bytes;    // offset 0x3C
    void* mip0;       // offset 0x40
    void* mip0Mem;    // offset 0x44
    s32 uses;         // offset 0x48
};

extern "C" {
void* memset(void* p, int c, u32 n);
u32 strlen(const char* s);
char* strcpy(char* d, const char* s);
char* strchr(const char* s, int c);
char* strrchr(const char* s, int c);
int strcasecmp(const char* a, const char* b);
void* fn_8012C370(const char* name, u32 type, u32* version, u32* size, u8* first, u8* swapped);
void fn_8012C4D8(void* res);
AsyncResource* ResourceGetStream(const char* name, u32 type, u32* version);
void fn_8012C958(AsyncResource* r);
void fn_801282EC(int a);
void fn_801282F4(void);
int fn_802C90E0(void);
void* fn_802D8DCC(const GXTexDesc* d, const char* name);
void* drCreateTexture(const GXTexDesc* d, const char* name);
void ReleaseTextureResources(void* gx);
int fn_802D9068(void);
void* LoadTextureHandle(void);
void fn_802D915C(void* gx);
void LoadTextureObject(void* gx, int map);
void ValidateLightmapTexture(void* gx);
void fn_802D93E8(void* gx);
void CopyTextureToBuffer(void);
void fn_802DB2C0(void* gx);
void fn_802DB2C4(void* gx);
void fn_802DBDE8(void* a, void* gx);
u32 fn_802E2C20(void);
void fn_802E30C8(const char* fmt, ...);
void fn_802E317C(const char* fmt, ...);
}

struct SimpleHeap;

struct HeapBlock {
    u32 magic;         // offset 0x0
    s32 size;          // offset 0x4
    HeapBlock* next;   // offset 0x8
    SimpleHeap* owner; // offset 0xC
};

struct SimpleHeap {
    SimpleHeap(void* mem, s32 n) {
        used = 0;
        align = 0x7F;
        HeapBlock* b = (HeapBlock*)mem;
        b->magic = 0xABCFEED0;
        b->next = 0;
        b->size = n - ((align + 0x10) & ~align);
        b->owner = this;
        free = b;
        strict = 1;
    }
    ~SimpleHeap(void) {
        if (used) {
            Dump("~SimpleHeap");
            fn_802E317C("SimpleHeap Destroyed with pending allocations");
        }
    }
    void* Alloc(s32 n);
    static void ReportAllocationFailure(s32 size) {
        fn_802E317C("SimpleHeap: out of memory for %d byte allocation.", size);
    }
    void Dump(const char* who) {
        fn_802E30C8("SimpleHeap dump: %s", who);
        fn_802E30C8("Allocated:");
        u32 total = 0;
        for (HeapBlock* b = used; b; b = b->next) {
            fn_802E30C8("\tuser ptr %8.8p: %d", b + 1, b->size);
            total += b->size;
        }
        fn_802E30C8("\t%dK total", total >> 10);
        u32 total2 = 0;
        fn_802E30C8("Free:");
        for (HeapBlock* b = free; b; b = b->next) {
            fn_802E30C8("\tuser ptr %8.8p: %d", b + 1, b->size);
            total2 += b->size;
        }
        fn_802E30C8("\t%dK total", total2 >> 10);
    }
    void UnlinkUsedBlock(HeapBlock* b) {
        HeapBlock* q;
        for (HeapBlock** pp = &used; (q = *pp) != 0; pp = &q->next) {
            if (q == b) {
                *pp = b->next;
                break;
            }
        }
    }
    HeapBlock** ReleaseBlock(void* p) {
        HeapBlock* b = (HeapBlock*)((u8*)p - (align + 1));
        UnlinkUsedBlock(b);
        b->next = free;
        free = b;
        return &free;
    }
    void CoalesceFreeBlocks(HeapBlock**& bp) {
        int merged;
        do {
            merged = 0;
            HeapBlock* m;
            HeapBlock* o;
            for (HeapBlock** pp = &free; (o = *pp) != 0; pp = &o->next) {
                m = *bp;
                int adj = 1;
                if ((1 + ((u8*)m + align) + m->size) != (u8*)o &&
                    (1 + ((u8*)o + align) + o->size) != (u8*)m) {
                    adj = 0;
                }
                if (adj) {
                    HeapBlock** first = bp;
                    if ((1 + ((u8*)o + align) + o->size) == (u8*)m) {
                        first = pp;
                        pp = bp;
                    }
                    (*first)->size += (*pp)->size + ((align + 0x10) & ~align);
                    *pp = (*pp)->next;
                    bp = first;
                    merged = 1;
                    break;
                }
            }
        } while (merged);
    }
    void Free(void* p) {
        HeapBlock** bp = ReleaseBlock(p);
        CoalesceFreeBlocks(bp);
    }

    u8 strict;         // offset 0x0
    s32 align;         // offset 0x4
    HeapBlock* free;   // offset 0x8
    HeapBlock* used;   // offset 0xC
};

namespace {

// A streaming load of one mip0 (0x18).
struct MipLoad {
    AsyncResource* res; // offset 0x0
    s32 tex;            // offset 0x4
    void* mem;          // offset 0x8
    void* gx;           // offset 0xC
    s32 wait;           // offset 0x10 (-1 loading, else discards still pending)
    MipLoad* next;      // offset 0x14
};

// A mip0 discarded but kept until the GPU is done with it (0x14).
struct MipDiscard {
    const char* name;   // offset 0x0
    void* gx;           // offset 0x4
    s32 frame;          // offset 0x8
    MipLoad* load;      // offset 0xC
    MipDiscard* next;   // offset 0x10
};

struct MipSlot {
    void Init(s32 i) { tex = i; }
    s32 tex;         // offset 0x0
    s32 state;       // offset 0x4 (0 none, 1 loading, 2 resident)
    f32 score;       // offset 0x8
    s32 frame;       // offset 0xC
    MipSlot* next;   // offset 0x10
};

struct MipHeap {
    void* mem;          // offset 0x0
    SimpleHeap* heap;   // offset 0x4
    s32 size;           // offset 0x8
    s32 unkC;           // offset 0xC
    s32 unk10;          // offset 0x10
    s32 unk14;          // offset 0x14
};

struct TexCache {
    TexCache(void);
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

    MipLoad* loads;          // offset 0x0
    MipLoad* freeLoads;      // offset 0x4
    MipLoad* loadPool;       // offset 0x8
    MipDiscard* discards;    // offset 0xC
    MipDiscard* freeDiscards; // offset 0x10
    MipDiscard* discardPool; // offset 0x14
    s32 loadedBytes;         // offset 0x18
    u32 startTime;           // offset 0x1C
    MipHeap mip;             // offset 0x20
    MipHeap* heapRef;        // offset 0x38
    MipSlot slots[512];      // offset 0x3C
    MipSlot* resident;       // offset 0x283C
    MipSlot* cut;            // offset 0x2840
    MipSlot* best;           // offset 0x2844
    s32 frame;               // offset 0x2848
};


}  // namespace


ModuleTag lbl_8055FCA0;
static const u16 lbl_8055FCA8 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055FCAA = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055FCAC = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
TexListEntry* lbl_8055FCB0;
s32 lbl_8055FCB4;     // null texture
s32 lbl_8055FCB8;     // bound texture
TexCache* lbl_8055FCBC;
extern "C" f32 lbl_8055FCC0;

const char* lbl_8055D038 = "null.tex";
s32 lbl_8055D03C = -1;  // lightmap

extern "C" {

void fn_802CB424(void);
void DestroyTextureCache(void);
void UnloadTextureMip(s32 id);
s32 fn_802CAC28(const char* name, s32 key);
void gxForgetTexture(s32 id);
void fn_802CAD28(s32 id);
TexListEntry* fn_802CB018(void);
TTHeader* CreateTextureHeader(u16 w, u16 h, u8 a, u8 b, u16 c, u8 d);
void fn_802CB3F4(void* gx);
void fn_802CB3F8(const char* name, const char* what);
void fn_802CBB9C(MipLoad** to, MipLoad** from, MipLoad* l);
void UnlinkMipLoadNode(MipLoad** list, MipLoad* l);
void fn_802CBD30(MipDiscard** to, MipDiscard** from, MipDiscard* d);
void UnlinkMipDiscardNode(MipDiscard** list, MipDiscard* d);
void fn_802CBFA0(TexCache* c, MipLoad* l);
void LoadTextureMipmap(TexCache* c, MipLoad* l);
void LoadTextureResource(TexCache* c, MipLoad* l, s32 id);
static int fn_802CC10C(TexCache* c, s32 id, s32 frame, MipLoad* l);
SimpleHeap* fn_802CC404(TexCache* c);

// Stripped from the DOL; only their strings remain.
int TexBitsPerTexel(int fmt) {
    fn_802E317C("texture: get_bits_per_texel: unknown tex type %d", fmt);
    return 0;
}

void InitializeTextureList(void) {
    lbl_8055FCB0 = new ("texlist") TexListEntry[512];
    fn_802CB424();
    for (int i = 0; i < 512; i++) {
        memset(&lbl_8055FCB0[i], 0, sizeof(TexListEntry));
    }
    lbl_8055FCB8 = -2;
    lbl_8055FCB4 = fn_802CAC28(lbl_8055D038, 0);
    if (lbl_8055FCB4 == -1) {
        fn_802E317C("texture: could not load %s!!", lbl_8055D038);
    }
    lbl_8055D03C = fn_802CAC28("gclmap.tex", 0);
    if (lbl_8055D03C != -1) {
        fn_802E30C8("texture: loaded lightmap");
        ValidateLightmapTexture(lbl_8055FCB0[lbl_8055D03C].gx);
    } else {
        fn_802E30C8("texture: can't load lightmap (pre-genesis)");
    }
}

void ReleaseTextureCache(void) {
    if (lbl_8055D03C != -1) {
        gxForgetTexture(lbl_8055D03C);
        lbl_8055D03C = -1;
    }
    gxForgetTexture(lbl_8055FCB4);
    lbl_8055FCB4 = -1;
    for (int i = 0; i < 512; i++) {
        if (lbl_8055FCB0[i].refs) {
            fn_802E317C("gxTexture: texture %d (%s) still in use", i, lbl_8055FCB0[i].name);
        }
    }
    DestroyTextureCache();
    delete[] lbl_8055FCB0;
    lbl_8055FCB0 = 0;
}

void* fn_802CA294(s32 id) { return lbl_8055FCB0[id].gx; }

// name.ext -> name.tm0
char* StripExtensionAndAddTm0(char* dst, int n, const char* name) {
    SafeStrCopy(dst, name, n);
    char* dot = strrchr(dst, '.');
    *dot = 0;
    const char* ext = ".tm0";
    char* p = dst;
    while (*p) {
        n--;
        p++;
    }
    if (n > 0) {
        SafeStrCopy(p, ext, n);
    }
    return dst;
}

char lbl_8055D050[] = "mip-0";
const char* lbl_8055D058 = lbl_8055D050;

s32 LoadTextureSpan(const char* name) {
    char buf[32];
    u32 ver;
    s32 span = 0;
    StripExtensionAndAddTm0(buf, 32, name);
    AsyncResource* r = ResourceGetStream(buf, 'TEX ', &ver);
    if (r) {
        span = r->Span();
        fn_8012C958(r);
    }
    return span;
}

void InitializeTextureDescriptor(GXTexDesc* d, const TTHeader* h, s32 mode, u32 data, s32 user) {
    memset(d, 0, sizeof(GXTexDesc));
    d->flags = h->mips & 1;
    d->format = h->flags & 0x7F;
    d->wrapT = h->wrapT;
    d->wrapS = h->wrapS;
    d->zhint = h->zhint;
    d->mips = h->mips;
    d->unk1C = h->unkA;
    d->mode = mode;
    d->fmt = h->fmt;
    d->w = h->w;
    d->h = h->h;
    d->data = (struct TexImage*)h->data;
    d->user = (struct GXTex*)data;
    if (user == 2) {
        d->flags |= 1;
    } else if (user == 6) {
        d->flags |= 2;
    } else if (user == 5) {
        d->flags |= 4;
    }
}

void* CreateSceneTexture(const TTHeader* h, const char* name, int rt, u32 data, s32 kind) {
    GXTexDesc d;
    if (!fn_802C90E0() && name != lbl_8055D058) {
        fn_802E30C8("texture: create %s in scene", name);
    }
    InitializeTextureDescriptor(&d, h, rt == 1 ? 3 : 1, data, kind);
    return drCreateTexture(&d, name);
}

void fn_802CA57C(TTHeader* h, const char* name, u32 data, s32 kind) {
    if (!(h->flags & 0x80)) {
        GXTexDesc d;
        SwapWord(&h->data);
        SwapHalf(&h->w);
        SwapHalf(&h->h);
        SwapHalf(&h->zhint);
        h->data = (u32)((u8*)h + h->data);  // offset -> pointer
        InitializeTextureDescriptor(&d, h, 0, data, kind);
        fn_802D8DCC(&d, name);
        h->flags |= 0x80;
    }
}

TTHeader* LoadTextureHeader(const char* name, s32 kind) {
    u32 ver;
    u32 size;
    u8 first = 0;
    u8 swapped = 0;
    TTHeader* h = (TTHeader*)fn_8012C370(name, 'TEX ', &ver, &size, &first, &swapped);
    if (h) {
        if ((u32)h & 0x7F) {
            fn_802E317C("tt_texture(%s) misaligned (0x%x)", name, h);
        }
        if (ver != 15) {
            fn_802E317C("tt_texture(%s) bad version (%d)", name, ver);
        }
        if (swapped) {
            fn_802CA57C(h, name, 0, kind);
        }
    }
    return h;
}

const char* GetMaterialTypeName(u32 type) {
    switch (type) {
    case 0:
        return "MMT_BASELAYER";
    case 2:
        return "MMT_BASELAYER_WITH_SIMPLE_SPECULAR";
    case 3:
        return "MMT_CHROME";
    case 4:
        return "MMT_ENVLAYER";
    case 5:
        return "MMT_DECAL_LAYER";
    case 6:
        return "MMT_DECAL_ENVLAYER";
    case 7:
        return "MMT_ZWRITE";
    case 8:
        return "MMT_GLASS";
    case 9:
        return "MMT_GLASS_ENVLAYER";
    case 10:
        return "MMT_GLASS_DECAL";
    case 11:
        return "MMT_GLASS_DECAL_ENVLAYER";
    case 12:
        return "MMT_DIRT_LAYER";
    case 13:
        return "MMT_INVALID";
    case 1:
        return "MMT_UNTEXTURED_BASELAYER";
    case 14:
        return "MMT_UNKNOWN";
    }
    return "<unknown>";
}

int fn_802CA7D4(const char* name, s32 kind, s32 cur) { return 1; }

int fn_802CA7DC(const char* name) { return *name == '*'; }

int fn_802CA7F4(const char* name) { return strchr(name, '/') != 0; }

const char* fn_802CA824(const char* name) {
    if (fn_802CA7DC(name)) {
        const char* p = strchr(name, '/');
        if (!p) {
            fn_802E317C("texture: bad extraction name %s", name);
        }
        return p + 1;
    }
    return name;
}

s32 LoadTextureFile(const char* name, s32 key, TTHeader* res, s32 kind) {
    if (strlen(name) >= 16 && !fn_802CA7DC(name) && !fn_802CA7F4(name)) {
        fn_802E317C("texture: \"%s\" is too long (%d >= %d)", name, strlen(name), 16);
    }
    if (strlen(name) >= 32) {
        fn_802E317C("texture: \"%s\" is really too long (%d >= %d)", name, strlen(name), 32);
    }
    if (*name == 0 && kind == 1) {
        name = "white.tex";
    }
    bool shared = res != 0;
    if (*name == 0 || *name == '.' || *name == '#') {
        return -1;
    }
    int slot = -1;
    int i;
    for (i = 0; i < 512; i++) {
        TexListEntry* t = &lbl_8055FCB0[i];
        if (t->refs > 0) {
            if (strcasecmp(t->name, fn_802CA824(name)) == 0 && t->key == key && !shared) {
                if (!fn_802CA7D4(name, kind, lbl_8055FCB0[i].kind)) {
                    fn_802E30C8("texture: disabling caching on %s", name);
                    lbl_8055FCB0[i].mip0Bytes = 0;
                    lbl_8055FCB0[i].kind = 14;
                }
                t->refs++;
                return i;
            }
        } else if (slot < 0) {
            slot = i;
        }
    }
    if (slot < 0) {
        fn_802E317C("Out of textures (%s)", name);
    }
    if (!shared) {
        res = LoadTextureHeader(name, kind);
        if (!res) {
            fn_802E30C8("texture: missing texture %s", name);
            res = LoadTextureHeader("badtex.tex", 14);
        }
    } else {
        fn_802CA57C(res, name, 0, kind);
    }
    if (!res) {
        return -1;
    }
    TexListEntry* t = &lbl_8055FCB0[slot];
    t->shared = shared;
    t->refs = 1;
    t->uses = 0;
    t->key = key;
    if (!fn_802CA7DC(name)) {
        SafeStrCopy(t->name, name, 32);
        s32 span = shared ? 0 : LoadTextureSpan(name);
        t->mip0Bytes = span;
        if (span < 16000) {
            t->mip0Bytes = 0;
        }
    } else {
        fn_802E30C8("texture: WARNING: extraction texture %s", name);
        const char* src = fn_802CA824(name);
        SafeStrCopy(t->name, src, 32);
        t->mip0Bytes = 0;
    }
    t->mip0 = 0;
    t->mip0Mem = 0;
    t->res = res;
    t->kind = kind;
    t->gx = CreateSceneTexture(res, name, 0, 0, kind);
    lbl_8055FCB8 = -2;
    return slot;
}

s32 fn_802CAC28(const char* name, s32 key) { return LoadTextureFile(name, key, 0, 14); }

s32 LoadTextureResourceHeader(const char* name, TTHeader* res) { return LoadTextureFile(name, 0, res, 14); }

s32 fn_802CAC44(const char* name, s32 kind) { return LoadTextureFile(name, 0, 0, kind); }

void gxForgetTexture(s32 id) {
    if (id == -1) {
        return;
    }
    if (id >= 0 && id < 512 && lbl_8055FCB0[id].refs <= 0) {
        fn_802E317C("gxForgetTexture: \"%s\" refcount = %d", lbl_8055FCB0[id].name, lbl_8055FCB0[id].refs);
    }
    TexListEntry* t = &lbl_8055FCB0[id];
    if (t->shared) {
        fn_802CAD28(id);
        return;
    }
    if (--t->refs == 0 && t->res) {
        UnloadTextureMip(id);
        fn_8012C4D8(t->res);
        t->res = 0;
        ReleaseTextureResources(t->gx);
    }
}

void fn_802CAD28(s32 id) {
    if (id == -1) {
        return;
    }
    TexListEntry* t = &lbl_8055FCB0[id];
    if (--t->refs == 0 && t->res) {
        t->res = 0;
        ReleaseTextureResources(t->gx);
    }
}

void fn_802CAD68(void) { lbl_8055FCB8 = -2; }

void fn_802CAD74(s32 id) {
    if (id == lbl_8055FCB8) {
        return;
    }
    lbl_8055FCB8 = id;
    if (id == -1) {
        fn_802CAD74(lbl_8055FCB4);
        return;
    }
    TexListEntry* t = &lbl_8055FCB0[id];
    t->uses++;
    if (t->mip0) {
        LoadTextureObject(t->mip0, 0);
    } else {
        LoadTextureObject(t->gx, 0);
    }
}

void fn_802CADD0(s32 id, void* a) {
    if (id == -1) {
        fn_802DBDE8(a, 0);
    } else {
        fn_802DBDE8(a, lbl_8055FCB0[id].gx);
    }
}

int fn_802CAE00(s32 id) {
    int ok = 0;
    if (id >= 0 && id < 512 && lbl_8055FCB0[id].refs > 0) {
        ok = 1;
    }
    return ok;
}

const char* GetTextureName(s32 id) {
    if (id == -1) {
        return "TEXTURE_NULL";
    }
    if (fn_802CAE00(id)) {
        return lbl_8055FCB0[id].name;
    }
    return "(INVALID)";
}

void SetTextureName(s32 id, const char* name) {
    if (fn_802CAE00(id)) {
        SafeStrCopy(lbl_8055FCB0[id].name, name, 32);
    }
}

void fn_802CAF1C(s32 id, u8 a, u8 b) {
    if (fn_802CAE00(id)) {
        lbl_8055FCB0[id].res->prio = a;
        lbl_8055FCB0[id].res->prio2 = b;
    }
}

int fn_802CAF8C(s32 id) {
    if (id == -1) {
        return 0;
    }
    u16* z = &lbl_8055FCB0[id].res->zhint;
    return *z != lbl_8055FCA8;
}

int GetTexturePriority(s32 id) {
    if (id == -1) {
        return 5;
    }
    return lbl_8055FCB0[id].res->prio;
}

int fn_802CAFF0(s32 id) {
    if (id == -1) {
        return 50;
    }
    return lbl_8055FCB0[id].res->prio2;
}

void TexSummary(void) {
    fn_802E30C8("gxTextureSummary:");
    for (int i = 0; i < 512; i++) {
        if (lbl_8055FCB0[i].refs) {
            fn_802E30C8("%16s : %4d", lbl_8055FCB0[i].name, lbl_8055FCB0[i].uses);
        }
    }
}

TexListEntry* fn_802CB018(void) {
    int slot = -1;
    for (int i = 1; i < 512; i++) {
        if (lbl_8055FCB0[i].refs == 0) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        fn_802E317C("tex: Out of texture slots");
    }
    return &lbl_8055FCB0[slot];
}

void TexGrab(void) { fn_802E317C("gxGrabTexture not supported"); }

void TexGrabOpaque(s32 id) {
    if (id == -1) {
        fn_802E317C("gxGrabOpaqueTexture: grabbing NULL texture");
    }
}

void TexCopy(void) { fn_802E317C("gxCopyTexture not supported"); }

s32 fn_802CB128(u16 w, u16 h, int unused, u32 flags) {
    const char* name = "rtarg";
    int z = lbl_8055FCAA;
    u8 wrap = 3;
    if (flags & 0x20) {
        wrap = 2;
    }
    if (flags & 0x40) {
        wrap &= ~2;
    }
    int fmt = (flags & 1) ? 3 : 2;
    TexListEntry* t = fn_802CB018();
    memset(t, 0, sizeof(TexListEntry));
    t->refs = 1;
    t->key = 0;
    t->mip0Bytes = 0;
    t->mip0 = 0;
    t->mip0Mem = 0;
    t->kind = 14;
    strcpy(t->name, name);
    t->res = CreateTextureHeader(w, h, 1, fmt, z, wrap);
    t->gx = CreateSceneTexture(t->res, "<rt>", 1, 0, t->kind);
    return t - lbl_8055FCB0;
}

s32 lbl_8055D06C = -2;

void fn_802CB228(s32 id) {
    TexListEntry* t = &lbl_8055FCB0[id];
    ReleaseTextureResources(t->gx);
    delete t->res;
    t->res = 0;
    t->refs = 0;
}

void fn_802CB274(s32 id) { fn_802DB2C0(lbl_8055FCB0[id].gx); }

void fn_802CB288(s32 id) { fn_802DB2C4(lbl_8055FCB0[id].gx); }

void fn_802CB29C(s32 id) {
    if (id != -1 && id != -2) {
        fn_802D93E8(lbl_8055FCB0[id].gx);
        lbl_8055D06C = id;
    } else {
        CopyTextureToBuffer();
        lbl_8055D06C = -2;
    }
}

TTHeader* CreateTextureHeader(u16 w, u16 h, u8 fmt, u8 flags, u16 zhint, u8 wrapT) {
    TTHeader* t = new ("tt tex") TTHeader;
    t->w = w;
    t->h = h;
    t->fmt = fmt;
    t->flags = flags;
    t->zhint = zhint;
    t->wrapS = 0;
    t->prio = 5;
    t->prio2 = 50;
    t->wrapT = wrapT;
    t->mips = 2;
    t->data = 0;
    t->unkA = 0;
    return t;
}

void* LoadTextureMip0(void* res, u32 data, s32 kind) {
    TTHeader* h = (TTHeader*)res;
    fn_802CA57C(h, "mip0", 0, kind);
    return CreateSceneTexture(h, lbl_8055D058, 0, data, kind);
}

void fn_802CB3F4(void* gx) { ReleaseTextureResources(gx); }

void fn_802CB3F8(const char* name, const char* what) {}

u8 lbl_8055D07D = 1;    // mip0 streaming on

s32 GetTextureMaxDimension(s32 id) {
    TTHeader* h = lbl_8055FCB0[id].res;
    s32 w = h->w;
    s32 hh = h->h;
    if (hh > w) {
        return hh;
    }
    return w;
}

}  // extern "C"

inline TexCache::TexCache(void) {
    mip.mem = 0;
    mip.heap = 0;
    mip.unkC = 0;
    mip.unk10 = 0;
    mip.unk14 = 0;
    mip.size = 0x177000;
    fn_801282EC(0x80);
    fn_801282F4();
    mip.mem = new ("mip0-memory") u8[0x177000];
    mip.heap = new ("mip0-allocator") SimpleHeap(mip.mem, 0x177000);
    mip.heap->strict = 0;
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
    memset(&loadedBytes, 0, 8);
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

extern "C" {

void fn_802CB424(void) {
    lbl_8055FCBC = new ("texcache") TexCache;
}



void DestroyTextureCache(void) {
    TexCache* c = lbl_8055FCBC;
    if (c) {
        c->~TexCache();
        operator delete(c);
    }
    lbl_8055FCBC = 0;
}

/* Helper name unproven: drops the pending loads of one texture; the boundary is needed (in place -0.66) */
static inline void CancelMipLoads(TexCache* c, s32 id, HeapBlock**& cursor) {
    for (MipLoad* l = c->loads; l; l = l->next) {
        if (l->tex == id) {
            for (MipDiscard* d = c->discards; d; d = d->next) {
                if (d->load == l) {
                    d->load = 0;
                }
            }
            if (l->wait == -1) {
                l->res->Cancel();
            }
            fn_8012C958(l->res);
            l->res = 0;
            fn_802D915C(l->gx);
            l->gx = 0;
            SimpleHeap* heap = c->heapRef->heap;
            cursor = c->heapRef->heap->ReleaseBlock(l->mem);
            heap->CoalesceFreeBlocks(cursor);
            l->mem = 0;
            fn_802CBB9C(&c->freeLoads, &c->loads, l);
            break;
        }
    }
}

static inline SimpleHeap* TextureHeap(TexCache* c) { return c->heapRef->heap; }

void UnloadTextureMip(s32 id) {
    HeapBlock** cursor;
    TexCache* c = lbl_8055FCBC;
    MipSlot* s = &c->slots[id];
    if (s->state == 2) {
        TexListEntry* t = &lbl_8055FCB0[id];
        fn_802CB3F4(t->mip0);
        t->mip0 = 0;
        SimpleHeap* heap = TextureHeap(c);
        cursor = heap->ReleaseBlock(t->mip0Mem);
        heap->CoalesceFreeBlocks(cursor);
        t->mip0Mem = 0;
        fn_802CB3F8(t->name, "quick-unload");
    } else if (s->state == 1) {
        CancelMipLoads(c, id, cursor);
    }
    s->state = 0;
}

void fn_802CBB9C(MipLoad** to, MipLoad** from, MipLoad* l) {
    UnlinkMipLoadNode(from, l);
    l->next = *to;
    *to = l;
}

void UnlinkMipLoadNode(MipLoad** list, MipLoad* l) {
    int found = 0;
    MipLoad* p;
    while ((p = *list) != 0) {
        if (p == l) {
            *list = l->next;
            l->next = 0;
            found = 1;
            break;
        }
        list = &p->next;
    }
    if (!found) {
        fn_802E317C("tex:unlink_node: can't find node!");
    }
}

void ProcessTextureDiscards(TexCache* c, s32 frame) {
    MipLoad* l;
    MipDiscard* d = c->discards;
    while (d) {
        if (d->frame <= frame) {
            fn_802CB3F8(d->name, "DISCARDED");
            fn_802CB3F4(d->gx);
            d->gx = 0;
            fn_802CBD30(&c->freeDiscards, &c->discards, d);
            l = d->load;
            if (l) {
                if (--l->wait == 0) {
                    l->wait = -1;
                    l->res->Load((u8*)l->mem, lbl_8055FCB0[l->tex].mip0Bytes, 0);
                    fn_802CB3F8(lbl_8055FCB0[l->tex].name, "LOADING");
                }
                d->load = 0;
            }
            d = c->discards;
        } else {
            d = d->next;
        }
    }
}

void fn_802CBD30(MipDiscard** to, MipDiscard** from, MipDiscard* d) {
    UnlinkMipDiscardNode(from, d);
    d->next = *to;
    *to = d;
}

void UnlinkMipDiscardNode(MipDiscard** list, MipDiscard* d) {
    int found = 0;
    MipDiscard* p;
    while ((p = *list) != 0) {
        if (p == d) {
            *list = d->next;
            d->next = 0;
            found = 1;
            break;
        }
        list = &p->next;
    }
    if (!found) {
        fn_802E317C("tex:unlink_node: can't find node!");
    }
}

// Starts loading the best candidate mip0, evicting resident ones that score worse if needed.
// Slot a scores lower than b (so a can be evicted for b).
static inline int Below(MipSlot* a, MipSlot* b) { return a->score < b->score; }

void fn_802CBDD0(TexCache* c) {
    if (c->best && c->freeLoads) {
        MipSlot* s;
        MipSlot** pp;
        for (pp = &c->resident; (s = *pp) != 0; pp = &s->next) {
            if (Below(s, c->best)) {
                c->cut = s;
                *pp = 0;
                break;
            }
        }
        s32 id = c->best->tex;
        int started = 0;
        MipSlot* victim = c->resident;
        TexListEntry* t;
        MipLoad* l = c->freeLoads;
        if (l) {
            if (fn_802D9068()) {
                t = &lbl_8055FCB0[id];
                l->wait = 0;
                for (;;) {
                    l->mem = fn_802CC404(c)->Alloc(t->mip0Bytes);
                    if (l->mem || !victim) {
                        break;
                    }
                    if (!fn_802CC10C(c, victim->tex, victim->frame + 2, l)) {
                        break;
                    }
                    victim->state = 0;
                    victim = victim->next;
                    l->wait++;
                }
                if (l->mem) {
                    LoadTextureResource(c, l, id);
                    if (l->wait == 0) {
                        LoadTextureMipmap(c, l);
                    }
                    started = 1;
                } else {
                    fn_802CBFA0(c, l);
                    l->wait = 0;
                }
            } else if (victim && lbl_8055FCB0[victim->tex].mip0Mem) {
                if (fn_802CC10C(c, victim->tex, victim->frame + 2, 0)) {
                    victim->state = 0;
                }
            }
        }
        if (started) {
            c->best->state = 1;
        }
    }
}

void fn_802CBFA0(TexCache* c, MipLoad* l) {
    for (MipDiscard* d = c->discards; d; d = d->next) {
        if (d->load == l) {
            d->load = 0;
        }
    }
}

void LoadTextureMipmap(TexCache* c, MipLoad* l) {
    l->wait = -1;
    l->res->Load((u8*)l->mem, lbl_8055FCB0[l->tex].mip0Bytes, 0);
    fn_802CB3F8(lbl_8055FCB0[l->tex].name, "LOADING");
}

void LoadTextureResource(TexCache* c, MipLoad* l, s32 id) {
    char buf[32];
    u32 ver;
    l->res = ResourceGetStream(StripExtensionAndAddTm0(buf, 32, lbl_8055FCB0[id].name), 'TEX ', &ver);
    l->tex = id;
    l->gx = LoadTextureHandle();
    if (!l->res) {
        fn_802E317C("tex: Can't load %s...how did tm0_bytes get set to nonzero?", buf);
    }
    if (ver != 15) {
        fn_802E317C("tex: bad tex version on %s (%d != %d)", buf, ver, 15);
    }
    fn_802CBB9C(&c->loads, &c->freeLoads, l);
}

static inline void DiscardMip(TexCache* c, s32 id, s32 frame, MipLoad* l, HeapBlock**& cursor, int& ok) {
    ok = 0;
    MipDiscard* d = c->freeDiscards;
    if (d) {
        TexListEntry* t = &lbl_8055FCB0[id];
        d->gx = t->mip0;
        d->frame = frame;
        d->load = l;
        d->name = t->name;
        fn_802CBD30(&c->discards, &c->freeDiscards, d);
        t->mip0 = 0;
        SimpleHeap* heap = TextureHeap(c);
        cursor = heap->ReleaseBlock(t->mip0Mem);
        heap->CoalesceFreeBlocks(cursor);
        t->mip0Mem = 0;
        ok = 1;
        fn_802CB3F8(t->name, "DISCARDING");
    }
}

static inline int fn_802CC10C(TexCache* c, s32 id, s32 frame, MipLoad* l) {
    HeapBlock** cursor;
    int ok;
    DiscardMip(c, id, frame, l, cursor, ok);
    return ok;
}


void TexCacheInflate(s32 k) { fn_802E30C8("texcache: won't inflate cache to %dK", k); }

void TexZHint(s32 id) {
    fn_802E30C8("the z hint is %x", lbl_8055FCB0[id].res->zhint);
    fn_802E317C("texture.cpp");
}

}  // extern "C"

inline void* SimpleHeap::Alloc(s32 size) {
    s32 mask;
    s32 bestSize;
    HeapBlock** l;
    s32 spacing;
    spacing = align;
    mask = ~spacing;
    s32 n = (size + spacing) & mask;
    void* res;
    HeapBlock* split;
    HeapBlock** best;
    HeapBlock* s;
    s32 rest;
    res = 0;
    best = 0;
    bestSize = 0x7FFFFFFF;
    for (l = &free; *l; l = &(*l)->next) {
        HeapBlock* b = *l;
        if (b->size >= n && bestSize > b->size) {
            best = l;
            bestSize = b->size;
        }
    }
    if (best) {
        HeapBlock* b = *best;
        split = 0;
        HeapBlock* next = b->next;
        rest = b->size - n;
        s32 hdr = mask & (spacing + 0x10);
        if (rest > hdr + 0x20) {
            s = (HeapBlock*)((u8*)b + spacing + (n + 1));
            s->magic = 0xABCFEED0;
            s->next = 0;
            s->size = rest - ((align + 0x10) & ~align);
            s->owner = this;
            b->size = n;
            split = s;
        }
        if (split) {
            split->next = next;
            *best = split;
        } else {
            *best = next;
        }
        b->next = used;
        used = b;
        res = (u8*)b + align + 1;
    }
    if (!res && strict) {
        ReportAllocationFailure(n);
    }
    return res;
}

extern "C" {

SimpleHeap* fn_802CC404(TexCache* c) { return c->heapRef->heap; }

void ProcessTextureLoadCompletion(TexCache* c) {
    for (;;) {
        MipLoad* l;
        s32 done = -2;
        for (l = c->loads; l; l = l->next) {
            if (l->wait == -1) {
                s32 n;
                TTHeader* h = (TTHeader*)l->res->Poll(&n);
                if (h) {
                    TexListEntry* t = &lbl_8055FCB0[l->tex];
                    t->mip0Mem = l->mem;
                    t->mip0 = LoadTextureMip0(h, (u32)l->gx, lbl_8055FCB0[l->tex].kind);
                    l->gx = 0;
                    fn_8012C958(l->res);
                    l->res = 0;
                    l->mem = 0;
                    fn_802CBB9C(&c->freeLoads, &c->loads, l);
                    fn_802CB3F8(t->name, "LOADED");
                    c->loadedBytes += t->mip0Bytes;
                    done = l->tex;
                    break;
                }
            }
        }
        if (done == -2) {
            break;
        }
        c->slots[done].state = 2;
    }
}

void CalculateFieldOfViewScale(int w, f32 fov) { lbl_8055FCC0 = 2.0f * fov / w; }

void fn_802CC550(s32 id, f32 dist, f32 scale) {
    if (id == -1) {
        return;
    }
    TexListEntry* t = &lbl_8055FCB0[id];
    if (!lbl_8055D07D) {
        return;
    }
    if (!t->mip0Bytes) {
        return;
    }
    f32 d = 1.0f > dist ? 1.0f : dist;
    f32 v = scale * (lbl_8055FCC0 * d);
    t->size = t->size < v ? t->size : v;
}

void fn_802CC5B8(s32 id) {
    if (id != -1) {
        fn_802CC550(id, 1.0f, 0.00001f);
        lbl_8055FCB0[id].uses = 1000000;
    }
}

void ResetTextureCacheStats(void) {
    static s32 frame;
    for (int i = 0; i < 512; i++) {
        lbl_8055FCB0[i].size = 1e12f;
        lbl_8055FCB0[i].uses = 0;
    }
    TexCache* c = lbl_8055FCBC;
    c->best = 0;
    c->resident = 0;
    c->cut = 0;
    if (!(u8)frame++) {
        c->startTime = fn_802E2C20();
    }
}

f32 lbl_8055FCC0;     // size scale

void fn_802CC73C(u8 on) { lbl_8055D07D = on; }

int fn_802CC744(void) { return lbl_8055D07D; }

int fn_802CC74C(void) {
    TexCache* c = lbl_8055FCBC;
    bool full = c && !c->freeLoads;
    if (full) {
        return 0;
    }
    return 1;
}

static inline int ScoreLess(const MipSlot* a, const MipSlot* b) { return a->score < b->score; }

static inline void Rank(TexCache* c, MipSlot* s, f32 score) {
    if (s->state == 0 && score < 0.75f && (!c->best || ScoreLess(s, c->best))) {
        c->best = s;
    }
    if (s->state == 2) {
        MipSlot* q;
        MipSlot** pp = &c->resident;
        while ((q = *pp) != 0) {
            if (ScoreLess(q, s)) {
                break;
            }
            pp = &q->next;
        }
        s->next = q;
        *pp = s;
    }
}

static inline f32 TextureRankScore(f32 a, const f32& b) { return a * b; }

static inline void RankVisibleTexture(int i) {
    TexListEntry* t = &lbl_8055FCB0[i];
    int stream = t->mip0Bytes != 0;
    if (t->refs > 0 && stream) {
        if (t->uses > 0) {
            s32 dim = GetTextureMaxDimension(i);
            TexCache* c = lbl_8055FCBC;
            MipSlot* s = &c->slots[i];
            f32 score = TextureRankScore((f32)(dim * 2), t->size) - 1.0f;
            s->score = score;
            if (s->state == 2) {
                s->frame = c->frame;
            }
            Rank(c, s, score);
        } else {
            TexCache* c = lbl_8055FCBC;
            MipSlot* s = &c->slots[i];
            f32 score = 4.0f;
            s->score = score;
            Rank(c, s, score);
        }
    }
}

/* Helper name unproven: discards the first resident mip marked for it; the boundary is needed (in place -0.54) */
static inline void DiscardOneResident(TexCache* c, HeapBlock**& cursor, int& ok) {
    for (MipSlot* s = c->resident; s; s = s->next) {
        if (s->state == 2) {
            DiscardMip(c, s->tex, s->frame + 2, 0, cursor, ok);
            if (ok) {
                s->state = 0;
            }
            break;
        }
    }
}

void fn_802CC770(void) {
    for (int i = 0; i < 512; i++) {
        RankVisibleTexture(i);
    }
    if (!lbl_8055D07D) {
        TexCache* c = lbl_8055FCBC;
        HeapBlock** cursor;
        int ok;
        DiscardOneResident(c, cursor, ok);
    }
    TexCache* c = lbl_8055FCBC;
    ProcessTextureLoadCompletion(c);
    fn_802CBDD0(c);
    ProcessTextureDiscards(c, c->frame);
    c->frame++;
    lbl_8055FCB8 = -2;
}

}  // extern "C"
