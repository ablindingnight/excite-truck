// The game tracks its own performance automatically. Players cannot open the profiler or see its results.
// From startup, a background task adds up the microseconds between readings. Separate counters track
// completed video frames and physics updates. Even a physics update that leaves the race paused counts.
// Race setup clears all three totals. The next time interval still starts at the previous clock reading.
// Retry, Restart and replay within that race keep counting. The profiler saves no individual timings for a report.
// Unused: no menu or button opens the profiler screen. It would draw nothing and ignore every key.
// The title screen and menus run in a loop that never returns to the cleanup that would stop the background task.
// Resetting or switching off the Wii follows a separate path.
// Talks to: kernel, bg, sysupdate, vidsetup, phystask, gameloop, mem.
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
    // Stays 0 in gProfTraceSlots, so ActivateProfTraces does nothing.
    s32 count;     // offset 0x8
    T storage[N];  // offset 0xC
};

struct ProfSlot {
    u8 pad0[0x10];
    // counters and used are only ever zeroed; active is set but never read.
    s32 counters[10];  // offset 0x10
    u8 pad38[0x41 - 0x38];
    u8 used;    // offset 0x41
    u8 active;  // offset 0x42
    u8 pad43[0x48 - 0x43];
};

struct ProfWatch {
    // No watch is ever set up: active stays 0 and target NULL.
    u8 active;  // offset 0x0
    u8 pad1[0x24 - 0x1];
    s32* target;  // offset 0x24
    u8 pad28[0x2C - 0x28];
};

typedef void (*ProfCallback)(int);

struct ProfTrace {
    // Nothing writes the trace entries (file, line, time).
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

// Unused profiler stub. It registers no callback and its diagnostic produces no output.
void ProfAddCallback(const char* name) { DebugPrint("prof: out of room for callbacks (%s)", name); }

// Unused profiler stub. It leaves the callback table untouched and its removal diagnostic is silent.
void ProfRemoveCallback(const char* name) { DebugPrint("prof: can't remove callback %s", name); }

// Unused timing report. It would pass an average in microseconds to the silent debug printer.
void ProfReportHR(const char* name, s32 usec) { DebugPrint("hrprof: %7d usec avg for %s", usec, name); }

// Unused stub for starting a profile. It claims no timing slot and the diagnostic is silent.
void ProfBegin(const char* name) { DebugPrint("prof: out of profs for %s", name); }

// Unused trace restart stub. It prints nothing and leaves trace state unchanged.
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

// Removes the ProfUpdate task. The trace count stays zero, so the silent DebugPrint calls never run.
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

// Unused name lookup. Negative indices give the string "Not Profiled" and all other indices give a null pointer.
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

// Reads the millisecond clock. Race teardown and the render counter's zero case both discard the result.
u32 ProfGetMilliseconds(void) { return GetMilliseconds(); }

// Empty draw callback for profiler mode 8, which the game never selects.
void ProfModeDraw(void) {}

// The unselected profiler mode would leave every key unhandled.
int ProfModeKey(int) { return 0; }

// Empty profiling hook on allocation and on frees that pass the initial null check.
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

// Unused table of PC scan codes for A, B, F, Space, Left, Right, Up, Down and Enter, followed by 0xFF.
// The table remains in the data section even though no code reads it.
u8 gProfKeys[] = {0x1E, 0x30, 0x21, 0x39, 0xCB, 0xCD, 0xC8, 0xD0, 0x1C, 0xFF};
