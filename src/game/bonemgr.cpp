// Bone manager (0x802D9C5C-0x802DACD4): bone pose commands built in a 100K stack allocator ("StackAlloc",
// each block framed by a used marker and its size) - a set of vectors or matrices for a range of bone slots,
// optionally with a list of extra words - and applied by copying them into the shared bone vector / matrix /
// word tables. Applying no command applies the default pose (80 zero vectors). Names are guesses apart from
// the strings.
#include "game/gx.h"
#include <string.h>
#include "game/common.h"
#include "game/tscale.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/rmtx.h"


void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

extern char gStackAllocOutOfMemoryFormat[];  // defined in stub16.cpp (.data, not const in retail)

// NOTE (natural form, user-approved 2026-12-01): this unit emits a dead weak table the retail linker strips, as retail did; main.dol is byte-identical, only this object's .data score in objdiff drops.
class AllocBuf {
public:
    AllocBuf(const char* n, s32 s, u8* b) {
        name = n;
        used = 0;
        size = s;
        buf = b;
    }
    virtual ~AllocBuf(void) { buf = 0; }
    u8* buf;  // offset 0x4
    const char* name;  // offset 0x8
    // Accessor names unproven: Alloc reads each field once directly and once through these, which gives
    // retail's repeated loads (the fields used to be volatile to force them).
    s32 Used(void) const { return used; }
    s32 Size(void) const { return size; }
    s32 size;  // offset 0xC
    s32 used;  // offset 0x10
};

class StackAlloc : public AllocBuf {
public:
    StackAlloc(u8* b, const char* n, s32 s) : AllocBuf(n, s, b) {}
    virtual ~StackAlloc(void) { delete[] buf; }
    void* Alloc(s32 n) {
        s32 a = (n + 3) & ~3;
        if (a + used + 8 > size) {
            GamePanic(gStackAllocOutOfMemoryFormat, name, n, Size() / 1024);
            return 0;
        }
        s32* h = (s32*)(buf + Used());
        *h = 1;
        void* p = h + 1;
        *(s32*)(buf + used + (a + 4)) = a;
        used = a + used + 8;
        return p;
    }
};

typedef RVec3 BVec;

#include "game/mtx33.h"
#include "game/mathutil.h"

// Extra words carried by a command (0x8 + 4 * count).
struct BoneWords {
    s32 start;    // offset 0x0
    s32 count;    // offset 0x4
    u32 data[1];  // offset 0x8
};

// A pose command; the vectors or matrices follow the header.
struct BoneCmd {
    u8* Data(void) { return (u8*)(this + 1); }
    s32 type;          // offset 0x0
    s32 start;         // offset 0x4
    s32 count;         // offset 0x8
    s32 mtx;           // offset 0xC
    u8 flag;           // offset 0x10
    BoneWords* words;  // offset 0x14
};

typedef void (*BoneCopy)(int start, const void* src, int n);

class BoneMgr {
public:
    BoneMgr(BoneCopy v, BoneCopy m, BoneCopy w) : alloc(new ("StackAlloc::buf") u8[0x19000], "BoneHandleAlloc", 0x19000) {
        copyVec = v;
        copyMtx = m;
        copyWords = w;
    }
    ~BoneMgr(void) {}
    BoneCmd* NewCmd(int start, const void* src, int n, int elemSize, int mtx, BoneWords* words) {
        int size = n * elemSize;
        u8 flag = dirty;
        dirty = 0;
        s32 total = sizeof(BoneCmd) + size;
        BoneCmd* command = (BoneCmd*)alloc.Alloc(total);
        command->type = 7;
        command->start = start;
        command->count = n;
        command->mtx = mtx;
        command->words = words;
        command->flag = flag;
        memcpy(command->Data(), src, size);
        return command;
    }
    StackAlloc alloc;    // offset 0x0
    BoneCmd* Rest(void) {
        if (rest == (BoneCmd*)-1) {
            f32 zero[80][3];
            memset(zero, 0, sizeof(zero));
            dirty = 1;
            rest = NewCmd(0, zero, 80, sizeof(zero[0]), 0, 0);
        }
        return rest;
    }
    BoneCopy copyVec;    // offset 0x14
    BoneCopy copyMtx;    // offset 0x18
    BoneCopy copyWords;  // offset 0x1C
    BoneCmd* rest;       // offset 0x20
    u8 flag;             // offset 0x24
    u8 dirty;            // offset 0x25
};

