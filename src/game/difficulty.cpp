// Difficulty: the easy/medium/hard levels and their values from
// difficulty.val, with per-event overrides (the event's own node, then "<mode>_<key>" keys).
// Talks to: eve (event values); read by the AI and race code.
#include "game/mem.h"
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/eve.h"
#include "game/difficulty.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/haschild.h"
#include "game/eventtype.h"





struct DiffLevel {
    // "easy", "medium" or "hard", matched without case by FindDifficultyLevelIndex.
    const char* name;     // offset 0x0
    // "Easy", "Medium" or "Hard"; nothing reads it.
    const char* display;  // offset 0x4
    // Name of the level's node in difficulty.val, and of an event's own child node that overrides it.
    const char* node;     // offset 0x8
};

const char* GetEventString(int event);
const DiffLevel* GetDiffLevel(int level);


namespace {

class Difficulty {
public:
    // Loads difficulty.val and takes the node of the level. For a valid event it also takes the event's own child
    // node of that name (if it has one) and the event's prefix: excite, zone or fs by event type, none for other
    // types.
    Difficulty(int level, int event) {
        this->level = level;
        table = NULL;
        levelNode = NULL;
        eventNode = NULL;
        prefix = NULL;
        table = LoadValueTable("difficulty.val");
        const DiffLevel* d = GetDiffLevel(level);
        levelNode = table->FindChild(d->node);
        if (event >= 0 && event < GetNumEvents()) {
            ValueNode* ev = GetEvent(event)->node;
            if (HasChild(ev, d->node)) {
                eventNode = ev->FindChild(d->node);
            }
            prefix = GetEventString(event);
        }
    }
    // FreeDifficulty, GetDifficultyString and GetDifficultyBool clear the prefix
    // and node pointers here, then release and clear the table.
    ~Difficulty(void) {
        prefix = NULL;
        levelNode = NULL;
        eventNode = NULL;
        FreeValueTable(table);
        table = NULL;
    }
    // The value of key from the event's own node if it has the key, else from the level's node; NULL if neither has
    // it.
    const char* Find(const char* key) const {
        if (eventNode && eventNode->Has(key)) {
            return eventNode->GetValue(key);
        }
        if (levelNode->Has(key)) {
            return levelNode->GetValue(key);
        }
        return NULL;
    }
    // Tries "<prefix>_<key>" first when the event has a prefix, then the plain key; a key that is not found is a
    // fatal error.
    const char* Get(const char* key) const {
        const char* v = NULL;
        if (prefix) {
            char buf[100];
            SafeSprintf(buf, sizeof(buf), "%s_%s", prefix, key);
            v = Find(buf);
        }
        if (!v) {
            v = Find(key);
        }
        if (!v) {
            GamePanic("Difficulty: \"%s\" was not found", key);
        }
        return v;
    }

    // 0 easy, 1 medium, 2 hard: the index into gDifficultyLevels, from the race options.
    int level;              // offset 0x0
    // The loaded difficulty.val.
    ValueTable* table;      // offset 0x4
    // difficulty.val's node for the level (DiffLevel::node).
    ValueNode* levelNode;   // offset 0x8
    // The event's own child node of that name, NULL when it has none; Find looks here first.
    ValueNode* eventNode;   // offset 0xC
    // "excite", "zone" or "fs", for Get to try "<prefix>_<key>" first; NULL for any other event.
    const char* prefix;     // offset 0x10
};

}  // namespace

u8 gDifficultyInitialized;
Difficulty* gCurrentDifficulty;      // current difficulty


// The key prefix for the event's type: "excite", "zone" or "fs"; NULL for any other type.
const char* GetEventString(int event) {
    switch (GetEvent(event)->type) {
    case kEventExcite:
        return "excite";
    case kEventZone:
        return "zone";
    case kEventFreestyle:
        return "fs";
    }
    return NULL;
}

const DiffLevel gDifficultyLevels[3] = {
    {"easy", "Easy", "easy_difficulty"},
    {"medium", "Medium", "medium_difficulty"},
    {"hard", "Hard", "hard_difficulty"},
};

// Returns the indexed Easy, Medium or Hard record without checking bounds. Construction uses its node name.
const DiffLevel* GetDiffLevel(int level) { return &gDifficultyLevels[level]; }

// The index of the level called easy, medium or hard (ignoring case); any other name is a fatal error.
int FindDifficultyLevelIndex(const char* name) {
    for (u32 i = 0; i < 3; i++) {
        if (strcasecmp(name, gDifficultyLevels[i].name) == 0) {
            return i;
        }
    }
    GamePanic("Difficulty: can't find a difficulty level named '%s'", name);
    return 0;
}

// Matches one of three difficulty names ignoring case and returns its index. A miss calls GamePanic.
int GetDifficultyLevelIndex(const char* name) { return FindDifficultyLevelIndex(name); }

// Makes the current difficulty from the level and event of the world's race options.
void InitializeDifficulty(void) {
    gDifficultyInitialized = 1;
    gCurrentDifficulty = NULL;
    RaceOpts* race_opts = GetWorldRaceOpts();
    gCurrentDifficulty = new ("difficulty") Difficulty(race_opts->difficulty, race_opts->event);
}

// Returns the active difficulty's numeric level copied from race options, without doing a name lookup.
int GetDifficultyLevel(void) { return gCurrentDifficulty->level; }

// The current difficulty's value for key as a number.
f32 GetDifficultyFloat(const char* key) { return atof(gCurrentDifficulty->Get(key)); }

// Tries excite_, zone_ or fs_ where applicable, then the plain key. Each tries event before level. A miss panics.
const char* GetDifficultyTuningString(const char* key) { return gCurrentDifficulty->Get(key); }

// The current difficulty's value for key as a flag: true for "yes" or "true", ignoring case.
int GetDifficultyTuningBool(const char* key) {
    const char* text = gCurrentDifficulty->Get(key);
    return strcasecmp(text, "yes") == 0 || strcasecmp(text, "true") == 0;
}

// Frees the current difficulty.
void FreeDifficulty(void) {
    gDifficultyInitialized = 0;
    delete gCurrentDifficulty;
}

// The value for key at the given level and event, from a temporary Difficulty (the current one is not touched) whose
// table is released when the call returns.
const char* GetDifficultyString(const char* key, int level, int event) {
    Difficulty d(level, event);
    return d.Get(key);
}

// Like GetDifficultyTuningBool, but for the given level and event.
bool GetDifficultyBool(const char* key, int level, int event) {
    Difficulty d(level, event);
    const char* text = d.Get(key);
    return !strcasecmp(text, "yes") || !strcasecmp(text, "true");
}
