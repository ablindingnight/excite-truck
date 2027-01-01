// Per-frame commands for drawing models in menus, Excite Race, Challenge, Versus, Tutorial and replays.
// 1. Graphics startup gives the manager 100 KiB. BeginGxFrame rewinds the buffer and forgets the cached rest
//    pose. The shared pose tables keep their contents.
// 2. Commands copy a range of vectors or matrices for later use. Truck dents can carry extra colour words.
//    Texture scrolling uses one vector. MarkBoneMgrDirty marks the next command built.
// 3. Before a queued surface is drawn, model.cpp skips command -1. A null command applies the rest pose
//    (80 zero vectors). Otherwise ApplyBoneCmd copies the specified slots and any extra words.
//    Applying a marked command or the rest pose lets drsurf.cpp skip skinning on eligible surfaces.
// Talks to: gx, model, carmodel, animobj, gmat, drsurf.
#include "game/bonemgr.h"
#include "game/mem.h"
#include "game/gx.h"
#include <string.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/rmtx.h"



extern char gStackAllocOutOfMemoryFormat[];  // defined in stub16.cpp (not const)

class AllocBuf {
public:
    // Stores name, size and buffer pointer and sets used to zero.
    AllocBuf(const char* n, s32 s, u8* b) {
        name = n;
        used = 0;
        size = s;
        buf = b;
    }
    // Clears the pointer after the derived bone allocator has already deleted its byte array.
    virtual ~AllocBuf(void) { buf = 0; }
    // Memory the blocks are cut from; ~StackAlloc deletes it.
    u8* buf;  // offset 0x4
    // Name given in the out-of-memory panic.
    const char* name;  // offset 0x8
    // Size of buf in bytes.
    s32 size;  // offset 0xC
    // Bytes consumed, including four-byte rounding and eight bytes per allocation. ResetBoneMgr rewinds to zero.
    s32 used;  // offset 0x10
};

class StackAlloc : public AllocBuf {
public:
    // Takes ownership of the bone manager's 100 KiB command buffer with no bytes used yet.
    StackAlloc(u8* b, const char* n, s32 s) : AllocBuf(n, s, b) {}
    // Returns the command buffer at graphics shutdown. A normal bone reset only rewinds it.
    virtual ~StackAlloc(void) { delete[] buf; }
    // An exact fit is allowed after four-byte rounding and space for the two bookkeeping words.
    bool Fits(s32 a) const { return a + used + 8 <= size; }  // the block and its two words
    // BoneMgr::NewCmd and NewWords allocate 4-byte-aligned blocks here,
    // panicking on overflow and framing each block with header and size words.
    void* Alloc(s32 n) {
        s32 a = (n + 3) & ~3;
        if (!Fits(a)) {
            GamePanic(gStackAllocOutOfMemoryFormat, name, n, size / 1024);
            return 0;
        }
        s32* h = (s32*)(buf + used);
        *h = 1;
        void* p = h + 1;
        *(s32*)(buf + used + (a + 4)) = a;
        used = a + used + 8;
        return p;
    }
};

#include "game/mtx33.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"

// Extra words carried by a command (0x8 + 4 * count).
struct BoneWords {
    // First gBoneWords slot the words are copied to.
    s32 start;    // offset 0x0
    // Number of words.
    s32 count;    // offset 0x4
    // The words, count of them following the header.
    u32 data[1];  // offset 0x8
};

// A pose command; the vectors or matrices follow the header.
struct BoneCmd {
    // Vectors or matrices start immediately after the command header. Extra words have their own pointer.
    u8* Data(void) { return (u8*)(this + 1); }
    s32 type;          // offset 0x0, always 7; never read
    // First bone slot the command's vectors or matrices go to.
    s32 start;         // offset 0x4
    // Number of vectors or matrices after the header.
    s32 count;         // offset 0x8
    // Nonzero if the data are matrices (copyMtx), 0 for vectors (copyVec).
    s32 mtx;           // offset 0xC
    // The manager's dirty byte when the command was built; applying it sets BoneMgr::flag.
    u8 flag;           // offset 0x10
    // Extra words applied with the command, or 0.
    BoneWords* words;  // offset 0x14
};

