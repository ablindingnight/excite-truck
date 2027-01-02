// Race results: this file hands the standings to the game after a race and also sorts a table of its own.
// The standings come from the event that ran the race, never from that table's places or bonuses.
// Excite Race and Versus take places from the race controller and add the event's scores.
// Gate combines race places with gate scores. Ring assigns first place to each listed player.
// Crush uses the car's position in the entry list, counting from zero. The game loop then adds
// driver IDs and replaces the unfinished indicator with whether the race was aborted.
// The separate table has eight slots. Setup copies cars until the first one excluded from racing.
// Each player entry also gets space for 501 laps. Neither actual finish times nor lap times go in.
// In race play, the end-of-race pass marks remaining cars as finished without a time, including
// computer opponents. It assigns places, then splits one point per race lap into three equal shares, even
// with fewer cars, for first to third place. First gets the remainder. The game calculates bonuses in this table,
// but the recording routines save none of them. Unused: qualifying would sort by best lap. With more than ten
// cars, a race would pass player one's finishing place to an empty bonus routine. The field holds at most eight.
// A race reset restores result defaults and resets lap entries unless locked. Replay locks them before
// restarting physics and unlocks them on exit. Reset always refreshes the lap count. World shutdown frees the tables.
// Talks to: world, phystask, physics, csreplay, gameloop, carinfo, cartype, amaster, deity.
#include "game/amaster.h"
#include "game/mem.h"
#include <string.h>
#include <stdlib.h>
#include "game/common.h"
#include "game/floatops.h"
#include "game/gamelistener.h"
#include "game/racesetup.h"
#include "game/carinfo.h"
#include "game/recordmgr.h"
#include "game/physics.h"
#include "game/moduletag.h"
#include "game/cartypes.h"
#include "game/raceopts.h"
#include "game/deity.h"
#include "game/league.h"


// A car's race result (0x1C).
struct RaceResult {
    // 0 from Reset, -1 once forced to finish; nothing records a real finishing time.
    f32 time;    // offset 0x0
    f32 rate;    // offset 0x4
    // Only ever 86400, from Reset.
    f32 best;    // offset 0x8
    // -100 until FinalizeRaceResults ranks the results from 1.
    s16 place;   // offset 0xC
    // 1 finished, set only by FinishRemainingPlayers with 4 and 8; 2 an active car.
    u16 flags;   // offset 0xE
    s16 x10;     // offset 0x10: GetRacePlaceBonus's result (always 0); never read
    // 5 for having points plus 5 for the most; never read.
    s16 bonus;   // offset 0x12
    // Written only by DistributeLeftoverPoints: places under 4 share gRecordTotalLaps.
    s16 points;  // offset 0x14
    // Compared by CompareRaceResults but only ever 0.
    s16 score;   // offset 0x16
    // Only ever 0, so CalculateRaceRate always stores -1 in rate.
    s16 laps;    // offset 0x18
    // The car's start slot, -1 past GetRacerCount; never read.
    s16 id;      // offset 0x1A
};

struct RaceResultTable {
    // Allocates eight race results and resets every entry, including the slots beyond the racer count.
    RaceResultTable(void) {
        n = 8;
        r = new ("record:RaceResults") RaceResult[n];
        Reset();
    }
    // Deletes the race result array and clears its pointer.
    ~RaceResultTable(void) {
        delete[] r;
        r = 0;
    }
    // Zeroes all n RaceResult entries, setting best to 86400 s (one day),
    // place to -100 and id to the racer's start slot or -1 past GetRacerCount.
    void Reset(void) {
        for (int i = 0; i < n; i++) {
            RaceResult* e = &r[i];
            memset(e, 0, sizeof(RaceResult));
            e->best = 86400.0f;
            e->place = -100;
            e->id = (i < GetRacerCount()) ? GetCarStartSlot(i) : -1;
        }
    }
    RaceResult* r;  // offset 0x0
    s32 n;          // offset 0x4
};

struct LapResult {
    u8 pad0[0x6];
    // Only ever zeroed; RecordMgr::Laps, which gets the laps, is empty.
    s16 x6;  // offset 0x6
};

