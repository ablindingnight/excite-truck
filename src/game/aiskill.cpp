// AI skill: reads each contest's skill range and speed factor (directly or
// interpolated between easy/medium/hard by AI strength), then spreads the AI drivers' start and race
// speeds across that range in a shuffled order, with per-driver overrides.
// Talks to: difficulty and eve (event values), driver, aidriver, random, valtable.
#include "game/driver.h"
#include "game/world.h"
#include "game/aiskill.h"

struct RaceSetup;
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/idealres.h"
#include "game/carrival.h"
#include "game/aidriver.h"
#include "game/random.h"
#include "game/tunedash.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/mathutil.h"



struct SkillEntry {
    // Starting skill, set by InitializeSkillOverrides and SetAISpeedFactor; nothing reads it.
    f32 start;  // offset 0x0
    // Race skill: PickAiRaceLineTime divides the line time by it, GetAiRaceSkill scales it by gDroneSpeed.
    f32 race;   // offset 0x4
};

struct SkillTable {
    // Both sorts start from sk.y. Each subtracts sk.x times the sorted index divided by max(1, count - 1).
    f32 base;              // offset 0x0
    // No code reads or writes it by name.
    f32 unk4;
    // Start and race skill per car slot.
    SkillEntry entries[kRaceCarSlots];  // offset 0x8
    // GetRaceTrackSpeedFactor of the race; written here and never read.
    f32 rtt;               // offset 0x48
};

struct DriverBonus {
    // Driver id, matched against SkillSlot::driver.
    s32 id;
    // The driver's rank, added to its sort score.
    s32 bonus;
};

struct SkillSlot {
    // Car slot of this sort record; picks its entry in gSkillOverrides.
    s32 idx;     // offset 0x0
    // Driver id racing in that slot, from cars; matched to DriverBonus::id.
    s32 driver;  // offset 0x4
    // Ascending sort key: a random jitter plus the driver's rank, jittered again before the second sort.
    s32 score;   // offset 0x8
};

struct StrengthDef {
    // Which blend the strength uses: 0 from easy to medium, 1 from medium to hard.
    s32 level;
    // Position within that blend, 0 to 1.
    f32 frac;
};

#include "game/resext.h"
#include "game/aigrid.h"



u8 gAiSkillActive;  // active
u8 gAiAttractMode;
f32 gDroneSpeed = 1.0f;  // drone speed
SkillTable gSkillOverrides;

// Calls GamePanic with the table name and key if the node lacks that key.
void CheckTableElementExists(ValueNode* node, const char* key, const char* table) {
    if (!node->Has(key)) {
        GamePanic("AI: Warning: table \"%s\" has no element \"%s\"", table, key);
    }
}

// Stripped by the linker; keeps its message in place.
f32 GetGhostSkillTime(void* ghost) {
    if (!ghost) {
        GamePanic("AI: Warning: No ghost data.");
    }
    return 60.0f;
}

// Ranks low scores first for start skill, then repeats after another random adjustment for race skill.
int CompareSkillSlots(const void* a, const void* b) { return ((SkillSlot*)a)->score - ((SkillSlot*)b)->score; }

// Returns easy_, medium_ or hard_ for indices 0, 1 or 2 respectively, without checking bounds.
const char* GetDifficultyName(int i) {
    const char* names[3] = {"easy_", "medium_", "hard_"};
    return names[i];
}

// Writes the difficulty name followed immediately by the key into buf and returns buf.
char* BuildDifficultyKey(char* buf, int lvl, const char* key) {
    strcpy(buf, GetDifficultyName(lvl));
    strcat(buf, key);
    return buf;
}

// Checks whether any difficulty supplies the key. GetSkillTableValue
// checks for the full set only after finding at least one.
int CheckHasKey(ValueNode* node, const char* key) {
    char buf[32];
    for (int i = 0; i < 3; i++) {
        if (node->Has(BuildDifficultyKey(buf, i, key))) {
            return 1;
        }
    }
    return 0;
}

// Checks the easy_, medium_ and hard_ versions of the key and calls GamePanic on a missing one.
void CheckDifficultyKeys(ValueNode* node, const char* key, const char* table) {
    char buf[32];
    for (int i = 0; i < 3; i++) {
        CheckTableElementExists(node, BuildDifficultyKey(buf, i, key), table);
    }
}

// Returns 0 without changing out if speed_factor is missing. Otherwise
// reads the required skill_range (x) and speed_factor (y) and returns 1.
int ReadSpeedFactorRange(V2* out, ValueNode* node, const char* table) {
    int r = node->Has("speed_factor");
    if (r) {
        out->x = node->GetFloat("skill_range");
        out->y = node->GetFloat("speed_factor");
    }
    return r;
}

// Interpolates the key's values at levels lvl and lvl + 1 using frac.
f32 InterpolateFloatValue(ValueNode* node, const char* key, int lvl, f32 frac) {
    char lo[32];
    char hi[32];
    return Lerp(node->GetFloat(BuildDifficultyKey(lo, lvl, key)), node->GetFloat(BuildDifficultyKey(hi, lvl + 1, key)),
                frac);
}


