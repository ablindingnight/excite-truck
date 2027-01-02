// Unlocks: which trucks are open, from common.res/unlock.val (read at start-up). Its counts come only from career
// (Excite Race) events that ran to their end; Challenge, Versus and tutorial runs throw theirs away after each run.
// 1. Trucks open when the lifetime score ("Lifetime Score") reaches their points: Boulder, Firefly, Wolf 0 (start);
//    Summit 750, Serpent 1500, Alpine 2500, Raven 3500, Dominator 5000, Rad 6000, Razor 7000, Dynamo 8000, Mongoose
//    9000, Blaster 10000, Mako 11000, Trekker 12000, Kodiac 13000, Saguaro 15000, Wolverine 17000, Wasp 20000. Until
//    each Excite-tier event's top-score run is an S, the score stops at 7500 (MAX_EXCITE_POINTS; any more is lost) and
//    the lists hide Dynamo and up.
// 2. A truck's _E (also extreme, special chassis; on screen a star, "a new paint job"): 10 races or 3 S grades in it,
//    repeats included. A race = an event that gave a score (not finishing gives none); _E runs count for the base.
// 3. Mammoth ("Monster Truck") opens with all 19 regular _E versions or an S on every Mirror event's top score.
//    Mammoth_E ("Crazy Monster Truck") needs those Mirror grades. Neither unlock is saved. All colours are open.
// After a career event, unless every attempt was quit, the game can announce new trucks and the driven truck's new _E.
// The last regular _E can reveal Mammoth. Mirror can add it silently and announces Mammoth_E separately. Career's
// list greys locked trucks (the garage refuses them); Versus omits them and the 19 _E (Mammoth, Mammoth_E show once
// open); Challenge and tutorials set the truck. Dead (proof at each): the unlock-all switch, each row's flag, the RANK
// rows, GetExcitePoints, GetExtremeUnlockReason's career text. Talks to: achieve, pathcareer, locale.
#include "game/achieve.h"
#include <string.h>
#include "game/common.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/simplearray.h"
#include "game/gamedb.h"
#include "game/pathcareer.h"
#include "game/sortwrap.h"
#include "game/unlocks.h"


// What a base chassis needs for its special chassis: races run or AAA (S) grades (either is enough).
struct UnlockReq {
    // "races_run": races in the base chassis that unlock the special one (10 for all 19 shipped).
    s32 races_run;        // offset 0x0
    // "AAAs": AAA grades in the base chassis that unlock it instead (3 for all 19 shipped).
    s32 aaas;             // offset 0x4
    // "special_chassis": the chassis these unlock.
    const char* special;  // offset 0x8
};

struct ChassisUnlock {
    // "base_chassis": the chassis the requirement is for.
    const char* name;  // offset 0x0
    UnlockReq req;     // offset 0x4
};

// The unlock-all switch: only UnlockAll sets it to 1, on a main-menu result (13) that is never returned, so it stays 0.
u8 gAllUnlocked;
// unlock.val, from UnlocksInit to UnlocksShutdown.
ValueTable* gUnlockTable;
// Chassis unlock table (stored in its own wrapper struct alongside the flat unlockables list).
struct ChassisTable {
    // One entry per base chassis (32 at most); a repeated base_chassis overwrites its entry.
    FixedSimpleArray<ChassisUnlock, 32> list;
};
// The 27 schedule rows (19 CAR, 7 RANK, 1 MAX_EXCITE_POINTS), sorted by points. The RANK rows (Novice 0 to Excite
// King 9725) show only in the uncalled unlock menu (unlkmenu.cpp) and evpath.cpp's never-set tally pop-up.
FixedSimpleArray<Unlockable, 32> gUnlockables;
ChassisTable gChassisUnlocks;

// Unused: only GetExcitePoints2 calls it (see there). The current slot's career points (GetCurrentSlotPoints).
s32 GetExcitePoints(void) {
    return GetCurrentSlotPoints();
}

// The lifetime score for the truck unlocks: achievement 0, the saved profile plus this session (not the race running).
s32 GetCarPoints(void) {
    return AchievementsGet(0);
}

// Sort order: fewer points first, ties by order in the file.
int CompareUnlockables(const void* a, const void* b) {
    const Unlockable* left = (const Unlockable*)a;
    const Unlockable* right = (const Unlockable*)b;
    int d = left->points - right->points;

    if (d == 0) {
        return left->order - right->order;
    }
    return d;
}

// Reads each "schedule" node of unlock.val (type, name, points; 27 in the US data) and sorts by points.
void LoadUnlockables(void) {
    Unlockable* u;
    int order;
    int i;

    order = 0;
    for (i = 0;; i++) {
        ValueNode* node = gUnlockTable->GetChild(i);
        if (node == NULL) {
            break;
        }
        if (strcmp(node->GetName(), "schedule") == 0) {
            u = gUnlockables.Add();
            u->type = node->GetValue("type");
            u->name = node->GetValue("name");
            u->points = node->GetIntValue("points");
            u->unlocked = 0;
            u->order = order++;
        }
    }
    SortArray(gUnlockables.data, gUnlockables.count, sizeof(Unlockable), CompareUnlockables);
}

