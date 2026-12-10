// Unlockables (0x80018B70-0x80019864): the "schedule" of things unlocked by Excite points and the
// special chassis unlocked by races run / AAA grades, from common.res/unlock.val, plus the event
// paths that explain an unlock. Names are guesses except where the messages give them.
// Talks to: achieve, locale; read by garage, evpath, unlkmenu, popwarn.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/arrayref.h"
#include "game/gamedb.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
const char* GetLocalizedString(const char* event_path);
void SortArray(void* base, int num, int size, int (*cmp)(const void*, const void*));
s32 GetCurrentSlotPoints(void);
int IsCareerDone(int);
}  // extern "C"

s32 AchievementsGet(int);
s32 AchievementsGetModelStat(int, const char*);

template <class T, int N>
class FixedArray : public ArrayRef<T> {
public:
    FixedArray(void) {
        this->data = storage;
        this->cap = N;
        this->count = 0;
    }
    ~FixedArray(void) {}
    s32 Size(void) const { return this->count; }
    T* Add(void) { return &this->data[this->count++]; }

    T storage[N];  // offset 0xC
};

struct UnlockReq {
    s32 races_run;        // offset 0x0
    s32 aaas;             // offset 0x4
    const char* special;  // offset 0x8
};

struct ChassisUnlock {
    const char* name;  // offset 0x0
    UnlockReq req;     // offset 0x4
};

u8 gAllUnlocked;
ValueTable* gUnlockTable;
// The chassis list lives in a wrapper object (its registered dtor is the wrapper's implicit one);
// the unlockables list is a plain FixedArray.
struct ChassisTable {
    FixedArray<ChassisUnlock, 32> list;
};
FixedArray<Unlockable, 32> gUnlockables;
ChassisTable gChassisUnlocks;

s32 GetExcitePoints(void) {
    return GetCurrentSlotPoints();
}

s32 GetCarPoints(void) {
    return AchievementsGet(0);
}

int CompareUnlockables(const void* a, const void* b) {
    int d = ((const Unlockable*)a)->points - ((const Unlockable*)b)->points;

    if (d == 0) {
        return ((const Unlockable*)a)->order - ((const Unlockable*)b)->order;
    }
    return d;
}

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

static inline int FindChassisUnlock(const char* name) {
    int i;

    for (i = 0; i < gChassisUnlocks.list.count; i++) {
        if (strcasecmp(gChassisUnlocks.list.data[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static inline UnlockReq* FindUnlockReq(const char* name) {
    int i = FindChassisUnlock(name);

    return i < 0 ? NULL : &gChassisUnlocks.list.data[i].req;
}

static inline void LoadChassisReq(ValueNode* node) {
    ChassisUnlock*c;
    int idx;
    const char*base;
    base = node->GetValue("base_chassis");
    idx = FindChassisUnlock(base);
    if (idx < 0) {
        idx = gChassisUnlocks.list.Size();
        gChassisUnlocks.list.Add()->name = base;
    }
    c = &gChassisUnlocks.list.data[idx];
    c->req.races_run = node->GetIntValue("races_run");
    c->req.aaas = node->GetIntValue("AAAs");
    c->req.special = node->GetValue("special_chassis");
}

void LoadChassisUnlocks(void) {
    ValueNode* node;

    for (int i = 0; (node = gUnlockTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(node->GetName(), "special_chassis") == 0) {
            LoadChassisReq(node);
        }
    }
}

s32 GetCarPoints2(void) {
    return GetCarPoints();
}

s32 GetExcitePoints2(void) {
    return GetExcitePoints();
}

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
        if (strcasecmp(name, gUnlockables.data[i].name) == 0 && strcasecmp(type, gUnlockables.data[i].type) == 0) {
            Unlockable* u = &gUnlockables.data[i];

            BOOL unlocked = TRUE;
            if (u->points > points && !u->unlocked) {
                unlocked = FALSE;
            }
            return unlocked;
        }
    }
    return TRUE;
}

void UnlocksInit(void) {
    gUnlockTable = LoadValueTable("common.res/unlock.val");
    LoadUnlockables();
    LoadChassisUnlocks();
    gAllUnlocked = 0;
}

void UnlocksShutdown(void) {
    FreeValueTable(gUnlockTable);
    gUnlockTable = NULL;
}

BOOL IsCarUnlocked(const char* name) {
    return IsUnlocked("car", name);
}

s32 GetMaxExcitePoints(void) {
    const char* type = "MAX_EXCITE_POINTS";

    for (int i = 0; i < gUnlockables.count; i++) {
        if (strcasecmp(gUnlockables.data[i].type, type) == 0) {
            return gUnlockables.data[i].points;
        }
    }
    GamePanic("Unlockable: didn't find \"%s\" unlockable!", type);
    return 0;
}

Unlockable* GetUnlockable(int i) {
    if (i >= 0 && i < gUnlockables.count) {
        return &gUnlockables.data[i];
    }
    return NULL;
}

int GetUnlockableCount(void) {
    return gUnlockables.count;
}

const char* GetSpecialChassis(const char* name) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        return req->special;
    }
    return NULL;
}

BOOL IsSpecialChassisUnlocked(const char* name) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        if (gAllUnlocked) {
            return TRUE;
        }
        bool races = AchievementsGetModelStat(0, name) >= req->races_run;
        BOOL grades = AchievementsGetModelStat(1, name) >= req->aaas;
        return races || grades;
    }
    return FALSE;
}