struct LapResultTable {
    // Allocates 501 lap records and clears the x6 field of each one.
    LapResultTable(void) {
        n = 501;
        laps = new ("LapResultTable") LapResult[n];
        Reset();
    }
    // Deletes the lap result array and clears its pointer.
    ~LapResultTable(void) {
        delete[] laps;
        laps = 0;
    }
    // Clears only the x6 field in each lap record.
    void Reset(void) {
        for (int i = 0; i < n; i++) {
            laps[i].x6 = 0;
        }
    }
    LapResult* laps;  // offset 0x0
    s32 n;            // offset 0x4
};

struct CarLapTable {
    // Clears all lap table pointers and sets the slot count to kRaceCarSlots.
    CarLapTable(void) {
        memset(t, 0, sizeof(t));
        n = kRaceCarSlots;
    }
    // EndRaceResults deletes the lap table in each occupied car slot.
    ~CarLapTable(void) {
        for (u32 i = 0; i < kRaceCarSlots; i++) {
            if (t[i]) {
                delete t[i];
                t[i] = 0;
            }
        }
    }
    // Resets each non-null lap table across all car slots.
    void Reset(void) {
        for (int i = 0; i < kRaceCarSlots; i++) {
            if (t[i]) {
                t[i]->Reset();
            }
        }
    }
    // Allocates a lap result table and stores its pointer in the specified car slot.
    void CreateLapTable(int i) {
        t[i] = new ("LapResultTable") LapResultTable;
    }
    LapResultTable* t[kRaceCarSlots];  // offset 0x0
    s32 n;                 // offset 0x20
};

struct Lap2 {
    // best is -1, or 86400 after FinalizeRaceResults in mode 1; rate is 1, then -1 or the time scale over best.
    f32 best;  // offset 0x0
    f32 rate;  // offset 0x4
};

class RecordMgr {
public:
    RecordMgr(int a);
    ~RecordMgr(void);
    void Laps(LapResult* laps, int n);
    void Results(RaceResult* r, int n);
    void Final(RaceResult* r, int n);
    void Bonus(int place);
    // Set to 0 by the constructor, never read.
    s32 x0;
};

CarLapTable* gCarLapTable;
RaceResultTable* gRaceResults;
RecordMgr* gRecordManager;
s32 gRecordTotalLaps;  // total laps
f32 gRecordTimeScale;  // time scale
u8 gRaceResultsLocked;
u8 gRaceResultsActive;
Lap2 gRaceBestLaps[kRaceCarSlots];
RaceCars gRaceEntries;
// Sorted entry indices.
static s32 sRaceOrder[kRaceCarSlots];
// Four 16-byte per-slot race scratch buffers cleared at race start.
static u8 sRaceScratch[4][0x10];

struct Leaders {
    // idx[0..n-1] are the finished results tied for the most points, best (-1 until one is found).
    s32 n;
    s32 idx[kRaceCarSlots];
    s32 best;
};

// Whether the driver type is kCarPlayer (a human player).
int IsHumanDriverType(s32 type) { return type == kCarPlayer; }

// Always 0.
int GetRacePlaceBonus(s32 p, int place) { return 0; }

// Flag 1 marks a finished result.
int HasFinishedFlag(u32 flags) { return flags & 1; }

// Tests the finish flag, including results marked finished with no recorded finish time.
int IsRaceResultFinished(RaceResult* result) { return HasFinishedFlag(result->flags); }

// For each finished entry: sets x10 from GetRacePlaceBonus, and the bonus to 5 if it has any points, plus 5 more if
// it has the most points of the finished entries (ties included).
void CalculateRaceBonuses(s32 p) {
    Leaders l;
    int i;
    l.best = -1;
    l.n = 0;
    for (i = 0; i < gRaceEntries.count; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r) && r->points >= l.best) {
            if (r->points > l.best) {
                l.n = 0;
            }
            l.idx[l.n++] = i;
            l.best = r->points;
        }
    }
    for (i = 0; i < gRaceEntries.count; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r)) {
            r->x10 = GetRacePlaceBonus(p, r->place);
            r->bonus = 0;
            if (r->points != 0) {
                r->bonus += 5;
            }
            for (int j = 0; j < l.n; j++) {
                if (i == l.idx[j]) {
                    r->bonus += 5;
                }
            }
        }
    }
}

// The player number kept in the low 2 bits of the entry's flags.
int GetEntryPlayerIndex(CarDef* entry) { return entry->flags & 3; }