// Returns the index of the first gChassisUnlocks entry whose name equals name (ignoring case), or -1.
static inline int FindChassisUnlock(const char* name) {
    int i;

    for (i = 0; i < gChassisUnlocks.list.count; i++) {
        if (strcasecmp(gChassisUnlocks.list[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

// Returns the first chassis requirement matching the name without regard to case, or null if none matches.
static inline UnlockReq* FindUnlockReq(const char* name) {
    int i = FindChassisUnlock(name);

    return i < 0 ? NULL : &gChassisUnlocks.list[i].req;
}

// Reads a special_chassis node: base_chassis, races_run, AAAs and the special chassis name.
static inline void LoadChassisReq(ValueNode* node) {
    ChassisUnlock*c;
    int idx;
    const char*base;
    base = node->GetValue("base_chassis");
    idx = FindChassisUnlock(base);
    if (idx < 0) {
        idx = gChassisUnlocks.list.Count();
        gChassisUnlocks.list.Add()->name = base;
    }
    c = &gChassisUnlocks.list.data[idx];
    c->req.races_run = node->GetIntValue("races_run");
    c->req.aaas = node->GetIntValue("AAAs");
    c->req.special = node->GetValue("special_chassis");
}

// UnlocksInit loads the chassis requirements from matching children
// of the unlock table, ignoring case in the node name.
void LoadChassisUnlocks(void) {
    ValueNode* node;

    for (int i = 0; (node = gUnlockTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(node->GetName(), "special_chassis") == 0) {
            LoadChassisReq(node);
        }
    }
}

// Supplies the achievement total for the CAR threshold check in IsUnlocked.
s32 GetCarPoints2(void) {
    return GetCarPoints();
}

// Unused: only IsUnlocked's non-car branch calls it, and IsUnlocked is asked only for cars. Would return career points.
s32 GetExcitePoints2(void) {
    return GetExcitePoints();
}

// True when the entry's points are reached or it is not listed (or for the unlock-all switch or the row's flag, never
// set). Cars compare with GetCarPoints (AchievementsGet 0), other types with the career points. Only IsCarUnlocked
// calls it.
BOOL IsUnlocked(const char* type, const char* name) {
    s32 points;

    if (gAllUnlocked) {
        return TRUE;
    }
    if (strcasecmp(type, "car") == 0) {
        points = GetCarPoints2();
    } else {
        points = GetExcitePoints2();
    }
    for (int i = 0; i < gUnlockables.count; i++) {
        if (strcasecmp(name, gUnlockables[i].name) == 0 && strcasecmp(type, gUnlockables[i].type) == 0) {
            Unlockable* u = &gUnlockables[i];

            BOOL unlocked = TRUE;
            if (u->points > points && !u->unlocked) {
                unlocked = FALSE;
            }
            return unlocked;
        }
    }
    return TRUE;
}

// Loads common.res/unlock.val and reads the unlockables and special chassis.
void UnlocksInit(void) {
    gUnlockTable = LoadValueTable("common.res/unlock.val");
    LoadUnlockables();
    LoadChassisUnlocks();
    gAllUnlocked = 0;
}

// Releases unlock.val; gUnlockables and gChassisUnlocks keep their pointers into it. AppShutdown calls it.
void UnlocksShutdown(void) {
    FreeValueTable(gUnlockTable);
    gUnlockTable = NULL;
}

// The schedule row's points check (IsUnlocked). Only FilterAvailableCars calls it, with the CAR rows' names, so an
// unlisted name (an _E, Mammoth) never comes here. The per-car override starts clear and has no setter in this build.
BOOL IsCarUnlocked(const char* name) {
    return IsUnlocked("car", name);
}

// The points of the MAX_EXCITE_POINTS entry (7500; a fatal error if there is none). Until every Excite-tier event has
// an S, it caps the lifetime score (achieve.cpp) and the truck lists (pathcareer.cpp FilterAvailableCars).
s32 GetMaxExcitePoints(void) {
    const char* type = "MAX_EXCITE_POINTS";

    for (int i = 0; i < gUnlockables.count; i++) {
        if (strcasecmp(gUnlockables[i].type, type) == 0) {
            return gUnlockables[i].points;
        }
    }
    GamePanic("Unlockable: didn't find \"%s\" unlockable!", type);
    return 0;
}

// Returns the unlockable at a zero-based index, or null for any index outside the list.
Unlockable* GetUnlockable(int i) {
    if (i >= 0 && i < gUnlockables.count) {
        return &gUnlockables[i];
    }
    return NULL;
}

// Counts all 27 scheduled US unlocks, including ranks and the points limit as well as cars.
int GetUnlockableCount(void) {
    return gUnlockables.count;
}

// Returns the special chassis name from the unlock requirement, or null if none is found.
const char* GetSpecialChassis(const char* name) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        return req->special;
    }
    return NULL;
}

// A base truck's _E is open once the base has enough races run or AAA (S) grades (AchievementsGetModelStat 0 and 1,
// by base chassis). name must be the base truck: an _E or Mammoth has no row (FALSE).
BOOL IsSpecialChassisUnlocked(const char* name) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        if (gAllUnlocked) {
            return TRUE;
        }
        bool races = AchievementsGetModelStat(0, name) >= req->races_run;
        bool grades = AchievementsGetModelStat(1, name) >= req->aaas;
        return races || grades;
    }
    return FALSE;
}

// Looks up the chassis name's unlock requirement; when found, stores its races_run and aaas and returns TRUE,
// otherwise returns FALSE and leaves both unchanged.
BOOL GetUnlockReq(const char* name, s32* races_run, s32* aaas) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        *races_run = req->races_run;
        *aaas = req->aaas;
        return TRUE;
    }
    return FALSE;
}

