// Difficulty (0x80204AA4-0x802057A8): the easy/medium/hard levels and their values from
// difficulty.val, with per-event overrides (the event's own node, then "<mode>_<key>" keys).
// Names are guesses apart from the file names, level names and messages.
// Talks to: eve (event values); read by the AI and race code.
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




void* operator new(size_t size, const char* tag);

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
    const char* Find(const char* key) {
        if (eventNode && eventNode->Has(key)) {
            return eventNode->GetValue(key);
        }
        if (levelNode->Has(key)) {
            return levelNode->GetValue(key);
        }
        return NULL;
    }
    const char* Get(const char* key) {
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

void InitializeDifficulty(void) {
    gDifficultyInitialized = 1;
    gCurrentDifficulty = NULL;
    RaceOpts* race_opts = GetWorldRaceOpts();
    gCurrentDifficulty = new ("difficulty") Difficulty(race_opts->difficulty, race_opts->event);
}

int GetDifficultyLevel(void) { return gCurrentDifficulty->level; }

#pragma push
#pragma opt_common_subs off  /* Was a flag for the whole file; only these two getters need it. Exact with it, original spelling unproven. */
f32 GetDifficultyFloat(const char* key) { return atof(gCurrentDifficulty->Get(key)); }

const char* GetDifficultyTuningString(const char* key) { return gCurrentDifficulty->Get(key); }
#pragma pop

int GetDifficultyTuningBool(const char* key) {
    const char* text = gCurrentDifficulty->Get(key);
    return strcasecmp(text, "yes") == 0 || strcasecmp(text, "true") == 0;
}

void FreeDifficulty(void) {
    gDifficultyInitialized = 0;
    delete gCurrentDifficulty;
}

const char* GetDifficultyString(const char* key, int level, int event) {
    Difficulty d(level, event);
    return d.Get(key);
}

int GetDifficultyBool(const char* key, int level, int event) {
    Difficulty d(level, event);
    const char* text = d.Get(key);
    int enabled = 1;
    if (strcasecmp(text, "yes") && strcasecmp(text, "true")) {
        enabled = 0;
    }
    return enabled;
}

}  // extern "C"
