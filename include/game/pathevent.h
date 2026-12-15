#ifndef GAME_PATHEVENT_H
#define GAME_PATHEVENT_H
// The distinct events of the career path: eventpath.cpp fills the list, multievt.cpp's menus show it.
#include "game/simplearray.h"

struct PathEvent {
    s32 id;               // offset 0x0
    const char* bracket;  // offset 0x4
    s32 index;            // offset 0x8, the bracket's place in its path
    const char* track;    // offset 0xC
    const char* name;     // offset 0x10
    u8 unlocked;          // offset 0x14
    u8 gated;             // offset 0x15
};

typedef SimpleArray<PathEvent> PathEventList;

// Name unproven.
inline int FindPathEvent(const PathEventList& list, const s32& id) {
    for (int i = 0; i < list.count; i++) {
        const PathEvent& e = list.data[i];
        if (e.id == id) {
            return i;
        }
    }
    return -1;
}

extern "C" void BuildPathEventList(PathEventList* list);

#endif