typedef void (*BoneCopy)(int start, const void* src, int n);

class BoneMgr {
public:
    // Allocates 0x19000 bytes for StackAlloc with new[] and saves the vector, matrix and word copy callbacks.
    BoneMgr(BoneCopy v, BoneCopy m, BoneCopy w)
        : alloc(new ("StackAlloc::buf") u8[0x19000], "BoneHandleAlloc", 0x19000) {
        copyVec = v;
        copyMtx = m;
        copyWords = w;
    }
    // The cached rest pose shares command storage, so destroying the manager needs no separate rest-pose cleanup.
    ~BoneMgr(void) {}
    // The rest pose, bone and texture scroll commands share this allocator.
    // It saves and clears the dirty flag and copies the data after the header.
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
    BoneWords* NewWords(int start, const u32* w, int n);
    BoneCmd* CmdOrRest(BoneCmd* c);
    // Stack of commands and word blocks (0x19000 bytes), emptied by ResetBoneMgr.
    StackAlloc alloc;    // offset 0x0
    // Builds a rest pose of 80 zero vectors the first time a null bone
    // command needs it after reset. Later requests reuse that command.
    BoneCmd* Rest(void) {
        if (rest == (BoneCmd*)-1) {
            f32 zero[80][3];
            memset(zero, 0, sizeof(zero));
            dirty = 1;
            rest = NewCmd(0, zero, 80, sizeof(zero[0]), 0, 0);
        }
        return rest;
    }
    // Takes a command's vectors into the bone tables (CopyBoneVectors).
    BoneCopy copyVec;    // offset 0x14
    // Takes a command's matrices into the bone tables (CopyBoneMatrices).
    BoneCopy copyMtx;    // offset 0x18
    // Takes a command's words into gBoneWords (CopyBoneWords).
    BoneCopy copyWords;  // offset 0x1C
    // Cached command for 80 zero vectors. Reset sets -1 and the first null command builds it.
    BoneCmd* rest;       // offset 0x20
    // flag of the last applied command (1 after reset); BoneMgrUsesUnskinnedSurfaces returns it.
    u8 flag;             // offset 0x24
    // MarkBoneMgrDirty sets this for the next command. Creating the rest pose sets it and immediately consumes it.
    u8 dirty;            // offset 0x25
};

u8 gBoneWordsChanged;
BoneMgr* gBoneManager;
BoneCmd* gLastBoneCmd;  // set by ApplyBoneCmd, never read
ValMatrix gBoneMatrices[22];
RVec3 gBoneVectors[81];
Mtx33 gBoneIdentityMatrix;  // set to identity by InitializeBoneManager, never read
u32 gBoneWords[4];

// Copies n vectors into the shared bone vector table starting at slot start.
void CopyBoneVectors(int start, const RVec3* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneVectors[start + i] = src[i];
    }
}

// Copies n matrices into the shared bone matrix table starting at slot start.
void CopyBoneMatrices(int start, const ValMatrix* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneMatrices[start + i] = src[i];
    }
}

// Copies n words from src into gBoneWords starting at start and sets gBoneWordsChanged to 1.
void CopyBoneWords(int start, const u32* src, int n) {
    for (int i = 0; i < n; i++) {
        gBoneWords[start + i] = src[i];
    }
    gBoneWordsChanged = 1;
}

// InitializeGraphicsSystem installs the bone copy routines and resets the matrices to identity.
void InitializeBoneManager(void) {
    gBoneManager =
        new ("bonemgr") BoneMgr((BoneCopy)CopyBoneVectors, (BoneCopy)CopyBoneMatrices, (BoneCopy)CopyBoneWords);
    for (int i = 0; i < 22; i++) {
        gBoneMatrices[i].Identity();
    }
    gBoneIdentityMatrix.Identity();
}

