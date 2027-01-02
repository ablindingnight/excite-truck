// Keep each profile's personal records and five best scores for each event and difficulty.
// The grade on the highest score determines whether the player passed the event.
// 1. In Excite Race and Challenge, hold new records until the event ends. A first stunt
//    record must beat the game's starting mark. Finish place and time have no starting
//    mark. Versus and Tutorial add no records.
// 2. Keep new records when the event ends without a quit. In Excite Race at least one
//    truck must finish, even if the player's truck does not. Retry comes after records
//    are kept. Restart from the pause menu discards pending records. Watching a replay
//    adds none.
// 3. Rank nonzero scores highest first. Break ties by faster finish in Excite Race and
//    higher recorded time in Challenge. Crush Challenge uses the time bonus for knocking
//    out all opponents. Put exact ties after earlier scores. Keep the truck and paint
//    choice with each record and score.
// 4. Save records and scores together. Clearing a profile erases that profile's results.
//    A failed load with missing save data can erase results for all profiles.
// Talks to: awards, eventpath, ident, mcsys, driver, locale, recscreen, loading, times.
#include "game/strcopy.h"
#include "game/driver.h"
#include "game/mem.h"
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/stats.h"
#include "game/ident.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/gamedb.h"
#include "game/highscore.h"
#include "game/stattype.h"
#include "game/rvec.h"
#include "game/dashhelper.h"
#include "game/mcsys.h"

#include "game/vehcolor.h"
#include "game/identevent.h"
#include "game/mcchunk.h"
#include "game/eventtype.h"




typedef void (*IdentCallback)(int slot, int event);

#define MAX_STATS_PER_IDENTITY 640
#define NUM_DIFFICULTIES 3
#define NUM_HS_LISTS 240
#define NUM_HIGH_SCORES 5
#define STRING_POOL_SIZE 0x1000

#define STF_DATA_TYPE_MASK 0x300
#define STF_DATA_TYPE_REAL 0x100
#define STF_DATA_TYPE_INT 0x200
#define STF_UNIT_MASK 0x1FC00
#define STF_COMPARE_MASK 0x60000
#define STF_COMPARE_LOWER 0x20000
#define STF_COMPARE_HIGHER 0x40000

#define COPY_STRING(dst_, src_, size_) SafeStrCopy((dst_), (src_), (size_))

// One difficulty's value of a stat; set is nonzero once a value has been recorded.
struct StatValue {
    // A float or an integer, as the stat's type says.
    u32 value;    // offset 0x0
    u32 choice;   // offset 0x4: PackChoice of the vehicle index, trim colour index and extreme bit
    u8 set;       // offset 0x8
};

// One stat of one identity: a type, a contest name and one value per difficulty.
class StatEntry {
public:
    // Sets the fallback stat entry's type to zero. The per-profile entries live in a separately cleared save block.
    StatEntry(void) { type = 0; }
    BOOL Matches(u32 type, const char* name) const;

    // type: STF_* data type and compare flags, 0 before CreateStat; name: the interned contest name.
    u32 type;                         // offset 0x0
    const char* name;                 // offset 0x4
    StatValue values[NUM_DIFFICULTIES]; // offset 0x8
};

// HighScore: game/highscore.h.
// name is the interned contest name; entries are kept best first.
struct HighScoreList {
    const char* name;                      // offset 0x0
    s32 difficulty;                        // offset 0x4
    HighScore entries[NUM_HIGH_SCORES];    // offset 0x8
    s32 count;                             // offset 0x6C
    u8 used;                               // offset 0x70
};

struct IdentityStats {
    StatEntry stats[MAX_STATS_PER_IDENTITY];  // offset 0x0
    // Stats in use, as saved; SyncStatCounts puts it back into gStatLists.
    s32 count;                                // offset 0x6E00
    // This identity's lists; identity below 0 uses StatsChunk::lists.
    HighScoreList lists[NUM_HS_LISTS];        // offset 0x6E04
};

struct StatsChunk {
    IdentityStats identities[kIdentitySlotCount];  // offset 0x0
    // The lists for no identity (identity below 0).
    HighScoreList lists[NUM_HS_LISTS];         // offset 0x36B10
    // The names' pool; FixupNames converts between pointers and offsets into it.
    char strings[STRING_POOL_SIZE];            // offset 0x3D7D0
};

// The stats of one identity, kept in its memory card block.
class StatList : public SimpleArray<StatEntry> {
public:
    // Starts an empty list over one profile's existing stat array, with room for n entries.
    StatList(StatEntry* storage, int n) : SimpleArray<StatEntry>(storage, n) {}
};

