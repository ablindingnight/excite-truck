// The course list connects each race or set of lessons to a track and its rules. Several contests can
// share a track entry, and several entries can use the same track. The game reads eves.val
// and the ten files it names. The list in memory depends on which menu needs it.
// Startup loads the arcade list. A track entry without a mode belongs to that list alone.
// Tutorial looks up one event for each of its four lesson sets there. Excite Race, Challenge and Versus
// all use the career list. The separate multiplayer and challenge lists are unused.
// The arcade list contains 10 track entries and 49 contests. The career list contains 13 entries
// and 40 contests. These are the loaded lists, before the menus choose what to offer.
// Each contest needs a known event type. It supplies the lap count and car limit, with defaults
// of zero laps and eight cars. The track's terrain choices are added to the contest's choices
// before any terrain the contest disables is removed.
// Contests keep their numbers when tracks are sorted. The game updates each contest's track number.
// Unloading frees the source tables. The next load starts the counts over.
// Unused: custom tracks and the kiosk list in demo_eves.val. Normal startup skips the kiosk.
// Talks to: race, valtable, league, carclass, eventpath, pathcareer, chalpath, gamedo, tutorial, times.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/eve.h"
#include "game/race.h"
#include "game/carclass.h"
#include "game/cmdline.h"
#include "game/res.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/event.h"
#include "game/strcopy.h"
#include "game/strlist.h"

#include "game/league.h"
#include "game/evemode.h"



#define MAX_TRACKS 35
#define MAX_EVENTS 250
#define MAX_VAL_FILES 32
#define MAX_CONTESTS 64
#define MAX_CHASSIS_ALLOWED 7
#define MAX_CARS 8


struct ModeInfo {
    // The kEve* code LoadEves asks GetModeInfo for.
    s32 mode;          // offset 0x0
    // Mode word ("arcade", "career", ...) that IsEveAllowed looks for in a node's "mode" text.
    const char* name;  // offset 0x4
    // Eve file LoadEves reads first; every row names one (demo_eves.val for demo).
    const char* file;  // offset 0x8
    // 0 in every row and never read.
    s32 unkC;          // offset 0xC
    // Whether an eve node with no "mode" text is taken; 1 only for arcade.
    u8 default_allow;  // offset 0x10
    u8 check_names;    // offset 0x11: 1 for career; LoadEves then builds an unused "no name value" line per contest
};

struct MyoTrack {
    Track track;   // offset 0x0
    // FixupMyoEves moves the track's event count here; nothing reads it.
    s32 num_contests;     // offset 0x84
};

// An entry of the last eve array, which nothing in ET refers to.
struct UnkEve {
    MyoTrack myo;  // offset 0x0
    s32 unk88;     // offset 0x88
};

struct ValFiles {
    ValueTable* tables[MAX_VAL_FILES];  // offset 0x0
    s32 count;                          // offset 0x80
};

s32 gEveMode = kEveNone;

ModeInfo gModeInfo[] = {
    {kEveArcade, "arcade", "eves.val", 0, 1, 0},
    {kEveCareer, "career", "eves.val", 0, 0, 1},
    {kEveMulti, "multi", "eves.val", 0, 0, 0},
    {kEveDemo, "demo", "demo_eves.val", 0, 0, 0},
    {kEveChallenge, "challenge", "eves.val", 0, 0, 0},
};

u8 gEvesLoaded;           // loaded
s32 gTrackCount;          // tracks
s32 gEventCount;          // events
s32 gLoadedTrackCount;
s32 gLoadedEventCount;
ValueNode* gVideotestVehicleMap;   // videotest_e3_vehicle_map
s32 gMakeYourOwnTrackCount;          // make-your-own tracks
s32 lbl_8055D51C;  // written, never read

ValFiles gEveTables;
Track gTrackTable[MAX_TRACKS];
EventInfo gEventTable[MAX_EVENTS];
MyoTrack gMakeYourOwnTracks[MAX_TRACKS];
// Nothing uses it (its users were stripped); the linker keeps it because this unit addresses its .bss from the
// section start. MAX_TRACKS entries of 0x8C bytes fill the room up to racing's .bss.
UnkEve lbl_80356478[MAX_TRACKS];

void LoadEves(int mode);
void LoadEveFile(const char* name);
void SortEves(void);
void FixupMyoEves(void);

