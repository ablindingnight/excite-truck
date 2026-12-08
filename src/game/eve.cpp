// Event ("eve") registry (0x800126CC-0x80013B90): loads eves.val / demo_eves.val for the current game
// mode, one entry per track with its contests (event type, laps, cars, terrain, purse...), plus the
// "make your own" eves. The "Eve:" messages give the name; the rest are guesses.
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/event.h"
#include "game/strcopy.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
char* strstr(const char* s, const char* sub);
char* strncpy(char* dst, const char* src, size_t n);
int sprintf(char* buf, const char* fmt, ...);
void qsort(void* base, size_t num, size_t size, int (*cmp)(const void*, const void*));
void DebugPrint(const char* fmt, ...);  // debug print
void fn_802E317C(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);  // snprintf
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
int ResourceExists(const char* name);  // resource exists
void LoadCarClassFile(void);
void FreeCarClassFile(void);
s32 FindCarClassByChassis(const char* chassis);
s32 GetCarClassIdByName(const char* car_class);
void ClearStringFlags(char* buf, int size);
void AppendStringToList(char* buf, int size, const char* s);
}

#include "game/league.h"


BOOL OptDirectToTrack(void);
BOOL OptPaTest(void);
int FindTrack(const char* name);
u32 FindEventType(const char* name);
const char* GetEventTypeName(u32 type);
const char* GetEventTypeDisplayName(u32 type);

#define MAX_TRACKS 35
#define MAX_EVENTS 250
#define MAX_VAL_FILES 32
#define MAX_CONTESTS 64
#define MAX_CHASSIS_ALLOWED 7
#define MAX_CARS 8

#define MODE_ARCADE 0x12F
#define MODE_CAREER 0x130
#define MODE_MULTI 0x131
#define MODE_DEMO 0x132
#define MODE_CHALLENGE 0x133
#define MODE_NONE 0x134

struct ModeInfo {
    s32 mode;          // offset 0x0
    const char* name;  // offset 0x4
    const char* file;  // offset 0x8
    s32 unkC;          // offset 0xC
    u8 default_allow;  // offset 0x10
    u8 check_names;    // offset 0x11
};

struct Track {
    s32 index;              // offset 0x0
    s32 league;             // offset 0x4
    char track[0x20];       // offset 0x8
    char name[0x40];        // offset 0x28
    s32 sort_major;         // offset 0x68
    s32 sort_minor;         // offset 0x6C
    s32 num_contests;       // offset 0x70
    s32 car_class;          // offset 0x74
    f32 unk78;              // offset 0x78
    ValueNode* chassis;     // offset 0x7C
    ValueNode* node;        // offset 0x80
};

struct MyoTrack {
    Track track;   // offset 0x0
    s32 unk84;     // offset 0x84
};

// An entry of the last eve array, which nothing in ET refers to (names unproven).
struct UnkEve {
    MyoTrack myo;  // offset 0x0
    s32 unk88;     // offset 0x88
};

struct ValFiles {
    ValueTable* tables[MAX_VAL_FILES];  // offset 0x0
    s32 count;                          // offset 0x80
};

s32 lbl_80558AD8 = MODE_NONE;

ModeInfo gModeInfo[] = {
    {MODE_ARCADE, "arcade", "eves.val", 0, 1, 0},
    {MODE_CAREER, "career", "eves.val", 0, 0, 1},
    {MODE_MULTI, "multi", "eves.val", 0, 0, 0},
    {MODE_DEMO, "demo", "demo_eves.val", 0, 0, 0},
    {MODE_CHALLENGE, "challenge", "eves.val", 0, 0, 0},
};

ModuleTag lbl_8055D4F8;
u8 lbl_8055D500;           // loaded
s32 gTrackCount;          // tracks
s32 gEventCount;          // events
s32 lbl_8055D50C;
s32 lbl_8055D510;
ValueNode* gVideotestVehicleMap;   // videotest_e3_vehicle_map
s32 gMakeYourOwnTrackCount;          // make-your-own tracks
s32 lbl_8055D51C;

UnkStatic123s lbl_80351828;
ValFiles lbl_8035183C;
Track gTrackTable[MAX_TRACKS];
Event gEventTable[MAX_EVENTS];
MyoTrack gMakeYourOwnTracks[MAX_TRACKS];
// Nothing uses it (its users were stripped); the linker keeps it because this unit addresses its .bss from the
// section start. MAX_TRACKS entries of 0x8C bytes fill the room up to racing's .bss.
UnkEve lbl_80356478[MAX_TRACKS];

