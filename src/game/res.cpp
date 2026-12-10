// Resource sets (0x8012A388-0x8012F150, "res:" in its messages): .res archives of named, typed,
// CRC-checked resources with a table of contents (stored in the set, or in the tocres.res library),
// loaded synchronously or through a background queue, plus double-buffered streaming of single
// resources. Little-endian headers are byte-swapped on load. Names are guesses.
// QueueResourceSet loads in the background (AsyncSetQueue task), WaitForResourceSet blocks,
// ReleaseResourceSet frees. Talks to: file, strmfile, crc, bg, kernel; used by every loader.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/bgobject.h"
#include "game/pool.h"
#include "game/byteswap.h"
#include "game/strcopy.h"
#include "game/strcat.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
int strcasecmp(const char* a, const char* b);
char* strrchr(const char* s, int c);
char* strstr(const char* s, const char* sub);
void* memset(void* p, int c, size_t n);
void* memcpy(void* d, const void* s, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
u32 ComputeCrc32(const void* p, s32 n);   // crc
int LoadFileWithName(const char* path);       // open
s32 GetFileSize(int fd);                 // file size
void FileClose(int* fd);               // close
int FileReadExact(int fd, void* buf, s32 n);  // read, checked
void FileSeekToPosition(int fd, s32 pos);       // seek
void ReadFileBuffer(int fd, void* buf, s32 n);  // read
int FindFirstFile(const char* pattern, char* name, s32 n);  // find first
int FileFindNext(int h, char* name, s32 n);                // find next
void FileFindClose(int h);                                  // find close
void CopyStringWithLimit(char* dst, const char* src, s32 n);
int LoadStreamFile(const char* path);
void GetStreamFileOffsetAndSize(int h, s32* sector, s32* size);
int ReadStreamSector(s32 sector, void* buf, s32 size);  // start read
int fn_802E7544(int h);                            // read done
void CloseStreamFile(int h);                           // finish read
char* strlwr(char* s);
void UseMem2ForNextAlloc(void);
void SetMemAlignment(s32 align);
void* MemAllocType2(const char* name, u32 size);  // MemAlloc
void MemFreeType2(void* p);                      // MemFree
void KeepSystemAlive(void);
void ExitWithCallbacks(int code);
u32 GetMilliseconds(void);       // time (ms)
void BusyWaitMilliseconds(int ms);    // sleep
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void RegisterBgTaskObject(BgObject* obj, const char* name);
void RemoveBgObject(BgObject* obj);
}

struct ResEntry;

struct ResData {
    ResEntry* entry;  // offset 0x0
    u32 magic;        // offset 0x4 ('MGI!')
    u8 body[4];       // offset 0x8
};

struct ResEntry {
    char name[0x20];  // offset 0x0
    u32 type;         // offset 0x20
    u32 info;         // offset 0x24
    s32 size;         // offset 0x28
    s32 offset;       // offset 0x2C
    u32 crc;          // offset 0x30
    u32 flags;        // offset 0x34 (1 got, 2 referenced, 4 extracted, 8 resident)
    s32 refs;         // offset 0x38
    ResData* data;    // offset 0x3C
    void* mem;        // offset 0x40
};

struct ResTocHeader {
    u32 version;     // offset 0x0
    u32 size;        // offset 0x4
    u32 createTime;  // offset 0x8
    u32 count;       // offset 0xC
    u32 loadSize;    // offset 0x10
};

struct ResToc {
    u32 version;          // offset 0x0
    u32 size;             // offset 0x4
    u32 createTime;       // offset 0x8
    u32 count;            // offset 0xC
    u32 loadSize;         // offset 0x10
    ResEntry entries[1];  // offset 0x14
};

struct ResSetHeader {
    u32 magic;         // offset 0x0 ('RST0')
    u32 headerSize;    // offset 0x4
    u32 version;       // offset 0x8
    u32 flags;         // offset 0xC (1: TOC in the library)
    u32 fileSize;      // offset 0x10
    u32 createTime;    // offset 0x14
    s32 baseOffset;    // offset 0x18
    u32 unk1C;
    s32 resCount;      // offset 0x20
    s32 loadSize;      // offset 0x24
    u32 unk28;
    u32 tocCrc;        // offset 0x2C
    u32 unk30;
};

class ResourceSet;

u8 gResourcesInitialized;
u8 gResourceReadFailed;           // a read failed
class TocLib* gTocLibrary;
ResourceSet* gLoadedResourceSets;  // loaded sets
const char* gResourcePathPrefix = "\\";

extern "C" {
void fn_8012A46C(void* p, const char* what);
void NoteResourceReadError(void);
void FixResourceEntryHeader(ResEntry* e);
void SwapResSetHeader(ResSetHeader* h);
int ValidateResourceChecksum(ResourceSet* set, int idx, ResEntry* e, u8* base);
int ValidateResourceSet(ResourceSet* set, s32 size);
int ValidateResourceToc(ResourceSet* set, u8* base, s32 size);
int FindResSector(const char* name);
void ValidateResourceSetReferences(ResourceSet* set);
void RemoveResourceSetFromList(ResourceSet** list, ResourceSet* set);
ResourceSet* FindResourceByName(ResourceSet* list, const char* name);
void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got);
int ReleaseResource(void* p);
void fn_8012D908(const char* name);
}

/* Helper name unproven: the header swap uses a byte-swap loop (the target's code), unlike Swap4 . */
static inline void FourCC(char* s, u32 v) {
    *(u32*)s = v;
    SwapWord(s);
    s[4] = 0;
}



inline ResToc* GetToc(const char* name);

extern "C" {
void LoadResourceSetNow(const char* name);
void fn_8012BF24(const char* name);
}

class TocLib {
public:
    TocLib(void) { LoadResourceSetNow("tocres.res"); }
    ~TocLib(void) { fn_8012BF24("tocres.res"); }
    // Reads one table of contents again if its file has changed.
    void ReloadFile(const char* name) {
        int fd;
        ResTocHeader th;
        fd = LoadFileWithName(name);
        if (fd != -1) {
            FileSeekToPosition(fd, 0x14);
            ReadFileBuffer(fd, &th, 0x14);
            if (th.version == 0) {
                ResToc* toc = GetToc(name);
                if (toc) {
                    if (th.createTime != toc->createTime) {
                        if (toc->count == th.count) {
                            DebugPrint("res(%s): reloading TOC! ", name);
                            toc->createTime = th.createTime;
                            toc->loadSize = th.loadSize;
                            ReadFileBuffer(fd, toc->entries, th.count * sizeof(ResEntry));
                        } else {
                            DebugPrint("res(%s): Can't reload TOC, res_count mismatch! (new %d old %d)",
                                        name, th.count, toc->count);
                        }
                    }
                    ReleaseResource(toc);
                } else {
                    DebugPrint("reload: no eth for %s", name);
                }
            } else {
                DebugPrint("reload: not a set, afaict %s", name);
            }
            FileClose(&fd);
        } else {
            DebugPrint("reload: failed even to open %s", name);
        }
    }
    void Reload(void);
};

