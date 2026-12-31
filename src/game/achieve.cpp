// Achievements: lifetime counts per profile, and the tally of one race that feeds them. 8 categories, 5 levels each
// (achievements.val): 0 Lifetime Score, 1 Lifetime Wins (1st places), 2 Lifetime S Grades, 3 Super Air, 4 Super Tree
// Runs, 5 Super Drifts, 6 Super Rings, 7 Super Truck Smashes; per truck (_E counts as plain, except Mammoth_E), [0]
// races finished, [1] S grades. Callers add for one player, not in replays: awards.cpp 0-2 and the truck counts once a
// race, at the result; stunts.cpp 3-7 at a normal race's finish, the count of 5-star stunts of that kind.
// 1. Every mode: adds go to s_race only while the world fade is clear. RunRace (gameloop.cpp) moves a race run to its
//    end and not quit into s_session, else drops it; a pause-menu restart drops it at once (the restarted run counts if
//    it finishes). A Retry is a new run of the same event; the run before is already kept or dropped.
// 2. Excite Race (pathcareer.cpp), after each event with a run not quit: new trucks (evpath.cpp), tally (achview.cpp),
//    AchievementsCommitSession (session into profile); SaveMemCard after every event. Challenge, Versus and Tutorial
//    clear the session instead: only Excite Race reaches the profile.
// Score cap, Excite Race (all 3 tiers) until every tier 0 (Excite) event's top high-score row is an S: a race's score
// add is at most 7500 (unlock.val) less profile + session; the rest is lost (high-score rows keep it).
// Dead: car_throw and 360 schedules (no category); score levels (achview.cpp shows 1-7); AchStats.unk20 (only saved).
// Read by unlocks.cpp (truck points vs the score; a truck's 10 races or 3 S open its _E), garage.cpp (truck counts),
// profile.cpp and pathcareer.cpp (score), achview.cpp (1-7). Talks to: ident, mcsys, locale, world, driver, unlocks.
#include "game/driver.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/achieve.h"
#include "game/ident.h"
#include "game/world.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/moduletag.h"
#include "game/strcopy.h"
#include "game/pathcareer.h"



#define NUM_CATEGORIES 8
#define NUM_MODELS 50
#define NUM_PROFILES 4

struct AchLevel {
    s32 threshold;  // category value needed to reach this level
    const char* model;  // model_name from achievements.val: the level's trophy model (AchGetLevelModel)
};

class ValueNode;
class AchSchedule {
public:
    AchSchedule(ValueNode* node);
    // Frees the schedule's level array and clears its pointer and count.
    ~AchSchedule(void) {
        if (levels != NULL) {
            delete[] levels;
        }
        levels = NULL;
        count = 0;
    }

    AchLevel* levels;  // one entry per "level" table, in file order
    s32 count;  // number of levels
};

struct AchCategory {
    const char* name;  // key used in achievements.val
    const char* loc_key;  // string-table key of the displayed name
    const char* loc_name;  // the localized name, filled in by AchLoad
    AchSchedule* schedule;  // level thresholds from the file; NULL when the file has none for this category
};

struct AchModelStat {
    char name[0x20];  // base chassis name; an empty name marks an unused slot
    s32 values[2];  // [0] races finished, [1] S grades in this truck (AchievementsAddModelStat's category)
};

struct AchStats {
    s32 totals[NUM_CATEGORIES];       // offset 0x0: one running total per category
    // No code uses it by name. It is zeroed with the record, and the profile records save it in 'ACHV'.
    u8 unk20[0x30];                   // offset 0x20
    // Counters per base chassis name: AchAddModelStat adds to the race record and AchMerge folds them in by name.
    AchModelStat models[NUM_MODELS];  // offset 0x50
};

#include "game/achquery.h"
#include "game/identevent.h"
#include "game/mcchunk.h"

ValueTable* gAchievementsTable;
u8 gScoreLimiterOn;
s32 gMaxExcitePoints;
// Saved totals per profile ('ACHV' chunk); s_session holds kept races not yet in the profile, s_race this race.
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

// Registers achievement storage and callbacks and clears the session before loading achievement definitions.
void AchievementsInit(void) {
    AchRegister();
    AchLoad();
}

// Passes the increment to AchAddValue. Recording gates all categories and only category zero can be capped.
void AchievementsAdd(int category, s32 value) {
    AchAddValue(category, value);
}


// The current profile's saved total plus the session's, not the current race (unlocks.cpp reads the score here).
s32 AchievementsGet(int category) {
    return AchievementsGetForSlot(category, IdentGetCurrentSlot());
}

// Returns the session plus profile total for a valid slot, or zero for an invalid slot.
s32 AchievementsGetForSlot(int category, int slot) {
    return AchGetValue(category, slot);
}