// Interned strings in a fixed buffer (StatsChunk::strings); a repeat name returns the existing copy.
class StringPool {
public:
    // Saves the supplied string buffer and its size for the pool to use.
    StringPool(char* buf, int n) {
        data = buf;
        size = n;
    }
    // Stats and high scores share names in this pool. A match ignores case
    // and keeps the spelling of the first entry.
    char* Intern(const char* text) {
        char* p;

        unk8 = 0;
        for (p = data; *p != '\0' && p - data < size; p++) {
            if (strcasecmp(p, text) == 0) {
                return p;
            }
            while (*p != '\0') {
                p++;
            }
        }
        SafeStrCopy(p, text, size - (p - data) - 1);
        return p;
    }

    char* data;  // offset 0x0
    s32 size;    // offset 0x4
    // Only ever cleared, by Intern.
    u8 unk8;     // offset 0x8
    u8 unk9[0xB];
};

struct StatTypeInfo {
    // The low byte is the stat's index; an entry with type 0 ends the table.
    StatType type;        // offset 0x0
    const char* key;      // offset 0x4, default_stats key
    const char* loc_key;  // offset 0x8
};

#include "game/vehchoice.h"

#include "game/statistic.h"



const char* GetStatLabel(u32 type);
char* FormatStatValue(u32 type, s32 value, char* buf, int size);
StatType GetStatTypeFromIndex(u32 index);
void StatsInitImpl(void);
void StatsShutdownImpl(void);
u32 GetStatValue(int identity, u32 type, const char* name, int difficulty, u32 def);
s32 GetHighScoreCount(int identity, const char* name, s32 difficulty);
HighScore* GetHighScore(int identity, const char* name, s32 difficulty, int index);
int AddHighScore(int identity, s32 event, s32 difficulty, const char* player, s32 score, s32 grade, f32 time);
int GetHighScoreRank(int identity, s32 event, s32 difficulty, s32 score, f32 time);
void UnpackChoice(u32 packed, s32* vehicle, s32* trim, bool* extreme);
const char* GetContestName(s32 event);
StatEntry* GetOrCreateStat(int identity, u32 type, const char* name);
BOOL GetDefaultStat(u32 type, const char* name, u32* out);
u32 PackChoice(s32 vehicle, s32 trim, s32 extreme);
void MarkIdentityUsed(int identity);
int CompareStatValues(StatEntry* a, int a_difficulty, StatEntry* b, int b_difficulty);
void StatsSaveEvent(int event);
void StatsIdentityCallback(int identity, int event);
void StatsFirstLoad(void);

u8 gStatsInitialized;              // set by StatsInit, cleared by StatsShutdown; nothing reads it
StatsChunk* gStatsMemoryCard;     // memory card chunk
StringPool* gStatsStrings;     // string pool
ValueTable* gStatsTable;     // stats.val
u8 gStatsFirstLoad;              // first load pending
StatEntry gNullStatEntry;       // returned when a stat has no contest
StatList* gStatLists[kIdentitySlotCount];

// Looks up the localized label using the stat type's localization key.
const char* StatsGetLabel(u32 type) {
    return GetStatLabel(type);
}

// Formats the supplied value according to the stat type and unit flags and returns the caller's buffer.
char* StatsFormatValue(u32 type, u32 value, char* buf, int size) {
    return FormatStatValue(type, value, buf, size);
}

// Returns the first stat type whose low byte matches the index and calls GamePanic if none matches.
u32 StatsGetTypeFromIndex(u32 index) {
    return GetStatTypeFromIndex(index);
}

// Sets the unread gStatsInitialized flag before StatsInitImpl allocates storage and registers callbacks.
void StatsInit(void) {
    gStatsInitialized = 1;
    StatsInitImpl();
}

// Clears the unread gStatsInitialized flag before StatsShutdownImpl releases the table, lists and storage.
void StatsShutdown(void) {
    gStatsInitialized = 0;
    StatsShutdownImpl();
}

// GetRecordString gets its default when the event has no contest name.
u32 StatsGetValue(int identity, u32 type, s32 event, int difficulty, u32 def) {
    const char* name = GetContestName(event);

    if (name != NULL) {
        return GetStatValue(identity, type, name, difficulty, def);
    }
    return def;
}

// Counts high scores for the identity, contest and difficulty, returning zero if the name or list is missing.
s32 StatsGetHighScoreCount(int identity, s32 event, s32 difficulty) {
    return GetHighScoreCount(identity, GetContestName(event), difficulty);
}

// Returns the indexed contest score, or null if the name or list is missing or the index is at least the count.
HighScore* StatsGetHighScore(int identity, s32 event, s32 difficulty, int index) {
    return GetHighScore(identity, GetContestName(event), difficulty, index);
}

// Returns one if the score enters the contest's top five, or zero for a missing contest name or a rank outside it.
int StatsAddHighScore(int identity, s32 event, s32 difficulty, const char* player, s32 score, s32 grade, f32 time) {
    return AddHighScore(identity, event, difficulty, player, score, grade, time);
}

