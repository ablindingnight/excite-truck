// Achievements (0x8001EF38-0x8001FD7C): eight categories with level schedules from
// achievements.val, per-profile totals saved under 'ACHV', and race/session accumulators with
// per-model stats. The "Achievements"/"AchievementsGetValue" prefixes come from its messages; the
// other names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/strcopy.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
const char* GetLocalizedString(const char* key);  // localize
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
void AddMemCardChunk(u32 code, u32, void* buf, s32 size, void (*cb)(int));
int GetWorldFadeAlpha(void);
}

const char* GetBaseChassisName(const char* chassis);
void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

int IdentGetCurrentSlot(void);
void IdentMarkSlotUsed(void);
void IdentRegisterCallback(void (*cb)(int slot, int event));
s32 GetMaxExcitePoints(void);

#define NUM_CATEGORIES 8
#define NUM_MODELS 50
#define NUM_PROFILES 4

struct AchLevel {
    s32 threshold;
    const char* model;
};

class ValueNode;
class AchSchedule {
public:
    AchSchedule(ValueNode* node);
    ~AchSchedule(void) {
        if (levels != NULL) {
            delete[] levels;
        }
        levels = NULL;
        count = 0;
    }

    AchLevel* levels;
    s32 count;
};

struct AchCategory {
    const char* name;
    const char* loc_key;
    const char* loc_name;
    AchSchedule* schedule;
};

struct AchModelStat {
    char name[0x20];
    s32 values[2];
};

struct AchStats {
    s32 totals[NUM_CATEGORIES];       // offset 0x0
    u8 unk20[0x30];                   // offset 0x20
    AchModelStat models[NUM_MODELS];  // offset 0x50
};

#include "game/achquery.h"

ValueTable* gAchievementsTable;
u8 gScoreLimiterOn;
s32 gMaxExcitePoints;
static AchStats s_profiles[NUM_PROFILES];
static AchStats s_session;
static AchStats s_race;

static AchCategory gAchievementCategoryTable[NUM_CATEGORIES] = {
    {"score", "Achievements:LIFETIME_SCORE", NULL, NULL},
    {"win", "Achievements:LIFETIME_WINS", NULL, NULL},
    {"AAA", "Achievements:LIFETIME_AAAS", NULL, NULL},
    {"air", "Achievements:AIR", NULL, NULL},
    {"tree_run", "Achievements:TREE_RUN", NULL, NULL},
    {"drift", "Achievements:DRIFT", NULL, NULL},
    {"rings", "Achievements:RINGS", NULL, NULL},
    {"crash", "Achievements:CRASH", NULL, NULL},
};

void AchRegister(void);
void AchLoad(void);
void AchAddValue(int category, s32 value);
s32 AchGetValue(int category, int slot);
const char* AchGetCategoryName(int category);
int AchGetLevel(int category, s32 value);
s32 AchGetLevelThreshold(int category, int level);
s32 AchGetLevelCount(int category);
const char* AchGetLevelModel(int category, int level);
void AchQueryValue(AchQuery* q);
void AchCommitRace(void);
void AchClearRace(void);
void AchCommitSession(void);
s32 AchGetModelStat(int category, const char* model);
void AchAddModelStat(int category, const char* model, s32 value);
void AchClearSession(void);
void AchFree(void);

void AchievementsInit(void) {
    AchRegister();
    AchLoad();
}

void AchievementsAdd(int category, s32 value) {
    AchAddValue(category, value);
}

s32 AchievementsGetForSlot(int category, int slot);

s32 AchievementsGet(int category) {
    return AchievementsGetForSlot(category, IdentGetCurrentSlot());
}

s32 AchievementsGetForSlot(int category, int slot) {
    return AchGetValue(category, slot);
}

const char* AchievementsGetCategoryName(int category) {
    return AchGetCategoryName(category);
}

int AchievementsGetLevel(int category, s32 value) {
    return AchGetLevel(category, value);
}

s32 AchievementsGetLevelThreshold(int category, int level) {
    return AchGetLevelThreshold(category, level);
}

s32 AchievementsGetLevelCount(int category) {
    return AchGetLevelCount(category);
}

const char* AchievementsGetLevelModel(int category, int level) {
    return AchGetLevelModel(category, level);
}

void AchievementsQuery(AchQuery* q) {
    AchQueryValue(q);
}

void AchievementsCommitRace(void) {
    AchCommitRace();
}

void AchievementsClearRace(void) {
    AchClearRace();
}

void AchievementsCommitSession(void) {
    AchCommitSession();
}

s32 AchievementsGetModelStat(int category, const char* model) {
    return AchGetModelStat(category, model);
}

void AchievementsAddModelStat(int category, const char* model, s32 value) {
    AchAddModelStat(category, model, value);
}

void AchievementsClearSession(void) {
    AchClearSession();
}

void AchievementsShutdown(void) {
    AchFree();
    AchClearSession();
}

int AchFindCategory(const char* name);