inline ResToc* GetToc(const char* name) {
    u32 i;
    char buf[0x80];
    bool swap;
    u32 info;
    ResToc* toc;
    SafeStrCopy(buf, name, 0x80);
    if (*strrchr(buf, '.')) {
        char* dot = strrchr(buf, '.');
        *dot = 0;
    }
    StrNCat(buf, ".toc", 0x80);
    strlwr(buf);
    toc = (ResToc*)ResourceGet(buf, 'ETOC', &info, 0, 0, &swap);
    if (toc && swap) {
        SwapWord(&toc->version);
        SwapWord(&toc->size);
        SwapWord(&toc->createTime);
        SwapWord(&toc->count);
        SwapWord(&toc->loadSize);
        if (toc->version != 0 || toc->size != 0x14) {
            GamePanic("res: Bad external toc version/size (%d != %d || %d != %d)", toc->version, 0,
                        toc->size, 0x14);
        }
        for (i = 0; i < toc->count; i++) {
            FixResourceEntryHeader(&toc->entries[i]);
        }
    }
    return toc;
}

inline void TocLib::Reload(void) {
    const char* patterns[] = {"*.res", "*.trk", "*.car"};
    u32 k;
    for (k = 0; k < sizeof(patterns) / sizeof(patterns[0]); k++) {
        char name[0x80];
        u32 h = FindFirstFile(patterns[k], name, sizeof(name));
        if (h != -1) {
            do {
                *strrchr(name, '.') = 0;
                StrNCat(name, ".toc", sizeof(name));
                ReloadFile(name);
            } while (FileFindNext(h, name, sizeof(name)));
            FileFindClose(h);
        }
    }
}

class ResourceSet {
public:
    ResourceSet(void) { loaded = 0; }
    ResourceSet(const char* n, const char* p, ResSetHeader* h, int f) {
        loaded = 0;
        Init(n, p, h, f);
    }
    ~ResourceSet(void);

    void Init(const char* n, const char* p, ResSetHeader* h, int f) {
        SafeStrCopy(name, n, sizeof(name));
        SafeStrCopy(path, p, sizeof(path));
        next = 0;
        entries = 0;
        if (h != 0) {
            hdr = *h;
        } else {
            memset(&hdr, 0, sizeof(hdr));
        }
        refs = 1;
        mem = 0;
        fd = f;
        loaded = 1;
        toc = 0;
        pending = 0;
    }

    void Unload(void) {
        int i;
        for (i = 0; i < hdr.resCount; i++) {
            if (entries[i].flags & 4) {
                GamePanic("res: extracted resource memory not freed until set unload. (%s)", &entries[i]);
            }
            entries[i].flags &= ~0xF;
        }
        if (toc) {
            ReleaseResource(toc);
        }
        if (mem) {
            MemFreeType2(mem);
        }
        loaded = 0;
    }

    char name[0x20];     // offset 0x0
    char path[0x40];     // offset 0x20
    ResEntry* entries;   // offset 0x60
    ResToc* toc;         // offset 0x64
    ResSetHeader hdr;    // offset 0x68
    s32 refs;            // offset 0x9C
    void* mem;           // offset 0xA0
    s32 fd;              // offset 0xA4 (first sector)
    ResourceSet* next;   // offset 0xA8
    u8 loaded;           // offset 0xAC
    u8 pending;          // offset 0xAD
};

// These two keep their messages in retail data order (their owners are still defined out of line).
struct ResStrings {
    static const char* NoTocEntryError(void) { return "res(%s): No toc entry."; }
    static const char* ResidencySizeError(void) { return "res: resident size exceeded buf! (%d > %d)"; }
};

#include "game/asyncres.h"

inline s32 AsyncResource::Start(void) const { return entry->offset + set->hdr.baseOffset; }

s32 gAsyncResourcePoolUsers;  // AsyncResource count
Pool* gAsyncResourcePool;

extern "C" {

void FixResourceEntryHeader(ResEntry* e) {
    SwapWord(&e->type);
    SwapWord(&e->info);
    SwapWord(&e->size);
    SwapWord(&e->offset);
    SwapWord(&e->crc);
    e->refs = 0;
    e->flags = 0;
    e->info &= 0xFFFF;
}

void fn_8012A46C(void* p, const char* what) {}

int ValidateResourceChecksum(ResourceSet* set, int idx, ResEntry* e, u8* base) {
    int ok;
    e->data = (ResData*)(base + e->offset - 8);
    fn_8012A46C(e->data->body, "toc fixup");
    ok = (e->crc - ComputeCrc32(e->data->body, e->size)) == 0;
    if (ok) {
        if (e->flags & 8) {
            DebugPrint("*************************************");
            DebugPrint("** DID YOU KNOW? Only non-resident **");
            DebugPrint("**   resources may be extracted!   **");
            DebugPrint("*************************************");
            GamePanic("%s[%d]/%s was already resident!", set, idx, e);
        }
        e->flags |= 8;
    } else {
        DebugPrint("res: crc failure on %s[%d]/%s", set, idx, e);
    }
    return ok;
}

}  // extern "C"

void* AsyncResource::operator new(size_t size, const char* name) {
    void* p;
    if (gAsyncResourcePoolUsers == 0) {
        gAsyncResourcePool = new ("AsyncResource::pool") Pool("AsyncResource::pool", 32, sizeof(AsyncResource));
    }
    p = gAsyncResourcePool->Alloc();
    if (p) {
        gAsyncResourcePoolUsers++;
    }
    return p;
}

void AsyncResource::operator delete(void* p) {
    gAsyncResourcePool->Free(p);
    if (--gAsyncResourcePoolUsers == 0) {
        delete gAsyncResourcePool;
        gAsyncResourcePool = 0;
    }
}

