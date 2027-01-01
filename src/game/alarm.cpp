// Race alarms never go off. Race setup makes room for 64 alarms, but nothing schedules one.
// Each unpaused physics tick checks the empty queue. Resetting race physics clears the count and keeps
// the storage. Race cleanup frees the storage.
// Talks to: phystask, physics.
#include "game/mem.h"
#include "game/physics.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/alarm.h"


struct AlarmEvent {
    // Unused: the physics tick when the alarm would come due.
    s32 time;                         // offset 0x0
    // Unused: when due, the alarm would pass its three saved numbers to the action chosen for it.
    void (*fn)(s32 a, s32 b, s32 c);  // offset 0x4
    s32 a;                            // offset 0x8
    s32 b;                            // offset 0xC
    s32 c;                            // offset 0x10
};


AlarmEvent* gAlarmEvents;
s32 gAlarmEventCount;

// Makes room for 64 alarms and starts the count at zero. Nothing adds an alarm.
void InitializeAlarmEvents(void) {
    gAlarmEvents = new ("alarm_event") AlarmEvent[64];
    gAlarmEventCount = 0;
}

// Deletes the alarm event array and nulls its pointer without resetting the event count.
void FreeAlarmEvents(void) {
    delete[] gAlarmEvents;
    gAlarmEvents = 0;
}

// Clears the count and keeps room for 64 alarms when race physics resets.
void ClearAlarmEvents(void) { gAlarmEventCount = 0; }

// Runs but does nothing: the queue stays empty. The game would run and remove alarms from the front in order,
// shifting the rest forward after each one and stopping at the first alarm due on a later tick.
void ProcessAlarmEvents(void) {
    s32 now = gPhysicsFrame;
    while (gAlarmEventCount > 0) {
        AlarmEvent* event = gAlarmEvents;
        if (now < event->time) {
            break;
        }
        event->fn(event->a, event->b, event->c);
        gAlarmEventCount--;
        for (int i = 0; i < gAlarmEventCount; i++) {
            gAlarmEvents[i] = gAlarmEvents[i + 1];
        }
    }
}