// Returns the gModeInfo entry (name, eve file, flags) for mode; panics when none (LoadEves and IsEveAllowed call it).
ModeInfo* GetModeInfo(int mode) {
    int i;

    for (i = 0; i < 5; i++) {
        if (mode == gModeInfo[i].mode) {
            break;
        }
    }
    if (i >= 5) {
        GamePanic("get_mode_info: can't find mode %d", mode);
    }
    return &gModeInfo[i];
}

// Loads the track and event tables in arcade mode.
void LoadArcadeEves(void) {
    LoadEves(kEveArcade);
}

// Loads the track and event tables in career mode.
void LoadCareerEves(void) {
    LoadEves(kEveCareer);
}

// Unused demo loader. Would load demo_eves.val for the kiosk loop, but main passes an empty command line.
void LoadDemoEves(void) {
    LoadEves(kEveDemo);
}

// Loads the track and event tables for the supplied mode through LoadEves.
void LoadModeEves(int mode) {
    LoadEves(mode);
}

// Frees each loaded eve file's table and marks the eves unloaded (gEveMode kEveNone); the track and event counts stay.
void UnloadEves(void) {
    int i;

    gEveMode = kEveNone;
    for (i = 0; i < gEveTables.count; i++) {
        FreeValueTable(gEveTables.tables[i]);
    }
    gEveTables.count = 0;
    gEvesLoaded = 0;
    gVideotestVehicleMap = NULL;
}

// Returns the current event mode, which is kEveNone at startup and after unloading.
int GetEveMode(void) {
    return gEveMode;
}

// Returns the track count excluding make-your-own tracks. Unloading leaves this count intact.
int GetNumTracks(void) {
    return gTrackCount;
}

// Return a track by its index. Unused: negative indices would select custom tracks, starting at -1.
Track* GetTrack(int i) {
    if (i >= 0) {
        return &gTrackTable[i];
    }
    return &gMakeYourOwnTracks[-1 - i].track;
}

// Returns the event count including disabled events. Unloading leaves this count intact.
int GetNumEvents(void) {
    return gEventCount;
}

// Returns a pointer to the event at the supplied index without checking bounds or the enabled flag.
EventInfo* GetEvent(int i) {
    return &gEventTable[i];
}

// Stripped from ET; only its strings remain.
EventInfo* FindReserveEvent(int track, int n) {
    int k = 0;
    int i;

    for (i = 0; i < gEventCount; i++) {
        if (track == gEventTable[i].track) {
            if (k == n) {
                return &gEventTable[i];
            }
            k++;
        }
    }
    GamePanic("Eve: Victor sucks.  Tried to find eve %d, reserve contest %d.", track, n);
    return NULL;
}

// Returns track's n-th enabled contest (n from 0; FixupMyoEves disables the make-your-own ones); panics when none.
EventInfo* FindTrackEvent(int track, int n) {
    int k = 0;
    int i;

    for (i = 0; i < gEventCount; i++) {
        if (track == gEventTable[i].track && gEventTable[i].enabled) {
            if (k == n) {
                return &gEventTable[i];
            }
            k++;
        }
    }
    GamePanic("Eve: Chris sucks.  Tried to find eve %d, contest %d.", track, n);
    return NULL;
}

// Looks up the indexed event's type in the display name table. An unknown type triggers GamePanic.
const char* GetEventDisplayName(int i) {
    return GetEventTypeDisplayName(GetEvent(i)->type);
}

// Returns size class 2 above 16 and class 1 otherwise.
int GetTrackSizeClass(f32 size) {
    if (size > 16.0f) {
        return 2;
    }
    return 1;
}

// Returns 2 if the event's track size exceeds 16 and 1 otherwise.
int GetEventSizeClass(int i) {
    return GetTrackSizeClass(GetTrack(GetEvent(i)->track)->size);
}