extern "C" {

void CreateResourcePool(void) {
    void* p = AsyncResource::operator new(sizeof(AsyncResource), "baz");  // creates the pool first
    gAsyncResourcePool->Free(p);
}

void FreeAsyncResourcePool(void) {
    gAsyncResourcePoolUsers = 0;
    delete gAsyncResourcePool;
    gAsyncResourcePool = 0;
}

int ValidateResourceSetHeader(ResSetHeader* h, const char* name, u32 fileSize) {
    u32 magic;
    ComputeCrc32(h, 0x30);
    magic = h->magic;
    if (magic != 'RST0') {
        char s[5];
        FourCC(s, 'RST0');
        DebugPrint("res: bad set header on %s: bad cookie '0x%x' != '0x%x'", name, magic, s);
    } else if (h->version != 8) {
        DebugPrint("res: bad set header on %s: bad version '%d' != '%d'", name, h->version, 8);
    } else if (h->headerSize != 0x34) {
        DebugPrint("res: bad set header on %s: bad header size '%d' != '%d'", name, h->headerSize, 0x34);
    } else if (h->fileSize != fileSize && fileSize != 0) {
        DebugPrint("res: bad set header on %s: bad file size '%d' != '%d'", name, h->fileSize, fileSize);
    } else {
        return 1;
    }
    return 0;
}

void NoteResourceReadError(void) {
    gResourceReadFailed = 1;
    BusyWaitMilliseconds(50);
}

void SwapResSetHeader(ResSetHeader* h) {
    SwapWordLocal(&h->magic);
    SwapWordLocal(&h->headerSize);
    SwapWordLocal(&h->version);
    SwapWordLocal(&h->flags);
    SwapWordLocal(&h->fileSize);
    SwapWordLocal(&h->createTime);
    SwapWordLocal(&h->baseOffset);
    SwapWordLocal(&h->unk1C);
    SwapWordLocal(&h->resCount);
    SwapWordLocal(&h->loadSize);
    SwapWordLocal(&h->unk28);
    SwapWordLocal(&h->tocCrc);
    SwapWordLocal(&h->unk30);
}

int ValidateResourceSet(ResourceSet* set, s32 size) {
    ResEntry* e = set->entries;
    s32 count = set->hdr.resCount;
    u8* base = (u8*)e;
    u32 crc = set->hdr.tocCrc;
    int ok = crc == ComputeCrc32(e, count * sizeof(ResEntry));
    if (ok) {
        int i;
        for (i = 0; i < count; e++, i++) {
            FixResourceEntryHeader(e);
            if (e->offset + e->size <= size && !ValidateResourceChecksum(set, i, e, base)) {
                ok = 0;
                break;
            }
        }
    } else {
        DebugPrint("res: Bad TOC crc on %s", set);
    }
    return ok;
}

int LoadResourceHeader(int fd, ResSetHeader* h, const char* name, u32 fileSize) {
    int ok = 0;
    if (FileReadExact(fd, h, sizeof(ResSetHeader))) {
        SwapResSetHeader(h);
        ok = ValidateResourceSetHeader(h, name, fileSize);
    }
    return ok;
}

int OpenResourceSetFile(const char* path, ResSetHeader* h) {
    int fd = LoadFileWithName(path);
    if (fd != -1 && !LoadResourceHeader(fd, h, path, GetFileSize(fd))) {
        FileClose(&fd);
        fd = -1;
    }
    return fd;
}

int FindResourceSector(const char* name, s32* sizeOut) {
    char path[0x104];
    s32 sector = -1;
    s32 size;
    int h;
    CopyStringWithLimit(path, name, sizeof(path));
    h = LoadStreamFile(path);
    if (h != -1) {
        GetStreamFileOffsetAndSize(h, &sector, &size);
        if (sizeOut) {
            *sizeOut = size;
        }
    }
    return sector;
}

int FindResSector(const char* name) { return FindResourceSector(name, 0); }

int ValidateResourceToc(ResourceSet* set, u8* base, s32 size) {
    int ok;
    ResEntry* entries;
    ResEntry* e;
    u32 i;
    if (!gTocLibrary) {
        GamePanic("res(%s): TOC library unavailable, can't load.", set);
    }
    ResToc* const toc = GetToc(set->name);
    if (!toc) {
        GamePanic("res(%s): Library has no TOC for set.", set);
    }
    if (set->hdr.createTime != toc->createTime) {
        GamePanic("res(%s): TOC mismatch (create_time) (%d != %d)", set, set->hdr.createTime, toc->createTime);
    }
    if (set->hdr.resCount != toc->count) {
        GamePanic("res(%s): TOC mismatch (res_count) (%d != %d)", set, set->hdr.resCount, toc->count);
    }
    if (set->hdr.loadSize != toc->loadSize) {
        GamePanic("res(%s): TOC mismatch (load_size) (%d != %d)", set, set->hdr.loadSize, toc->loadSize);
    }
    entries = toc->entries;
    e = entries;
    ok = 1;
    for (i = 0; i < toc->count; e++, i++) {
        if (e->offset + e->size <= size && !ValidateResourceChecksum(set, i, e, base)) {
            ok = 0;
            break;
        }
    }
    set->entries = entries;
    set->toc = toc;
    return ok;
}

ResourceSet* LoadResourceSet(const char* path, const char* name) {
    ResSetHeader hdr;
    ResourceSet* set = 0;
    int fd = OpenResourceSetFile(path, &hdr);
    if (fd != -1) {
        s32 size;
        void* mem;
        int ok;
        set = new ("res:ResourceSetNode") ResourceSet(name, path, &hdr, FindResSector(path));
        size = hdr.loadSize;
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);
        mem = MemAllocType2(name, size);
        FileSeekToPosition(fd, set->hdr.baseOffset);
        ReadFileBuffer(fd, mem, size);
        set->mem = mem;
        if (hdr.flags & 1) {
            set->entries = 0;
            ok = ValidateResourceToc(set, (u8*)mem, size);
        } else {
            set->entries = (ResEntry*)set->mem;
            ok = ValidateResourceSet(set, size);
        }
        if (!ok) {
            NoteResourceReadError();
            if (set) {
                if (set->loaded) {
                    set->Unload();
                }
                operator delete(set);
            }
            set = 0;
        }
        FileClose(&fd);
    }
    return set;
}

// Stripped from ET; only their strings remain.
static void ResCacheSets(void) {
    DebugPrint("tracks,tracks2,");
    DebugPrint("car,car2,");
    DebugPrint("uicar.res");
}

static void ResCacheReport(const char* name, s32 bytes, s32 ms, f32 kps) {
    DebugPrint("rescache: %s: copied %d bytes in %d ms (%.1f K/s)", name, bytes, ms, kps);
}

static char sTrackExtension[] = ".trk";

char* FormatResourcePath(char* buf, const char* name, int i) {
    char* path = 0;
    if (i == 0) {
        sprintf(buf, "%s%s", gResourcePathPrefix, name);
        path = buf;
    }
    return path;
}

char* MakeResPath(const char* name, char* buf, int i) { return FormatResourcePath(buf, name, i); }

void LoadAsyncResourceFile(const char* path) {}

void OnResSetOpened(ResourceSet* set) {}

ResourceSet* LoadResourceSetByName(const char* name) {
    char buf[0x40];
    ResourceSet* set = 0;
    int i;
    char* path;
    DebugPrint("res: loading %s", name);
    for (i = 0;; i++) {
        path = MakeResPath(name, buf, i);
        if (!path) {
            break;
        }
        set = LoadResourceSet(path, name);
        if (set) {
            OnResSetOpened(set);
            break;
        }
        LoadAsyncResourceFile(path);
    }
    return set;
}

void ExtractResourcePath(char* setName, int setLen, char* resName, int resLen, const char* src) {
    char* p;
    SafeStrCopy(setName, src, setLen);
    p = strrchr(setName, '/');
    if (p) {
        *p = 0;
        SafeStrCopy(resName, p + 1, resLen);
    } else {
        *setName = 0;
        SafeStrCopy(resName, src, resLen);
    }
}

const char* ParseStarPrefix(const char* name, bool* star) {
    *star = *name == '*';
    if (*name == '*') {
        name++;
    }
    return name;
}

int fn_8012B50C(ResEntry* a, ResEntry* b) {
    if ((a->flags & 0x20) && (b->flags & 0x10)) {
        return 1;
    }
    return 0;
}