// Deletes the global bone manager and sets its pointer to null.
void FreeBoneMgr(void) {
    delete gBoneManager;
    gBoneManager = 0;
}

// Empties the command allocator and marks the default pose to be built again; BeginGxFrame calls it at each frame
// start. The constructor leaves rest, flag and dirty unset; they are first set here.
void ResetBoneMgr(void) {
    BoneMgr* m = gBoneManager;
    m->alloc.used = 0;
    m->rest = (BoneCmd*)-1;
    m->flag = 1;
    m->dirty = 0;
}

// Copies the extra words for a bone vector command into the manager's
// storage along with their starting index and count.
inline BoneWords* BoneMgr::NewWords(int start, const u32* w, int n) {
    int bytes = n * 4;
    s32 total = sizeof(BoneWords) - 4 + bytes;
    BoneWords* words = (BoneWords*)alloc.Alloc(total);
    words->start = start;
    words->count = n;
    memcpy(words->data, w, bytes);
    return words;
}

// Builds a bone vector command with a separate copy of the extra words and their destination index.
BoneCmd* NewBoneVectorCmdWithWords(int start, const ValVec3* v, int n, int wstart, const u32* w, int wn) {
    BoneMgr* m = gBoneManager;
    BoneWords* words = m->NewWords(wstart, w, wn);
    return m->NewCmd(start, v, n, sizeof(RVec3), 0, words);
}

// Builds a bone command at start with a copy of n vectors, the matrix flag clear and no extra words.
BoneCmd* NewBoneVectorCmd(int start, const ValVec3* v, int n) {
    BoneMgr* m = gBoneManager;
    return m->NewCmd(start, v, n, sizeof(RVec3), 0, 0);
}

// Builds a bone command at start with a copy of n matrices, the matrix flag set and no extra words.
BoneCmd* NewBoneMatrixCmd(int start, const ValMatrix* v, int n) {
    BoneMgr* m = gBoneManager;
    return m->NewCmd(start, v, n, sizeof(ValMatrix), 1, 0);
}

// Packs a, b and the reciprocal of c squared for mrCreateTextureScrollCommand.
BoneCmd* NewTextureScrollCmd(f32 a, f32 b, f32 c) {
    f32 v[3];
    v[0] = a;
    v[1] = b;
    v[2] = 1.0f / Sq(c);
    BoneMgr* m = gBoneManager;
    return m->NewCmd(1, v, 1, sizeof(v), 0, 0);
}

// Returns c when non-null, or Rest() otherwise.
inline BoneCmd* BoneMgr::CmdOrRest(BoneCmd* c) {
    if (!c) {
        c = Rest();
    }
    return c;
}

// Applies pose command c, or the default pose (80 zero vectors) when c is null: its vectors or matrices go into the
// bone tables from its start and its words into gBoneWords; BoneMgrUsesUnskinnedSurfaces then returns its flag.
void ApplyBoneCmd(BoneCmd* c) {
    gLastBoneCmd = c;
    BoneMgr* m = gBoneManager;
    c = m->CmdOrRest(c);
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

// Applies four billboard vectors along the frame's positive and negative X
// and Y axes for mrSetBillboardBoneVectors.
void SetBillboardBoneVectors(const ValMatrix* frame) {
    RVec3 v[4];
    ScaleVector(&v[0], frame->rot.x, 10.0f);
    ScaleVector(&v[1], frame->rot.x, -10.0f);
    ScaleVector(&v[2], frame->rot.y, 10.0f);
    ScaleVector(&v[3], frame->rot.y, -10.0f);
    ApplyBoneCmd(NewBoneVectorCmd(0x4C, v, 4));
}

// Marks only the next bone command so applying it selects unskinned drawing for eligible surfaces.
void MarkBoneMgrDirty(void) { gBoneManager->dirty = 1; }

// Reset favors unskinned normals. Applying a bone command replaces that choice with the command's saved flag.
int BoneMgrUsesUnskinnedSurfaces(void) { return gBoneManager->flag; }