// Returns the insertion rank, creating a missing list for a named contest. A missing name gives NUM_HIGH_SCORES.
int StatsGetHighScoreRank(int identity, s32 event, s32 difficulty, s32 score, f32 time) {
    return GetHighScoreRank(identity, event, difficulty, score, time);
}

// Returns a VehicleChoice with vehicle and trim color from the low two bytes and extreme set if byte 2 is nonzero.
VehicleChoice StatsUnpackChoice(u32 packed) {
    VehicleChoice c;

    UnpackChoice(packed, &c.vehicle, &c.color, &c.extreme);
    return c;
}

// Returns the event number saved at construction for the race time comparison.
s32 Statistic::GetEvent(void) {
    return event;
}

// Returns the address of the raw default value without checking whether a default exists.
u32* Statistic::GetDefaultPtr(void) {
    return &default_value;
}

// Returns the address of the working value, which can differ from the stored difficulty entry until commit.
u32* Statistic::GetValuePtr(void) {
    return &value;
}

// Stores the raw value and marks the statistic dirty without updating the entry.
void Statistic::SetRaw(u32 v) {
    value = v;
    dirty = 1;
}

// If event has a contest name, gets or creates the identity's stat of this type for it and looks up its default;
// otherwise uses gNullStatEntry with no default. Starts with the entry's value for difficulty, and dirty cleared.
Statistic::Statistic(int identity, u32 type, s32 event, int difficulty) {
    const char* name;

    this->identity = identity;
    this->difficulty = difficulty;
    this->type = type;
    this->event = event;
    name = GetContestName(event);
    if (name != NULL) {
        entry = GetOrCreateStat(this->identity, this->type, name);
        has_default = GetDefaultStat(this->type, name, &default_value);
    } else {
        entry = &gNullStatEntry;
        has_default = 0;
    }
    value = entry->values[this->difficulty].value;
    dirty = 0;
}

// Reports whether the difficulty entry is set or the statistic has an uncommitted value.
BOOL Statistic::HasValue(void) {
    return entry->values[difficulty].set || dirty;
}

// Returns the complete stat type, including the flags used to compare records.
u32 Statistic::GetType(void) {
    return type;
}

// Reports whether construction found a default for this stat type and contest.
BOOL Statistic::HasDefault(void) {
    return has_default;
}

// Formats the statistic's current working value by type and returns the caller's buffer.
char* Statistic::Format(char* buf, int size) {
    return FormatStatValue(type, value, buf, size);
}

// Unpacks the vehicle, color and extreme flag stored for this statistic's difficulty.
VehicleChoice Statistic::GetChoice(void) {
    return StatsUnpackChoice(entry->values[difficulty].choice);
}

// Tests whether this stored value beats the other's at their respective difficulties. Set beats unset. Ties fail.
BOOL Statistic::IsBetterThan(const Statistic* other) const {
    return CompareStatValues(entry, difficulty, other->entry, other->difficulty) < 0;
}

// When dirty and not on gNullStatEntry, writes value as the entry's value for difficulty, marks it set, stores the
// player 0 vehicle choice (index, trim, extreme) and calls MarkIdentityUsed. Clears dirty either way.
void Statistic::Commit(void) {
    if (dirty && entry != &gNullStatEntry) {
        VehicleInfo* v;
        VehicleColor* c;

        entry->values[difficulty].value = value;
        entry->values[difficulty].set = 1;
        v = GetPlayerVehicle(0);
        c = GetVehicleColor(v, 0);
        entry->values[difficulty].choice = PackChoice(v->index, c->trim, c->extreme);
        MarkIdentityUsed(identity);
    }
    dirty = 0;
}

// Restores the value for the statistic's own difficulty from the entry and clears the dirty flag.
void Statistic::Revert(void) {
    value = entry->values[difficulty].value;
    dirty = 0;
}

// Uses Statistic to look up the event and load the difficulty slot whose bits the real accessors read as a float.
RealStatistic::RealStatistic(int identity, u32 type, s32 event, int difficulty)
    : Statistic(identity, type, event, difficulty) {}

// Reads the default value's bits as a float without checking the default flag.
f32 RealStatistic::GetDefault(void) {
    return *(f32*)GetDefaultPtr();
}

// Reads the working value's bits as a float, including any uncommitted edit.
f32 RealStatistic::GetValue(void) {
    return *(f32*)GetValuePtr();
}

// Stores the float's bit pattern as the working value and marks the statistic dirty.
void RealStatistic::SetValue(f32 v) {
    SetRaw(*(u32*)&v);
}