ResourceSet* FindResourceEntry(const char* name, int* idx, int flags) {
    bool star;
    char resName[0x100];
    char setName[0x100];
    int any = flags & 1;
    int quiet = (flags >> 1) & 1;
    ResourceSet* found;
    ResourceSet* set;
    name = ParseStarPrefix(name, &star);
    ExtractResourcePath(setName, sizeof(setName), resName, sizeof(resName), name);
    if (star && !setName[0]) {
        DebugPrint("res: *%s is a meaningless resource name.", name);
    }
    *idx = -1;
    found = 0;
    for (set = gLoadedResourceSets; set; set = set->next) {
        if (!setName[0] || !strcasecmp(set->name, setName)) {
            int i;
            for (i = 0; i < set->hdr.resCount; i++) {
                if (!strcasecmp(set->entries[i].name, resName)) {
                    if (*idx != -1) {
                        fn_8012B50C(&found->entries[*idx], &set->entries[i]);
                    } else {
                        found = set;
                        *idx = i;
                    }
                }
            }
        }
    }
    if (found && found->pending && !quiet) {
        GamePanic("res(%s/%s): Get-Before-Wait failure! Resource set still in flight.",
                    found ? found->name : "?", name);
    }
    if (!any && found && !star && !(found->entries[*idx].flags & 8)) {
        found = 0;
    }
    if (!found && !quiet) {
        fn_8012D908(name);
    }
    return found;
}

int LoadResourceFile(ResourceSet* set, int idx) {
    ResEntry* e = &set->entries[idx];
    if (!(e->flags & 8)) {
        s32 size = e->size + 0x80;
        u8* mem;
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);
        mem = (u8*)MemAllocType2(e->name, size);
        if (mem) {
            u32 start = GetMilliseconds();
            int fd = LoadFileWithName(set->path);
            if (fd != -1) {
                ResData* d = (ResData*)(mem + 0x80 - offsetof(ResData, body));
                d->entry = e;
                d->magic = 'MGI!';
                FileSeekToPosition(fd, e->offset + set->hdr.baseOffset);
                ReadFileBuffer(fd, d->body, e->size);
                if (e->crc == ComputeCrc32(d->body, e->size)) {
                    e->flags |= 0xC;
                    e->data = d;
                    e->mem = mem;
                    fn_8012A46C(d->body, "extracted res");
                    DebugPrint("EXTRACTION: LOADED %s/%s %d msec", set, e, GetMilliseconds() - start);
                } else {
                    DebugPrint("res: crc failure on extraction: %s", e);
                    NoteResourceReadError();
                }
                FileClose(&fd);
            }
            if (!(e->flags & 8)) {
                MemFreeType2(mem);
            }
        }
    }
    return (e->flags >> 3) & 1;
}

void* LoadResourceData(const char* name, u32 type, u32* info, s32* sizeOut, bool* first, bool* got) {
    int idx;
    void* data = 0;
    ResourceSet* set = FindResourceEntry(name, &idx, 0);
    if (set) {
        if (LoadResourceFile(set, idx)) {
            ResEntry* e = &set->entries[idx];
            if (type == e->type) {
                e->flags |= 2;
                if (got) {
                    u32 was = e->flags & 1;
                    e->flags |= 1;
                    *got = was == 0;
                }
                if (sizeOut) {
                    *sizeOut = e->size;
                }
                if (first) {
                    *first = e->refs == 0;
                }
                if (e->refs++ == 0) {
                    e->data->magic = 'MGI!';
                    e->data->entry = e;
                }
                *info = e->info;
                data = e->data->body;
                fn_8012A46C(data, "ResourceGet");
            } else {
                char want[5];
                char have[5];
                FourCC(want, type);
                FourCC(have, e->type);
                DebugPrint("res: ResourceGet(\"%s\"): Expected type '%s', got type '%s'", name, want, have);
            }
        } else {
            DebugPrint("res: Can't make %s resident.", name);
        }
    }
    return data;
}

void ValidateResourceSetReferences(ResourceSet* set) {
    int i;
    for (i = 0; i < set->hdr.resCount; i++) {
        ResEntry* e = &set->entries[i];
        if (e->refs > 0) {
            DebugPrint("ResourceSetUnload(\"%s\"): \"%s\" still used by %d", set, e, e->refs);
        }
    }
    if (strstr(set->name, sTrackExtension) && strcasecmp(set->name, "uitrack.trk")) {
        for (i = 0; i < set->hdr.resCount; i++) {
            ResEntry* e = &set->entries[i];
            if ((e->flags & 0xA) == 8) {
                DebugPrint("res: %s: never referenced %s", set, e);
            }
        }
    }
}

int fn_8012BB18(ResourceSet* set) { return 1; }

void UnloadResourceSet(ResourceSet** list, ResourceSet* set) {
    if (fn_8012BB18(set)) {
        ValidateResourceSetReferences(set);
        RemoveResourceSetFromList(list, set);
        if (set) {
            if (set->loaded) {
                set->Unload();
            }
            operator delete(set);
        }
    }
}

void RemoveResourceSetFromList(ResourceSet** list, ResourceSet* set) {
    ResourceSet* s;
    while ((s = *list) != 0) {
        if (s == set) {
            *list = set->next;
            return;
        }
        list = &s->next;
    }
}

int DecrementResourceReference(void* data, void (*cb)(void*, void*), void* arg) {
    ResEntry* e = ((ResData*)((u8*)data - 8))->entry;
    if (!e) {
        return 0;
    }
    if (e->refs) {
        e->refs--;
    } else {
        DebugPrint("Someone tried to forget \"%s\" too many times!", e);
    }
    if (e->refs == 0) {
        if (cb) {
            cb(data, arg);
        }
        if (e->flags & 4) {
            MemFreeType2(e->mem);
            e->flags &= ~0xC;
            e->mem = 0;
            e->data = 0;
            e->flags &= ~1;
        }
    }
    return e->refs == 0;
}

ResourceSet* FindResourceByName(ResourceSet* list, const char* name) {
    ResourceSet* s = list;
    while (s) {
        if (!strcasecmp(name, s->name)) {
            break;
        }
        s = s->next;
    }
    return s;
}

ResourceSet* get_resource_set(const char* name, ResourceSet** list) {
    ResourceSet* set = FindResourceByName(*list, name);
    if (!set) {
        int tries;
        for (tries = 0; tries < 10; tries++) {
            gResourceReadFailed = 0;
            set = LoadResourceSetByName(name);
            if (set) {
                set->next = *list;
                *list = set;
            } else if (gResourceReadFailed) {
                DebugPrint("get_resource_set(%s): BAD READ, retrying", name);
                KeepSystemAlive();
            }
            if (!gResourceReadFailed || set) {
                break;
            }
        }
        if (!set) {
            DebugPrint("Can't load resource set \"%s\"", name);
            ExitWithCallbacks(2);
        }
    } else {
        set->refs++;
    }
    return set;
}

void CreateResourcePool(void);
void CreateAsyncSetQueue(void);

int InitializeTocLib(void) {
    CreateResourcePool();
    gResourcesInitialized = 1;
    gTocLibrary = new ("toclib") TocLib;
    CreateAsyncSetQueue();
    return 1;
}

void QueueResourceSet(const char* name);
void WaitForResourceSet(const char* name);
void ReleaseResourceSet(const char* name);

void LoadResourceSetNow(const char* name) {
    QueueResourceSet(name);
    WaitForResourceSet(name);
}

