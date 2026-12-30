// Profiler ("prof:" in its messages), mostly stripped from the release build. It counts render frames and physics
// ticks and keeps a running time total. Shutdown removes its background task. Nothing sets the trace count, so the
// trace list is never printed.
// ProfUpdate is a background task. Talks to: kernel, bg.
#include "game/prof.h"
#include "game/bg.h"
#include <string.h>
#include "game/common.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"

template <typename T, int N>
class FixedArray {
public:
    // Points data at the embedded storage, sets capacity to N and starts with no entries.
    FixedArray(void) {
        data = storage;
        max = N;
        count = 0;
    }
    // For nonnegative i, returns a pointer i places back from the last element or null if i reaches the count.
    T* GetFromEnd(int i) {
        if (count - i - 1 >= 0) {
            return &data[count] - i - 1;
        }
        return 0;
    }

    T* data;       // offset 0x0
    s32 max;       // offset 0x4
    s32 count;     // offset 0x8
    T storage[N];  // offset 0xC
};

struct ProfSlot {
    u8 pad0[0x10];
    s32 counters[10];  // offset 0x10
    u8 pad38[0x41 - 0x38];
    u8 used;    // offset 0x41
    u8 active;  // offset 0x42
    u8 pad43[0x48 - 0x43];
};

struct ProfWatch {
    u8 active;  // offset 0x0
    u8 pad1[0x24 - 0x1];
    s32* target;  // offset 0x24
    u8 pad28[0x2C - 0x28];
};

typedef void (*ProfCallback)(int);

struct ProfTrace {
    const char* file;  // offset 0x0
    s32 line;          // offset 0x4
    s32 time;          // offset 0x8
};

ProfSlot gProfSlots[16];
// Two separate arrays, not one.
ProfCallback gProfCallbacks[4];
ProfWatch gProfWatches[16];
FixedArray<s32, 16> gProfTraceSlots;
struct ProfTraceBuffer {
    ProfTrace entries[3];
} ALIGN(8);
ProfTraceBuffer gProfileTraceBuffer;

u64 gProfTotalTime;  // total time
u64 gProfLastTime;  // last time
s32 lbl_8055DF28;  // written, never read
s32 lbl_8055DF2C;  // written, never read
s32 gPhysicsTickCounter;
s32 gProfFrameCount;
s32 lbl_8055DF38;  // written, never read
s32 lbl_8055DF3C;  // written, never read
u32 gProfFrameStart;  // frame start time
s32 gProfileTraceCount;  // trace count

void ProfUpdate(void);

// Marks every slot in the trace list as active.
void ActivateProfTraces(void) {
    s32* p;
    for (int i = 0; (p = gProfTraceSlots.GetFromEnd(i)) != 0; i++) {
        gProfSlots[*p].active = 1;
    }
}

// Stripped from ET; only their strings remain.
void ProfAddCounter(const char* name) { DebugPrint("prof: out of custom counters (%s)", name); }

void ProfAddCallback(const char* name) { DebugPrint("prof: out of room for callbacks (%s)", name); }

void ProfRemoveCallback(const char* name) { DebugPrint("prof: can't remove callback %s", name); }

void ProfReportHR(const char* name, s32 usec) { DebugPrint("hrprof: %7d usec avg for %s", usec, name); }

void ProfBegin(const char* name) { DebugPrint("prof: out of profs for %s", name); }

void ProfRestartTrace(void) { DebugPrint("prof: restarting trace system!"); }

// Clears the slots and callbacks, takes a first time reading, adds ProfUpdate as a background task and clears the
// totals; returns 1.
int InitializeProfileData(void) {
    memset(gProfSlots, 0, sizeof(gProfSlots));
    memset(gProfCallbacks, 0, sizeof(gProfCallbacks));
    ProfUpdate();
    RegisterBackgroundTask(ProfUpdate, "ProfUpdate");
    gProfTotalTime = 0;
    gPhysicsTickCounter = 0;
    gProfFrameCount = 0;
    return 1;
}