// A result sets a record if it beats the current best, including a pending improvement.
// With no record yet, beat the game's starting mark if one exists. Otherwise accept
// the first result. For time records, a faster finish wins in Excite Race and a higher
// time wins in Challenge. Crush Challenge compares the bonus for knocking out all opponents.
BOOL RealStatistic::IsNewRecord(f32 v) {
    if (HasValue() || HasDefault()) {
        f32 best;
        u32 compare;

        if (HasValue()) {
            best = GetValue();
        } else {
            best = GetDefault();
        }
        u32 type = GetType();

        compare = type & STF_COMPARE_MASK;
        if (type == kStatRaceTime) {
            s32 ev = GetEvent();
            if (ev >= 0) {
                EventInfo* e = ::GetEvent(ev);
                compare = STF_COMPARE_HIGHER;
                if (e->type == kEventExcite) {
                    compare = STF_COMPARE_LOWER;
                }
            }
        }
        switch (compare) {
        default:
            GamePanic("RealStatistic: stat type %x has invalid compare type %x!", GetType(),
                        GetType() & STF_COMPARE_MASK);
        case STF_COMPARE_HIGHER:
            return v > best;
        case STF_COMPARE_LOWER:
            return v < best;
        }
    }
    return 1;
}

// Initializes the event or best record through Statistic. The integer accessors use the stored word directly.
IntStatistic::IntStatistic(int identity, u32 type, s32 event, int difficulty)
    : Statistic(identity, type, event, difficulty) {}

// Returns the default word as a signed integer without checking whether a default exists.
s32 IntStatistic::GetDefault(void) {
    return *GetDefaultPtr();
}

// Reads the working value as a signed integer, including any uncommitted edit.
s32 IntStatistic::GetValue(void) {
    return *(s32*)GetValuePtr();
}

// Passes the integer to SetRaw to replace the working value and mark the statistic dirty.
void IntStatistic::SetValue(s32 v) {
    SetRaw(v);
}

// True if v beats the stored value (or the default if none is stored) by the type's STF_COMPARE
// bits; always true if neither exists.
BOOL IntStatistic::IsNewRecord(s32 v) {
    if (HasValue() || HasDefault()) {
        s32 best;

        if (HasValue()) {
            best = GetValue();
        } else {
            best = GetDefault();
        }
        switch (GetType() & STF_COMPARE_MASK) {
        default:
            GamePanic("IntStatistic: stat type %x has invalid compare type %x!", GetType(),
                        GetType() & STF_COMPARE_MASK);
        case STF_COMPARE_HIGHER:
            return v > best;
        case STF_COMPARE_LOWER:
            return v < best;
        }
    }
    return 1;
}

// Names match ignoring case; "*" matches anything.
BOOL MatchContestName(const char* a, const char* b) {

    BOOL match = strcasecmp(a, b) == 0 || strcasecmp(a, "*") == 0 || strcasecmp(b, "*") == 0;
    return match;
}

// Requires equal stat types and a case-insensitive name match, with a lone * matching any name on either side.
BOOL StatEntry::Matches(u32 type, const char* name) const {
    return this->type == type && MatchContestName(this->name, name);
}

// The identity's stat of this type and contest name, or NULL.
StatEntry* FindStat(int identity, u32 type, const char* name) {
    int i;

    for (i = 0; i < gStatLists[identity]->Count(); i++) {
        StatEntry* e = gStatLists[identity]->At(i);
        if (e->Matches(type, name)) {
            return e;
        }
    }
    return NULL;
}

// Adds an empty stat to the identity's list and keeps the saved count in step; it
// is a fatal error if the list is full.
StatEntry* CreateStat(int identity, u32 type, const char* name) {
    StatEntry* e;

    if (!gStatLists[identity]->HasRoom()) {
        GamePanic("Stats: create_stat couldn't add a stat to identity %d; try increasing MAX_STATS_PER_IDENTITY "
                    "from %d",
                    identity, MAX_STATS_PER_IDENTITY);
    }
    e = gStatLists[identity]->Add();
    e->type = type;
    e->name = gStatsStrings->Intern(name);
    e->values[0].set = 0;
    e->values[1].set = 0;
    e->values[2].set = 0;
    gStatsMemoryCard->identities[identity].count = gStatLists[identity]->count;
    return e;
}

// StatsCheck is empty and StatsCheck2 and StatsCheck3 only call it in turn, so the calls in GetOrCreateStat and
// GetStatValue do nothing.
void StatsCheck(void) {}

// GetOrCreateStat calls this before FindStat. It runs the empty StatsCheck and leaves the lookup to its caller.
void StatsCheck2(void) {
    StatsCheck();
}

// GetStatValue calls this before FindStat. It delegates to StatsCheck2 and does no validation.
void StatsCheck3(void) {
    StatsCheck2();
}

