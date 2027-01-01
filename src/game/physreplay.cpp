// Two kinds of replay. The Replay menu runs the race again from recorded controls (playcar.cpp, replay.cpp).
// This file sets up a separate queue for snapshots of physics objects. It stays empty in Excite Race, Challenge,
// Versus and Tutorial, even while you watch a replay.
// 1. InitializeRacePhysics clears the handlers, queue pointer and playback flag. Collision sounds install handlers
//    for sound and impact. After the objects are built, CreateReplay allocates 50 frame slots and a 20 KiB heap,
//    with the queue disabled. A print handler goes in last (event numbers in physreplay.h).
// 2. PhysReplayAddBody, PhysReplayRecordBodies and PhysReplayRecordMessage run but do nothing. Adding a rigid body,
//    stepping the simulation and reporting a collision leave every slot at time -1.
// 3. EnterPostRacePhysics enables the queue. Retry, Restart and replay resets keep the queue and its enabled flag.
//    CleanupRaceSession removes the handlers and frees the queue.
// Unused: ProcessReplayData and its frame readers. UpdatePhobs calls it only if gPhysicsPacketPlayback is set.
// Its sole write is 0. The reader would blend samples six ticks apart and read events from the earlier one.
// Talks to: phystask, collisionsound, vmem. Deity, physcam, physdriver and playcar also test the playback flag.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/physreplay.h"
#include "game/physics.h"
#include "game/statepacket.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/deity.h"
#include "game/collvol.h"
#include "game/vmem.h"



// One recorded frame (0xC): the physics frame it was taken on, and its data's offset in the heap. An element of
// FramePool::mFrames (its allocation tag).
struct ReplayFrame {
    // -1 from Reset and never written again, since nothing records frames.
    s32 time;    // offset 0x0
    // Zeroed by Reset, never read.
    s32 unk4;    // offset 0x4
    // The data's handle in the pool's heap.
    s32 handle;  // offset 0x8
};

struct FramePool {
    FramePool(void);
    ~FramePool(void);
    void Initialize(u32 frame_count, s32 heap_size);
    void Reset(void);
    ReplayFrame* GetFrame(u32 i);
    u32 GetFirstIndex(void);
    u32 GetLastIndex(void);
    u32 GetNextIndex(u32 i);
    u32 GetPrevIndex(u32 i);
    u32 GetCount(void);

    VirtualMemory* heap;  // offset 0x0
    // The heap's bytes.
    s32 size;          // offset 0x4
    // unk8 to unk14 are set by Reset (0, size, size, 0) and never read.
    s32 unk8;          // offset 0x8
    s32 unkC;          // offset 0xC
    s32 unk10;         // offset 0x10
    s32 unk14;         // offset 0x14
    ReplayFrame* frames;     // offset 0x18
    // Frames in the ring. head is the oldest and tail the next free; nothing records, so both stay 0.
    u32 capacity;      // offset 0x1C
    u32 head;          // offset 0x20
    u32 tail;          // offset 0x24
};

struct Replay {
    Replay(void);
    ~Replay(void);
    s32 GetMaxSize(void);
    void CalculateBufferSize(s32* dataSize, s32* frames, u32 avail);
    void Enable(void);
    int LockFrames(u8** frame_before, u8** frame_after, f32* t, s32 time);
    void UnlockHandles(s32 time);
    int HasFrames(void);
    s32 GetStartTime(void);
    s32 GetEndTime(void);
    int IsAtEnd(s32 time);
    ReplayFrame* GetFrame(u32 i);
    ReplayFrame* GetFrameAfter(u32 i);
    u32 GetFrameIndexAt(s32 time);
    f32 GetFrameFraction(s32 time);

    u8 enabled;      // offset 0x0
    FramePool pool;  // offset 0x4
};

// The first packet of each frame (0xC); InterpolateHeaderPacket unpacks it into PhysStats.
struct HeaderPacket {
    s32 unk0;  // offset 0x0
    u8 lap;   // offset 0x4
    u16 driven_wheel_speed;  // offset 0x6
    u16 bounce_x;            // offset 0x8
    u16 bounce_z;            // offset 0xA
};


struct ReplayEvents {
    // unk0 is never accessed; unk200 and unk204 are only zeroed.
    u8 unk0[0x200];             // offset 0x0
    s32 unk200;                 // offset 0x200
    s32 unk204;                 // offset 0x204
    // By event type; only packet playback calls them, and that never runs.
    ReplayEventHandler handlers[16];  // offset 0x208
};

ReplayEvents gReplayEvents;
u8 gPhysicsPacketPlayback;
s32 gReplayEventArgument;
Replay* gPhysicsReplay;
u8* gLastReplayData;