void fn_8012BF24(const char* name) { ReleaseResourceSet(name); }


void ReloadTocLibrary(void) {
    if (gTocLibrary) {
        gTocLibrary->Reload();
    }
}

int ResourceExists(const char* name) {
    int idx;
    return FindResourceEntry(name, &idx, 0) != 0;
}

void* ResourceGet(const char* name, u32 type, u32* info, s32* size, bool* first, bool* got) {
    void* data;
    int tries;
    for (tries = 0; tries < 10; tries++) {
        gResourceReadFailed = 0;
        data = LoadResourceData(name, type, info, size, first, got);
        if (!gResourceReadFailed || data) {
            break;
        }
        DebugPrint("ResourceGet(%s): BAD READ, retrying", name);
        KeepSystemAlive();
    }
    return data;
}

void ForEachResourceInSet(int (*cb)(ResEntry*, u32, ResourceSet*, void*), void* arg, const char* setName) {
    ResourceSet* set;
    for (set = gLoadedResourceSets; set; set = set->next) {
        if (!setName || !strcasecmp(set->name, setName)) {
            int i;
            for (i = 0; i < set->hdr.resCount; i++) {
                ResEntry* e = &set->entries[i];
                if ((e->flags & 8) && !cb(e, e->type, set, arg)) {
                    return;
                }
            }
        }
    }
}

int ReleaseResource(void* p) { return DecrementResourceReference(p, 0, 0); }

int ReleaseResourceWithCallback(void* p, void (*cb)(void*, void*), void* arg) { return DecrementResourceReference(p, cb, arg); }

void DeleteAsyncSetQueue(void);

void ResourceEnd(void) {
    ResourceSet* s;
    DeleteAsyncSetQueue();
    FreeAsyncResourcePool();
    delete gTocLibrary;
    gTocLibrary = 0;
    gResourcesInitialized = 0;
    if ((s = gLoadedResourceSets) != 0) {
        for (; s; s = s->next) {
            DebugPrint("res: set never unloaded: %s with %d refs", s, s->refs);
        }
        GamePanic("ResourceEnd: sets remain loaded.");
    }
}

const char* GetResourceName(void* data) {
    const char* name = "res:unknown";
    if (data && ((u32*)data)[-1] == 'MGI!') {
        name = ((ResEntry**)data)[-2]->name;
    }
    return name;
}

AsyncResource* ResourceGetStream(const char* name, u32 type, u32* info) {
    int idx;
    AsyncResource* r = 0;
    ResourceSet* set = FindResourceEntry(name, &idx, 1);
    if (set) {
        ResEntry* e = &set->entries[idx];
        if (e->type == type) {
            *info = e->info;
            r = new ("AsyncResource") AsyncResource;
            r->entry = e;
            r->set = set;
        } else {
            char want[5];
            char have[5];
            FourCC(want, type);
            FourCC(have, e->type);
            DebugPrint("ResourceGetStream: type mismatch (%s != %s)", want, have);
        }
    }
    return r;
}

}  // extern "C"

s32 AsyncResource::Span(void) {
    s32 start = entry->offset + set->hdr.baseOffset;
    return ((start + entry->size + 0x7FF) & ~0x7FF) - (start & ~0x7FF);
}

void AsyncResource::Load(u8* dst, s32 n, s32 offs) {
    if (!(entry->flags & 8)) {
        s32 pos = offs + Start();
        handle = ReadStreamSector(set->fd + pos / 0x800, dst, n);
        buf = dst + (pos & 0x7FF);
        size = n;
    } else {
        DebugPrint("ResourceStreamLoad(%s): resource already resident", entry);
        memcpy(dst, entry->data->body, entry->size);
        buf = dst;
        handle = -1;
        size = n;
    }
}

u8* AsyncResource::Poll(s32* sizeOut) {
    ResEntry* e;
    u8* data = 0;
    if (handle != -1 && fn_802E7544(handle)) {
        CloseStreamFile(handle);
        handle = -1;
    }
    if (handle == -1 && buf) {
        e = entry;
        if (size < e->size || ComputeCrc32(buf, e->size) == e->crc) {
            data = buf;
            if (sizeOut) {
                *sizeOut = e->size;
            }
        } else {
            DebugPrint("AsyncResource: Bad crc on %s", e);
            Load(buf - ((entry->offset + set->hdr.baseOffset) & 0x7FF), size, 0);
        }
    }
    return data;
}

void AsyncResource::Cancel(void) {
    if (handle != -1) {
        CloseStreamFile(handle);
        handle = -1;
        buf = 0;
    }
}

extern "C" void DeleteAsyncResource(AsyncResource* r) {
    if (r->handle != -1) {
        r->Cancel();
    }
    delete r;
}

class AsyncResourceSet {
public:
    void Retry(void);
public:
    AsyncResourceSet(s32 size, const char* name) {
        state = 1;
        handle = -1;
        bufSize = (size + 0x7FF) & ~0x7FF;
        UseMem2ForNextAlloc();
        SetMemAlignment(0x80);
        buf = (u8*)MemAllocType2(name, bufSize);
        fileSize = 0;
    }
    ~AsyncResourceSet(void) {
        Update();
        Reset();
        MemFreeType2(buf);
        state = 0;
    }
    static void* operator new(size_t size, const char* name);
    static void operator delete(void* p);

    void Stop(void) {
        switch (state) {
        case 2:
            if (handle != -1) {
                CloseStreamFile(handle);
                handle = -1;
            }
            set.Unload();
            break;
        case 3:
            ValidateResourceSetReferences(&set);
            RemoveResourceSetFromList(&gLoadedResourceSets, &set);
            set.Unload();
            break;
        }
        state = 1;
    }
    int Begin(const char* name) {
        char path0[0x40];
        int ok = 0;
        do {
            s32 size;
            int sector;
            char* path = MakeResPath(name, path0, tries);
            if (!path) {
                break;
            }
            ok = 0;
            sector = FindResourceSector(path, &size);
            if (sector != -1) {
                fileSize = bufSize;
                if (fileSize <= bufSize) {
                    handle = ReadStreamSector(sector, buf, fileSize);
                    if (handle != -1) {
                        state = 2;
                        set.Init(name, path, 0, sector);
                        ok = 1;
                        deadline = GetMilliseconds() + 500 + fileSize / 3000;
                    }
                }
            }
            tries++;
        } while (!ok);
        return ok;
    }

    int Restart(const char* name);
    int Open(const char* name, char* path);
    int StartLoad(const char* name);
    void Reset(void);
    static void CopyHeader(ResSetHeader* d, const ResSetHeader* s);
    int Ready(void);
    void Finish(void);
    void Update(void);
    int Status(void);
    int Reload(const char* name);

    s32 deadline;     // offset 0x0
    ResourceSet set;  // offset 0x4
    s32 handle;       // offset 0xB4
    s32 state;        // offset 0xB8
    s32 tries;        // offset 0xBC
    s32 fileSize;     // offset 0xC0
    s32 unkC4;
    u8* buf;          // offset 0xC8
    s32 bufSize;      // offset 0xCC
};

s32 gAsyncResourceSetPoolUsers;  // AsyncResourceSet count
Pool* gAsyncResourceSetPool;