RaceResult* GetFinishedRaceResult(int i);

// Check for an extra race bonus. Unused: passing the first player's finishing place to the empty bonus
// callback would require more than ten entries. There is room for eight.
void CheckAndApplyBonus(int mode) {
    int ok = mode == 2 && gRaceEntries.count > 10;
    if (ok) {
        int best = 0;
        for (int i = 0; i < gRaceEntries.count; i++) {
            CarDef* e = &gRaceEntries.defs[i];
            if (e->type == kCarPlayer && GetEntryPlayerIndex(e) == 0) {
                RaceResult* r = GetFinishedRaceResult(i);
                if (r) {
                    best = r->place;
                }
            }
        }
        if (best >= 1) {
            gRecordManager->Bonus(best);
        }
    }
}

// Sets flag 1 (finished), and flag 4 when b is set.
void MarkResultFinished(u16* flags, int b) {
    *flags |= 1;
    if (b) {
        *flags |= 4;
    }
}

// The game has 86400.0f (a day, "no time yet") before the constants of CalculateRaceRate, although
// its first user is the later GetRaceBestLap, so this unused function used it here.
static f32 NoTime(void) { return 86400.0f; }

// At the end of race play, set the rate to -1 for each truck that was unfinished when the race ended.
// The game first marks the truck finished and records -1 in place of a finish time.
// Unused: with a positive lap count and a recorded time greater than 1, the rate would be 1,000 times
// the completed laps divided by the recorded time, then multiplied by the fraction of race laps completed.
void CalculateRaceRate(RaceResult* result) {
    if (result->laps > 0 && result->time > 1.0f) {
        result->rate = gRecordTimeScale * result->laps / result->time;
        result->rate *= (f32)result->laps / gRecordTotalLaps;
    } else {
        result->rate = -1.0f;
    }
}

// Mark unfinished entries through the last real car slot as forced finishes, including computer cars.
// Both the time and the rate become -1 to indicate no valid result.
void FinishRemainingPlayers(void) {
    int n = GetRealCarSlotCount();
    for (int i = 0; i < n; i++) {
        if (i < gRaceResults->n) {
            RaceResult* r = &gRaceResults->r[i];
            if (!IsRaceResultFinished(r)) {
                MarkResultFinished(&r->flags, 1);
                r->flags |= 8;
                r->time = -1.0f;
                CalculateRaceRate(r);
            }
        }
    }
}

// The best lap of entry i's result when it is finished, else 86400; rate gets the time scale over that lap, or -1.
f32 GetRaceBestLap(int i, f32* rate) {
    if (rate) {
        *rate = -1.0f;
    }
    RaceResult* r = &gRaceResults->r[i];
    if (IsRaceResultFinished(r)) {
        if (rate) {
            *rate = gRecordTimeScale / r->best;
        }
        return r->best;
    }
    return 86400.0f;
}

// 0 when the two differ by no more than the float epsilon, else 1 if a is greater and -1 if it is smaller.
int CompareFloatsEpsilon(f32 a, f32 b) {
    if (FAbs(a - b) <= FLT_EPSILON) {
        return 0;
    }
    if (b < a) {
        return 1;
    }
    return -1;
}

// qsort order for entry numbers: unfinished results last; among finished ones those with flag 8 after the rest; then
// the lower score first, then the lower time.
// Two unfinished results, or two with flag 8, give 1 in either order, never 0.
int CompareRaceResults(const void* pa, const void* pb) {
    s32 ia = *(const s32*)pa;
    s32 ib = *(const s32*)pb;
    RaceResult* a = GetFinishedRaceResult(ia);
    RaceResult* b = GetFinishedRaceResult(ib);
    if (a && b) {
        if (((a->flags | b->flags) & 8) == 0) {
            if (a->score == b->score) {
                return CompareFloatsEpsilon(a->time, b->time);
            }
            return a->score - b->score;
        }
        return a->flags & 8 ? 1 : -1;
    }
    return !a ? 1 : -1;
}

f32 GetRaceEntryBestLap(int i, f32* rate);

