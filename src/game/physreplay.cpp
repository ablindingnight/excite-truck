// Replay recording (0x801B45E0-0x801B53DC): a ring of frames (time + data handle) over a packet heap,
// the recorded header packet (unpacked from 16-bit fixed point and blended between two frames), playback
// of every physics object's packets and of the event packets (up to 16 installed handlers, by type).
// Names are guesses apart from the strings.
// Talks to: phystask, collisionsound (handlers), replay.
#include <string.h>
#include "game/common.h"
#include "game/physreplay.h"
#include "game/physics.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"

extern "C" {
int GetRacerCount(void);                   // racer count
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

extern "C" PacketHeap* VirtualMemoryCreate(s32 size);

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
    virtual void Play(f32 t, u8* a, u8* b, s32* sizeA, s32* sizeB) = 0;  // retail ApplyPackets__9RigidBodyFfP7RPacketPC7RPacketPlPl order (x86 stack ABI)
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
    FramePool(void);
    ~FramePool(void);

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
    Replay(void);
    ~Replay(void);

    u8 enabled;      // offset 0x0
    FramePool pool;  // offset 0x4
};

// The header packet of a frame (0xC) and its unpacked form.
struct HeaderPacket {
    s32 unk0;  // offset 0x0
    u8 lap;   // offset 0x4
    u16 x;     // offset 0x6
    u16 y;     // offset 0x8
    u16 z;     // offset 0xA
};