void LoadEves(int mode);
void LoadEveFile(const char* name);
void SortEves(void);
void FixupMyoEves(void);

ModeInfo* GetModeInfo(int mode) {
    int i;

    for (i = 0; i < 5; i++) {
        if (mode == gModeInfo[i].mode) {
            break;
        }
    }
    if (i >= 5) {
        fn_802E317C("get_mode_info: can't find mode %d", mode);
    }
    return &gModeInfo[i];
}

void LoadArcadeEves(void) {
    LoadEves(MODE_ARCADE);
}

void LoadCareerEves(void) {
    LoadEves(MODE_CAREER);
}

void LoadDemoEves(void) {
    LoadEves(MODE_DEMO);
}

void LoadModeEves(int mode) {
    LoadEves(mode);
}

void UnloadEves(void) {
    int i;

    lbl_80558AD8 = MODE_NONE;
    for (i = 0; i < lbl_8035183C.count; i++) {
        FreeValueTable(lbl_8035183C.tables[i]);
    }
    lbl_8035183C.count = 0;
    lbl_8055D500 = 0;
    gVideotestVehicleMap = NULL;
}

int GetEveMode(void) {
    return lbl_80558AD8;
}

int GetNumTracks(void) {
    return gTrackCount;
}

Track* GetTrack(int i) {
    if (i >= 0) {
        return &gTrackTable[i];
    }
    return &gMakeYourOwnTracks[-1 - i].track;
}

int GetNumEvents(void) {
    return gEventCount;
}

Event* GetEvent(int i) {
    return &gEventTable[i];
}

// Stripped from ET; only its strings remain.
Event* FindReserveEvent(int track, int n) {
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
    fn_802E317C("Eve: Victor sucks.  Tried to find eve %d, reserve contest %d.", track, n);
    return NULL;
}

Event* FindTrackEvent(int track, int n) {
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
    fn_802E317C("Eve: Chris sucks.  Tried to find eve %d, contest %d.", track, n);
    return NULL;
}

const char* GetEventDisplayName(int i) {
    return GetEventTypeDisplayName(GetEvent(i)->type);
}

int GetTrackSizeClass(f32 size) {
    if (size > 16.0f) {
        return 2;
    }
    return 1;
}

int GetEventSizeClass(int i) {
    return GetTrackSizeClass(GetTrack(GetEvent(i)->track)->unk78);
}

void LoadEves(int mode) {
    ModeInfo* info;

    LoadCarClassFile();
    info = GetModeInfo(mode);
    gVideotestVehicleMap = NULL;
    lbl_80558AD8 = info->mode;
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
    lbl_8055D50C = gTrackCount;
    lbl_8055D510 = gEventCount;
    if (info->check_names) {
        int i;

        for (i = 0; i < lbl_8055D510; i++) {
            char buf[0x80];
            SafeSprintf(buf, sizeof(buf), "%s %s: %s contest has no name value", info->name,
                        gTrackTable[gEventTable[i].track].track, GetEventTypeName(gEventTable[i].type));
        }
    }
    FixupMyoEves();
    FreeCarClassFile();
    lbl_8055D500 = 1;
}