// Loads the eves for mode: its file, plus "drct2trk.val" and "pa_test.val" when those options are on; then sorts
// them and fixes up the make-your-own eves.
void LoadEves(int mode) {
    ModeInfo* info;

    LoadCarClassFile();
    info = GetModeInfo(mode);
    gVideotestVehicleMap = NULL;
    gEveMode = info->mode;
    gEventCount = 0;
    lbl_8055D51C = 0;
    gTrackCount = 0;
    gMakeYourOwnTrackCount = 0;
    if (info->file != NULL) {
        LoadEveFile(info->file);
    }
    if (OptDirectToTrack()) {
        LoadEveFile("drct2trk.val");
    }
    if (OptPaTest()) {
        LoadEveFile("pa_test.val");
    }
    SortEves();
    gLoadedTrackCount = gTrackCount;
    gLoadedEventCount = gEventCount;
    // Career only: builds a "contest has no name value" line for each contest and drops it; nothing tests for a name.
    if (info->check_names) {
        int i;

        for (i = 0; i < gLoadedEventCount; i++) {
            char buf[0x80];
            SafeSprintf(buf, sizeof(buf), "%s %s: %s contest has no name value", info->name,
                        gTrackTable[gEventTable[i].track].name, GetEventTypeName(gEventTable[i].type));
        }
    }
    FixupMyoEves();
    FreeCarClassFile();
    gEvesLoaded = 1;
}

// Whether ParseEveTable takes an "eve" or "myo_eve" node: yes under OptDirectToTrack; else when its "mode" text
// contains the current mode's name, or by the mode's default_allow (1 only for arcade) when it has no "mode".
BOOL IsEveAllowed(ValueNode* node) {
    if (OptDirectToTrack()) {
        return 1;
    }
    ModeInfo* info = GetModeInfo(gEveMode);
    const char* name = info->name;
    BOOL allowed = info->default_allow;
    const char* modes = node->GetString("mode", NULL);
    if (modes != NULL) {
        allowed = 0;
        if (strstr(modes, name) != NULL) {
            allowed = 1;
        }
    }
    return allowed;
}

void CheckNoField(const char* key, ValueNode* node, const char* what);