// Text saying why the special chassis unlocked: the AAA grades first, then races run, else congratulations.
const char* GetUnlockReason(const char* name) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        bool races = AchievementsGetModelStat(0, name) >= req->races_run;
        bool grades = AchievementsGetModelStat(1, name) >= req->aaas;
        if (grades) {
            return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_S_GRADES");
        }
        if (races) {
            return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_RACES_RUN");
        }
    }
    return GetLocalizedString("EventPath:CONGRATULATIONS");
}

// Always denies this extra bypass for extreme chassis and career completion. The menu override is checked separately.
BOOL IsUnlockAllEnabled(void) {
    return FALSE;
}

// True when every CAR unlockable that has a special chassis has it unlocked.
BOOL AllExtremeCarsUnlocked(void) {
    for (int i = 0; i < GetUnlockableCount(); i++) {
        Unlockable* u = GetUnlockable(i);
        if (strcasecmp(u->type, "CAR") == 0 && GetSpecialChassis(u->name) != NULL &&
            !IsSpecialChassisUnlocked(u->name)) {
            return FALSE;
        }
    }
    return TRUE;
}

// Same as AllExtremeCarsUnlocked (no Mirror path): RunCareerPath's check for announcing Mammoth.
BOOL AllExtremeCarsUnlocked2(void) {
    return AllExtremeCarsUnlocked();
}


// The all-extremes chassis (Mammoth): open when every _E is, or when the career is complete (IsCareerComplete).
BOOL IsExtremeChassisUnlocked(void) {
    if (gAllUnlocked) {
        return TRUE;
    }
    return IsUnlockAllEnabled() || AllExtremeCarsUnlocked2() || IsCareerComplete();
}

// Reads all_extremes_chassis (Mammoth) from other_unlockables, returning null if the table, child or key is missing.
const char* GetAllExtremesChassis(void) {
    if (gUnlockTable != NULL && gUnlockTable->HasChild("other_unlockables")) {
        return gUnlockTable->FindChild("other_unlockables")->GetString("all_extremes_chassis", NULL);
    }
    return NULL;
}

// Text saying why the all-extremes chassis unlocked: all extreme cars unlocked, else career completed. The career text
// never shows: the only caller (pathcareer.cpp RunCareerPath) asks only when every _E is open.
const char* GetExtremeUnlockReason(void) {
    if (AllExtremeCarsUnlocked()) {
        return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_ALL_EXTREME_CARS_UNLOCKED");
    } else {
        return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_CAREER_COMPLETED");
    }
}

// True when career tier 2 (Mirror) is done, an S on every event (IsCareerDone); the unlock-all paths are never on.
// This is what opens Mammoth_E (FilterAvailableCars lists it) and, also, Mammoth.
BOOL IsCareerComplete(void) {
    if (gAllUnlocked) {
        return TRUE;
    }
    return IsUnlockAllEnabled() || IsCareerDone(2);
}

// Reads career_completed_chassis (Mammoth_E) from other_unlockables, null if the table, child or key is missing.
const char* GetCareerCompletedChassis(void) {
    if (gUnlockTable != NULL && gUnlockTable->HasChild("other_unlockables")) {
        return gUnlockTable->FindChild("other_unlockables")->GetString("career_completed_chassis", NULL);
    }
    return NULL;
}

// Returns the localized career completion reason ("You have completed Excite Race!"), shown over Mammoth_E (evpath).
const char* GetCareerCompletedReason(void) {
    return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_CAREER_COMPLETED");
}

// Sets the global unlock override in menu case 13, a result the shipped menu never returns.
void UnlockAll(void) {
    gAllUnlocked = 1;
}

// Clears the temporary unlock override on entry to each profile's main menu loop.
void ClearUnlockAll(void) {
    gAllUnlocked = 0;
}

// Reads the shared cup, car and menu override, which stays clear with the shipped menu bindings.
int IsUnlockAll(void) {
    return gAllUnlocked;
}