BOOL IsEveAllowed(ValueNode* node) {
    if (OptDirectToTrack()) {
        return 1;
    }
    ModeInfo* info = GetModeInfo(lbl_80558AD8);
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

void ParseTrack(Track* t, int index, ValueNode* node, const char* file) {
    char leagues[0x100];
    char title[0xC0];
    const char* chassis;
    const char* value;
    u32 terrain;
    ValueNode* c;
    int i;
    int j;

    memset(t, 0, sizeof(Track));
    t->index = index;
    ClearStringFlags(leagues, sizeof(leagues));
    for (i = 0; i < 4; i++) {
        const char* name = GetLeague(i)->name;
        AppendStringToList(leagues, sizeof(leagues), name);
    }
    {
        const char* key = "league";
        t->league = node->Has(key) ? node->GetEnum(key, leagues) : 0;
    }
    SafeStrCopy(t->track, node->GetValue("track"), sizeof(t->track));
    if (FindTrack(t->track) == -1) {
        fn_802E317C("Eve(%s):  I don't know track '%s'", file, t->track);
    }
    t->sort_minor = 1;
    t->sort_major = 1;
    strncpy(t->name, node->Has("name2") ? node->GetValue("name2") : node->GetValue("name"), sizeof(t->name));
    t->name[sizeof(t->name) - 1] = '\0';
    if (node->Has("car_class")) {
        t->car_class = GetCarClassIdByName(node->GetValue("car_class"));
        if (t->car_class == 6) {
            fn_802E317C("Eve(%s): Invalid car_class name for eve %s", file, t->name);
        }
    } else {
        t->car_class = 1;
    }
    t->unk78 = 12.0f;
    t->chassis = node->FindChild("chassis_allowed");
    if (t->chassis != NULL) {
        for (i = 0; t->chassis->GetPair(i, &chassis, &value); i++) {
            if (FindCarClassByChassis(chassis) == 6) {
                fn_802E317C("Eve: %s chassis allowed has invalid chassis %s", t->name, chassis);
            }
        }
        if (i > MAX_CHASSIS_ALLOWED) {
            fn_802E317C("Eve: %s has too many chassis allowed (%d requested, %d max)", t->name, i,
                        MAX_CHASSIS_ALLOWED);
        }
    }
    t->node = node;
    CheckNoField("event_type", node, t->name);
    CheckNoField("laps", node, t->name);
    CheckNoField("drivers", node, t->name);
    CheckNoField("opt_terrain", node, t->name);
    CheckNoField("max_cars", node, t->name);
    CheckNoField("purse", node, t->name);
    if (node->Has("speed_factor") || node->Has("skill_range")) {
        if (!node->Has("speed_factor") || !node->Has("skill_range")) {
            fn_802E317C("eve: Eve %s must have both speed_factor and skill_range or neither", t->name);
        }
    }
    terrain = node->GetInt("terrain_mask", 0);
    for (j = 0; (c = node->GetChildAt(j)) != NULL; j++) {
        if (strcasecmp(c->GetName(), "contest") == 0) {
            Event* e;

            if (gEventCount >= MAX_EVENTS) {
                fn_802E317C("Eve: too many overall contests (%d), ask a programmer to increase", gEventCount);
            }
            if (t->num_contests >= MAX_CONTESTS) {
                fn_802E317C("Eve: %s has too many contests (%d), ask a programmer to increase", t->name,
                            t->num_contests);
            }
            e = &gEventTable[gEventCount];
            e->index = gEventCount;
            e->track = t->index;
            e->enabled = 1;
            if (c->Has("event_type")) {
                e->type = FindEventType(c->GetValue("event_type"));
                if (e->type == 0) {
                    fn_802E317C("Eve %s, contest %d has bad event_type", t->name, gEventCount + 1);
                }
            } else {
                fn_802E317C("Eve %s, contest %d has no event_type", t->name, gEventCount + 1);
            }
            sprintf(title, "%s: %s", t->name, GetEventTypeDisplayName(e->type));
            e->laps = c->GetInt("laps", 0);
            e->drivers = c->GetInt("max_cars", MAX_CARS);
            if (e->drivers > MAX_CARS) {
                fn_802E317C("Eve: %s has %d cars, %d is max", title, e->drivers, MAX_CARS);
            }
            e->terrain = c->GetInt("terrain_mask", -1);
            if (e->terrain == 0xFFFFFFFF) {
                s32 opt = c->GetInt("opt_terrain", 0);
                if (opt != 0) {
                    e->terrain = 1 << (opt - 1);
                } else {
                    e->terrain = 0;
                }
            }
            e->terrain |= terrain;
            e->terrain &= ~c->GetInt("terrain_disable_mask", 0);
            e->rounds = c->GetInt("rounds", 1);
            e->purse = c->GetInt("purse", 1000);
            e->node = c;
            CheckNoField("league", c, title);
            CheckNoField("date", c, title);
            CheckNoField("time", c, title);
            if (c->Has("speed_factor") || c->Has("skill_range")) {
                if (!c->Has("speed_factor") || !c->Has("skill_range")) {
                    fn_802E317C("Eve: %s must have both speed_factor and skill_range or neither", title);
                }
            }
            if ((e->type & 0x400) && e->drivers * 2 > MAX_CARS) {
                fn_802E317C("Eve: %s has too many vehicles (%d cars + %d trailers > %d max)", title, e->drivers,
                            e->drivers, MAX_CARS);
            }
            gEventCount++;
            t->num_contests++;
        }
    }
    if (t->num_contests <= 0) {
        fn_802E317C("Eve: eve %s has no contests!", t->name);
    }
}

s32 ValueNode::GetInt(const char* key, s32 def) {
    if (Has(key)) {
        return GetIntValue(key);
    }
    return def;
}

void ParseEveTable(ValueTable* table, const char* file) {
    ValueNode* c;
    int i;

    if (table != NULL) {
        for (i = 0; (c = table->GetChild(i)) != NULL; i++) {
            if (strcasecmp(c->GetName(), "include") == 0) {
                if (!ResourceExists(c->GetValue("name"))) {
                    fn_802E317C("eve: Can't include \"%s\", no such resource", c->GetValue("name"));
                }
                LoadEveFile(c->GetString("name", NULL));
            } else if (strcasecmp(c->GetName(), "eve") == 0) {
                if (gTrackCount >= MAX_TRACKS) {
                    fn_802E317C("Too many eves (more than %d) increase MAX_EVES", gTrackCount - 1);
                }
                if (IsEveAllowed(c)) {
                    ParseTrack(&gTrackTable[gTrackCount], gTrackCount, c, file);
                    gTrackCount++;
                }
            } else if (strcasecmp(c->GetName(), "myo_eve") == 0) {
                if (gMakeYourOwnTrackCount >= MAX_TRACKS) {
                    fn_802E317C("Too many make-your-own eves (more than %d) - increase MAX_EVES", gMakeYourOwnTrackCount - 1);
                }
                if (IsEveAllowed(c)) {
                    ParseTrack(&gMakeYourOwnTracks[gMakeYourOwnTrackCount].track, -1 - gMakeYourOwnTrackCount, c, file);
                    gMakeYourOwnTracks[gMakeYourOwnTrackCount].unk84 = 0;
                    gMakeYourOwnTrackCount++;
                }
            } else if (strcasecmp(c->GetName(), "videotest_e3_vehicle_map") == 0) {
                if (gVideotestVehicleMap == NULL) {
                    gVideotestVehicleMap = c;
                }
            }
        }
    }
}

void CheckNoField(const char* key, ValueNode* node, const char* what) {
    if (node->Has(key)) {
        fn_802E317C("Eve: %s shouldn't have a %s field", what, key);
    }
}

void LoadEveFile(const char* name) {
    if (name != NULL && ResourceExists(name)) {
        ValueTable* table = LoadValueTable(name);

        lbl_8035183C.tables[lbl_8035183C.count++] = table;
        ParseEveTable(table, name);
    }
}

int CompareDisplayOrder(const void* a, const void* b) {
    return ((const Track*)a)->node->GetInt("display_order", 99) - ((const Track*)b)->node->GetInt("display_order", 99);
}

// Stripped from ET; only its strings remain.
const char* GetTrackDisplayName(int i) {
    if (i < 0) {
        return "Make Your Own";
    }
    return GetTrack(i)->name;
}

int CompareSortKeys(const void* a, const void* b) {
    const Track* ta = (const Track*)a;
    const Track* tb = (const Track*)b;

    if (ta->sort_major == tb->sort_major) {
        return ta->sort_minor - tb->sort_minor;
    }
    return ta->sort_major - tb->sort_major;
}

void SortEves(void) {
    int i;

    if (lbl_80558AD8 == MODE_CHALLENGE) {
        qsort(gTrackTable, gTrackCount, sizeof(Track), CompareDisplayOrder);
        qsort(gMakeYourOwnTracks, gMakeYourOwnTrackCount, sizeof(MyoTrack), CompareDisplayOrder);
    } else if (lbl_80558AD8 == MODE_CAREER) {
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

void FixupMyoEves(void) {
    int i;
    int j;

    {
        MyoTrack* t = gMakeYourOwnTracks;
        for (i = 0; i < gMakeYourOwnTrackCount; i++, t++) {
            t->unk84 += t->track.num_contests;
            t->track.num_contests = 0;
        }
    }
    for (i = 0; i < gEventCount; i++) {
        Event* e = &gEventTable[i];
        for (j = 0; j < gMakeYourOwnTrackCount; j++) {
            if (e->track == gMakeYourOwnTracks[j].track.index) {
                e->enabled = 0;
            }
        }
    }
}