// Returns the category's localized name through AchGetCategoryName.
const char* AchievementsGetCategoryName(int category) {
    return AchGetCategoryName(category);
}

// Returns the number of successive achievement thresholds met, or zero without usable level data.
int AchievementsGetLevel(int category, s32 value) {
    return AchGetLevel(category, value);
}

// Returns 0 for a bad category or no schedule, -1 for missing levels or a bad index, else the threshold of the level
// (one-based).
s32 AchievementsGetLevelThreshold(int category, int level) {
    return AchGetLevelThreshold(category, level);
}

// Returns the category's scheduled level count, or zero for an invalid category or missing schedule.
s32 AchievementsGetLevelCount(int category) {
    return AchGetLevelCount(category);
}

// Assumes a valid category. Returns its one-based level model or null for a missing schedule or bad level.
const char* AchievementsGetLevelModel(int category, int level) {
    return AchGetLevelModel(category, level);
}

// Sums profile, session and race totals. An invalid identity slot contributes zero for the profile only.
void AchievementsQuery(AchQuery* q) {
    AchQueryValue(q);
}

// Merges race achievements into the session and clears the race record.
void AchievementsCommitRace(void) {
    AchCommitRace();
}

// Discards the race achievement record without adding it to the session.
void AchievementsClearRace(void) {
    AchClearRace();
}

// Merges session and race achievements into the current profile, clears both records and marks the slot used.
void AchievementsCommitSession(void) {
    AchCommitSession();
}

// Sums the base chassis statistic for this category across the current profile, session and race.
s32 AchievementsGetModelStat(int category, const char* model) {
    return AchGetModelStat(category, model);
}

// When world fade alpha is zero, adds the value to race statistics for the model's base chassis.
void AchievementsAddModelStat(int category, const char* model, s32 value) {
    AchAddModelStat(category, model, value);
}

// Clears both the session and current race achievement records.
void AchievementsClearSession(void) {
    AchClearSession();
}

// Free the level lists and forget the session.
void AchievementsShutdown(void) {
    AchFree();
    AchClearSession();
}

int AchFindCategory(const char* name);

// Count the "level" children of the node, then read each one's threshold and model name; none is a panic.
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