#define RP_MIN(a, b) (((a) < (b)) ? (a) : (b))

namespace {

extern const f32 kUnitMax;
extern const f32 kReplayWheelSpeedMin;
extern const f32 kReplayWheelSpeedSpan;

}  // namespace

// Unused packet playback helper. Maps 0 through 65535 to 0 through 1 and clamps the result to that range.
static inline f32 ReplayFraction(u32 packed_fraction) {
    f32 f = RP_MIN(kUnitMax, InvLerp(0.0f, 65535.0f, packed_fraction));
    f = MaxF(f, 0.0f);
    return f;
}

// Unused replay header decoder. Clamps packed_fraction / 65535 to [0, 1] and blends lo to hi for bounce.
static inline f32 Unpack(u32 packed_fraction, f32 lo, f32 hi) {
    const f32 f = ReplayFraction(packed_fraction);
    return Lerp(lo, hi, f);
}

// Unused packet playback helper. Maps the clamped replay fraction to wheel speed from -300 to 300.
static inline f32 UnpackWheelSpeed(u32 packed_fraction) {
    const f32 f = ReplayFraction(packed_fraction);
    return kReplayWheelSpeedMin + f * kReplayWheelSpeedSpan;
}


// Unused replay header blend. Multiplies b minus a by t before adding a.
static inline f32 LerpScaleFirst(f32 a, f32 b, f32 t) {
    b = t * (b - a);
    return a + b;
}

// Zeros the heap and frame pointers, size, unk8 through unk14, capacity, head and tail.
FramePool::FramePool(void) {
    heap = 0;
    size = unk8 = unkC = unk10 = unk14 = 0;
    frames = 0;
    capacity = head = tail = 0;
}

// FreePhysReplay destroys the replay's frame pool, freeing its heap and frame array.
FramePool::~FramePool(void) {
    delete heap;
    heap = 0;
    size = unk8 = unkC = unk10 = unk14 = 0;
    delete[] frames;
    frames = 0;
    capacity = head = tail = 0;
}

// Allocates replay frames and a virtual memory heap, then resets the pool.
void FramePool::Initialize(u32 frame_count, s32 heap_size) {
    capacity = frame_count;
    frames = new ("FramePool::mFrames") ReplayFrame[frame_count];
    size = heap_size;
    heap = VirtualMemoryCreate(heap_size);
    Reset();
}

// Sets each time to -1, unk4 and handle to 0, unk8 and unk14 to 0, unkC and unk10 to size, head and tail to 0.
// The heap's Reset runs but does nothing (vmem.cpp).
void FramePool::Reset(void) {
    for (u32 i = 0; i < capacity; i++) {
        frames[i].time = -1;
        frames[i].unk4 = 0;
        frames[i].handle = 0;
    }
    unk8 = 0;
    unkC = size;
    unk10 = size;
    unk14 = 0;
    head = 0;
    tail = 0;
    heap->Reset();
}

// The unused packet reader would take a frame slot directly by index, with no wrap or bounds check here.
ReplayFrame* FramePool::GetFrame(u32 i) { return &frames[i]; }

// The unused packet reader would start at the head slot to find the first timestamp or count forward by frames.
u32 FramePool::GetFirstIndex(void) { return head; }

// The unused packet reader would take the slot before the tail, wrapping zero to the last slot.
u32 FramePool::GetLastIndex(void) { return GetPrevIndex(tail); }

// Unused packet playback helper. Returns the next frame index, wrapping to zero at capacity.
u32 FramePool::GetNextIndex(u32 i) {
    return (i + 1 < capacity) ? i + 1 : 0;
}

// Unused packet playback helper. Returns the previous frame index, wrapping zero to capacity minus one.
u32 FramePool::GetPrevIndex(u32 i) {
    return (i != 0) ? i - 1 : capacity - 1;
}

// Unused: the reader counts equal indices as a full ring (50), even with every slot still at time -1.
u32 FramePool::GetCount(void) {
    if (head < tail) {
        return tail - head;
    }
    return tail + (capacity - head);
}

// Supplies 1 MiB for a duration estimate. The pool actually gets 50 frames and a 0x5000-byte heap.
s32 Replay::GetMaxSize(void) { return 0x100000; }

// n and secs only feed the message: the pool always gets 50 frames and 0x5000 bytes.
void Replay::CalculateBufferSize(s32* dataSize, s32* frames, u32 avail) {
    int n = avail / ((GetRacerCount() + 1) * 0x44 + 0xC);
    n = MinI(n, 0x7E90);
    *dataSize = 0x5000;
    int secs = n / 9;
    *frames = 50;
    DebugPrint("replay: Allocing %d:%2.2ds (%dK) frames and %dK data (%dK avail)", secs / 60, secs % 60,
                *frames * sizeof(ReplayFrame) / 1024, *dataSize / 1024, avail / 1024);
}

