#ifndef GAME_PATHEVENT_H
#define GAME_PATHEVENT_H
// The distinct events of the career path: eventpath.cpp fills the list, multievt.cpp's menus show it.
#include "game/simplearray.h"

// Path event keyed by ID. The event list combines unlocks for repeated IDs.
struct PathEvent {
    // Compares only the event id, so a search can find the same event under a different bracket.
    bool operator==(s32 key) const { return id == key; }
    // The contest's event id (EventId); the course screen finds, selects and names events by it, and == compares it.
    s32 id;               // offset 0x0
    // BuildPathEventList stores the bracket name for both Versus menus. Single Race uses EventFriendlyName instead.
    const char* bracket;  // offset 0x4
    s32 index;            // offset 0x8, the bracket's place in its path
    // Contest track name used to group events without regard to case. The friendly name is stored separately.
    const char* track;    // offset 0xC
    // Friendly name from the first occurrence of an event ID. Both multiplayer course copies use a limit of 50.
    const char* name;     // offset 0x10
    // True if any occurrence of this event has both bracket and contest open. Duplicate IDs keep earlier unlocks.
    u8 unlocked;          // offset 0x14
    // First bracket's gate flag. An unlocked gated event sets anyNew even when its track already has a group.
    u8 gated;             // offset 0x15
};

typedef SimpleArray<PathEvent> PathEventList;

void BuildPathEventList(PathEventList* list);

#endif
