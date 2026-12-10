// AI skill (0x8013A660-0x8013B7B4): reads each contest's skill range and speed factor (directly or
// interpolated between easy/medium/hard by AI strength), then spreads the AI drivers' start and race
// speeds across that range in a shuffled order, with per-driver overrides. Names are guesses apart from
// the value keys and messages.
// Talks to: difficulty and eve (event values), driver, aidriver, random, valtable.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/mathutil.h"

extern "C" {
char* strcpy(char* d, const char* s);
char* strcat(char* d, const char* s);
int sscanf(const char* s, const char* fmt, ...);
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int RandomIntInRange(int seed, int lo, int hi);    // random int
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);    // random float
int AreRivalsEnabled(void);
void AddTuneFloat(const char* name, f32* v, f32 lo, f32 hi, f32 step);  // debug tweak
f32 GetAiTunable(const char* key, f32 def);
s32 GetRacingCarCount(void);
void GetWorldRaceSetup(void);
}

int GetNumDrivers(void);


struct SkillEntry {
    f32 start;  // offset 0x0
    f32 race;   // offset 0x4
};

struct SkillTable {
    f32 base;              // offset 0x0
    f32 unk4;
    SkillEntry entries[8];  // offset 0x8
    f32 rtt;               // offset 0x48
};

struct DriverBonus {
    s32 id;
    s32 bonus;
};

struct SkillSlot {
    s32 idx;     // offset 0x0
    s32 driver;  // offset 0x4
    s32 score;   // offset 0x8
};

struct StrengthDef {
    s32 level;
    f32 frac;
};

#include "game/resext.h"

extern "C" DeityCar* GetDeityCar(int i);
extern "C" ResExt* FindIdealLineExtType0(void* res);


u8 gAiSkillActive;  // active
u8 gAiAttractMode;
f32 gDroneSpeed = 1.0f;  // drone speed
SkillTable gSkillOverrides;