// qsort order for entry numbers: the shorter best lap first; a best lap under 1 counts as 10000.
int CompareBestLapOrder(const void* pa, const void* pb) {
    s32 ia = *(const s32*)pa;
    s32 ib = *(const s32*)pb;
    f32 a = GetRaceEntryBestLap(ia, 0);
    f32 b = GetRaceEntryBestLap(ib, 0);
    if (a < 1.0f) {
        a = 10000.0f;
    }
    if (b < 1.0f) {
        b = 10000.0f;
    }
    return CompareFloatsEpsilon(a, b);
}

// The total laps minus the points given out, split in three (whole numbers): every entry with a place under 4 (this
// includes places 0 or less) gets a third, and first place also gets the remainder.
void DistributeLeftoverPoints(void) {
    int left = gRecordTotalLaps;
    for (int i = 0; i < gRaceEntries.count; i++) {
        left -= gRaceResults->r[i].points;
    }
    int share = left / 3;
    int rest = left % 3;
    for (int i = 0; i < gRaceEntries.count; i++) {
        RaceResult* r = &gRaceResults->r[i];
        s16 place = r->place;
        if (place < 4) {
            r->points += share;
            if (place == 1) {
                gRaceResults->r[i].points += rest;
            }
        }
    }
}

// Empty startup hook. The game creates the record manager when it starts collecting race results.
void RecordManagerBegin(void) {}

// Unused app exit hook. The front end keeps looping, and each race frees its own manager and tables.
void HandleAppShutdown(void) {}

// Stops ResetRecordManagers from clearing the results, and locks the arena results.
void LockRaceResults(void) {
    gRaceResultsLocked = 1;
    LockArenaResults();
}

// Clears the race results lock. The arena hook only clears an unread flag in Zone and is empty elsewhere.
void UnlockRaceResults(void) {
    gRaceResultsLocked = 0;
    UnlockArenaResults();
}

// Clears the results and lap tables unless locked; always takes the total laps from the race.
void ResetRecordManagers(void) {
    if (!gRaceResultsLocked) {
        gRaceResults->Reset();
        gCarLapTable->Reset();
    }
    gRecordTotalLaps = GetTotalLaps();
}

RecordMgr* CreateRecordManager(RaceSetup* s);

// Creates the lap tables, the result table and the record manager and copies the setup's cars up to the first one
// that is not a real car. Each player gets a lap table; the order starts as 0, 1, 2, ...; best laps, lock, time scale
// (1000) and total laps (-1) are set to their starting values.
void BeginRaceResults(const RaceSetup* setup) {
    int i;
    gRaceResultsActive = 1;
    gCarLapTable = new ("CarLapTable") CarLapTable;
    gRaceResults = new ("RaceResultTable") RaceResultTable;
    gRecordManager = CreateRecordManager((RaceSetup*)setup);
    gRaceEntries.count = 0;
    for (i = 0; i < setup->cars.count; i++) {
        s32 type = setup->cars.defs[i].type;
        if (!CarTypeIsReal(type, &setup->opts)) {
            break;
        }
        gRaceEntries.defs[i] = setup->cars.defs[i];
        sRaceOrder[i] = i;
        gRaceEntries.count++;
        if (IsHumanDriverType(type)) {
            gCarLapTable->CreateLapTable(i);
        }
    }
    for (int i = 0; i < gRaceEntries.count; i++) {
        gRaceBestLaps[i].best = -1.0f;
        gRaceBestLaps[i].rate = 1.0f;
    }
    gRaceResultsLocked = 0;
    gRecordTimeScale = 1000.0f;
    gRecordTotalLaps = -1;
    for (int i = 0; i < 4; i++) {
        memset(sRaceScratch[i], 0, sizeof(sRaceScratch[i]));
    }
}

void DeleteRecordManager(RecordMgr* manager);

// Deletes the record manager, lap tables and results.
void EndRaceResults(void) {
    gRaceResultsActive = 0;
    DeleteRecordManager(gRecordManager);
    gRecordManager = 0;
    delete gCarLapTable;
    gCarLapTable = 0;
    delete gRaceResults;
    gRaceResults = 0;
}

// Sets flag 2 on each finished result whose car info (GetCarInfo) is marked active.
void MarkFinishedActiveResults(void) {
    for (int i = 0; i < gRaceEntries.count; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r) && GetCarInfo(i)->active) {
            r->flags |= 2;
        }
    }
}