// Initializes the replay pool with 50 frames and a 0x5000-byte heap, then leaves replay disabled.
Replay::Replay(void) {
    s32 dataSize;
    s32 frames;
    CalculateBufferSize(&dataSize, &frames, GetMaxSize());
    pool.Initialize(frames, dataSize);
    enabled = 0;
}

// The destructor body is empty. The frame pool member releases the packet heap and frame array.
Replay::~Replay(void) {}

// Sets the queue flag checked by HasFrames. This does not switch physics to packet playback.
void Replay::Enable(void) { enabled = 1; }

// Unused: returns 0 unless HasFrames (in effect, enabled). Otherwise gets the heap addresses for this sample and
// the next (reuses the first address at the end), sets *t to the fraction of six ticks elapsed and returns 1.
// VirtualMemory::Lock adds the handle to the base address and ignores the flags (0x2200).
int Replay::LockFrames(u8** frame_before, u8** frame_after, f32* t, s32 time) {
    if (!HasFrames()) {
        return 0;
    }
    u32 i = GetFrameIndexAt(time);
    s32 h = GetFrame(i)->handle;
    *frame_before = pool.heap->Lock(h, 0x2200);
    if (IsAtEnd(time)) {
        *frame_after = *frame_before;
    } else {
        h = GetFrameAfter(i)->handle;
        *frame_after = pool.heap->Lock(h, 0x2200);
    }
    *t = GetFrameFraction(time);
    return 1;
}

// Unused: calls the empty Unlock on this handle and the next, even when LockFrames reused the first address.
void Replay::UnlockHandles(s32 time) {
    u32 i = GetFrameIndexAt(time);
    s32 handle = GetFrame(i)->handle;
    pool.heap->Unlock(handle);
    handle = GetFrameAfter(i)->handle;
    pool.heap->Unlock(handle);
}

// Unused packet playback test. Requires an enabled Replay and a nonzero pool count. Equal indices count as capacity.
int Replay::HasFrames(void) {
    return pool.GetCount() && enabled;
}

// Unused packet playback helper. Returns the timestamp at the frame pool head.
s32 Replay::GetStartTime(void) {
    return pool.GetFrame(pool.GetFirstIndex())->time;
}

// Unused packet playback helper. Returns the timestamp of the slot before the tail, wrapping if needed.
s32 Replay::GetEndTime(void) {
    return pool.GetFrame(pool.GetLastIndex())->time;
}

// The unused packet reader would treat the final timestamp itself and all later times as the end.
int Replay::IsAtEnd(s32 time) { return time >= GetEndTime(); }

// The unused packet reader would look up a frame by pool index to lock or unlock its data.
ReplayFrame* Replay::GetFrame(u32 i) { return pool.GetFrame(i); }

// Unused packet playback helper. Returns the next frame slot with wraparound and no replay end check.
ReplayFrame* Replay::GetFrameAfter(u32 i) {
    return pool.GetFrame(pool.GetNextIndex(i));
}

// Unused: steps around the ring from its head, one slot per six ticks since the first sample.
u32 Replay::GetFrameIndexAt(s32 time) {
    int elapsed_ticks = time - GetStartTime();
    u32 i = pool.GetFirstIndex();
    int n = elapsed_ticks / 6;
    while (n--) {
        i = pool.GetNextIndex(i);
    }
    return i;
}

// The unused packet reader would blend by (ticks since the first sample % 6) / 6.0, with no clamping.
f32 Replay::GetFrameFraction(s32 time) { return ((time - GetStartTime()) % 6) / 6.0f; }

// The packed wheel speed spans [-300, 300]; the bounces span [-4, 4].
namespace {

const f32 kUnitMax = 1.0f;
const f32 kReplayWheelSpeedMin = -300.0f;
const f32 kReplayWheelSpeedSpan = 600.0f;

}  // namespace

// Unused packet playback helper. Copies unk0 and lap from the first packet and blends wheel speed and X/Z bounce.
void InterpolateHeaderPacket(PhysStats* header, const HeaderPacket* from, const HeaderPacket* to, f32 t) {
    header->unk0 = from->unk0;
    header->lap = from->lap;
    header->driven_wheel_speed =
        LerpScaleFirst(UnpackWheelSpeed(from->driven_wheel_speed), UnpackWheelSpeed(to->driven_wheel_speed), t);
    header->bounce_x = LerpScaleFirst(Unpack(from->bounce_x, -4.0f, 4.0f), Unpack(to->bounce_x, -4.0f, 4.0f), t);
    header->bounce_z = LerpScaleFirst(Unpack(from->bounce_z, -4.0f, 4.0f), Unpack(to->bounce_z, -4.0f, 4.0f), t);
}