void* AsyncResourceSet::operator new(size_t size, const char* name) {
    void* p;
    if (gAsyncResourceSetPoolUsers == 0) {
        gAsyncResourceSetPool = new ("AsyncResourceSet::pool") Pool("AsyncResourceSet::pool", 32, sizeof(AsyncResourceSet));
    }
    p = gAsyncResourceSetPool->Alloc();
    if (p) {
        gAsyncResourceSetPoolUsers++;
    }
    return p;
}

void AsyncResourceSet::operator delete(void* p) {
    gAsyncResourceSetPool->Free(p);
    if (--gAsyncResourceSetPoolUsers == 0) {
        delete gAsyncResourceSetPool;
        gAsyncResourceSetPool = 0;
    }
}

extern "C" AsyncResourceSet* CreateAsyncResourceSet(s32 size, const char* name) {
    return new ("arsb") AsyncResourceSet(size, name);
}

ResourceSet::~ResourceSet(void) {
    if (loaded) {
        Unload();
    }
}

extern "C" int RestartAsyncResourceSet(AsyncResourceSet* s, const char* name) { return s->Restart(name); }

int AsyncResourceSet::Restart(const char* name) {
    if (state == 2 && fn_802E7544(handle) && Ready()) {
        int ok;
        CloseStreamFile(handle);
        handle = -1;
        CopyHeader(&set.hdr, (ResSetHeader*)buf);
        SwapResSetHeader(&set.hdr);
        set.mem = 0;
        if (set.hdr.baseOffset + set.hdr.loadSize > bufSize) {
            GamePanic(ResStrings::ResidencySizeError(), bufSize, set.hdr.loadSize);
        }
        if (set.hdr.flags & 1) {
            set.entries = 0;
            ok = ValidateResourceToc(&set, buf + set.hdr.baseOffset, fileSize - set.hdr.baseOffset);
        } else {
            set.entries = (ResEntry*)(buf + set.hdr.baseOffset);
            ok = ValidateResourceSet(&set, fileSize - set.hdr.baseOffset);
        }
        if (ok) {
            OnResSetOpened(&set);
            set.next = gLoadedResourceSets;
            gLoadedResourceSets = &set;
            state = 3;
        } else {
            Reset();
            LoadAsyncResourceFile(set.path);
            tries++;
            StartLoad(set.name);
        }
    }
    switch (state) {
    case 2:
        if (handle != -1) {
            CloseStreamFile(handle);
            handle = -1;
        }
        set.Unload();
        break;
    case 3:
        ValidateResourceSetReferences(&set);
        RemoveResourceSetFromList(&gLoadedResourceSets, &set);
        set.Unload();
        break;
    }
    state = 1;
    tries = 0;
    return Begin(name);
}

/* Helper name unproven: opens the file's sector into the buffer and starts the set. */
inline int AsyncResourceSet::Open(const char* name, char* path) {
    int ok = 0;
    s32 size;
    int sector = FindResourceSector(path, &size);
    if (sector != -1) {
        fileSize = bufSize;
        if (fileSize <= bufSize) {
            handle = ReadStreamSector(sector, buf, fileSize);
            if (handle != -1) {
                state = 2;
                set.Init(name, path, 0, sector);
                ok = 1;
                deadline = GetMilliseconds() + 500 + fileSize / 3000;
            }
        }
    }
    return ok;
}

int AsyncResourceSet::StartLoad(const char* name) {
    char path0[0x40];
    int ok = 0;
    do {
        char* path;
        path = MakeResPath(name, path0, tries);
        if (!path) {
            break;
        }
        ok = Open(name, path);
        tries++;
    } while (!ok);
    return ok;
}

void AsyncResourceSet::Reset(void) { Stop(); }

void AsyncResourceSet::CopyHeader(ResSetHeader* d, const ResSetHeader* s) { *d = *s; }

int AsyncResourceSet::Ready(void) { return 1; }

void AsyncResourceSet::Finish(void) {
    Update();
    Reset();
}

/* Helper name unproven: reloads the set and starts it again. */
inline void AsyncResourceSet::Retry(void) {
    LoadAsyncResourceFile(set.path);
    tries++;
    Begin(set.name);
}

void AsyncResourceSet::Update(void) {
    if (state == 2 && fn_802E7544(handle)) {
        int ok;
        CloseStreamFile(handle);
        handle = -1;
        set.hdr = *(ResSetHeader*)buf;
        SwapResSetHeader(&set.hdr);
        set.mem = 0;
        if (set.hdr.baseOffset + set.hdr.loadSize > bufSize) {
            GamePanic(ResStrings::ResidencySizeError(), bufSize, set.hdr.loadSize);
        }
        if (set.hdr.flags & 1) {
            set.entries = 0;
            ok = ValidateResourceToc(&set, buf + set.hdr.baseOffset, fileSize - set.hdr.baseOffset);
        } else {
            set.entries = (ResEntry*)(buf + set.hdr.baseOffset);
            ok = ValidateResourceSet(&set, fileSize - set.hdr.baseOffset);
        }
        if (ok) {
            OnResSetOpened(&set);
            set.next = gLoadedResourceSets;
            gLoadedResourceSets = &set;
            state = 3;
        } else {
            Stop();
            Retry();
        }
    }
}

int AsyncResourceSet::Status(void) {
    Update();
    switch (state) {
    case 1:
        return 0;
    case 2:
        return 1;
    case 3:
        return 2;
    }
    return 0;
}

extern "C" void DeleteAsyncResourceSet(AsyncResourceSet* s) { delete s; }

struct QueueNode {
    QueueNode* link;          // offset 0x0 (pool lists)
    QueueNode* next;          // offset 0x4 (pending list)
    s32 refs;                 // offset 0x8
    char name[0x40];          // offset 0xC
    AsyncResourceSet* async;  // offset 0x4C

    void Init(const char* n, s32 size);
    void Free(void);
};

struct NodePool {
    QueueNode* Alloc(void);
    QueueNode* Used(void);
    void Free(QueueNode* n);

    QueueNode* nodes;  // offset 0x0
    s32 cap;           // offset 0x4
    QueueNode* used;   // offset 0x8
    QueueNode* free;   // offset 0xC
};

struct NodeList {
    void Append(QueueNode* n);
    QueueNode* PopFront(void);
    QueueNode* First(void);

    QueueNode* head;   // offset 0x0
    QueueNode** tail;  // offset 0x4
};

struct TocSizer {
    s32 LoadSize(const char* name);
};

/* Helper name unproven: the first pending set whose table of contents lists the file */
static inline QueueNode* FindPendingWith(QueueNode* n, const char* name) {
    QueueNode* found = 0;
    while (n && !found) {
        ResToc* toc = GetToc(n->name);
        bool present = false;
        for (u32 i = 0; i < toc->count; i++) {
            if (!strcasecmp(toc->entries[i].name, name)) {
                present = true;
                break;
            }
        }
        if (present) {
            found = n;
        }
        ReleaseResource(toc);
        n = n->next;
    }
    return found;
}