// Fetch the localized category names, then load the level list of each "achievement_schedule" table; one naming no
// category (car_throw and 360 in the data) only gets a debug line.
void AchLoad(void) {
    ValueNode* node;

    u32 n;
    AchCategory* cat;
    for (n = 0, cat = gAchievementCategoryTable; n < NUM_CATEGORIES; n++, cat++) {
        cat->loc_name = GetLocalizedString(cat->loc_key);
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

// Frees each category's level list and the achievements table (nothing to do when it was not loaded).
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

// Returns the address of the achievement category at the supplied index without checking the index.
AchCategory* AchGetCategory(int category) {
    return &gAchievementCategoryTable[category];
}

// Returns the localized name stored in the achievement category record.
const char* AchGetCategoryName(int category) {
    return AchGetCategory(category)->loc_name;
}

// Trophy model name for a level (1-based), or NULL if there is none.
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

// The index of the category with that name (ignoring case), or -1.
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

// Memory-card chunk callback: clear all profile totals before a load or when nothing loaded.
void AchSaveEvent(int event) {
    switch (event) {
    case kChunkPreLoad:
    case kChunkNotLoaded:
        memset(s_profiles, 0, sizeof(s_profiles));
        break;
    case kChunkPreSave:
        break;
    }
}

// Identity callback: a cleared profile loses its achievement totals.
void AchIdentEvent(int slot, int event) {
    switch (event) {
    case kIdentCleared:
        DebugPrint("Achievements: Identity called to say that %d was cleared", slot);
        memset(&s_profiles[slot], 0, sizeof(AchStats));
        break;
    }
}

// Hooks up the 'ACHV' memory card chunk (version 3, with AchSaveEvent) and the identity callback, and clears the
// session and the race records (AchClearSession).
void AchRegister(void) {
    AddMemCardChunk('ACHV', 3, s_profiles, sizeof(s_profiles), AchSaveEvent);
    IdentRegisterCallback(AchIdentEvent);
    AchClearSession();
}

// Zeros the entire session and race statistics records, leaving the profile records alone.
void AchClearSession(void) {
    memset(&s_session, 0, sizeof(AchStats));
    memset(&s_race, 0, sizeof(AchStats));
}

// Add src into dst: category totals, and per-model counters matched by name (new models take an empty slot).
void AchMerge(AchStats* dst, const AchStats* src) {
    const AchModelStat* src_model;
    AchModelStat* dst_model;
    u32 i;
    int found;
    int empty;
    u32 j;

    for (i = 0; i < NUM_CATEGORIES; i++) {
        dst->totals[i] += src->totals[i];
    }
    for (i = 0, src_model = src->models; i < NUM_MODELS; i++, src_model++) {
        found = FALSE;
        empty = -1;
        for (j = 0, dst_model = dst->models; !found && j < NUM_MODELS; dst_model++, j++) {
            if (empty < 0 && dst_model->name[0] == '\0') {
                empty = j;
            } else if (strcasecmp(dst_model->name, src_model->name) == 0) {
                found = TRUE;
                s32* out = dst_model->values;
                const s32* src_stat = src_model->values;
                int n = 2;
                while (n--) {
                    *out += *src_stat;
                    ++out;
                    ++src_stat;
                }
            }
        }
        if (!found) {
            memcpy(&dst->models[empty], src_model, sizeof(AchModelStat));
        }
    }
}

// Fold the finished race into the session totals and reset the race.
void AchCommitRace(void) {
    AchMerge(&s_session, &s_race);
    memset(&s_race, 0, sizeof(AchStats));
}

// Zeros the entire race achievement record, including category totals and model statistics.
void AchClearRace(void) {
    memset(&s_race, 0, sizeof(AchStats));
}

// Add the session and s_race (empty by now: RunRace commits or drops every run) to the current profile and mark it
// used. Writing the card is the caller's (pathcareer.cpp SaveMemCard).
void AchCommitSession(void) {
    AchStats* profile = &s_profiles[IdentGetCurrentSlot()];

    AchMerge(profile, &s_session);
    AchMerge(profile, &s_race);
    AchClearSession();
    IdentMarkSlotUsed();
}

BOOL AchIsRecording(void);

// Add to the race total while recording. With the score limiter on, a category 0 (score) add is at most the cap minus
// the profile + session total (never below 0: see AchSetScoreLimiter); the part cut off is not kept anywhere.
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

// A profile's saved total plus this session's (the current race is not included). The file's names come from its
// message prefixes "Achievements:" and "AchievementsGetValue".
s32 AchGetValue(int category, int slot) {
    if (slot >= 0 && (u32)slot < NUM_PROFILES) {
        return s_session.totals[category] + s_profiles[slot].totals[category];
    }
    DebugPrint("AchievementsGetValue: identity %d is out of range", slot);
    return 0;
}

// Fill q with the current profile's saved total and the grand total including session and race.
void AchQueryValue(AchQuery* q) {
    int slot = IdentGetCurrentSlot();

    if (slot >= 0 && (u32)slot < NUM_PROFILES) {
        q->profile = s_profiles[slot].totals[q->category];
    } else {
        q->profile = 0;
    }
    q->total = q->profile + s_session.totals[q->category] + s_race.totals[q->category];
}

// Number of levels whose threshold the value has reached (0 when none, or no level list).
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

// Threshold of a level (1-based): -1 when the level is out of range, 0 when the category has no level list.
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

// The number of levels of a category, 0 for a bad category or one with no level list.
s32 AchGetLevelCount(int category) {
    if (category >= 0 && (u32)category < NUM_CATEGORIES) {
        AchSchedule* sched = gAchievementCategoryTable[category].schedule;
        if (sched != NULL) {
            return sched->count;
        }
    }
    return 0;
}

// Sum a model's counter over the profile, session and race records.
s32 AchGetModelStat(int category, const char* model) {
    const char* name = GetBaseChassisName(model);
    s32 total = 0;
    AchStats* profile = &s_profiles[IdentGetCurrentSlot()];

    for (u32 i = 0; i < NUM_MODELS; i++) {
        if (strcasecmp(profile->models[i].name, name) == 0) {
            total += profile->models[i].values[category];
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


// Add to the current race's counter for the model's base chassis, using the first empty slot for a new one. A full
// table would write slot -1 (here and in AchMerge), but 50 slots outnumber the 21 names that can fill one.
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
    if (found < 0) {
        SafeStrCopy(s_race.models[empty].name, name, sizeof(s_race.models[empty].name));
        s_race.models[empty].values[category] = value;
    } else {
        s_race.models[found].values[category] += value;
    }
}

// Counting only happens when the world fade is fully clear (never without a world: the fade reads 255 then).
BOOL AchIsRecording(void) {
    return GetWorldFadeAlpha() == 0;
}

// Turn the score cap on or off and remember the maximum excite points. pathcareer.cpp turns it on while IsCareerDone(0)
// is false. The profile + session score passes the cap only while it is off, and once true IsCareerDone(0) stays true
// (a higher top row never has a worse grade; clearing a profile zeroes both), so a capped add is never negative.
void AchSetScoreLimiter(u8 enable) {
    gScoreLimiterOn = enable;
    gMaxExcitePoints = GetMaxExcitePoints();
}