// When node has easy_skill_range, sets out to skill_range (x) and speed_factor (y), each blended from its easy_,
// medium_ and hard_ keys by race_opts->level (ParseAIStrength; the level is always 0, so the easy_ values); returns
// whether it had it. table is unused.
int GetSkillRangeValues(V2* out, ValueNode* node, RaceOpts* race_opts, const char* table) {
    int r = node->Has("easy_skill_range");
    if (r) {
        s32 lvl;
        f32 frac;
        ParseAIStrength(&lvl, &frac, race_opts->level);
        out->x = InterpolateFloatValue(node, "skill_range", lvl, frac);
        out->y = InterpolateFloatValue(node, "speed_factor", lvl, frac);
    }
    return r;
}

// Returns key's easy_/medium_/hard_ values blended by race_opts->level (always 0: the easy_ value), or 0 when node has
// none of them; with only some of them GamePanic (naming table) halts the game. CalculateSkillTableValues reads srd
// and sfd.
f32 GetSkillTableValue(ValueNode* node, const char* key, const char* table, RaceOpts* race_opts) {
    f32 v = 0.0f;
    if (CheckHasKey(node, key)) {
        s32 lvl;
        f32 frac;
        ParseAIStrength(&lvl, &frac, race_opts->level);
        CheckDifficultyKeys(node, key, table);
        v = InterpolateFloatValue(node, key, lvl, frac);
    }
    return v;
}

// Sets out to the race's skill range (x) and speed factor (y) from the first of: speed_factor in the event, in the
// track, the difficulty blends in the event, in the track, else 0.05 and 1.5. Without rivals adds the event's srd/sfd.
void CalculateSkillTableValues(V2* out, RaceOpts* race_opts) {
    EventInfo* ev = GetEvent(race_opts->event);
    Track* trk = GetTrack(ev->track);
    if (!ReadSpeedFactorRange(out, ev->node, "Contest Table") &&
        !ReadSpeedFactorRange(out, trk->node, "Eve Table") &&
        !GetSkillRangeValues(out, ev->node, race_opts, "Contest Table") &&
        !GetSkillRangeValues(out, trk->node, race_opts, "Eve Table")) {
        out->x = 0.05f;
        out->y = 1.5f;
        DebugPrint("skill: !! !! no skill for this contest !! !!");
    }
    if (!AreRivalsEnabled()) {
        out->x += GetSkillTableValue(ev->node, "srd", "Contest Table", race_opts);
        out->y += GetSkillTableValue(ev->node, "sfd", "Contest Table", race_opts);
    }
}

// Reads rtt_speed_factor from the race event's track, defaulting to 1.
f32 GetRaceTrackSpeedFactor(const RaceOpts* race_opts) {
    EventInfo* ev = GetEvent(race_opts->event);
    Track* trk = GetTrack(ev->track);
    return trk->node->GetFloat("rtt_speed_factor", 1.0f);
}

// Sets the AI skill overrides for the racing cars: the base speed factor comes from ovr or the event tables; the cars,
// sorted by driver rank plus a small random step, get start speeds spread from the base down by the skill range, then
// race speeds the same way after another random step. override_start_skill and override_skill, when set, win.
void InitializeSkillOverrides(V2* ovr, const s32* cars) {
    DriverBonus bonus[50];
    SkillSlot slots[kRaceCarSlots];
    V2 sk;
    RaceOpts* race_opts = GetWorldRaceOpts();
    s32 n = GetRacingCarCount();
    int nd;
    int i;
    GetWorldRaceSetup();
    if (!ovr) {
        CalculateSkillTableValues(&sk, race_opts);
    } else {
        DebugPrint("skill: override %.2f/%.2f", ovr->y, ovr->x);
        sk = *ovr;
    }
    gSkillOverrides.rtt = GetRaceTrackSpeedFactor(race_opts);
    gSkillOverrides.base = sk.y;
    int num = GetNumDrivers();
    for (nd = 0; nd < num; nd++) {
        DriverInfo* d = GetDriver(nd);
        bonus[nd].id = d->id;
        bonus[nd].bonus = d->rank;
    }
    for (i = 0; i < n; i++) {
        SkillSlot* slot = &slots[i];
        slot->idx = i;
        slot->driver = cars[i];
        slot->score = RandomIntInRange(3, -2, 2);
        for (int j = 0; j < nd; j++) {
            if (slot->driver == bonus[j].id) {
                slot->score += bonus[j].bonus;
                break;
            }
        }
    }
    qsort(slots, n, sizeof(SkillSlot), CompareSkillSlots);
    f32 span = 1.0f;
    if ((n - 1) > span) {
        span = n - 1;
    }
    for (i = 0; i < n; i++) {
        f32 t = i / span;
        gSkillOverrides.entries[slots[i].idx].start = gSkillOverrides.base - t * sk.x;
    }
    for (i = 0; i < n; i++) {
        slots[i].score += RandomIntInRange(3, -2, 2);
    }
    qsort(slots, n, sizeof(SkillSlot), CompareSkillSlots);
    for (i = 0; i < n; i++) {
        f32 t = i / span;
        gSkillOverrides.entries[slots[i].idx].race = gSkillOverrides.base - t * sk.x;
    }
    // A race skill override also sets the starting skill unless the driver has a separate start override
    for (i = 0; i < n; i++) {
        SkillSlot* slot = &slots[i];
        DriverInfo* d = 0;
        for (int j = 0; j < nd; j++) {
            s32 id = bonus[j].id;
            if (id == slot->driver) {
                d = GetDriver(j);
            }
        }
        int idx = slot->idx;
        int hasStart = d->node->Has("override_start_skill");
        if (hasStart) {
            gSkillOverrides.entries[idx].start = sk.y * d->node->GetFloat("override_start_skill");
        }
        if (d->node->Has("override_skill")) {
            gSkillOverrides.entries[idx].race = sk.y * d->node->GetFloat("override_skill");
            if (!hasStart) {
                gSkillOverrides.entries[idx].start = gSkillOverrides.entries[idx].race;
            }
        }
    }
}