inline AchSchedule::AchSchedule(ValueNode* node) {
    levels = NULL;
    count = 0;
    ValueNode* child;
    int j;
    for (j = 0; (child = node->GetChildAt(j)) != NULL; j++) {
        if (strcasecmp(child->GetName(), "level") == 0) {
            count++;
        }
    }
    if (count == 0) {
        GamePanic("Achievements: achievements table %s has no \"level\" tables!", node->GetName());
    }
    levels = new ("schedule_item") AchLevel[count];
    count = 0;
    for (j = 0; (child = node->GetChildAt(j)) != NULL; j++) {
        if (strcasecmp(child->GetName(), "level") == 0) {
            levels[count].threshold = child->GetIntValue("threshhold");
            levels[count].model = child->GetValue("model_name");
            count++;
        }
    }
}

void AchLoad(void) {
    ValueNode* node;

    {
        u32 n;
        AchCategory* cat;
        for (n = 0, cat = gAchievementCategoryTable; n < NUM_CATEGORIES; n++, cat++) {
            cat->loc_name = GetLocalizedString(cat->loc_key);
        }
    }

    gAchievementsTable = TryLoadValueTable("achievements.val");
    if (gAchievementsTable == NULL) {
        return;
    }

    for (u32 i = 0; (node = gAchievementsTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(node->GetName(), "achievement_schedule") != 0) {
            continue;
        }
        int idx = AchFindCategory(node->GetValue("name"));
        if (idx >= 0 && idx < NUM_CATEGORIES) {
            if ((u32)idx < NUM_CATEGORIES) {
                AchSchedule* sched = new ("AchievementSchedule") AchSchedule(node);
                gAchievementCategoryTable[idx].schedule = sched;
            }
        } else {
            DebugPrint("Achievements: table %s has invalid category name %s", node->GetName(), node->GetValue("name"));
        }
    }
}

void AchFree(void) {
    if (gAchievementsTable == NULL) {
        return;
    }
    for (u32 i = 0; i < NUM_CATEGORIES; i++) {
        if (gAchievementCategoryTable[i].schedule != NULL) {
            delete gAchievementCategoryTable[i].schedule;
            gAchievementCategoryTable[i].schedule = NULL;
        }
    }
    FreeValueTable(gAchievementsTable);
    gAchievementsTable = NULL;
}

AchCategory* AchGetCategory(int category) {
    return &gAchievementCategoryTable[category];
}

const char* AchGetCategoryName(int category) {
    return AchGetCategory(category)->loc_name;
}

const char* AchGetLevelModel(int category, int level) {
    AchSchedule* sched = AchGetCategory(category)->schedule;

    if (sched != NULL) {
        if (level > 0 && level <= sched->count) {
            return sched->levels[level - 1].model;
        }
        return NULL;
    }
    return NULL;
}

