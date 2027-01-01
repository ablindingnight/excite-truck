// Background tasks keep controls, sound, loading and saves moving during system updates.
// The game checks the HOME Menu first. A normal update runs the tasks if more than 16 milliseconds
// have passed since the last run began. An immediate update skips the wait.
// Tasks run in list order. Removing a task before its turn during a run still lets it take that turn.
// After the run, the game fills each gap with the last remaining task, which can change the order.
// All tasks share a limit of ten. Trying to add an eleventh stops the game.
// Talks to: sysupdate, kernel, joy, res, rmemcard, soundmgr, engsnd, musicplr, sdmp3, gx, prof.
#include "game/bg.h"
#include "game/common.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/bgobject.h"


struct BgTask {
    // Clears name, fn, obj and dead to zero.
    BgTask(void) {
        name = 0;
        fn = 0;
        obj = 0;
        dead = 0;
    }

    // Function run by the task; 0 for an object task.
    BgFunc fn;         // offset 0x0
    // Object whose Update is the task when fn is 0.
    BgObject* obj;     // offset 0x4
    // Name the task was added under; CheckForUnfreedHooks hands it to DebugPrint, which is silent here.
    const char* name;  // offset 0x8
    // Removal during a pass marks this task for cleanup afterwards. A pending turn in the same pass still runs.
    u8 dead;           // offset 0xC

    // Matches a function registration for removal only when its object slot is empty.
    int IsFunc(BgFunc f) { return fn == f && obj == 0; }
    // Matches the registered object by address and requires an empty function slot.
    int IsObj(BgObject* o) { return fn == 0 && obj == o; }
};

class BgTasks {
public:
    // Starts the background task list with no entries and its running flag clear.
    BgTasks(void) {
        running = 0;
        count = 0;
    }
    // During a background update, removal only marks the task dead.
    // After the callbacks finish, the last task fills the vacated slot.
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

    // Removes only the first matching function task. During a background
    // update the task stays in its slot until the cleanup pass.
    void RemoveFunc(BgFunc fn) {
        int i;
        for (i = 0; i < count; i++) {
            if (tasks[i].IsFunc(fn)) {
                RemoveAt(i);
                return;
            }
        }
    }
    // Removes only the first task for this object. The update loop defers
    // closing the gap until all callbacks have run.
    void RemoveObj(BgObject* obj) {
        int i;
        for (i = 0; i < count; i++) {
            if (tasks[i].IsObj(obj)) {
                RemoveAt(i);
                return;
            }
        }
    }

    // 1 while UpdateBackgroundTasks runs the tasks: RemoveAt then only marks them dead.
    u8 running;        // offset 0x0
    s32 count;         // offset 0x4
    // Task slots in use up to count; removal moves the last one into the gap.
    BgTask tasks[10];  // offset 0x8
};


BgTasks gBackgroundTasks;
s32 gBgLastRunTime;  // last run time

// Runs every task in order (a function, or an object's Update), then removes the ones marked dead while it ran, and
// stores the time.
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

// The global task list is already initialized. Kernel startup leaves any registered callbacks in place.
void BgBegin(void) {}

// Adds a function as a task; the 11th is a fatal error.
void RegisterBackgroundTask(BgFunc fn, const char* name) {
    bool ok = gBackgroundTasks.count < 10;
    if (ok) {
        BgTask* task = &gBackgroundTasks.tasks[gBackgroundTasks.count++];
        task->fn = fn;
        task->obj = 0;
        task->name = name;
        task->dead = 0;
    }
    if (!ok) {
        GamePanic("bg: too many tasks (adding %s)", name);
    }
}

// Adds an object whose Update is called as a task; the 11th is a fatal error.
void RegisterBgTaskObject(BgObject* obj, const char* name) {
    bool ok = gBackgroundTasks.count < 10;
    if (ok) {
        BgTask* task = &gBackgroundTasks.tasks[gBackgroundTasks.count++];
        task->fn = 0;
        task->obj = obj;
        task->name = name;
        task->dead = 0;
    }
    if (!ok) {
        GamePanic("bg: too many task objects (adding %s)", name);
    }
}

// Removes the first match. During dispatch it can still run this pass before the final sweep removes it.
void RemoveBackgroundFunction(BgFunc fn) { gBackgroundTasks.RemoveFunc(fn); }

// During an update, removing an object marks its slot for cleanup without skipping its pending callback.
void RemoveBgObject(BgObject* obj) { gBackgroundTasks.RemoveObj(obj); }

// Unused: would check for tasks left at shutdown without freeing them. The main menu keeps
// running, so the game never reaches this check.
void CheckForUnfreedHooks(void) {
    for (int i = 0; i < gBackgroundTasks.count; i++) {
        DebugPrint("bg: Unfreed hook! \"%s\"", gBackgroundTasks.tasks[i].name);
    }
}

// Runs callbacks immediately and restarts the millisecond interval used by the regular background check.
void UpdateBackgroundTasksNow(void) { UpdateBackgroundTasks(GetMilliseconds()); }

// Runs the tasks if more than 16 of GetMilliseconds' units have passed since the last run.
void UpdateBackgroundTasksIfDue(void) {
    s32 now = GetMilliseconds();
    if (now - gBgLastRunTime > 16) {
        UpdateBackgroundTasks(now);
    }
}