// Fills a Track from an "eve" or "myo_eve" node: league, "track" (which must exist), title, car_class and
// "chassis_allowed", panicking on bad values or contest-only keys; then adds each "contest" child to gEventTable
// (event_type, laps, max_cars, terrain, rounds, purse). A track with no contests panics.
void ParseTrack(Track* t, int index, ValueNode* node, const char* file) {
    char leagues[0x100];
    char title[0xC0];
    const char* chassis;
    const char* value;
    u32 terrain;
    ValueNode* child;
    int i;
    int j;

    memset(t, 0, sizeof(Track));
    t->index = index;
    // Resolve the track's league, name, car class, and optional chassis allow-list.
    ClearStringList(leagues, sizeof(leagues));
    for (i = 0; i < 4; i++) {
        const char* name = GetLeague(i)->name;
        AppendStringToList(leagues, sizeof(leagues), name);
    }
    const char* key = "league";
    t->league = node->Has(key) ? node->GetEnum(key, leagues) : 0;
    SafeStrCopy(t->name, node->GetValue("track"), sizeof(t->name));
    if (FindTrack(t->name) == -1) {
        GamePanic("Eve(%s):  I don't know track '%s'", file, t->name);
    }
    t->sort_minor = 1;
    t->sort_major = 1;
    strncpy(t->title, node->Has("name2") ? node->GetValue("name2") : node->GetValue("name"), sizeof(t->title));
    t->title[sizeof(t->title) - 1] = '\0';
    if (node->Has("car_class")) {
        t->car_class = GetCarClassIdByName(node->GetValue("car_class"));
        if (t->car_class == 6) {
            GamePanic("Eve(%s): Invalid car_class name for eve %s", file, t->title);
        }
    } else {
        t->car_class = 1;
    }
    t->size = 12.0f;
    t->chassis = node->FindChild("chassis_allowed");
    if (t->chassis != NULL) {
        for (i = 0; t->chassis->GetPair(i, &chassis, &value); i++) {
            if (FindCarClassByChassis(chassis) == 6) {
                GamePanic("Eve: %s chassis allowed has invalid chassis %s", t->title, chassis);
            }
        }
        if (i > MAX_CHASSIS_ALLOWED) {
            GamePanic("Eve: %s has too many chassis allowed (%d requested, %d max)", t->title, i,
                        MAX_CHASSIS_ALLOWED);
        }
    }
    t->node = node;
    // Reject contest-only keys at track scope and ensure speed_factor/skill_range appear together.
    CheckNoField("event_type", node, t->title);
    CheckNoField("laps", node, t->title);
    CheckNoField("drivers", node, t->title);
    CheckNoField("opt_terrain", node, t->title);
    CheckNoField("max_cars", node, t->title);
    CheckNoField("purse", node, t->title);
    if (node->Has("speed_factor") || node->Has("skill_range")) {
        if (!node->Has("speed_factor") || !node->Has("skill_range")) {
            GamePanic("eve: Eve %s must have both speed_factor and skill_range or neither", t->title);
        }
    }
    // Parse each child "contest" node into gEventTable with its event type, driver cap, and terrain mask.
    terrain = node->GetInt("terrain_mask", 0);
    for (j = 0; (child = node->GetChildAt(j)) != NULL; j++) {
        if (strcasecmp(child->GetName(), "contest") == 0) {
            EventInfo* event;

            if (gEventCount >= MAX_EVENTS) {
                GamePanic("Eve: too many overall contests (%d), ask a programmer to increase", gEventCount);
            }
            if (t->events >= MAX_CONTESTS) {
                GamePanic("Eve: %s has too many contests (%d), ask a programmer to increase", t->title,
                            t->events);
            }
            event = &gEventTable[gEventCount];
            event->id = gEventCount;
            event->track = t->index;
            event->enabled = 1;
            if (child->Has("event_type")) {
                event->type = FindEventType(child->GetValue("event_type"));
                if (event->type == 0) {
                    GamePanic("Eve %s, contest %d has bad event_type", t->title, gEventCount + 1);
                }
            } else {
                GamePanic("Eve %s, contest %d has no event_type", t->title, gEventCount + 1);
            }
            sprintf(title, "%s: %s", t->title, GetEventTypeDisplayName(event->type));
            event->laps = child->GetInt("laps", 0);
            event->drivers = child->GetInt("max_cars", MAX_CARS);
            if (event->drivers > MAX_CARS) {
                GamePanic("Eve: %s has %d cars, %d is max", title, event->drivers, MAX_CARS);
            }
            event->terrain = child->GetInt("terrain_mask", -1);
            if (event->terrain == 0xFFFFFFFF) {
                s32 opt = child->GetInt("opt_terrain", 0);
                if (opt != 0) {
                    event->terrain = 1 << (opt - 1);
                } else {
                    event->terrain = 0;
                }
            }
            event->terrain |= terrain;
            event->terrain &= ~child->GetInt("terrain_disable_mask", 0);
            event->rounds = child->GetInt("rounds", 1);
            event->purse = child->GetInt("purse", 1000);
            event->node = child;
            CheckNoField("league", child, title);
            CheckNoField("date", child, title);
            CheckNoField("time", child, title);
            if (child->Has("speed_factor") || child->Has("skill_range")) {
                if (!child->Has("speed_factor") || !child->Has("skill_range")) {
                    GamePanic("Eve: %s must have both speed_factor and skill_range or neither", title);
                }
            }
            if ((event->type & 0x400) && event->drivers * 2 > MAX_CARS) {
                GamePanic("Eve: %s has too many vehicles (%d cars + %d trailers > %d max)", title, event->drivers,
                            event->drivers, MAX_CARS);
            }
            gEventCount++;
            t->events++;
        }
    }
    if (t->events <= 0) {
        GamePanic("Eve: eve %s has no contests!", t->title);
    }
}

// Parses an eve table: "include" loads that eve file, an allowed "eve" / "myo_eve" adds a track / make-your-own
// track, and the first "videotest_e3_vehicle_map" is kept.
void ParseEveTable(ValueTable* table, const char* file) {
    ValueNode* node;
    int i;

    if (table != NULL) {
        for (i = 0; (node = table->GetChild(i)) != NULL; i++) {
            if (strcasecmp(node->GetName(), "include") == 0) {
                if (!ResourceExists(node->GetValue("name"))) {
                    GamePanic("eve: Can't include \"%s\", no such resource", node->GetValue("name"));
                }
                LoadEveFile(node->GetString("name", NULL));
            } else if (strcasecmp(node->GetName(), "eve") == 0) {
                if (gTrackCount >= MAX_TRACKS) {
                    GamePanic("Too many eves (more than %d) increase MAX_EVES", gTrackCount - 1);
                }
                if (IsEveAllowed(node)) {
                    ParseTrack(&gTrackTable[gTrackCount], gTrackCount, node, file);
                    gTrackCount++;
                }
            } else if (strcasecmp(node->GetName(), "myo_eve") == 0) {
                if (gMakeYourOwnTrackCount >= MAX_TRACKS) {
                    GamePanic("Too many make-your-own eves (more than %d) - increase MAX_EVES",
                              gMakeYourOwnTrackCount - 1);
                }
                if (IsEveAllowed(node)) {
                    ParseTrack(&gMakeYourOwnTracks[gMakeYourOwnTrackCount].track, -1 - gMakeYourOwnTrackCount, node,
                               file);
                    gMakeYourOwnTracks[gMakeYourOwnTrackCount].num_contests = 0;
                    gMakeYourOwnTrackCount++;
                }
            } else if (strcasecmp(node->GetName(), "videotest_e3_vehicle_map") == 0) {
                if (gVideotestVehicleMap == NULL) {
                    gVideotestVehicleMap = node;
                }
            }
        }
    }
}