int AchFindCategory(const char* name) {
    AchCategory* cat;
    u32 i;

    for (i = 0, cat = gAchievementCategoryTable; i < NUM_CATEGORIES; i++, cat++) {
        if (strcasecmp(cat->name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void AchSaveEvent(int event) {
    switch (event) {
    case 0:
    case 2:
        memset(s_profiles, 0, sizeof(s_profiles));
        break;
    case 3:
        break;
    }
}

void AchIdentEvent(int slot, int event) {
    switch (event) {
    case 0:
        DebugPrint("Achievements: Identity called to say that %d was cleared", slot);
        memset(&s_profiles[slot], 0, sizeof(AchStats));
        break;
    }
}

void AchRegister(void) {
    AddMemCardChunk('ACHV', 3, s_profiles, sizeof(s_profiles), AchSaveEvent);
    IdentRegisterCallback(AchIdentEvent);
    AchClearSession();
}

void AchClearSession(void) {
    memset(&s_session, 0, sizeof(AchStats));
    memset(&s_race, 0, sizeof(AchStats));
}

void AchMerge(AchStats* dst, const AchStats* src) {
    const AchModelStat* s;
    AchModelStat* d;
    u32 i;
    int found;
    int empty;
    u32 j;

    for (i = 0; i < NUM_CATEGORIES; i++) {
        dst->totals[i] += src->totals[i];
    }
    for (i = 0, s = src->models; i < NUM_MODELS; i++, s++) {
        found = FALSE;
        empty = -1;
        for (j = 0, d = dst->models; !found && j < NUM_MODELS; d++, j++) {
            if (empty < 0 && d->name[0] == '\0') {
                empty = j;
            } else if (strcasecmp(d->name, s->name) == 0) {
                found = TRUE;
                s32* out = d->values;
                const s32* in = s->values;
                int n = 2;
                while (n--) {
                    *out += *in;
                    ++out;
                    ++in;
                }
            }
        }
        if (!found) {
            memcpy(&dst->models[empty], s, sizeof(AchModelStat));
        }
    }
}

void AchCommitRace(void) {
    AchMerge(&s_session, &s_race);
    memset(&s_race, 0, sizeof(AchStats));
}

void AchClearRace(void) {
    memset(&s_race, 0, sizeof(AchStats));
}

void AchCommitSession(void) {
    AchStats* p = &s_profiles[IdentGetCurrentSlot()];

    AchMerge(p, &s_session);
    AchMerge(p, &s_race);
    AchClearSession();
    IdentMarkSlotUsed();
}

BOOL AchIsRecording(void);

void AchAddValue(int category, s32 value) {
    if (AchIsRecording()) {
        if (category == 0 && gScoreLimiterOn) {
            s32 total = AchGetValue(category, IdentGetCurrentSlot());
            s32 limited = MIN(gMaxExcitePoints - total, value);
            DebugPrint("Achievements: limiting value %d to %d due to scoring limiter", value, limited);
            value = limited;
        }
        s_race.totals[category] += value;
    }
}

s32 AchGetValue(int category, int slot) {
    if (slot >= 0 && (u32)slot < NUM_PROFILES) {
        return s_session.totals[category] + s_profiles[slot].totals[category];
    }
    DebugPrint("AchievementsGetValue: identity %d is out of range", slot);
    return 0;
}

void AchQueryValue(AchQuery* q) {
    int slot = IdentGetCurrentSlot();

    if (slot >= 0 && (u32)slot < NUM_PROFILES) {
        q->profile = s_profiles[slot].totals[q->category];
    } else {
        q->profile = 0;
    }
    q->total = q->profile + s_session.totals[q->category] + s_race.totals[q->category];
}

int AchGetLevel(int category, s32 value) {
    if (category >= 0 && (u32)category < NUM_CATEGORIES) {
        const AchSchedule* sched = gAchievementCategoryTable[category].schedule;
        if (sched != NULL) {
            AchLevel* levels = sched->levels;
            if (levels == NULL) {
                return 0;
            }
            for (int i = 0; i < sched->count; i++) {
                if (levels[i].threshold > value) {
                    return i;
                }
            }
            return sched->count;
        }
    }
    return 0;
}

s32 AchGetLevelThreshold(int category, int level) {
    if (category >= 0 && (u32)category < NUM_CATEGORIES) {
        AchSchedule* sched = gAchievementCategoryTable[category].schedule;
        if (sched != NULL) {
            AchLevel* levels = sched->levels;
            if (levels == NULL || sched->count < level || level <= 0) {
                return -1;
            }
            return levels[level - 1].threshold;
        }
    }
    return 0;
}

s32 AchGetLevelCount(int category) {
    if (category >= 0 && (u32)category < NUM_CATEGORIES) {
        AchSchedule* sched = gAchievementCategoryTable[category].schedule;
        if (sched != NULL) {
            return sched->count;
        }
    }
    return 0;
}

static inline s32 AchSumModel(AchStats* stats, int category, const char* name) {
    s32 total = 0;
    u32 i;

    for (i = 0; i < NUM_MODELS; i++) {
        if (strcasecmp(stats->models[i].name, name) == 0) {
            total += stats->models[i].values[category];
        }
    }
    return total;
}

s32 AchGetModelStat(int category, const char* model) {
    const char* name = GetBaseChassisName(model);
    s32 total = 0;
    AchStats* p = &s_profiles[IdentGetCurrentSlot()];

    for (u32 i = 0; i < NUM_MODELS; i++) {
        if (strcasecmp(p->models[i].name, name) == 0) {
            total += p->models[i].values[category];
        }
    }
    for (u32 i = 0; i < NUM_MODELS; i++) {
        if (strcasecmp(s_session.models[i].name, name) == 0) {
            total += s_session.models[i].values[category];
        }
    }
    for (u32 j = 0; j < NUM_MODELS; j++) {
        if (strcasecmp(s_race.models[j].name, name) == 0) {
            total += s_race.models[j].values[category];
        }
    }
    return total;
}

static inline void StoreModelStat(int found, int empty, const char* name, int category, s32 value) {
    if (found < 0) {
        SafeStrCopy(s_race.models[empty].name, name, sizeof(s_race.models[empty].name));
        s_race.models[empty].values[category] = value;
    } else {
        s_race.models[found].values[category] += value;
    }
}

void AchAddModelStat(int category, const char* model, s32 value) {
    if (!AchIsRecording()) {
        return;
    }
    const char* name = GetBaseChassisName(model);
    int found = -1;
    int empty = -1;
    for (u32 i = 0; i < NUM_MODELS; i++) {
        if (empty < 0 && s_race.models[i].name[0] == '\0') {
            empty = i;
        } else if (strcasecmp(s_race.models[i].name, name) == 0) {
            found = i;
        }
    }
    StoreModelStat(found, empty, name, category, value);
}

BOOL AchIsRecording(void) {
    return GetWorldFadeAlpha() == 0;
}

void AchSetScoreLimiter(u8 enable) {
    gScoreLimiterOn = enable;
    gMaxExcitePoints = GetMaxExcitePoints();
}
