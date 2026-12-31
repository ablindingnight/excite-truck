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

    // Index in the event table. Sorting tracks rewrites track, leaving this ID in its original slot.
    s32 id;           // offset 0x0
    // SortEves remaps the original track index. A make-your-own track in slot k becomes -1 - k.
    s32 track;        // offset 0x4
    // Code from event_type. With bit 0x400 set, ParseTrack rejects a driver count whose double exceeds MAX_CARS.
    u32 type;         // offset 0x8
    // Event laps, zero if omitted. The beta time limit and the loading screen goals both use this count.
    s32 laps;         // offset 0xC
    s32 drivers;      // offset 0x10: number of racers
    // ParseTrack falls back to opt_terrain for all ones, adds track bits and clears disabled bits. No later reader.
    u32 terrain;      // offset 0x14
    // ParseTrack stores rounds with a default of 1. Race code never reads this field.
    s32 rounds;       // offset 0x18
    // ParseTrack stores purse with a default of 1000. Award code never reads this field.
    s32 purse;        // offset 0x1C
    ValueNode* node;  // offset 0x20: the event's settings
    // FindTrackEvent counts enabled contests. All start enabled and the US tables supply no myo_eve entries to disable.
    u8 enabled;       // offset 0x24
};

// ParseTrack reads the track file name and the display title separately.
struct Track {
    // After sorting, regular tracks use their array slot and make-your-own tracks use -1 minus their slot.
    s32 index;          // offset 0x0
    // ParseTrack stores the league index or zero. No game code uses this field to choose a league.
    s32 league;         // offset 0x4
    // The track file name: the event's "track" value, at most 31 characters.
    char name[0x20];    // offset 0x8
    // Track name from name2 or name. ParseTrack combines it with the event type in a separate diagnostic label.
    char title[0x40];   // offset 0x28
    // First track sort key. ParseTrack sets both keys to 1, so CompareSortKeys ties every pair in the career sort.
    s32 sort_major;     // offset 0x68
    // Compared when sort_major ties. Both keys are 1 on every loaded track, so this comparison always returns zero.
    s32 sort_minor;     // offset 0x6C
    // Contest count. Make-your-own tracks transfer it to num_contests and clear it before disabling their events.
    s32 events;         // offset 0x70
    // US tracks omit car_class and get 1. An explicit class resolving to 6 would panic. No later field read.
    s32 car_class;      // offset 0x74
    // Always 12 (ParseTrack, no key), so GetEventSizeClass returns 1 and the large race camera projection never runs.
    f32 size;          // offset 0x78
    // No US track supplies chassis_allowed. ParseTrack would check the keys and pair count. No later field read.
    ValueNode* chassis; // offset 0x7C
    // The track's event-file node; AI skill, vehicle choice, track order and kiosk code read keys (vehicle_map ...).
    ValueNode* node;    // offset 0x80
};

void ClearEventHandlers(void);
void RegisterEventHandler(EventHandler h, u8 type);
void EventUnInstallHandler(EventHandler h);
void DispatchEventQueue(EventQueue* q);
void EventEndWorld(void);

#endif