static const StatTypeInfo gStatTypes[] = {
    {kStatJump, "jump", "Records:JUMP"},
    {kStatDrift, "drift", "Records:DRIFT"},
    {kStatAirSpin, "air_spin", "Records:AIR_SPIN"},
    {kStatJumpCombo, "jump_combo", "Records:JUMP_COMBO"},
    {kStatFinish, NULL, "Records:FINISH"},
    {kStatCloseCall, "close_call", "Records:TREE_RUN"},
    {kStatRaceTime, NULL, "Records:RACE_TIME"},
    {kStatNone, NULL, NULL},
};

// Looks up a stat by type. Type zero ends the table, so a request for
// zero takes the same panic path as any other unknown type.
const StatTypeInfo* GetStatTypeInfo(s32 type) {
    const StatTypeInfo* info;

    for (info = gStatTypes; info->type != 0; info++) {
        if (info->type == type) {
            return info;
        }
    }
    GamePanic("Stats: get_stat_type_info called with invalid type %d", type);
    return NULL;
}

// Finds the list with this name and difficulty (an identity below 0 means the chunk's shared set, which no caller
// uses), or with create makes one in an unused slot.
HighScoreList* FindHighScoreList(int identity, const char* name, s32 difficulty, BOOL create) {
    HighScoreList* empty;
    int i;
    HighScoreList* list;

    if (identity < 0) {
        list = gStatsMemoryCard->lists;
    } else {
        list = gStatsMemoryCard->identities[identity].lists;
    }
    empty = NULL;
    for (i = 0; i < NUM_HS_LISTS; i++, list++) {
        if (!list->used) {
            empty = list;
        } else if (list->difficulty == difficulty && list->name != NULL && strcasecmp(name, list->name) == 0) {
            return list;
        }
    }
    if (!create) {
        return NULL;
    }
    DebugPrint("Stats: creating a new high score list for %s", name);
    if (empty == NULL) {
        GamePanic("Stats: didn't find an empty slot for %s!", name);
    }
    memset(empty, 0, sizeof(HighScoreList));
    empty->name = gStatsStrings->Intern(name);
    empty->difficulty = difficulty;
    empty->used = 1;
    return empty;
}

// Returns the localized string for the matching stat type's loc_key.
const char* GetStatLabel(u32 type) {
    return GetLocalizedString(GetStatTypeInfo(type)->loc_key);
}

// Formats a stat for display by its data type (real or int) and unit bits; an air spin counts 360 per unit.
char* FormatStatValue(u32 type, s32 value, char* buf, int size) {
    union {
        s32 i;
        f32 f;
    } u;

    u.i = value;
    switch (type & STF_DATA_TYPE_MASK) {
    case STF_DATA_TYPE_REAL: {
        f32 v = u.f;

        switch (type & STF_UNIT_MASK) {
        case 0x400:
            FormatRaceTime(buf, size, v);
            break;
        case 0x800:
            FormatDistanceValue(buf, size, 1, v);
            break;
        default:
            GamePanic("stats: unit type (%x) is not value with data type STF_DATA_TYPE_REAL", type & STF_UNIT_MASK);
        case 0x4000:
            SafeSprintf(buf, size, "%.1f", v);
            break;
        }
        break;
    }
    case STF_DATA_TYPE_INT:
        switch (type & STF_UNIT_MASK) {
        case 0x1000:
            SafeSprintf(buf, size, "%d %s", value, value == 1 ? "Time" : "Times");
            break;
        case 0x2000:
            FormatIntegerWithSuffix(value, buf);
            break;
        case 0x8000:
            SafeSprintf(buf, size, "%d%s", value * 360, GetLocalizedString("Records:AIR_SPIN_UNITS") + 1);
            break;
        case 0x10000:
            SafeSprintf(buf, size, "%d %s", value, GetLocalizedString("Records:JUMP_COMBO_UNITS") + 1);
            break;
        default:
            GamePanic("stats: unit type (%x) is not value with data type STF_DATA_TYPE_INT", type & STF_UNIT_MASK);
        case 0x4000:
            SafeSprintf(buf, size, "%d", value);
            break;
        }
        break;
    default:
        GamePanic("stats: unknown data type field (%x)", type & STF_DATA_TYPE_MASK);
        SafeSprintf(buf, size, "INVALID_DATA_TYPE");
        break;
    }
    return buf;
}

// Returns the gStatTypes type whose low byte (type & 0xFF) equals index; panics with "Stats: get_from_index called with
// invalid index %d" when there is none.
StatType GetStatTypeFromIndex(u32 index) {
    const StatTypeInfo* info;

    for (info = gStatTypes; info->type != 0; info++) {
        if ((info->type & 0xFF) == index) {
            return info->type;
        }
    }
    GamePanic("Stats: get_from_index called with invalid index %d", index);
    return kStatNone;
}