// Rank the internal results after the race. In race play mark unfinished cars as finished without a time,
// then mark which finished cars are active. Pass the lap tables and race results to empty callbacks.
// Assign places starting at one, split leftover points and calculate bonuses. The final callback does
// nothing and the field is too small to award the extra bonus. Unused: ranking by best lap for qualifying
// and passing that order back to the race controller.
void FinalizeRaceResults(void) {
    int i;
    int mode = GetPhysicsMode();
    bool notRace = mode != 2;
    if (!notRace) {
        FinishRemainingPlayers();
    }
    MarkFinishedActiveResults();
    for (i = 0; i < gCarLapTable->n; i++) {
        LapResultTable* t = gCarLapTable->t[i];
        if (t) {
            gRecordManager->Laps(t->laps, t->n);
        }
    }
    if (!notRace) {
        gRecordManager->Results(gRaceResults->r, gRaceResults->n);
    }
    if (mode == 1) {
        for (int i = 0; i < gRaceEntries.count; i++) {
            gRaceBestLaps[i].best = GetRaceBestLap(i, &gRaceBestLaps[i].rate);
        }
    }
    qsort(sRaceOrder, gRaceEntries.count, 4, (mode == 1) ? CompareBestLapOrder : CompareRaceResults);
    for (int i = 0; i < gRaceEntries.count; i++) {
        gRaceResults->r[sRaceOrder[i]].place = i + 1;
    }
    DistributeLeftoverPoints();
    CalculateRaceBonuses(GetLeagueIndex());
    if (!notRace) {
        gRecordManager->Final(gRaceResults->r, gRaceResults->n);
    }
    CheckAndApplyBonus(mode);
    if (mode == 1) {
        for (int i = 0; i < gRaceEntries.count; i++) {
            int idx = sRaceOrder[i];
            UpdateQualifyInfo(idx, i, GetRaceEntryBestLap(idx, 0));
        }
    }
}

// Result i when it is in the table and finished, else NULL.
RaceResult* GetFinishedRaceResult(int i) {
    RaceResult* r = 0;
    if (i < gRaceResults->n) {
        r = &gRaceResults->r[i];
        if (!IsRaceResultFinished(r)) {
            r = 0;
        }
    }
    return r;
}

// Asks the arena results and then the deity snapshot for the standings. InitializeDeitySnapshot always returns 1, so
// the rest (a list of every entry with its place when finished, -1 when not, score 0) is never reached.
void FillRaceStandings(RaceStandings* standings) {
    if (FillArenaResults(standings) == 0 && InitializeDeitySnapshot(standings) == 0) {
        int n = gRaceEntries.count;
        standings->count = n;
        standings->player_count = 0;
        standings->isRingChallenge = 0;
        standings->leader_done = 1;
        for (int i = 0; i < n; i++) {
            RaceResultEntry* row = &standings->entries[i];
            RaceResult* r = GetFinishedRaceResult(i);
            if (r) {
                row->place = r->place;
                row->score = 0;
                row->status = 0;
            } else {
                row->place = -1;
                row->score = 0;
                row->status = 0;
            }
        }
    }
}

// The stored best lap of entry i, and its rate in rate.
f32 GetRaceEntryBestLap(int i, f32* rate) {
    if (rate) {
        *rate = gRaceBestLaps[i].rate;
    }
    return gRaceBestLaps[i].best;
}

// Creates the per-race record manager with a fixed argument of -1, ignoring the supplied race setup.
RecordMgr* CreateRecordManager(RaceSetup* s) { return new ("RecordMgr") RecordMgr(-1); }

// Deletes the record manager while leaving its caller to release the separate lap and result tables.
void DeleteRecordManager(RecordMgr* manager) { delete manager; }

// Initializes the manager's sole integer to zero regardless of the factory argument.
RecordMgr::RecordMgr(int a) { x0 = 0; }

// The record manager owns no result tables and needs no destructor work.
RecordMgr::~RecordMgr(void) {}

// Called for each player entry with a lap table after the race. It records nothing.
void RecordMgr::Laps(LapResult* laps, int n) {}

// Race play sends the results here before sorting. This callback does nothing.
void RecordMgr::Results(RaceResult* r, int n) {}

// Race play calls this after calculating bonuses. It records nothing.
void RecordMgr::Final(RaceResult* r, int n) {}

// Unused bonus hook for player one's place. Its caller needs more than ten entries in an eight-car race table.
void RecordMgr::Bonus(int place) {}