// Calls GamePanic with the supplied label and key if the node contains that forbidden field.
void CheckNoField(const char* key, ValueNode* node, const char* what) {
    if (node->Has(key)) {
        GamePanic("Eve: %s shouldn't have a %s field", what, key);
    }
}

// Loads, records and parses a value table for LoadEves only if the name is non-null and the resource exists.
void LoadEveFile(const char* name) {
    if (name != NULL && ResourceExists(name)) {
        ValueTable* table = LoadValueTable(name);

        gEveTables.tables[gEveTables.count++] = table;
        ParseEveTable(table, name);
    }
}

// Subtracts the second track's display_order from the first's, using 99 for each missing value.
int CompareDisplayOrder(const void* a, const void* b) {
    return ((const Track*)a)->node->GetInt("display_order", 99) - ((const Track*)b)->node->GetInt("display_order", 99);
}

// Stripped from ET; only its strings remain.
const char* GetTrackDisplayName(int i) {
    if (i < 0) {
        return "Make Your Own";
    }
    return GetTrack(i)->title;
}

// SortEves orders both track tables by the major key, breaking ties
// with the minor key.
int CompareSortKeys(const void* a, const void* b) {
    const Track* ta = (const Track*)a;
    const Track* tb = (const Track*)b;

    if (ta->sort_major == tb->sort_major) {
        return ta->sort_minor - tb->sort_minor;
    }
    return ta->sort_major - tb->sort_major;
}

// Sorts the tracks and make-your-own tracks ("display_order" in challenge mode, sort keys in career mode),
// renumbers them and repoints each event at its track.
void SortEves(void) {
    int i;

    if (gEveMode == kEveChallenge) {
        qsort(gTrackTable, gTrackCount, sizeof(Track), CompareDisplayOrder);
        qsort(gMakeYourOwnTracks, gMakeYourOwnTrackCount, sizeof(MyoTrack), CompareDisplayOrder);
    } else if (gEveMode == kEveCareer) {
        qsort(gTrackTable, gTrackCount, sizeof(Track), CompareSortKeys);
        qsort(gMakeYourOwnTracks, gMakeYourOwnTrackCount, sizeof(MyoTrack), CompareSortKeys);
    }
    for (i = 0; i < gEventCount; i++) {
        BOOL found = 0;
        int j;
        int k;

        for (j = 0; j < gTrackCount; j++) {
            if (gTrackTable[j].index == gEventTable[i].track) {
                gEventTable[i].track = j;
                found = 1;
                break;
            }
        }
        if (!found) {
            for (k = 0; k < gMakeYourOwnTrackCount; k++) {
                if (gMakeYourOwnTracks[k].track.index == gEventTable[i].track) {
                    gEventTable[i].track = -1 - k;
                    break;
                }
            }
        }
    }
    for (i = 0; i < gTrackCount; i++) {
        gTrackTable[i].index = i;
    }
    for (i = 0; i < gMakeYourOwnTrackCount; i++) {
        gMakeYourOwnTracks[i].track.index = -1 - i;
    }
}

// Runs but does nothing: there are no custom tracks. With them it would move each one's contest count
// to a separate field and disable its events.
void FixupMyoEves(void) {
    int i;
    int j;

    MyoTrack* t = gMakeYourOwnTracks;
    for (i = 0; i < gMakeYourOwnTrackCount; i++, t++) {
        t->num_contests += t->track.events;
        t->track.events = 0;
    }
    for (i = 0; i < gEventCount; i++) {
        EventInfo* event = &gEventTable[i];
        for (j = 0; j < gMakeYourOwnTrackCount; j++) {
            if (event->track == gMakeYourOwnTracks[j].track.index) {
                event->enabled = 0;
            }
        }
    }
}