// Allocates the memory card chunk ('Stat'), the per-identity lists and the string pool, and loads stats.val.
void StatsInitImpl(void) {
    int i;

    DebugPrint("Stats: allocating %d bytes for memcard chunk", sizeof(StatsChunk));
    gStatsMemoryCard = (StatsChunk*)operator new(sizeof(StatsChunk), "StatsMC");
    memset(gStatsMemoryCard, 0, sizeof(StatsChunk));
    for (i = 0; i < kIdentitySlotCount; i++) {
        gStatLists[i] =
            new ("stats_array") StatList(gStatsMemoryCard->identities[i].stats, MAX_STATS_PER_IDENTITY);
    }
    gStatsStrings = new ("stats_strings") StringPool(gStatsMemoryCard->strings, STRING_POOL_SIZE);
    AddMemCardChunk('Stat', 7, gStatsMemoryCard, sizeof(StatsChunk), StatsSaveEvent);
    IdentRegisterCallback(StatsIdentityCallback);
    gStatsTable = LoadValueTable("stats.val");
    gStatsFirstLoad = 1;
}

// Frees the stats.val table, the string pool, each identity's stat list and the memory card chunk (set to NULL).
void StatsShutdownImpl(void) {
    int i;

    FreeValueTable(gStatsTable);
    delete gStatsStrings;
    for (i = 0; i < kIdentitySlotCount; i++) {
        delete gStatLists[i];
    }
    delete gStatsMemoryCard;
    gStatsMemoryCard = NULL;
}

// Looks up the default for this contest in stats.val, falling back to default_default_stats (the only node the
// shipped stats.val has). A distance default is in the current short-distance unit (feet or meters) and is divided
// by its conv to give meters. Returns 0 when the name is NULL or the type has no default key.
BOOL GetDefaultStat(u32 type, const char* name, u32* out) {
    const StatTypeInfo* info;
    ValueNode* node;
    int i;

    if (name == NULL) {
        return 0;
    }
    info = GetStatTypeInfo(type);
    if (info->key == NULL) {
        return 0;
    }
    for (i = 0; (node = gStatsTable->GetChild(i)) != NULL; i++) {
        if (strcasecmp(node->GetName(), "default_stats") == 0 &&
            strcasecmp(node->GetString("contest_name", ""), name) == 0 && node->Has(info->key)) {
            break;
        }
    }
    if (node == NULL) {
        node = gStatsTable->FindChild("default_default_stats");
    }
    if (out != NULL) {
        switch (type & STF_DATA_TYPE_MASK) {
        case STF_DATA_TYPE_INT:
            *out = node->GetIntValue(info->key);
            break;
        case STF_DATA_TYPE_REAL: {
            f32 v = node->GetFloat(info->key);
            switch (type & STF_UNIT_MASK) {
            case 0x800:
                v = v / gCurrentUnits.sys.s_dist.conv;
                break;
            }
            *out = *(u32*)&v;
            break;
        }
        }
    }
    return 1;
}

// Returns the identity's stat of this type and contest name, creating it with CreateStat when FindStat finds none.
StatEntry* GetOrCreateStat(int identity, u32 type, const char* name) {
    StatEntry* e;

    StatsCheck2();
    e = FindStat(identity, type, name);
    if (e == NULL) {
        e = CreateStat(identity, type, name);
    }
    return e;
}

// Returns the value for difficulty of the identity's stat of this type and contest name, or def when there is no
// such stat or the difficulty is not set. Does not create a stat.
u32 GetStatValue(int identity, u32 type, const char* name, int difficulty, u32 def) {
    StatEntry* e;

    StatsCheck3();
    e = FindStat(identity, type, name);
    if (e == NULL || !e->values[difficulty].set) {
        return def;
    }
    return e->values[difficulty].value;
}

// Returns the stored entry count for an identity's named high-score
// list at difficulty, or 0 if name is null or no list exists.
s32 GetHighScoreCount(int identity, const char* name, s32 difficulty) {
    if (name != NULL) {
        HighScoreList* list = FindHighScoreList(identity, name, difficulty, 0);
        if (list != NULL) {
            return list->count;
        }
    }
    return 0;
}

// Returns a pointer to the indexed high score, or null for a missing
// list or index >= count. The function assumes a nonnegative index.
HighScore* GetHighScore(int identity, const char* name, s32 difficulty, int index) {
    if (name != NULL) {
        HighScoreList* list = FindHighScoreList(identity, name, difficulty, 0);
        if (list != NULL && index < list->count) {
            return &list->entries[index];
        }
    }
    return NULL;
}

