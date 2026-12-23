// Difficulty: the easy/medium/hard levels and their values from
// difficulty.val, with per-event overrides (the event's own node, then "<mode>_<key>" keys).
// Names are guesses apart from the file names, level names and messages.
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
    const char* name;     // offset 0x0
    const char* display;  // offset 0x4
    const char* node;     // offset 0x8
};

extern "C" {
const char* GetEventString(int event);
const DiffLevel* GetDiffLevel(int level);
}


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

    int level;              // offset 0x0
    ValueTable* table;      // offset 0x4
    ValueNode* levelNode;   // offset 0x8
    ValueNode* eventNode;   // offset 0xC
    const char* prefix;     // offset 0x10
};

}  // namespace

u8 gDifficultyInitialized;
Difficulty* gCurrentDifficulty;      // current difficulty


extern "C" {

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

}  // extern "C"

const DiffLevel gDifficultyLevels[3] = {
    {"easy", "Easy", "easy_difficulty"},
    {"medium", "Medium", "medium_difficulty"},
    {"hard", "Hard", "hard_difficulty"},
};

extern "C" {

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

int GetDifficultyLevelIndex(const char* name) { return FindDifficultyLevelIndex(name); }

// Makes the current difficulty from the level and event of the world's race options.
void InitializeDifficulty(void) {
    gDifficultyInitialized = 1;
    gCurrentDifficulty = NULL;
    RaceOpts* race_opts = GetWorldRaceOpts();
    gCurrentDifficulty = new ("difficulty") Difficulty(race_opts->difficulty, race_opts->event);
}

int GetDifficultyLevel(void) { return gCurrentDifficulty->level; }

// The current difficulty's value for key as a number.
f32 GetDifficultyFloat(const char* key) { return atof(gCurrentDifficulty->Get(key)); }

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

}  // extern "C"