// Only the unused path command reports here. Its success and failure messages would both be discarded.
void PrintConsoleMessage(const char* fmt, ...) {}

// Stripped by the linker (the "skill" debug command); keeps its messages in place.
void HandleSkillCommand(const char* arg) {
    f32 speed_factor;
    f32 skill_range;
    int on;
    if (sscanf(arg, "set %f %f", &speed_factor, &skill_range) == 2) {
        DebugPrint("skill: set to %.2f / %.2f", speed_factor, skill_range);
    } else if (sscanf(arg, "attract %d", &on) == 1) {
        DebugPrint("skill: attract mode is %s", arg);
    } else {
        DebugPrint("skill: expected \"skill set [speed_factor] [range]\"");
        DebugPrint("OR \"skill attract 0|1\"");
    }
}


// AI start of a race (InitRaceAi): sets the cars' skill entries from the grid's drivers (InitializeSkillOverrides),
// sets gDroneSpeed to 1 and adds it to the tune dash as "Drone Speed", sets gAiSkillActive and clears gAiAttractMode.
void SetDroneSpeedSettings(const RaceCars* grid, const RaceSetup*) {
    s32 cars[kRaceCarSlots];
    for (int i = 0; i < grid->count; i++) {
        cars[i] = grid->defs[i].driver;
    }
    InitializeSkillOverrides(0, cars);
    gDroneSpeed = 1.0f;
    AddTuneFloat("Drone Speed", &gDroneSpeed, 0.2f, 1.4f, 0.05f);
    gAiSkillActive = 1;
    gAiAttractMode = 0;
}

// Clears the unused skill activity flag at teardown, leaving the per-car entries intact.
void ClearAiSkillActive(void) { gAiSkillActive = 0; }

// Looks up skill by original grid slot after the separate start and race rankings.
SkillEntry* GetSkillEntry(int i) { return &gSkillOverrides.entries[i]; }

// PickAiRaceLineTime uses the second float of the type-0 line extension, or 60 if absent.
f32 GetCarRaceLineTime(int car) {
    ResExt* line_ext = FindIdealLineExtType0(GetDeityCar(car)->Line()->line);
    if (line_ext) {
        return line_ext->fdata[1];
    }
    return 60.0f;
}

// Divides race line time by the car's race skill and varies the result by up to half a percent either way.
f32 PickAiRaceLineTime(int car, int seed) {
    SkillEntry* skill = GetSkillEntry(car);
    f32 v = GetCarRaceLineTime(car) / skill->race;
    return v + v * GetRandomFloatInRange(seed, -0.005f, 0.005f);
}

// Adds qualify_bias, defaulting to zero, to the race line time picked with random stream 3.
f32 GetAiQualifyValue(int car) {
    f32 bias = GetAiTunable("qualify_bias", 0.0f);
    f32 v = PickAiRaceLineTime(car, 3);
    return v + bias;
}

// Sets both the start and race speed overrides for one car to the same factor.
void SetAISpeedFactor(int car, f32 speed_factor) {
    gSkillOverrides.entries[car].start = gSkillOverrides.entries[car].race = speed_factor;
}

// Turns AI strength 0-4 into the level and fraction for the easy/medium/hard blends (0 easy, 2 medium, 4 hard, odd ones
// half way between); over 4 GamePanic halts the game.
void ParseAIStrength(s32* lvl, f32* frac, s32 strength) {
    static const StrengthDef defs[5] = {{0, 0.0f}, {0, 0.5f}, {0, 1.0f}, {1, 0.5f}, {1, 1.0f}};
    if (strength <= 4) {
        *lvl = defs[strength].level;
        *frac = defs[strength].frac;
    } else {
        GamePanic("Unrecognized AI Strength %d", strength);
        *lvl = 0;
        *frac = 0.0f;
    }
}

// GetAiDriverSkill gets race skill times gDroneSpeed. Attract mode uses
// 1 minus 0.01 times the car index.
f32 GetAiRaceSkill(int car) {
    if (gAiAttractMode) {
        return 1.0f - 0.01f * car;
    }
    f32 r = GetSkillEntry(car)->race;
    return r * gDroneSpeed;
}