// Removes the ProfUpdate task, then, if any traces were taken, prints each one's time, the time to the next entry and
// its file and line.
void PrintProfileTraceList(void) {
    RemoveBackgroundFunction(ProfUpdate);
    if (gProfileTraceCount) {
        DebugPrint("=======================================================");
        DebugPrint("prof: trace list %d", gProfileTraceCount);
        for (int i = 0; i < gProfileTraceCount; i++) {
            DebugPrint(" %08d : %8d : %s:%d", gProfileTraceBuffer.entries[i].time,
                       gProfileTraceBuffer.entries[i + 1].time - gProfileTraceBuffer.entries[i].time,
                       gProfileTraceBuffer.entries[i].file, gProfileTraceBuffer.entries[i].line);
        }
        DebugPrint("=======================================================");
    }
}

// Stripped from ET; only their strings remain.
void ProfPrintLine(const char* indent, int width, const char* name, const char* label, f32 pct) {
    DebugPrint("  %s%-*.*s  %32.32s %10.2f%%*", indent, width, width, name, label, pct);
}

const char* ProfGetName(int index) { return index < 0 ? "Not Profiled" : 0; }

// Clears every slot's used flag and 10 counters, the total time, the frame and tick counters and four more counters,
// zeroes the value of each active watch, takes the frame start time and calls each callback that is set with 0.
void ResetProfileSlots(void) {
    for (int i = 0; i < 16; i++) {
        ProfSlot* s = &gProfSlots[i];
        s->used = 0;
        s->counters[9] = 0;
        s->counters[8] = 0;
        s->counters[7] = 0;
        s->counters[6] = 0;
        s->counters[5] = 0;
        s->counters[4] = 0;
        s->counters[3] = 0;
        s->counters[2] = 0;
        s->counters[1] = 0;
        s->counters[0] = 0;
    }
    gProfTotalTime = 0;
    gPhysicsTickCounter = 0;
    gProfFrameCount = 0;
    lbl_8055DF2C = 0;
    lbl_8055DF28 = 0;
    lbl_8055DF3C = 0;
    lbl_8055DF38 = 0;
    for (int i = 0; i < sizeof(gProfWatches) / sizeof(gProfWatches[0]); i++) {
        if (gProfWatches[i].active) {
            *gProfWatches[i].target = 0;
        }
    }
    gProfFrameStart = GetMilliseconds();
    for (int i = 0; i < 4; i++) {
        if (gProfCallbacks[i]) {
            gProfCallbacks[i](0);
        }
    }
}

// Resets the slots and activates the traced ones.
void ResetProf(void) {
    ResetProfileSlots();
    ActivateProfTraces();
}

u32 ProfGetMilliseconds(void) { return GetMilliseconds(); }

void ProfModeDraw(void) {}

int ProfModeKey(int) { return 0; }

void ProfOnMemOp(void) {}

// Adds the microseconds since the last call to the total time.
void ProfUpdate(void) {
    u64 now = GetMicroseconds();
    gProfTotalTime += now - gProfLastTime;
    gProfLastTime = now;
}

// Counts a render frame.
void ProfAdvanceRenderFrame(void) {
    if (++gProfFrameCount == 0) {
        ProfGetMilliseconds();
    }
}

// Returns the physics tick count so far, then counts one more.
s32 ProfAdvancePhysicsTick(void) { return gPhysicsTickCounter++; }

// PC keyboard scan codes (A, B, F, Space, Left, Right, Up, Down, Enter) and 0xFF (the use is unproven). Their
// user was stripped; the linker keeps the table because this unit addresses its .data from the section start.
u8 gProfKeys[] = {0x1E, 0x30, 0x21, 0x39, 0xCB, 0xCD, 0xC8, 0xD0, 0x1C, 0xFF};