struct Header {
    s32 unk0;  // offset 0x0
    s32 lap;  // offset 0x4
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
u8 gPhysicsPacketPlayback;
s32 gReplayEventArgument;
Replay* gPhysicsReplay;
u8* gLastReplayData;

extern s32 gPhysicsFrame;  // game time

#define RP_MIN(a, b) (((a) < (b)) ? (a) : (b))

namespace {

extern const f32 kUnitMax;
extern const f32 kReplayXMin;
extern const f32 kReplayXSpan;

}  // namespace

static inline f32 ReplayFraction(u32 packed_fraction) {
    f32 f = RP_MIN(kUnitMax, InvLerp(0.0f, 65535.0f, packed_fraction));
    f = (f > 0.0f) ? f : 0.0f;
    return f;
}

static inline f32 Unpack(u32 packed_fraction, f32 lo, f32 hi) {
    const f32 f = ReplayFraction(packed_fraction);
    return lo + f * (hi - lo);
}

static inline f32 UnpackX(u32 packed_fraction) {
    const f32 f = ReplayFraction(packed_fraction);
    return kReplayXMin + f * kReplayXSpan;
}


static inline f32 LerpScaleFirst(f32 a, f32 b, f32 t) {
    b = t * (b - a);
    return a + b;
}

FramePool::FramePool(void) {
    heap = 0;
    size = unk8 = unkC = unk10 = unk14 = 0;
    frames = 0;
    count = head = tail = 0;
}

FramePool::~FramePool(void) {
    delete heap;
    heap = 0;
    size = unk8 = unkC = unk10 = unk14 = 0;
    delete[] frames;
    frames = 0;
    count = head = tail = 0;
}

extern "C" {

void ResetFramePool(FramePool* pool);

void InitializeFramePool(FramePool* pool, u32 frame_count, s32 size) {
    pool->count = frame_count;
    pool->frames = new ("FramePool::mFrames") ReplayFrame[frame_count];
    pool->size = size;
    pool->heap = VirtualMemoryCreate(size);
    ResetFramePool(pool);
}

void ResetFramePool(FramePool* pool) {
    for (u32 i = 0; i < pool->count; i++) {
        pool->frames[i].time = -1;
        pool->frames[i].unk4 = 0;
        pool->frames[i].handle = 0;
    }
    pool->unk8 = 0;
    pool->unkC = pool->size;
    pool->unk10 = pool->size;
    pool->unk14 = 0;
    pool->head = 0;
    pool->tail = 0;
    pool->heap->Reset();
}

ReplayFrame* GetReplayFrameAt(FramePool* pool, u32 i) { return &pool->frames[i]; }

u32 GetFirstReplayFrameIndex(FramePool* pool) { return pool->head; }

u32 GetPrevReplayFrameIndex(FramePool* pool, u32 i);

u32 GetLastReplayFrameIndex(FramePool* pool) { return GetPrevReplayFrameIndex(pool, pool->tail); }

u32 GetNextReplayFrame(FramePool* pool, u32 i) {
    return (i + 1 < pool->count) ? i + 1 : 0;
}

u32 GetPrevReplayFrameIndex(FramePool* pool, u32 i) {
    return (i != 0) ? i - 1 : pool->count - 1;
}

u32 GetReplayFrameCount(FramePool* pool) {
    if (pool->head < pool->tail) {
        return pool->tail - pool->head;
    }
    return pool->tail + (pool->count - pool->head);
}

s32 GetMaxReplaySize(Replay* r) { return 0x100000; }

void CalculateReplayBufferSize(Replay* r, s32* dataSize, s32* frames, u32 avail) {
    int n = avail / ((GetRacerCount() + 1) * 0x44 + 0xC);
    n = MinI(n, 0x7E90);
    *dataSize = 0x5000;
    int secs = n / 9;
    *frames = 50;
    DebugPrint("replay: Allocing %d:%2.2ds (%dK) frames and %dK data (%dK avail)", secs / 60, secs % 60,
                *frames * sizeof(ReplayFrame) / 1024, *dataSize / 1024, avail / 1024);
}

Replay::Replay(void) {
    s32 dataSize;
    s32 frames;
    CalculateReplayBufferSize(this, &dataSize, &frames, GetMaxReplaySize(this));
    InitializeFramePool(&pool, frames, dataSize);
    enabled = 0;
}

Replay::~Replay(void) {}

void EnableReplay(Replay* replay) { replay->enabled = 1; }

int HasReplayFrames(Replay* replay);
int IsReplayAtEnd(Replay* replay, s32 time);
ReplayFrame* GetReplayFrame(Replay* replay, u32 i);
ReplayFrame* GetReplayFrameAfter(Replay* replay, u32 i);
u32 GetReplayFrameIndexAt(Replay* replay, s32 time);
f32 GetReplayFrameFraction(Replay* replay, s32 time);

int LockReplayFrames(Replay* replay, u8** frame_before, u8** frame_after, f32* t, s32 time) {
    if (!HasReplayFrames(replay)) {
        return 0;
    }
    u32 i = GetReplayFrameIndexAt(replay, time);
    s32 h = GetReplayFrame(replay, i)->handle;
    *frame_before = replay->pool.heap->Lock(h, 0x2200);
    if (IsReplayAtEnd(replay, time)) {
        *frame_after = *frame_before;
    } else {
        h = GetReplayFrameAfter(replay, i)->handle;
        *frame_after = replay->pool.heap->Lock(h, 0x2200);
    }
    *t = GetReplayFrameFraction(replay, time);
    return 1;
}

void UnlockReplayHandles(Replay* replay, s32 time) {
    u32 i = GetReplayFrameIndexAt(replay, time);
    s32 handle = GetReplayFrame(replay, i)->handle;
    replay->pool.heap->Unlock(handle);
    handle = GetReplayFrameAfter(replay, i)->handle;
    replay->pool.heap->Unlock(handle);
}

int HasReplayFrames(Replay* replay) {
    return GetReplayFrameCount(&replay->pool) && replay->enabled;
}

s32 GetReplayStartTime(Replay* replay) { return GetReplayFrameAt(&replay->pool, GetFirstReplayFrameIndex(&replay->pool))->time; }

s32 GetReplayEndTime(Replay* replay) { return GetReplayFrameAt(&replay->pool, GetLastReplayFrameIndex(&replay->pool))->time; }

int IsReplayAtEnd(Replay* replay, s32 time) { return time >= GetReplayEndTime(replay); }

ReplayFrame* GetReplayFrame(Replay* replay, u32 i) { return GetReplayFrameAt(&replay->pool, i); }

ReplayFrame* GetReplayFrameAfter(Replay* replay, u32 i) { return GetReplayFrameAt(&replay->pool, GetNextReplayFrame(&replay->pool, i)); }

u32 GetReplayFrameIndexAt(Replay* replay, s32 time) {
    int elapsed_frames = time - GetReplayStartTime(replay);
    u32 i = GetFirstReplayFrameIndex(&replay->pool);
    int n = elapsed_frames / 6;
    while (n--) {
        i = GetNextReplayFrame(&replay->pool, i);
    }
    return i;
}

f32 GetReplayFrameFraction(Replay* replay, s32 time) { return (f32)((time - GetReplayStartTime(replay)) % 6) / 6.0f; }

// Replay X spans [-300, 300]. Keep its constants in the retail pool order.
namespace {

const f32 kUnitMax = 1.0f;
const f32 kReplayXMin = -300.0f;
const f32 kReplayXSpan = 600.0f;

}  // namespace

void InterpolateHeaderPacket(Header* header, const HeaderPacket* from, const HeaderPacket* to, f32 t) {
    header->unk0 = from->unk0;
    header->lap = from->lap;
    header->x = LerpScaleFirst(UnpackX(from->x), UnpackX(to->x), t);
    header->y = LerpScaleFirst(Unpack(from->y, -4.0f, 4.0f), Unpack(to->y, -4.0f, 4.0f), t);
    header->z = LerpScaleFirst(Unpack(from->z, -4.0f, 4.0f), Unpack(to->z, -4.0f, 4.0f), t);
}

void ApplyReplayHeaderBlend(const HeaderPacket* from, const HeaderPacket* to, f32 t) { InterpolateHeaderPacket(GetPhysStats(), from, to, t); }

void ProcessReplayData(ReplayObj** list, int n) {
    if (gPhysicsReplay == 0 || !HasReplayFrames(gPhysicsReplay)) {
        return;
    }
    u8* frame_before;
    u8* frame_after;
    f32 t;
    if (LockReplayFrames(gPhysicsReplay, &frame_before, &frame_after, &t, gPhysicsFrame)) {
        u8* start = frame_before;
        ApplyReplayHeaderBlend((HeaderPacket*)frame_before, (HeaderPacket*)frame_after, t);
        frame_before += sizeof(HeaderPacket);
        frame_after += sizeof(HeaderPacket);
        for (int i = 0; i < n; i++) {
            ReplayObj* replay_obj = list[i];
            if (replay_obj && replay_obj->Replays()) {
                s32 sizeA = -1;
                s32 sizeB = -1;
#ifdef __MWERKS__
                replay_obj->Play(frame_before, frame_after, t, &sizeA, &sizeB);
#else
                replay_obj->Play(t, frame_before, frame_after, &sizeA, &sizeB);
#endif
                frame_before += sizeA;
                frame_after += sizeB;
            }
        }
        if (gLastReplayData != start) {
            for (;;) {
                if (*frame_before >= 16) {
                    break;
                }
                EventHandler h = gReplayEvents.handlers[*frame_before];
                if (!h) {
                    break;
                }
                frame_before += h(frame_before + 1, gReplayEventArgument) + 1;
            }
        }
        gLastReplayData = start;
        UnlockReplayHandles(gPhysicsReplay, gPhysicsFrame);
    }
    if (IsReplayAtEnd(gPhysicsReplay, gPhysicsFrame)) {
        PausePhysics();
    }
}

int IsPhysicsPacketPlayback(void) { return gPhysicsPacketPlayback; }

void ResetPhysReplay(void) {
    memset(gReplayEvents.handlers, 0, sizeof(gReplayEvents.handlers));
    gReplayEvents.unk200 = 0;
    gReplayEvents.unk204 = 0;
    gPhysicsReplay = 0;
    gPhysicsPacketPlayback = 0;
    gReplayEventArgument = 3;
}

void CreateReplay(void) {
    DebugPrint("replay: done creating");
    gPhysicsReplay = new ("ReplayPacketQueue::recording") Replay;
}

void PhysReplayAddBody(void* p) {}

void FreePhysReplay(void) {
    if (gPhysicsReplay) {
        delete gPhysicsReplay;
        gPhysicsReplay = 0;
    }
}

void EnablePhysicsReplay(void) { EnableReplay(gPhysicsReplay); }

void PhysReplayRecordBodies(void* list, int n) {}

void PhysReplayRecordMessage(int, const void*, int) {}

void SetEventHandler(int type, EventHandler handler) { gReplayEvents.handlers[type] = handler; }

void PhysReplayUninstallEventHandler(EventHandler handler) {
    for (int i = 0; i < 16; i++) {
        if (gReplayEvents.handlers[i] == handler) {
            gReplayEvents.handlers[i] = 0;
            return;
        }
    }
    GamePanic("PhysReplayUninstallEventHandler: couldn't find handler 0x%x!", handler);
}

}  // extern "C"
