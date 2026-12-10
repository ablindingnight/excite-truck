// Background tasks (0x80127B5C-0x801281A0, "bg:" in its messages): up to ten per-frame hooks, each a
// plain function or an object with an Update method, run once a frame (or when 16 ticks have passed);
// removals during a run are deferred. Names are guesses.
// Run through unk_80127398: UpdateSystem (when due) and UpdateSystemNow (at once, from FinishVideoFrame).
// Panics with "bg: too many tasks" when full. Main functions: RegisterBackgroundTask,
// RegisterBgTaskObject, UpdateBackgroundTasks. Tasks include joy, music, mp3, memcard and the sound manager.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/bgobject.h"

typedef void (*BgFunc)(void);

struct BgTask {
    BgTask(void) {
        name = 0;
        fn = 0;
        obj = 0;
        dead = 0;
    }

    BgFunc fn;         // offset 0x0
    BgObject* obj;     // offset 0x4
    const char* name;  // offset 0x8
    u8 dead;           // offset 0xC

    int IsFunc(BgFunc f) { return fn == f && obj == 0; }
    int IsObj(BgObject* o) { return fn == 0 && obj == o; }
};

class BgTasks {
public:
    BgTasks(void) {
        running = 0;
        count = 0;
    }
    void RemoveAt(int i) {
        if (i < 0 || i >= count) {
            return;
        }
        if (running) {
            tasks[i].dead = 1;
        } else {
            tasks[i] = tasks[--count];
        }
    }

    void RemoveFunc(BgFunc fn) {
        int i;
        for (i = 0; i < count; i++) {
            if (tasks[i].IsFunc(fn)) {
                RemoveAt(i);
                return;
            }
        }
    }
    void RemoveObj(BgObject* obj) {
        int i;
        for (i = 0; i < count; i++) {
            if (tasks[i].IsObj(obj)) {
                RemoveAt(i);
                return;
            }
        }
    }

    u8 running;        // offset 0x0
    s32 count;         // offset 0x4
    BgTask tasks[10];  // offset 0x8
};

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void DebugPrint(const char* fmt, ...);  // debug print
u32 GetMilliseconds(void);
}

BgTasks gBackgroundTasks;
s32 gBgLastRunTime;  // last run time

extern "C" {

void UpdateBackgroundTasks(u32 time) {
    BgTask* t;
    int i;
    gBackgroundTasks.running = 1;
    for (i = 0, t = gBackgroundTasks.tasks; i < gBackgroundTasks.count; t++, i++) {
        if (t->fn) {
            t->fn();
        } else if (t->obj) {
            t->obj->Update();
        }
    }
    gBackgroundTasks.running = 0;
    for (i = 0; i < gBackgroundTasks.count;) {
        if (gBackgroundTasks.tasks[i].dead) {
            gBackgroundTasks.RemoveAt(i);
        } else {
            i++;
        }
    }
    gBgLastRunTime = time;
}

void fn_80127C8C(void) {}

void RegisterBackgroundTask(BgFunc fn, const char* name) {
    bool ok = gBackgroundTasks.count < 10;
    if (ok) {
        BgTask* t = &gBackgroundTasks.tasks[gBackgroundTasks.count++];
        t->fn = fn;
        t->obj = 0;
        t->name = name;
        t->dead = 0;
    }
    if (!ok) {
        GamePanic("bg: too many tasks (adding %s)", name);
    }
}

void RegisterBgTaskObject(BgObject* obj, const char* name) {
    bool ok = gBackgroundTasks.count < 10;
    if (ok) {
        BgTask* t = &gBackgroundTasks.tasks[gBackgroundTasks.count++];
        t->fn = 0;
        t->obj = obj;
        t->name = name;
        t->dead = 0;
    }
    if (!ok) {
        GamePanic("bg: too many task objects (adding %s)", name);
    }
}

void RemoveBackgroundFunction(BgFunc fn) { gBackgroundTasks.RemoveFunc(fn); }

void RemoveBgObject(BgObject* obj) { gBackgroundTasks.RemoveObj(obj); }

void CheckForUnfreedHooks(void) {
    for (int i = 0; i < gBackgroundTasks.count; i++) {
        DebugPrint("bg: Unfreed hook! \"%s\"", gBackgroundTasks.tasks[i].name);
    }
}

void UpdateBackgroundTasksNow(void) { UpdateBackgroundTasks(GetMilliseconds()); }

void UpdateBackgroundTasksIfDue(void) {
    s32 now = GetMilliseconds();
    if (now - gBgLastRunTime > 16) {
        UpdateBackgroundTasks(now);
    }
}

}  // extern "C"