BOOL GetUnlockReq(const char* name, s32* races_run, s32* aaas) {
    UnlockReq* req = FindUnlockReq(name);

    if (req != NULL) {
        *races_run = req->races_run;
        *aaas = req->aaas;
        return TRUE;
    }
    return FALSE;
}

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

extern "C" BOOL fn_80019430(void) {
    return FALSE;
}

BOOL AllExtremeCarsUnlocked(void) {
    for (int i = 0; i < GetUnlockableCount(); i++) {
        Unlockable* u = GetUnlockable(i);
        if (strcasecmp(u->type, "CAR") == 0 && GetSpecialChassis(u->name) != NULL && !IsSpecialChassisUnlocked(u->name)) {
            return FALSE;
        }
    }
    return TRUE;
}

BOOL AllExtremeCarsUnlocked2(void) {
    return AllExtremeCarsUnlocked();
}

BOOL IsCareerComplete(void);

BOOL IsExtremeChassisUnlocked(void) {
    BOOL unlocked;

    if (gAllUnlocked) {
        unlocked = TRUE;
    } else {
        unlocked = fn_80019430() || AllExtremeCarsUnlocked2() || IsCareerComplete();
    }
    return unlocked;
}

const char* GetAllExtremesChassis(void) {
    if (gUnlockTable != NULL && gUnlockTable->HasChild("other_unlockables")) {
        return gUnlockTable->FindChild("other_unlockables")->GetString("all_extremes_chassis", NULL);
    }
    return NULL;
}

const char* GetExtremeUnlockReason(void) {
    if (AllExtremeCarsUnlocked()) {
        return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_ALL_EXTREME_CARS_UNLOCKED");
    } else {
        return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_CAREER_COMPLETED");
    }
}

BOOL IsCareerComplete(void) {
    BOOL complete;

    if (gAllUnlocked) {
        complete = TRUE;
    } else {
        complete = fn_80019430() || IsCareerDone(2);
    }
    return complete;
}

const char* GetCareerCompletedChassis(void) {
    if (gUnlockTable != NULL && gUnlockTable->HasChild("other_unlockables")) {
        return gUnlockTable->FindChild("other_unlockables")->GetString("career_completed_chassis", NULL);
    }
    return NULL;
}

const char* GetCareerCompletedReason(void) {
    return GetLocalizedString("EventPath:CAR_UNLOCK_REASON_CAREER_COMPLETED");
}

void UnlockAll(void) {
    gAllUnlocked = 1;
}

void ClearUnlockAll(void) {
    gAllUnlocked = 0;
}

int IsUnlockAll(void) {
    return gAllUnlocked;
}