class AsyncSetQueue : public BgObject {
public:
    ResToc* NodeToc(QueueNode* n);
public:
    AsyncSetQueue(void) {
        int i;
        pool.cap = 32;
        pool.nodes = storage;
        pool.free = 0;
        pool.used = 0;
        for (i = 0; i < pool.cap - 1; i++) {
            *(QueueNode**)&pool.nodes[i] = &pool.nodes[i + 1];
        }
        *(QueueNode**)&pool.nodes[pool.cap - 1] = 0;
        pool.free = pool.nodes;
        pending.head = 0;
        pending.tail = &pending.head;
        RegisterBgTaskObject(this, "AsyncSetQueue");
        busy = 0;
    }
    virtual ~AsyncSetQueue(void) { RemoveBgObject(this); }
    virtual void Update(void);

    void Pump(void) {
        if (!busy) {
            int done;
            busy = 1;
            do {
                QueueNode* n;
                done = 0;
                n = pending.First();
                if (n) {
                    switch (n->async->Status()) {
                    case 0:
                        n->async->Reload(n->name);
                        break;
                    case 1:
                        break;
                    case 2: {
                        ResourceSet* set = FindResourceByName(gLoadedResourceSets, n->name);
                        set->refs = n->refs;
                        set->pending = 1;
                        pending.PopFront();
                        done = 1;
                        break;
                    }
                    }
                }
            } while (done);
            busy = 0;
        }
    }
    void Process(void);
    void Flush(void);
    void Wait(const char* name);
    void WaitFirst(const char* name);
    // Queues a set for loading (or counts another user of it).
    int Add(const char* name) {
        int found = 0;
        QueueNode* n;
        for (n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                n->refs++;
                found = 1;
                break;
            }
        }
        if (!found) {
            DebugPrint("res: Queueing %s...", name);
            n = pool.Alloc();
            if (!n) {
                Flush();
                n = pool.Alloc();
            }
            if (n) {
                n->Init(name, sizer.LoadSize(name));
                pending.Append(n);
                Process();
                found = 1;
            }
        }
        return found;
    }
    // Frees a queued set.
    int Remove(const char* name) {
        int found = 0;
        for (QueueNode* n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                Wait(name);
                break;
            }
        }
        for (QueueNode* n = pending.First(); n; n = n->next) {
            if (!strcasecmp(n->name, name)) {
                GamePanic("res: wtf!  this node should not be in the fifo anymore");
            }
        }
        for (QueueNode* n = pool.Used(); n; n = n->link) {
            if (!strcasecmp(n->name, name)) {
                n->Free();
                pool.Free(n);
                found = 1;
                break;
            }
        }
        return found;
    }
    void ClearPending(const char* name) {  /* Helper name unproven */
        ResourceSet* set = FindResourceByName(gLoadedResourceSets, name);
        if (set) {
            set->pending = 0;
        } else {
            DebugPrint("res: Someone was waiting for %s, but it just wasn't pending!", name);
        }
    }

    void ReportWait(QueueNode* n, s32 start) {  /* Helper name unproven */
        DebugPrint("res: wait(%s) took %d msec", n->name, GetMilliseconds() - start);
    }

    void SayWaiting(QueueNode* n) {  /* Helper name unproven */
        DebugPrint("res: waiting for %s...", n->name);
    }
    void CheckGet(const char* name) {
        QueueNode* found = FindPendingWith(pending.head, name);
        if (found) {
            GamePanic("res-CRIP(%s/%s): Get-Before-Wait error! Must wait for set.", found->name, name);
        }
    }
    QueueNode* FindNodeFor(const char* name);

    TocSizer sizer;          // offset 0x4

    NodePool pool;           // offset 0x8
    QueueNode storage[32];   // offset 0x18
    NodeList pending;        // offset 0xA18
    u8 busy;                 // offset 0xA20
};

AsyncSetQueue* gAsyncSetQueuePtr;

// Whether a set's table of contents lists a resource.
static inline int TocHas(ResToc* toc, const char* name) {
    int in = 0;
    u32 i;
    for (i = 0; i < toc->count; i++) {
        if (!strcasecmp(toc->entries[i].name, name)) {
            in = 1;
            break;
        }
    }
    return in;
}

extern "C" void fn_8012D908(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        q->CheckGet(name);
    }
}

extern "C" void CreateAsyncSetQueue(void) {
    if (gTocLibrary) {
        gAsyncSetQueuePtr = new ("AsyncSetQ") AsyncSetQueue;
    }
}

extern "C" void DeleteAsyncSetQueue(void) {
    if (gAsyncSetQueuePtr) {
        delete gAsyncSetQueuePtr;
        gAsyncSetQueuePtr = 0;
    }
}

extern "C" void QueueResourceSet(const char* name) {
    AsyncSetQueue* q;
    if (!FindResourceByName(gLoadedResourceSets, name) && (q = gAsyncSetQueuePtr) != 0) {
        if (q->Add(name)) {
            return;
        }
    }
    get_resource_set(name, &gLoadedResourceSets);
}

void AsyncSetQueue::Process(void) {
    if (!busy) {
        QueueNode* n;
        int done;
        busy = 1;
        do {
            n = pending.head;
            done = 0;
            if (n) {
                switch (n->async->Status()) {
                case 0:
                    n->async->Restart(n->name);
                    break;
                case 1:
                    break;
                case 2: {
                    ResourceSet* set = FindResourceByName(gLoadedResourceSets, n->name);
                    set->refs = n->refs;
                    set->pending = 1;
                    {
                        QueueNode* h = pending.head;
                        if (h) {
                            pending.head = h->next;
                            if (!pending.head) {
                                pending.tail = &pending.head;
                            }
                            h->next = 0;
                        }
                    }
                    done = 1;
                    break;
                }
                }
            }
        } while (done);
        busy = 0;
    }
}

void NodeList::Append(QueueNode* n) {
    *tail = n;
    tail = &n->next;
    n->next = 0;
}

void QueueNode::Init(const char* n, s32 size) {
    SafeStrCopy(name, n, sizeof(name));
    async = CreateAsyncResourceSet(size, n);
    refs = 1;
}

s32 TocSizer::LoadSize(const char* name) {
    ResToc* toc = GetToc(name);
    s32 size;
    if (!toc) {
        GamePanic(ResStrings::NoTocEntryError(), name);
    }
    size = toc->loadSize + 0x80;
    ReleaseResource(toc);
    return size;
}

void AsyncSetQueue::Flush(void) {
    QueueNode* n = pending.head;
    if (n) {
        while (n->async->Status() != 2) {
            KeepSystemAlive();
            BusyWaitMilliseconds(10);
        }
        Pump();
    }
}

QueueNode* NodeList::PopFront(void) {
    QueueNode* n = head;
    QueueNode* r = 0;
    if (n) {
        r = n;
        head = n->next;
        if (!head) {
            tail = &head;
        }
        n->next = 0;
    }
    return r;
}

int AsyncResourceSet::Reload(const char* name) {
    Update();
    Reset();
    tries = 0;
    return StartLoad(name);
}

QueueNode* NodePool::Alloc(void) {
    QueueNode* n = free;
    QueueNode* r = 0;
    if (n) {
        r = n;
        free = n->link;
        n->link = used;
        used = n;
    }
    return r;
}

QueueNode* NodeList::First(void) { return head; }