extern "C" {

void CheckTableElementExists(ValueNode* t, const char* key, const char* table) {
    if (!t->Has(key)) {
        GamePanic("AI: Warning: table \"%s\" has no element \"%s\"", table, key);
    }
}

// Stripped by the linker; keeps its message in place.
f32 fn_8013A660_ghost(void* ghost) {
    if (!ghost) {
        GamePanic("AI: Warning: No ghost data.");
    }
    return 60.0f;
}

int CompareSkillSlots(const void* a, const void* b) { return ((SkillSlot*)a)->score - ((SkillSlot*)b)->score; }

const char* GetDifficultyName(int i) {
    const char* names[3] = {"easy_", "medium_", "hard_"};
    return names[i];
}

char* BuildDifficultyKey(char* buf, int lvl, const char* key) {
    strcpy(buf, GetDifficultyName(lvl));
    strcat(buf, key);
    return buf;
}

int CheckHasKey(ValueNode* t, const char* key) {
    char buf[32];
    for (int i = 0; i < 3; i++) {
        if (t->Has(BuildDifficultyKey(buf, i, key))) {
            return 1;
        }
    }
    return 0;
}

void CheckDifficultyKeys(ValueNode* t, const char* key, const char* table) {
    char buf[32];
    for (int i = 0; i < 3; i++) {
        CheckTableElementExists(t, BuildDifficultyKey(buf, i, key), table);
    }
}

int ReadSpeedFactorRange(V2* out, ValueNode* t, const char* table) {
    int r = t->Has("speed_factor");
    if (r) {
        out->x = t->GetFloat("skill_range");
        out->y = t->GetFloat("speed_factor");
    }
    return r;
}

f32 InterpolateFloatValue(ValueNode* t, const char* key, int lvl, f32 frac) {
    char lo[32];
    char hi[32];
    return Lerp(t->GetFloat(BuildDifficultyKey(lo, lvl, key)), t->GetFloat(BuildDifficultyKey(hi, lvl + 1, key)), frac);
}

void ParseAIStrength(s32* lvl, f32* frac, s32 strength);

int GetSkillRangeValues(V2* out, ValueNode* t, RaceOpts* s, const char* table) {
    int r = t->Has("easy_skill_range");
    if (r) {
        s32 lvl;
        f32 frac;
        ParseAIStrength(&lvl, &frac, s->level);
        out->x = InterpolateFloatValue(t, "skill_range", lvl, frac);
        out->y = InterpolateFloatValue(t, "speed_factor", lvl, frac);
    }
    return r;
}

f32 GetSkillTableValue(ValueNode* t, const char* key, const char* table, RaceOpts* s) {
    f32 v = 0.0f;
    if (CheckHasKey(t, key)) {
        s32 lvl;
        f32 frac;
        ParseAIStrength(&lvl, &frac, s->level);
        CheckDifficultyKeys(t, key, table);
        v = InterpolateFloatValue(t, key, lvl, frac);
    }
    return v;
}

void CalculateSkillTableValues(V2* out, RaceOpts* s) {
    EventInfo* ev = GetEvent(s->event);
    TrackInfo* trk = GetTrack(ev->track);
    if (!ReadSpeedFactorRange(out, ev->node, "Contest Table") &&
        !ReadSpeedFactorRange(out, trk->node, "Eve Table") &&
        !GetSkillRangeValues(out, ev->node, s, "Contest Table") &&
        !GetSkillRangeValues(out, trk->node, s, "Eve Table")) {
        out->x = 0.05f;
        out->y = 1.5f;
        DebugPrint("skill: !! !! no skill for this contest !! !!");
    }
    if (!AreRivalsEnabled()) {
        out->x += GetSkillTableValue(ev->node, "srd", "Contest Table", s);
        out->y += GetSkillTableValue(ev->node, "sfd", "Contest Table", s);
    }
}

f32 GetRaceTrackSpeedFactor(const RaceOpts* s) {
    EventInfo* ev = GetEvent(s->event);
    TrackInfo* trk = GetTrack(ev->track);
    return trk->node->GetFloat("rtt_speed_factor", 1.0f);
}

void InitializeSkillOverrides(V2* ovr, const s32* cars) {
    DriverBonus bonus[50];
    SkillSlot slots[8];
    V2 sk;
    RaceOpts* s = GetWorldRaceOpts();
    s32 n = GetRacingCarCount();
    int nd;
    int i;
    GetWorldRaceSetup();
    if (!ovr) {
        CalculateSkillTableValues(&sk, s);
    } else {
        DebugPrint("skill: override %.2f/%.2f", ovr->y, ovr->x);
        sk = *ovr;
    }
    gSkillOverrides.rtt = GetRaceTrackSpeedFactor(s);
    gSkillOverrides.base = sk.y;
    int num = GetNumDrivers();
    for (nd = 0; nd < num; nd++) {
        DriverInfo* d = GetDriver(nd);
        bonus[nd].id = d->id;
        bonus[nd].bonus = d->rank;
    }
    for (i = 0; i < n; i++) {
        SkillSlot* e = &slots[i];
        e->idx = i;
        e->driver = cars[i];
        e->score = RandomIntInRange(3, -2, 2);
        for (int j = 0; j < nd; j++) {
            if (e->driver == bonus[j].id) {
                e->score += bonus[j].bonus;
                break;
            }
        }
    }
    qsort(slots, n, sizeof(SkillSlot), CompareSkillSlots);
    f32 span = 1.0f;
    if ((f32)(n - 1) > span) {
        span = (f32)(n - 1);
    }
    for (i = 0; i < n; i++) {
        f32 t = (f32)i / span;
        gSkillOverrides.entries[slots[i].idx].start = gSkillOverrides.base - t * sk.x;
    }
    for (i = 0; i < n; i++) {
        slots[i].score += RandomIntInRange(3, -2, 2);
    }
    qsort(slots, n, sizeof(SkillSlot), CompareSkillSlots);
    for (i = 0; i < n; i++) {
        f32 t = (f32)i / span;
        gSkillOverrides.entries[slots[i].idx].race = gSkillOverrides.base - t * sk.x;
    }
    for (i = 0; i < n; i++) {
        SkillSlot* e = &slots[i];
        DriverInfo* d = 0;
        for (int j = 0; j < nd; j++) {
            s32 id = bonus[j].id;
            if (id == e->driver) {
                d = GetDriver(j);
            }
        }
        int idx = e->idx;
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

void fn_8013B490(const char* fmt, ...) {}

// Stripped by the linker (the "skill" debug command); keeps its messages in place.
void fn_8013B490_cmd(const char* arg) {
    f32 a;
    f32 b;
    int on;
    if (sscanf(arg, "set %f %f", &a, &b) == 2) {
        DebugPrint("skill: set to %.2f / %.2f", a, b);
    } else if (sscanf(arg, "attract %d", &on) == 1) {
        DebugPrint("skill: attract mode is %s", arg);
    } else {
        DebugPrint("skill: expected \"skill set [speed_factor] [range]\"");
        DebugPrint("OR \"skill attract 0|1\"");
    }
}


#include "game/aigrid.h"

void SetDroneSpeedSettings(AIGrid* g, void*) {
    s32 cars[8];
    for (int i = 0; i < g->count; i++) {
        cars[i] = g->cars[i].driver;
    }
    InitializeSkillOverrides(0, cars);
    gDroneSpeed = 1.0f;
    AddTuneFloat("Drone Speed", &gDroneSpeed, 0.2f, 1.4f, 0.05f);
    gAiSkillActive = 1;
    gAiAttractMode = 0;
}

void ClearAiSkillActive(void) { gAiSkillActive = 0; }

SkillEntry* GetSkillEntry(int i) { return &gSkillOverrides.entries[i]; }

f32 GetCarRaceLineTime(int car) {
    ResExt* e = FindIdealLineExtType0(GetDeityCar(car)->Line()->line);
    if (e) {
        return e->fdata[1];
    }
    return 60.0f;
}

f32 PickAiRaceLineTime(int car, int seed) {
    SkillEntry* e = GetSkillEntry(car);
    f32 v = GetCarRaceLineTime(car) / e->race;
    return v + v * GetRandomFloatInRange(seed, -0.005f, 0.005f);
}

f32 GetAiQualifyValue(int car) {
    f32 bias = GetAiTunable("qualify_bias", 0.0f);
    f32 v = PickAiRaceLineTime(car, 3);
    return v + bias;
}

void SetAISpeedFactor(int car, f32 v) { gSkillOverrides.entries[car].start = gSkillOverrides.entries[car].race = v; }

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

f32 GetAiRaceSkill(int car) {
    if (gAiAttractMode) {
        return 1.0f - 0.01f * car;
    }
    {
        f32 r = GetSkillEntry(car)->race;
        return r * gDroneSpeed;
    }
}

}  // extern "C"