// Return the proposed rank without adding the score. Count the rows before the
// first missing player name, lower score or equal score with a worse time. A faster
// finish wins in Excite Race. A higher time wins in Challenge, including the knockout
// time bonus in Crush Challenge. Count earlier exact ties too. If the score would
// come last, return the number of entries already in the list.
int FindHighScorePos(HighScoreList* list, s32 event, s32 score, f32 time) {
    EventInfo* ev = GetEvent(event);
    int i;

    for (i = 0; i < list->count; i++) {
        if (list->entries[i].name == NULL) {
            break;
        }
        if (list->entries[i].score < score) {
            break;
        }
        if (score == list->entries[i].score) {
            if (ev->type == kEventExcite) {
                if (list->entries[i].time > time) {
                    break;
                }
            } else if (list->entries[i].time < time) {
                break;
            }
        }
    }
    return i;
}

// Where score would place in the identity's list for the event and difficulty; makes the list if it is missing.
// NUM_HIGH_SCORES when the event has no contest name.
int GetHighScoreRank(int identity, s32 event, s32 difficulty, s32 score, f32 time) {
    const char* name = GetContestName(event);

    if (name != NULL) {
        return FindHighScorePos(FindHighScoreList(identity, name, difficulty, 1), event, score, time);
    }
    return NUM_HIGH_SCORES;
}

// Puts a high score into the identity's list for the event's contest and difficulty (made if missing): the player name
// interned in the pool, score, grade, time and player 0's packed vehicle choice, at its FindHighScorePos place, the
// last of NUM_HIGH_SCORES dropping out. Returns 1 when placed; 0 below the list or with no contest name.
int AddHighScore(int identity, s32 event, s32 difficulty, const char* player, s32 score, s32 grade, f32 time) {
    const char* name = GetContestName(event);

    if (name != NULL) {
        HighScoreList* list = FindHighScoreList(identity, name, difficulty, 1);
        int pos = FindHighScorePos(list, event, score, time);

        if (pos < NUM_HIGH_SCORES) {
            HighScore hs;
            VehicleInfo* v;
            VehicleColor* c;

            hs.name = gStatsStrings->Intern(player);
            hs.score = score;
            hs.grade = grade;
            hs.time = time;
            v = GetPlayerVehicle(0);
            c = GetVehicleColor(v, 0);
            hs.choice = PackChoice(v->index, c->trim, c->extreme);
            list->count = list->count > NUM_HIGH_SCORES - 1 ? NUM_HIGH_SCORES - 1 : list->count;
            memmove(&list->entries[pos] + 1, &list->entries[pos], (list->count - pos) * sizeof(HighScore));
            list->entries[pos] = hs;
            list->count++;
            return 1;
        }
        return 0;
    }
    return 0;
}

// Combines vehicle, trim shifted left 8 bits and extreme shifted left 16 bits with bitwise OR.
u32 PackChoice(s32 vehicle, s32 trim, s32 extreme) {
    return (extreme << 16) | (trim << 8) | vehicle;
}

// Reads vehicle and trim from the two low bytes in order and tests the third byte for extreme mode.
void UnpackChoice(u32 packed, s32* vehicle, s32* trim, bool* extreme) {
    *vehicle = packed & 0xFF;
    *trim = (packed >> 8) & 0xFF;
    *extreme = ((packed >> 16) & 0xFF) != 0;
}

// Reads the event node's name string with a null fallback for a missing attribute.
const char* GetContestName(s32 event) {
    return GetEvent(event)->node->GetString("name", NULL);
}

// Marks the requested identity slot used, then restores the previous slot.
void MarkIdentityUsed(int identity) {
    int cur = IdentGetCurrentSlot();

    IdentSelectSlot(identity);
    IdentMarkSlotUsed();
    IdentSelectSlot(cur);
}

// A set value beats an unset one. Two unset values give 0. With both set, a's type selects real or signed
// integer comparison and whether lower or higher wins. Invalid types panic only on this path.
// Returns -1 if a wins and 1 if b wins or the two set values tie.
int CompareStatValues(StatEntry* a, int a_difficulty, StatEntry* b, int b_difficulty) {
    StatValue* av = &a->values[a_difficulty];

    if (av->set) {
        StatValue* bv = &b->values[b_difficulty];
        if (bv->set) {
            switch (a->type & STF_DATA_TYPE_MASK) {
            case STF_DATA_TYPE_REAL:
                switch (a->type & STF_COMPARE_MASK) {
                case STF_COMPARE_LOWER:
                    if (*(f32*)&av->value < *(f32*)&bv->value) {
                        return -1;
                    }
                    return 1;
                case STF_COMPARE_HIGHER:
                    if (*(f32*)&av->value > *(f32*)&bv->value) {
                        return -1;
                    }
                    return 1;
                default:
                    GamePanic("compare_stats: invalid stat compare type %x", a->type & STF_COMPARE_MASK);
                    return 0;
                }
            case STF_DATA_TYPE_INT:
                switch (a->type & STF_COMPARE_MASK) {
                case STF_COMPARE_LOWER:
                    return (s32)av->value < (s32)bv->value ? -1 : 1;
                case STF_COMPARE_HIGHER:
                    return (s32)av->value > (s32)bv->value ? -1 : 1;
                default:
                    GamePanic("compare_stats: invalid stat compare type %x", a->type & STF_COMPARE_MASK);
                    return 0;
                }
            default:
                GamePanic("compare_stats: invalid stat data type %x", a->type & STF_DATA_TYPE_MASK);
                return 0;
            }
        }
        return -1;
    }
    return b->values[b_difficulty].set;
}