u8 gBoneWordsChanged;
BoneMgr* gBoneManager;
BoneCmd* gLastBoneCmd;
ValMatrix gBoneMatrices[22];
BVec gBoneVectors[81];
Mtx33 gBoneIdentityMatrix;
u32 gBoneWords[4];

extern "C" {

void CopyBoneVectors(int start, const BVec* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneVectors[start + i] = src[i];
    }
}

void CopyBoneMatrices(int start, const ValMatrix* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneMatrices[start + i] = src[i];
    }
}

void CopyBoneWords(int start, const u32* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneWords[start + i] = src[i];
    }
    gBoneWordsChanged = 1;
}

void InitializeBoneManager(void) {
    gBoneManager = new ("bonemgr") BoneMgr((BoneCopy)CopyBoneVectors, (BoneCopy)CopyBoneMatrices, (BoneCopy)CopyBoneWords);
    for (int i = 0; i < 22; i++) {
        gBoneMatrices[i].Identity();
    }
    gBoneIdentityMatrix.Identity();
}

void FreeBoneMgr(void) {
    delete gBoneManager;
    gBoneManager = 0;
}

void ResetBoneMgr(void) {
    BoneMgr* m = gBoneManager;
    m->alloc.used = 0;
    m->rest = (BoneCmd*)-1;
    m->flag = 1;
    m->dirty = 0;
}

/* Helper NewWords unproven */
static inline BoneWords* NewWords(BoneMgr* m, int start, const u32* w, int n) {
    int bytes = n * 4;
    s32 total = sizeof(BoneWords) - 4 + bytes;
    BoneWords* words = (BoneWords*)m->alloc.Alloc(total);
    words->start = start;
    words->count = n;
    memcpy(words->data, w, bytes);
    return words;
}

BoneCmd* NewBoneVectorCmdWithWords(int start, const BVec* v, int n, int wstart, const u32* w, int wn) {
    BoneMgr* m = gBoneManager;
    BoneWords* words = NewWords(m, wstart, w, wn);
    return m->NewCmd(start, v, n, sizeof(BVec), 0, words);
}

BoneCmd* NewBoneVectorCmd(int start, const BVec* v, int n) {
    BoneMgr* m = gBoneManager;
    return m->NewCmd(start, v, n, sizeof(BVec), 0, 0);
}

BoneCmd* CreateCameraBoneCommand(int start, const ValMatrix* v, int n) {
    BoneMgr* m = gBoneManager;
    return m->NewCmd(start, v, n, sizeof(ValMatrix), 1, 0);
}

BoneCmd* NewTextureScrollCmd(f32 a, f32 b, f32 c) {
    f32 v[3];
    v[0] = a;
    v[1] = b;
    v[2] = 1.0f / (c * c);
    BoneMgr* m = gBoneManager;
    return m->NewCmd(1, v, 1, sizeof(v), 0, 0);
}

static inline BoneCmd* CmdOrRest(BoneCmd* c, BoneMgr* m) {
    if (!c) {
        if (m->rest == (BoneCmd*)-1) {
            f32 zero[80][3];
            memset(zero, 0, sizeof(zero));
            m->dirty = 1;
            m->rest = m->NewCmd(0, zero, 80, sizeof(zero[0]), 0, 0);
        }
        c = m->rest;
    }
    return c;
}

void ApplyBoneCmd(BoneCmd* c) {
    gLastBoneCmd = c;
    BoneMgr* m = gBoneManager;
    c = CmdOrRest(c, m);
    if (c->mtx == 0) {
        m->copyVec(c->start, c->Data(), c->count);
    } else {
        m->copyMtx(c->start, c->Data(), c->count);
    }
    BoneWords* w = c->words;
    if (w) {
        m->copyWords(w->start, w->data, w->count);
    }
    m->flag = c->flag;
}

void SetBillboardBoneVectors(const ValMatrix* frame) {
    BVec v[4];
    TScale(&v[0], &frame->rot.x, 10.0f);
    TScale(&v[1], &frame->rot.x, -10.0f);
    TScale(&v[2], &frame->rot.y, 10.0f);
    TScale(&v[3], &frame->rot.y, -10.0f);
    ApplyBoneCmd(NewBoneVectorCmd(0x4C, v, 4));
}

void MarkBoneMgrDirty(void) { gBoneManager->dirty = 1; }

int BoneMgrUsesUnskinnedSurfaces(void) { return gBoneManager->flag; }

}  // extern "C"
