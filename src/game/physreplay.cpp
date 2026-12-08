// Replay recording (0x801B45E0-0x801B53DC): a ring of frames (time + data handle) over a packet heap,
// the recorded header packet (unpacked from 16-bit fixed point and blended between two frames), playback
// of every physics object's packets and of the event packets (up to 16 installed handlers, by type).
// Names are guesses apart from the strings.
#include "game/common.h"
#include "game/mathutil.h"

extern "C" {
void* memset(void* p, int c, u32 n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int GetRacerCount(void);                   // racer count
void PausePhysics(void);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

class PacketHeap {
public:
    virtual ~PacketHeap(void);
    virtual u8* Lock(s32 handle, int flags);
    virtual void vf10(void);
    virtual void Unlock(s32 handle);
    virtual void Reset(void);
};

extern "C" PacketHeap* fn_802E4CA4(s32 size);

class ReplayObj {
public:
    virtual void vf08(void) = 0;
    virtual ~ReplayObj(void) {}  // 0x0C: the RigidBody family's destructor (Init at 0x08); two slots on the PC Itanium ABI
    virtual void vf10(void) = 0;
    virtual void vf14(void) = 0;
    virtual void vf18(void) = 0;
    virtual void vf1C(void) = 0;
    virtual void vf20(void) = 0;
    virtual void vf24(void) = 0;
    virtual void vf28(void) = 0;
    virtual void vf2C(void) = 0;
#ifdef __MWERKS__
    virtual void Play(u8* a, u8* b, f32 t, s32* sizeA, s32* sizeB) = 0;  // PPC: f32 travels in f1 whatever its position
#else
    virtual void Play(f32 t, u8* a, u8* b, s32* sizeA, s32* sizeB) = 0;  // retail vf30__9RigidBodyFfP7RPacketPC7RPacketPlPl order (x86 stack ABI)
#endif
    virtual void vf34(void) = 0;
    virtual void vf38(void) = 0;
    virtual void vf3C(void) = 0;
    virtual int Replays(void) = 0;
};

// One recorded frame (0xC), an element of FramePool::mFrames (its allocation tag). Was "Frame", a name other units use for
// 0x30 poses (port ODR). /* Helper name unproven */
struct ReplayFrame {
    s32 time;    // offset 0x0
    s32 unk4;    // offset 0x4
    s32 handle;  // offset 0x8
};

struct FramePool {
    PacketHeap* heap;  // offset 0x0
    s32 size;          // offset 0x4
    s32 unk8;          // offset 0x8
    s32 unkC;          // offset 0xC
    s32 unk10;         // offset 0x10
    s32 unk14;         // offset 0x14
    ReplayFrame* frames;     // offset 0x18
    u32 count;         // offset 0x1C
    u32 head;          // offset 0x20
    u32 tail;          // offset 0x24
};

struct Replay {
    u8 enabled;      // offset 0x0
    FramePool pool;  // offset 0x4
};

// The header packet of a frame (0xC) and its unpacked form.
struct HeaderPacket {
    s32 unk0;  // offset 0x0
    u8 unk4;   // offset 0x4
    u16 x;     // offset 0x6
    u16 y;     // offset 0x8
    u16 z;     // offset 0xA
};

struct Header {
    s32 unk0;  // offset 0x0
    s32 unk4;  // offset 0x4
    f32 x;     // offset 0x8
    f32 y;     // offset 0xC
    f32 z;     // offset 0x10
};

extern "C" Header* GetPhysStats(void);

typedef s32 (*EventHandler)(u8* data, s32 arg);

struct ReplayEvents {
    u8 unk0[0x200];             // offset 0x0
    s32 unk200;                 // offset 0x200
    s32 unk204;                 // offset 0x204
    EventHandler handlers[16];  // offset 0x208
};

ReplayEvents gReplayEvents;
ModuleTag lbl_8055E6C8;
u8 lbl_8055E6D0;
s32 lbl_8055E6D4;
Replay* gPhysicsReplay;
u8* lbl_8055E6DC;

extern s32 gPhysicsFrame;  // game time

#define RP_MIN(a, b) (((a) < (b)) ? (a) : (b))

namespace {

extern const f32 kUnitMax;
extern const f32 kReplayXMin;
extern const f32 kReplayXSpan;

}  // namespace

static inline f32 ReplayFraction(const u16& v) {
    f32 f = RP_MIN(kUnitMax, InvLerp(0.0f, 65535.0f, v));
    f = (f > 0.0f) ? f : 0.0f;
    return f;
}

static inline f32 Unpack(const u16& v, f32 lo, f32 hi) {
    const f32 f = ReplayFraction(v);
    return lo + f * (hi - lo);
}

static inline f32 UnpackSpan(const u16& v, const f32& lo, f32 span) {
    const f32 f = ReplayFraction(v);
    return lo + f * span;
}

static inline f32 UnpackX(const u16& v) { return UnpackSpan(v, kReplayXMin, kReplayXSpan); }


static inline f32 LerpScaleFirst(f32 a, f32 b, f32 t) {
    b = t * (b - a);
    return a + b;
}

extern "C" {

FramePool* InitReplayFramePool(FramePool* p) {
    p->heap = 0;
    p->size = p->unk8 = p->unkC = p->unk10 = p->unk14 = 0;
    p->frames = 0;
    p->count = p->head = p->tail = 0;
    return p;
}

FramePool* FreeFramePool(FramePool* p, int flags) {
    if (p) {
        delete p->heap;
        p->heap = 0;
        p->size = p->unk8 = p->unkC = p->unk10 = p->unk14 = 0;
        delete[] p->frames;
        p->frames = 0;
        p->count = p->head = p->tail = 0;
        if (flags > 0) {
            operator delete(p);
        }
    }
    return p;
}

void ResetFramePool(FramePool* p);

void InitializeFramePool(FramePool* p, u32 n, s32 size) {
    p->count = n;
    p->frames = new ("FramePool::mFrames") ReplayFrame[n];
    p->size = size;
    p->heap = fn_802E4CA4(size);
    ResetFramePool(p);
}

void ResetFramePool(FramePool* p) {
    for (u32 i = 0; i < p->count; i++) {
        p->frames[i].time = -1;
        p->frames[i].unk4 = 0;
        p->frames[i].handle = 0;
    }
    p->unk8 = 0;
    p->unkC = p->size;
    p->unk10 = p->size;
    p->unk14 = 0;
    p->head = 0;
    p->tail = 0;
    p->heap->Reset();
}

ReplayFrame* fn_801B479C(FramePool* p, u32 i) { return &p->frames[i]; }

u32 fn_801B47AC(FramePool* p) { return p->head; }

u32 fn_801B47D4(FramePool* p, u32 i);

u32 fn_801B47B4(FramePool* p) { return fn_801B47D4(p, p->tail); }

u32 GetNextReplayFrame(FramePool* p, u32 i) {
    return (i + 1 < p->count) ? i + 1 : 0;
}

u32 fn_801B47D4(FramePool* p, u32 i) {
    return (i != 0) ? i - 1 : p->count - 1;
}

u32 GetReplayFrameCount(FramePool* p) {
    if (p->head < p->tail) {
        return p->tail - p->head;
    }
    return p->tail + (p->count - p->head);
}

s32 fn_801B4818(Replay* r) { return 0x100000; }

void CalculateReplayBufferSize(Replay* r, s32* dataSize, s32* frames, u32 avail) {
    int n = avail / ((GetRacerCount() + 1) * 0x44 + 0xC);
    n = MinI(n, 0x7E90);
    *dataSize = 0x5000;
    int secs = n / 9;
    *frames = 50;
    DebugPrint("replay: Allocing %d:%2.2ds (%dK) frames and %dK data (%dK avail)", secs / 60, secs % 60,
                *frames * sizeof(ReplayFrame) / 1024, *dataSize / 1024, avail / 1024);
}

Replay* InitializeReplay(Replay* r) {
    s32 dataSize;
    s32 frames;
    InitReplayFramePool(&r->pool);
    CalculateReplayBufferSize(r, &dataSize, &frames, fn_801B4818(r));
    InitializeFramePool(&r->pool, frames, dataSize);
    r->enabled = 0;
    return r;
}

Replay* DestroyReplay(Replay* r, int flags) {
    if (r) {
        FreeFramePool(&r->pool, -1);
        if (flags > 0) {
            operator delete(r);
        }
    }
    return r;
}

void EnableReplay(Replay* r) { r->enabled = 1; }

int HasReplayFrames(Replay* r);
int IsReplayAtEnd(Replay* r, s32 time);
ReplayFrame* GetReplayFrame(Replay* r, u32 i);
ReplayFrame* GetReplayFrameAfter(Replay* r, u32 i);
u32 GetReplayFrameIndexAt(Replay* r, s32 time);
f32 GetReplayFrameFraction(Replay* r, s32 time);

int LockReplayFrames(Replay* r, u8** a, u8** b, f32* t, s32 time) {
    if (!HasReplayFrames(r)) {
        return 0;
    }
    u32 i = GetReplayFrameIndexAt(r, time);
    s32 h = GetReplayFrame(r, i)->handle;
    *a = r->pool.heap->Lock(h, 0x2200);
    if (IsReplayAtEnd(r, time)) {
        *b = *a;
    } else {
        h = GetReplayFrameAfter(r, i)->handle;
        *b = r->pool.heap->Lock(h, 0x2200);
    }
    *t = GetReplayFrameFraction(r, time);
    return 1;
}

void UnlockReplayHandles(Replay* r, s32 time) {
    u32 i = GetReplayFrameIndexAt(r, time);
    s32 h = GetReplayFrame(r, i)->handle;
    r->pool.heap->Unlock(h);
    h = GetReplayFrameAfter(r, i)->handle;
    r->pool.heap->Unlock(h);
}

int HasReplayFrames(Replay* r) {
    return GetReplayFrameCount(&r->pool) && r->enabled;
}

s32 GetReplayStartTime(Replay* r) { return fn_801B479C(&r->pool, fn_801B47AC(&r->pool))->time; }

s32 GetReplayEndTime(Replay* r) { return fn_801B479C(&r->pool, fn_801B47B4(&r->pool))->time; }

int IsReplayAtEnd(Replay* r, s32 time) { return time >= GetReplayEndTime(r); }

ReplayFrame* GetReplayFrame(Replay* r, u32 i) { return fn_801B479C(&r->pool, i); }

ReplayFrame* GetReplayFrameAfter(Replay* r, u32 i) { return fn_801B479C(&r->pool, GetNextReplayFrame(&r->pool, i)); }

u32 GetReplayFrameIndexAt(Replay* r, s32 time) {
    int d = time - GetReplayStartTime(r);
    u32 i = fn_801B47AC(&r->pool);
    int n = d / 6;
    while (n--) {
        i = GetNextReplayFrame(&r->pool, i);
    }
    return i;
}

f32 GetReplayFrameFraction(Replay* r, s32 time) { return (f32)((time - GetReplayStartTime(r)) % 6) / 6.0f; }

// Replay X spans [-300, 300]. Keep its constants in the retail pool order.
namespace {

const f32 kUnitMax = 1.0f;
const f32 kReplayXMin = -300.0f;
const f32 kReplayXSpan = 600.0f;

}  // namespace

void InterpolateHeaderPacket(Header* h, const HeaderPacket* a, const HeaderPacket* b, f32 t) {
    h->unk0 = a->unk0;
    h->unk4 = a->unk4;
    h->x = LerpScaleFirst(UnpackX(a->x), UnpackX(b->x), t);
    h->y = LerpScaleFirst(Unpack(a->y, -4.0f, 4.0f), Unpack(b->y, -4.0f, 4.0f), t);
    h->z = LerpScaleFirst(Unpack(a->z, -4.0f, 4.0f), Unpack(b->z, -4.0f, 4.0f), t);
}

void fn_801B5060(const HeaderPacket* a, const HeaderPacket* b, f32 t) { InterpolateHeaderPacket(GetPhysStats(), a, b, t); }

void ProcessReplayData(ReplayObj** list, int n) {
    if (gPhysicsReplay == 0 || !HasReplayFrames(gPhysicsReplay)) {
        return;
    }
    u8* a;
    u8* b;
    f32 t;
    if (LockReplayFrames(gPhysicsReplay, &a, &b, &t, gPhysicsFrame)) {
        u8* start = a;
        fn_801B5060((HeaderPacket*)a, (HeaderPacket*)b, t);
        a += sizeof(HeaderPacket);
        b += sizeof(HeaderPacket);
        for (int i = 0; i < n; i++) {
            ReplayObj* o = list[i];
            if (o && o->Replays()) {
                s32 sizeA = -1;
                s32 sizeB = -1;
#ifdef __MWERKS__
                o->Play(a, b, t, &sizeA, &sizeB);
#else
                o->Play(t, a, b, &sizeA, &sizeB);
#endif
                a += sizeA;
                b += sizeB;
            }
        }
        if (lbl_8055E6DC != start) {
            for (;;) {
                if (*a >= 16) {
                    break;
                }
                EventHandler h = gReplayEvents.handlers[*a];
                if (!h) {
                    break;
                }
                a += h(a + 1, lbl_8055E6D4) + 1;
            }
        }
        lbl_8055E6DC = start;
        UnlockReplayHandles(gPhysicsReplay, gPhysicsFrame);
    }
    if (IsReplayAtEnd(gPhysicsReplay, gPhysicsFrame)) {
        PausePhysics();
    }
}

int fn_801B526C(void) { return lbl_8055E6D0; }

void ResetPhysReplay(void) {
    memset(gReplayEvents.handlers, 0, sizeof(gReplayEvents.handlers));
    gReplayEvents.unk200 = 0;
    gReplayEvents.unk204 = 0;
    gPhysicsReplay = 0;
    lbl_8055E6D0 = 0;
    lbl_8055E6D4 = 3;
}

void CreateReplay(void) {
    DebugPrint("replay: done creating");
    Replay* r = (Replay*)operator new(sizeof(Replay), "ReplayPacketQueue::recording");
    if (r) {
        r = InitializeReplay(r);
    }
    gPhysicsReplay = r;
}

void fn_801B5318(void* p) {}

void FreePhysReplay(void) {
    if (gPhysicsReplay) {
        DestroyReplay(gPhysicsReplay, 1);
        gPhysicsReplay = 0;
    }
}

void fn_801B5354(void) { EnableReplay(gPhysicsReplay); }

void fn_801B535C(void* list, int n) {}

void fn_801B5360(int, const void*, int) {}

void SetEventHandler(int type, EventHandler h) { gReplayEvents.handlers[type] = h; }

void PhysReplayUninstallEventHandler(EventHandler h) {
    for (int i = 0; i < 16; i++) {
        if (gReplayEvents.handlers[i] == h) {
            gReplayEvents.handlers[i] = 0;
            return;
        }
    }
    GamePanic("PhysReplayUninstallEventHandler: couldn't find handler 0x%x!", h);
}

}  // extern "C"
