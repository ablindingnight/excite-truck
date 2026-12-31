// Race/track registry: reads the track list from tracks.val, maps event
// type ids to names, and holds the camera-name strings. The "race:" prefix of its messages
// suggests race.cpp.
// Event types: zone, excite, freestyle, crush.
// Talks to: eve, cartype; used by the menus, arenabnd and the results screens.
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/eve.h"
#include "game/race.h"
#include "game/raceopts.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

struct EventType {
    // A kEvent* id; 0 ends gEventTypes.
    u32 id;
    // name is what FindEventType matches ("zone"), display_name what players see ("Zone").
    const char* name;
    const char* display_name;
};

struct TrackEntry {
    // The "name", "friendly_name" and "environ" of a "track" node in tracks.val.
    const char* name;
    const char* friendly_name;
    const char* environment;
};

// Unit-local (port ODR: other units define a different TrackList).
namespace {
struct TrackList {
    TrackEntry entries[40];  // offset 0x0
    u32 count;               // offset 0x1E0
    // tracks.val, kept loaded: the entries' strings are its values.
    ValueTable* table;       // offset 0x1E4
};
}  // namespace

TrackList gTrackListData;

EventType gEventTypes[] = {
    {kEventZone, "zone", "Zone"},
    {kEventExcite, "excite_beta_race", "Excite"},
    {kEventFreestyle, "freestyle", "Freestyle"},
    {kEventCrush, "crush", "Crush"},
    {0, NULL, NULL},
};

// Compares two track entries by name without regard to case for the track list sort.
int CompareTracks(const void* a, const void* b) {
    return strcasecmp(((const TrackEntry*)a)->name, ((const TrackEntry*)b)->name);
}

// Reads the "track" nodes of tracks.val (name, and friendly_name and environ, which default to ""; reaching 40 tracks
// is a fatal error, so at most 39 load) and sorts them by name, ignoring case.
void LoadTracks(void) {
    gTrackListData.table = LoadValueTable("tracks.val");
    gTrackListData.count = 0;
    int i = 0;
    for (;;) {
        ValueNode* track = gTrackListData.table->GetChild(i++);
        if (track == NULL) {
            break;
        }
        if (strcasecmp(track->GetName(), "track") == 0) {
            gTrackListData.entries[gTrackListData.count].name = track->GetValue("name");
            gTrackListData.entries[gTrackListData.count].friendly_name = track->GetString("friendly_name", "");
            gTrackListData.entries[gTrackListData.count].environment = track->GetString("environ", "");
            if (++gTrackListData.count >= 40) {
                GamePanic("race: Too many tracks!");
                break;
            }
        }
    }
    qsort(gTrackListData.entries, gTrackListData.count, sizeof(TrackEntry), CompareTracks);
}

// Frees the track value table and clears its pointer. The entry count stays unchanged until the next load.
void FreeTracks(void) {
    FreeValueTable(gTrackListData.table);
    gTrackListData.table = NULL;
}

// Loads tracks, resets tires and tweaks, then loads arcade events.
void RaceInit(void) {
    LoadTracks();
    ResetTiresAndTweaks();
    LoadArcadeEves();
}

// Unloads events, ends car type handling and frees tracks in that order.
void RaceShutdown(void) {
    UnloadEves();
    CarTypeEnd();
    FreeTracks();
}

// The name of an event type id; an unknown id is a fatal error.
const char* GetEventTypeName(u32 type) {
    for (EventType* e = gEventTypes; e->id != 0; e++) {
        if (e->id == type) {
            return e->name;
        }
    }
    GamePanic("race: can't find event type for 0x%x", type);
    return "?";
}

// The display name of an event type id; an unknown id is a fatal error.
const char* GetEventTypeDisplayName(u32 type) {
    for (EventType* e = gEventTypes; e->id != 0; e++) {
        if (e->id == type) {
            return e->display_name;
        }
    }
    GamePanic("race: can't find event type for 0x%x", type);
    return "unknown";
}

// The id of the event type with that name, or 0 (with a message).
u32 FindEventType(const char* name) {
    u32 id;

    for (EventType* e = gEventTypes; (id = e->id) != 0; e++) {
        if (strcmp(e->name, name) == 0) {
            return id;
        }
    }
    DebugPrint("race: No such event identifier: \"%s\"", name);
    return 0;
}

// Stripped from ET; only its strings remain.
const char* GetSkillName(int skill) {
    switch (skill) {
    case 0:
        return "1 Rookie";
    case 1:
        return "3 Veteran";
    default:
        return "5 Legend";
    }
}

// Returns the track list count. FreeTracks leaves it unchanged until the next load.
int GetTrackCount(void) {
    return gTrackListData.count;
}

const char* GetTrackName(int idx);

// The index of the track with that name (ignoring case), or -1.
int FindTrack(const char* name) {
    for (int i = 0; i < GetTrackCount(); i++) {
        if (strcasecmp(name, GetTrackName(i)) == 0) {
            return i;
        }
    }
    return -1;
}

// Returns the indexed track list name or "invalid" if the index is outside the list.
const char* GetTrackName(int idx) {
    if (idx >= 0 && idx < (int)gTrackListData.count) {
        return gTrackListData.entries[idx].name;
    }
    return "invalid";
}

// Returns the friendly name for a case-insensitive track match without checking for a failed lookup.
const char* GetTrackFriendlyName(const char* name) {
    return gTrackListData.entries[FindTrack(name)].friendly_name;
}

// Returns the environment for a case-insensitive track match without checking for a failed lookup.
const char* GetTrackEnviron(const char* name) {
    return gTrackListData.entries[FindTrack(name)].environment;
}

// The event's lap count, or 200 when the options' flags & 1 is set.
s32 GetEventLaps(const RaceOpts* obj) {
    if ((obj->flags & 1) == 0) {
        return GetEvent(obj->event)->laps;
    } else {
        return 200;
    }
}

// Sets the event to -1 and the type, flags, level and difficulty to 0.
void ClearEventRef(RaceOpts* obj) {
    obj->event = -1;
    obj->type = 0;
    obj->flags = 0;
    obj->level = 0;
    obj->difficulty = 0;
}

// Clears the reference, then copies the id and type of event id.
void SetEventRefFromId(RaceOpts* obj, s32 id) {
    ClearEventRef(obj);
    EventInfo* src = GetEvent(id);
    obj->event = src->id;
    obj->type = src->type;
}

// Twelve separate statics, not an array, as in the original.
static LocString s_cameraCockpit("CameraNames:Cockpit");
static LocString s_cameraBumper("CameraNames:Bumper");
static LocString s_cameraChassis("CameraNames:Chassis");
static LocString s_cameraRear("CameraNames:Rear");
static LocString s_cameraNearChase("CameraNames:NearChase");
static LocString s_cameraChase("CameraNames:Chase");
static LocString s_cameraFarChase("CameraNames:FarChase");
static LocString s_cameraRearChase("CameraNames:RearChase");
static LocString s_cameraOverhead("CameraNames:Overhead");
static LocString s_cameraAerial("CameraNames:Aerial");
static LocString s_cameraBlimp("CameraNames:Blimp");
static LocString s_cameraTV("CameraNames:TV");

// Unused 512-byte region retained in this unit's BSS. Its size alone does not identify an element type.
u8 lbl_8034F1B0[0x200];