// After loading or saving, add the start address of the stats string pool to each saved byte offset.
// Before saving, subtract that address to get the offsets of stat names, high score lists' event names
// and the player names on those lists.
u32 PoolOffsetToPtr(u32 offset) {
    return offset + (u32)gStatsStrings->data;
}

u32 PoolPtrToOffset(u32 ptr) {
    return ptr - (u32)gStatsStrings->data;
}

typedef u32 (*NameFixup)(u32 name);

// For each used list of the n, replaces its name and the name of each of its entries (up to count) with fix(name).
void FixupHighScoreLists(HighScoreList* lists, int n, NameFixup fix) {
    int i;

    for (i = 0; i < n; i++) {
        if (lists[i].used) {
            int j;

            lists[i].name = (const char*)fix((u32)lists[i].name);
            for (j = 0; j < lists[i].count; j++) {
                lists[i].entries[j].name = (const char*)fix((u32)lists[i].entries[j].name);
            }
        }
    }
}

// Replaces names in the chunk with fix(name): for each identity its stat names (up to count) and, through
// FixupHighScoreLists, its high score lists; then the chunk's own lists.
void FixupNames(NameFixup fix) {
    int i;

    for (i = 0; i < kIdentitySlotCount; i++) {
        IdentityStats* id = &gStatsMemoryCard->identities[i];
        int j;

        for (j = 0; j < id->count; j++) {
            id->stats[j].name = (const char*)fix((u32)id->stats[j].name);
        }
        FixupHighScoreLists(id->lists, NUM_HS_LISTS, fix);
    }
    FixupHighScoreLists(gStatsMemoryCard->lists, NUM_HS_LISTS, fix);
}

// Restores stat and high score name pointers in place from offsets into the stats string pool.
void StatsNamesToPtrs(void) {
    FixupNames(PoolOffsetToPtr);
}

// Converts stat and high score name pointers in place to offsets into the stats string pool before saving.
void StatsNamesToOffsets(void) {
    FixupNames(PoolPtrToOffset);
}

// Copies every identity's count from the stats memory card chunk into the corresponding stat list.
static inline void SyncStatCounts(void) {
    int i;

    for (i = 0; i < kIdentitySlotCount; i++) {
        gStatLists[i]->count = gStatsMemoryCard->identities[i].count;
    }
}

// Save all profiles' records and scores together in the 0x3E7D0-byte statistics
// section (version 7). During the write, record each name's position
// from the start of the shared name pool. Restore memory addresses after writing.
// On load, restore addresses and record counts. The first successful load also
// runs an empty routine. If a load fails with any required section missing, clear
// all profiles' statistics and counts, even if the statistics section was present.
// Unused: save notification 5 would also restore addresses. The save system never sends it.
void StatsSaveEvent(int event) {
    switch (event) {
    case kChunkPreLoad:
        break;
    case kChunkLoaded:
        StatsNamesToPtrs();
        SyncStatCounts();
        if (gStatsFirstLoad) {
            StatsFirstLoad();
            gStatsFirstLoad = 0;
        }
        break;
    case kChunkNotLoaded:
        memset(gStatsMemoryCard, 0, sizeof(StatsChunk));
        SyncStatCounts();
        break;
    case kChunkPreSave:
        StatsNamesToOffsets();
        break;
    case kChunkSaved:
    case 5:
        StatsNamesToPtrs();
        break;
    }
}

// Handles identity notifications by zeroing the slot's saved stats and
// resetting its stat-list count when an identity is cleared.
void StatsIdentityCallback(int identity, int event) {
    switch (event) {
    case kIdentCleared:
        DebugPrint("Stats: Identity called to say that %d was cleared", identity);
        memset(&gStatsMemoryCard->identities[identity], 0, sizeof(IdentityStats));
        gStatLists[identity]->count = 0;
        break;
    }
}

// Empty hook after the first Stat load restores names and counts. The callback then clears the first-load flag.
void StatsFirstLoad(void) {}
