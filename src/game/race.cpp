// Race/track registry (0x80007D94-0x80008390): reads the track list from tracks.val, maps event
// type ids to names, and holds the camera-name strings. The "race:" prefix of its messages
// suggests race.cpp; the function names are guesses.
// Event types: zone, excite, freestyle, crush.
// Talks to: eve, cartype; used by the menus, arenabnd and the results screens.
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/eventtype.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void qsort(void* base, size_t num, size_t size, int (*cmp)(const void*, const void*));
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
void ResetTiresAndTweaks(void);
void fn_80279488(void);
}
void LoadArcadeEves(void);
void UnloadEves(void);

struct EventType {
    u32 id;
    const char* name;
    const char* display_name;
};

struct TrackEntry {
    const char* name;
    const char* friendly_name;
    const char* environment;
};

// Unit-local (port ODR: other units define a different TrackList).
namespace {
struct TrackList {
    TrackEntry entries[40];  // offset 0x0
    u32 count;               // offset 0x1E0
    ValueTable* table;       // offset 0x1E4
};
}  // namespace

struct Unk_8000822C {
    s32 id;     // offset 0x0
    s32 unk4;   // offset 0x4
    s32 unk8;   // offset 0x8
    s32 unkC;   // offset 0xC
    u32 flags;  // offset 0x10
};

TrackList gTrackListData;

EventType gEventTypes[] = {
    {kEventZone, "zone", "Zone"},
    {kEventExcite, "excite_beta_race", "Excite"},
    {kEventFreestyle, "freestyle", "Freestyle"},
    {kEventCrush, "crush", "Crush"},
    {0, NULL, NULL},
};

int CompareTracks(const void* a, const void* b) {
    return strcasecmp(((const TrackEntry*)a)->name, ((const TrackEntry*)b)->name);
}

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

void FreeTracks(void) {
    FreeValueTable(gTrackListData.table);
    gTrackListData.table = NULL;
}

void RaceInit(void) {
    LoadTracks();
    ResetTiresAndTweaks();
    LoadArcadeEves();
}

void RaceShutdown(void) {
    UnloadEves();
    fn_80279488();
    FreeTracks();
}

const char* GetEventTypeName(u32 type) {
    for (EventType* e = gEventTypes; e->id != 0; e++) {
        if (e->id == type) {
            return e->name;
        }
    }
    GamePanic("race: can't find event type for 0x%x", type);
    return "?";
}

const char* GetEventTypeDisplayName(u32 type) {
    for (EventType* e = gEventTypes; e->id != 0; e++) {
        if (e->id == type) {
            return e->display_name;
        }
    }
    GamePanic("race: can't find event type for 0x%x", type);
    return "unknown";
}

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

int GetTrackCount(void) {
    return gTrackListData.count;
}

const char* GetTrackName(int idx);

int FindTrack(const char* name) {
    for (int i = 0; i < GetTrackCount(); i++) {
        if (strcasecmp(name, GetTrackName(i)) == 0) {
            return i;
        }
    }
    return -1;
}

const char* GetTrackName(int idx) {
    if (idx >= 0 && idx < (int)gTrackListData.count) {
        return gTrackListData.entries[idx].name;
    }
    return "invalid";
}

const char* GetTrackFriendlyName(const char* name) {
    return gTrackListData.entries[FindTrack(name)].friendly_name;
}

const char* GetTrackEnviron(const char* name) {
    return gTrackListData.entries[FindTrack(name)].environment;
}

extern "C" s32 GetEventLaps(Unk_8000822C* obj) {
    if ((obj->flags & 1) == 0) {
        return GetEvent(obj->id)->laps;
    } else {
        return 200;
    }
}

extern "C" void ClearEventRef(Unk_8000822C* obj) {
    obj->id = -1;
    obj->unk4 = 0;
    obj->flags = 0;
    obj->unkC = 0;
    obj->unk8 = 0;
}

extern "C" void SetEventRefFromId(Unk_8000822C* obj, s32 id) {
    ClearEventRef(obj);
    EventInfo* src = GetEvent(id);
    obj->id = src->id;
    obj->unk4 = src->type;
}

// Twelve separate statics, not an array: MWCC then pools their .bss addresses off one base
// register in the static initializer, as in the original.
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

// A buffer whose user was stripped (type unproven); the linker keeps it because this unit addresses its .bss from
// the section start.
u8 lbl_8034F1B0[0x200];
