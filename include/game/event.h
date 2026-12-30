// Event storage, handler registration, and dispatch.
#ifndef GAME_EVENT_H
#define GAME_EVENT_H

#include "game/common.h"
#include "game/physmsg.h"

// DispatchEventQueue supplies a read-only byte payload; handlers return its size.
typedef int (*EventHandler)(const void* event_data);

// EventQueue stores a length followed by up to 0x1000 payload bytes.
struct EventQueue {
    // Copies only the bytes in use. Defined in physics.cpp.
    EventQueue& operator=(const EventQueue& src);

    // Bytes in use, including one type byte per event.
    s32 size;
    u8 data[0x1000];  // Each type byte precedes its payload. The last handler supplies the payload length.
};

// The event registry in eve.cpp. The enabled flag follows the settings pointer.
// The full entry is 0x28 bytes, including tail padding.
struct EventInfo {
    int IndexInTrack(void);

    s32 id;           // offset 0x0
    s32 track;        // offset 0x4
    u32 type;         // offset 0x8
    // Event laps, zero if omitted. The beta time limit and the loading screen goals both use this count.
    s32 laps;         // offset 0xC
    s32 drivers;      // offset 0x10: number of racers
    u32 terrain;      // offset 0x14
    // ParseTrack stores rounds with a default of 1. Race code never reads this field.
    s32 rounds;       // offset 0x18
    // ParseTrack stores purse with a default of 1000. Award code never reads this field.
    s32 purse;        // offset 0x1C
    ValueNode* node;  // offset 0x20: the event's settings
    u8 enabled;       // offset 0x24
};

// ParseTrack reads the track file name and the display title separately.
struct Track {
    s32 index;          // offset 0x0
    // ParseTrack stores the league index or zero. No game code uses this field to choose a league.
    s32 league;         // offset 0x4
    char name[0x20];    // offset 0x8
    char title[0x40];   // offset 0x28
    s32 sort_major;     // offset 0x68
    s32 sort_minor;     // offset 0x6C
    s32 events;         // offset 0x70
    s32 car_class;      // offset 0x74
    f32 size;          // offset 0x78
    ValueNode* chassis; // offset 0x7C
    ValueNode* node;    // offset 0x80
};

void ClearEventHandlers(void);
void RegisterEventHandler(EventHandler h, u8 type);
void EventUnInstallHandler(EventHandler h);
void DispatchEventQueue(EventQueue* q);
void EventEndWorld(void);

#endif
