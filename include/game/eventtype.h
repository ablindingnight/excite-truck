#ifndef GAME_EVENTTYPE_H
#define GAME_EVENTTYPE_H

// RaceOpts::type / EventInfo::type: the event kind, named by gEventTypes (race.cpp). kEventRaceFlag is
// set in every type except kEventZone. (EventType is the gEventTypes entry struct.)
enum EventTypeId {
    kEventRaceFlag = 0x100,
    kEventZone = 0x180201,       // "zone"
    kEventExcite = 0x180302,     // "excite_beta_race", the main race
    kEventFreestyle = 0x180303,  // "freestyle"
    kEventCrush = 0x180304       // "crush"
};

#endif