// Unused packet playback helper. Copies unk0 and lap, then blends driven wheel speed and both bounce components.
void ApplyReplayHeaderBlend(const HeaderPacket* from, const HeaderPacket* to, f32 t) {
    InterpolateHeaderPacket(GetPhysStats(), from, to, t);
}

// Unused: see top. With the queue enabled, blend the header at gPhysicsFrame, then pass both packets to each
// rigid body. When the first frame's address changes, read its events up to the first type >= 16 or missing
// handler. At or past the last timestamp, request a pause.
void ProcessReplayData(CollVolume** list, int n) {
    if (gPhysicsReplay == 0 || !gPhysicsReplay->HasFrames()) {
        return;
    }
    u8* frame_before;
    u8* frame_after;
    f32 t;
    if (gPhysicsReplay->LockFrames(&frame_before, &frame_after, &t, gPhysicsFrame)) {
        u8* start = frame_before;
        ApplyReplayHeaderBlend((HeaderPacket*)frame_before, (HeaderPacket*)frame_after, t);
        frame_before += sizeof(HeaderPacket);
        frame_after += sizeof(HeaderPacket);
        for (int i = 0; i < n; i++) {
            CollVolume* replay_obj = list[i];
            if (replay_obj && replay_obj->IsRigidBody()) {
                s32 sizeA = -1;
                s32 sizeB = -1;
                replay_obj->ApplyPackets((const RPacket*)frame_before, (const RPacket*)frame_after, t, &sizeA, &sizeB);
                frame_before += sizeA;
                frame_after += sizeB;
            }
        }
        if (gLastReplayData != start) {
            for (;;) {
                if (*frame_before >= 16) {
                    break;
                }
                ReplayEventHandler h = gReplayEvents.handlers[*frame_before];
                if (!h) {
                    break;
                }
                frame_before += h(frame_before + 1, gReplayEventArgument) + 1;
            }
        }
        gLastReplayData = start;
        gPhysicsReplay->UnlockHandles(gPhysicsFrame);
    }
    if (gPhysicsReplay->IsAtEnd(gPhysicsFrame)) {
        PausePhysics();
    }
}

// Always 0 in the game: only ResetPhysReplay writes gPhysicsPacketPlayback, with 0.
int IsPhysicsPacketPlayback(void) { return gPhysicsPacketPlayback; }

// Clears replay handlers and the replay pointer, keeps packet playback off and sets the event argument to 3.
void ResetPhysReplay(void) {
    memset(gReplayEvents.handlers, 0, sizeof(gReplayEvents.handlers));
    gReplayEvents.unk200 = 0;
    gReplayEvents.unk204 = 0;
    gPhysicsReplay = 0;
    gPhysicsPacketPlayback = 0;
    gReplayEventArgument = 3;
}

// Allocates a disabled Replay after a silent DebugPrint call. Enabling it leaves packet playback off.
void CreateReplay(void) {
    DebugPrint("replay: done creating");
    gPhysicsReplay = new ("ReplayPacketQueue::recording") Replay;
}

// Runs but does nothing when AddPhob adds a rigid body.
void PhysReplayAddBody(void* p) {}

// Deletes the physics replay if present and clears the global pointer.
void FreePhysReplay(void) {
    if (gPhysicsReplay) {
        delete gPhysicsReplay;
        gPhysicsReplay = 0;
    }
}

// Enables the packet queue on entry to post-race physics. Packet playback stays off.
void EnablePhysicsReplay(void) { gPhysicsReplay->Enable(); }

// Runs but does nothing after UpdatePhobs updates the active objects.
void PhysReplayRecordBodies(CollVolume** list, int n) {}

// Runs but does nothing for impact and sound messages from ProcessCollisionResponse.
void PhysReplayRecordMessage(int, const void*, int) {}

// Registers a handler by event type even though the physics packet reader never dispatches these events in play.
void PhysReplayInstallEventHandler(int type, ReplayEventHandler handler) { gReplayEvents.handlers[type] = handler; }

// Clears the first matching callback slot from the 16 replay event
// handlers and calls GamePanic if the handler is not registered.
void PhysReplayUninstallEventHandler(ReplayEventHandler handler) {
    for (int i = 0; i < 16; i++) {
        if (gReplayEvents.handlers[i] == handler) {
            gReplayEvents.handlers[i] = 0;
            return;
        }
    }
    GamePanic("PhysReplayUninstallEventHandler: couldn't find handler 0x%x!", handler);
}