extern "C" void ReleaseResourceSet(const char* name) {
    WaitForResourceSet(name);
    ResourceSet* set = FindResourceByName(gLoadedResourceSets, name);
    if (set && --set->refs == 0) {
        AsyncSetQueue* q = gAsyncSetQueuePtr;
        if (q && q->Remove(name)) {
            return;
        }
        UnloadResourceSet(&gLoadedResourceSets, set);
    }
}

void NodePool::Free(QueueNode* n) {
    int found = 0;
    QueueNode** p = &used;
    while (*p) {
        if (*p == n) {
            *p = (*p)->link;
            found = 1;
            break;
        }
        p = &(*p)->link;
    }
    if (found) {
        n->link = free;
        free = n;
    }
}

void QueueNode::Free(void) {
    async->Finish();
    DeleteAsyncResourceSet(async);
    async = 0;
    name[0] = 0;
}

QueueNode* NodePool::Used(void) { return used; }

void AsyncSetQueue::Wait(const char* name) {
    QueueNode* n;
    for (n = pending.head; n; n = n->next) {
        if (!strcasecmp(name, n->name)) {
            s32 start = GetMilliseconds();
            s32 next = start + 2000;
            while (n->async->Status() != 2) {
                s32 now;
                KeepSystemAlive();
                BusyWaitMilliseconds(10);
                now = GetMilliseconds();
                if (now > next) {
                    SayWaiting(n);
                    next = now + 2000;
                }
            }
            Pump();
            ReportWait(n, start);
            break;
        }
    }
    ClearPending(name);
}

inline void AsyncSetQueue::WaitFirst(const char* name) {
    QueueNode* n;
    for (n = pending.First(); n; n = n->next) {
        if (!strcasecmp(name, n->name)) {
            s32 start = GetMilliseconds();
            s32 next = start + 2000;
            while (n->async->Status() != 2) {
                s32 now;
                KeepSystemAlive();
                BusyWaitMilliseconds(10);
                now = GetMilliseconds();
                if (now > next) {
                    SayWaiting(n);
                    next = now + 2000;
                }
            }
            Process();
            ReportWait(n, start);
            break;
        }
    }
    ClearPending(name);
}

extern "C" void WaitForResourceSet(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        q->WaitFirst(name);
    }
}

extern "C" int IsResourceSetLoaded(const char* name) { return FindResourceByName(gLoadedResourceSets, name) != 0; }

extern "C" void WaitForAsyncResourceSet(const char* name) {
    AsyncSetQueue* q = gAsyncSetQueuePtr;
    if (q) {
        int idx;
        ResourceSet* set = FindResourceEntry(name, &idx, 3);
        if (!set) {
            QueueNode* n = q->FindNodeFor(name);
            if (n) {
                q->Wait(n->name);
            }
        } else {
            q->Wait(set->name);
        }
    }
}

inline ResToc* AsyncSetQueue::NodeToc(QueueNode* n) {
    return GetToc(n->name);
}

QueueNode* AsyncSetQueue::FindNodeFor(const char* name) {
    QueueNode* found = 0;
    QueueNode* n = pending.head;
    while (n && !found) {
        ResToc* toc = NodeToc(n);
        if (TocHas(toc, name)) {
            found = n;
        }
        ReleaseResource(toc);
        n = n->next;
    }
    return found;
}

struct StreamSlot {
    u8* buf;             // offset 0x0
    AsyncResource* res;  // offset 0x4
    s32 pos;             // offset 0x8
    s32 state;           // offset 0xC (0 idle, 1 loading, 2 ready)
};

struct StreamBuf {
    s32 size;             // offset 0x0
    StreamSlot slots[2];  // offset 0x4
    s32 total;            // offset 0x24
    s32 pos;              // offset 0x28
};

extern "C" void UpdateStreamBuf(StreamBuf* b);

extern "C" StreamBuf* CreateResourceStreamBuf(s32 size) {
    StreamBuf* b = (StreamBuf*)operator new(sizeof(StreamBuf), "resbuf");
    u8* data;
    memset(b, 0, sizeof(StreamBuf));
    b->size = size;
    SetMemAlignment(0x80);
    data = new ("resbufb") u8[size * 2];
    b->slots[0].res = 0;
    b->slots[0].buf = data;
    b->slots[0].state = 0;
    b->slots[1].res = 0;
    b->slots[1].buf = data + size;
    b->slots[1].state = 0;
    b->pos = 0;
    b->total = 0;
    return b;
}

extern "C" void FreeResourceStreamBuf(StreamBuf* b) {
    StreamSlot* s = b->slots;
    int i;
    for (i = 0; i < 2; i++, s++) {
        if (s->res) {
            s->res->Cancel();
            DeleteAsyncResource(s->res);
            s->res = 0;
        }
    }
    delete[] b->slots[0].buf;
    operator delete(b);
}

extern "C" int OpenStreamBuf(StreamBuf* b, const char* name, u32 type, u32* info) {
    StreamSlot* s;
    StreamSlot* slots = b->slots;
    int j;
    int i;
    for (s = slots, i = 0; i < 2; i++, s++) {
        if (s->res) {
            s->res->Cancel();
            DeleteAsyncResource(s->res);
            s->res = 0;
            s->state = 0;
        }
    }
    b->pos = 0;
    for (j = 0; j < 2; j++, slots++) {
        slots->res = ResourceGetStream(name, type, info);
        if (!slots->res) {
            return 0;
        }
        b->total = slots->res->Span();
    }
    UpdateStreamBuf(b);
    return 1;
}

extern "C" s32 GetStreamBufPosition(StreamBuf* b) { return b->pos; }

extern "C" void UpdateStreamBuf(StreamBuf* b) {
    StreamSlot* s;
    const struct {
        StreamSlot* first;
    } slots = {b->slots};
    s = slots.first;
    s32 streamEnd = b->pos;
    for (int i = 0; i < 2; i++, s++) {
        if (s->state) {
            if (s->state == 1 && s->res->Poll(0)) {
                s->state = 2;
            }
            const s32 slotEnd = s->pos + b->size;
            if (slotEnd > streamEnd) {
                streamEnd = slotEnd;
            }
        }
    }
    s = slots.first;
    for (int i = 0; i < 2; i++, s++) {
        if ((s->state == 0 && s->res) || (s->state == 2 && s->pos + b->size < b->pos)) {
            s32 start;
            s32 n;
            s->pos = streamEnd;
            start = streamEnd;
            n = b->size;
            streamEnd += n;
            if (start + n > b->total) {
                n = b->total - start;
            }
            if (n > 0) {
                s->res->Load(s->buf, n, start);
                s->state = 1;
            } else {
                s->state = 0;
            }
        }
    }
}

extern "C" int ReadStreamBuf(StreamBuf* b, void* dst, s32 n) {
    int i;
    if (b->pos + n >= b->total) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        StreamSlot* s = &b->slots[i];
        if (s->state == 2 && b->pos >= s->pos && b->pos < s->pos + b->size) {
            memcpy(dst, s->buf + (b->pos - s->pos), n);
            b->pos += n;
            return 1;
        }
    }
    return 0;
}

void AsyncSetQueue::Update(void) { Pump(); }
