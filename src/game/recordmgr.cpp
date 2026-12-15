// Race results (0x801AE600-0x801AFAC8): the per-car result table ("RaceResultTable": finish time, place,
// points, best lap, flags), per-car lap tables ("CarLapTable"/"LapResultTable", 501 laps each, only for
// 0x50-type entries), the race entry list copied from the race setup, and the end-of-race pass: mark the
// unfinished cars, sort the entries (by score, or by best time in time trials), hand the leftover points
// to the podium and award bonus points. The record manager hooks ("RecordMgr") are stubs in this build.
// Names are guesses apart from the allocation tags.
// Talks to: deity, amaster, betarace, world, physics.
#include <string.h>
#include "game/common.h"
#include "game/recordmgr.h"
#include "game/physics.h"
#include "game/moduletag.h"
#include "game/cartypes.h"

extern "C" {
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
int GetRacerCount(void);           // racer count
s32 GetCarStartSlot(int i);          // racer id
int GetTotalLaps(void);           // total laps
void UpdateQualifyInfo(int, int, f32);
int GetHumanPlayerCount(void);           // human count
u8* GetCarInfo(int i);          // car info (first byte: still racing)
void* GetLeagueIndex(void);
int CarTypeIsReal(s32 type, void* car);
int FillArenaResults(void* results);
int InitializeDeitySnapshot(void* snapshot);
void LockArenaResults(void);
void UnlockArenaResults(void);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);
void operator delete[](void* p);

extern f32 __float_epsilon[];  // FLT_EPSILON

// A car's race result (0x1C).
struct RaceResult {
    f32 time;    // offset 0x0
    f32 rate;    // offset 0x4
    f32 best;    // offset 0x8
    s16 place;   // offset 0xC
    u16 flags;   // offset 0xE
    s16 x10;     // offset 0x10
    s16 bonus;   // offset 0x12
    s16 points;  // offset 0x14
    s16 score;   // offset 0x16
    s16 laps;    // offset 0x18
    s16 id;      // offset 0x1A
};

struct RaceResultTable {
    RaceResultTable(void) {
        n = 8;
        r = new ("record:RaceResults") RaceResult[n];
        Reset();
    }
    ~RaceResultTable(void) {
        delete[] r;
        r = 0;
    }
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
    s16 x6;  // offset 0x6
};

struct LapResultTable {
    static LapResultTable* Create(void) { return new ("LapResultTable") LapResultTable; }
    LapResultTable(void) {
        n = 501;
        laps = new ("LapResultTable") LapResult[n];
        Reset();
    }
    ~LapResultTable(void) {
        delete[] laps;
        laps = 0;
    }
    void Reset(void) {
        for (int i = 0; i < n; i++) {
            laps[i].x6 = 0;
        }
    }
    LapResult* laps;  // offset 0x0
    s32 n;            // offset 0x4
};

struct CarLapTable {
    CarLapTable(void) {
        memset(t, 0, sizeof(t));
        n = 8;
    }
    ~CarLapTable(void) {
        for (u32 i = 0; i < 8; i++) {
            if (t[i]) {
                delete t[i];
                t[i] = 0;
            }
        }
    }
    void Reset(void) {
        for (int i = 0; i < 8; i++) {
            if (t[i]) {
                t[i]->Reset();
            }
        }
    }
    void CreateLapTable(int i) {
        t[i] = LapResultTable::Create();
    }
    LapResultTable* t[8];  // offset 0x0
    s32 n;                 // offset 0x20
};

// A race entry (0x78), copied from the race setup.
// The part of an entry that describes the driver; copied as a unit (offsets below are within RaceEntry).
struct RaceDriver {
    RaceDriver(void) {}
    char name[0x40]; // offset 0x4
    char tag[0x20];  // offset 0x44
    s32 x64;         // offset 0x64
    s32 x68;         // offset 0x68
    s32 x6C;         // offset 0x6C
    u8 player_slot_flags;          // offset 0x70
    s32 x74;         // offset 0x74
};

struct RaceEntry {
    s32 type;          // offset 0x0
    RaceDriver driver; // offset 0x4
};

// A view of racesetup.h's RaceSetup (its CarDefs read as RaceEntry, whose driver block copies as one unit;
// reading the real RaceSetup changes BeginRaceResults). Own name for the port (ODR).
struct RecordSetup {
    u8 pad0[0x20];
    RaceEntry e[8];  // offset 0x20
    s32 n;           // offset 0x3E0
    u8 car[1];       // offset 0x3E4
};

struct Lap2 {
    f32 a;  // offset 0x0
    f32 b;  // offset 0x4
};

struct RaceEntries {
    s32 Count(void) { return n; }
    RaceEntry e[8];      // offset 0x0
    s32 n;               // offset 0x3C0
    u8 pad3C4[0x4];
};


class RecordMgr {
public:
    RecordMgr(int a);
    ~RecordMgr(void);
    void Laps(LapResult* laps, int n);
    void Results(RaceResult* r, int n);
    void Final(RaceResult* r, int n);
    void Bonus(int place);
    s32 x0;
};

CarLapTable* gCarLapTable;
RaceResultTable* gRaceResults;
RecordMgr* gRecordManager;
s32 gRecordTotalLaps;  // total laps
f32 gRecordTimeScale;  // time scale
u8 gRaceResultsLocked;
u8 gRaceResultsActive;
Lap2 gRaceBestLaps[8];
RaceEntries gRaceEntries;
// Sorted entry indices; separate owner inferred from actual pooled address operation.
static s32 sRaceOrder[8];
// Four 16-byte race scratch slots; name/ownership provisional from reset use.
static u8 sRaceScratch[4][0x10];


struct Leaders {
    s32 n;
    s32 idx[8];
    s32 best;
};

extern "C" {

int IsHumanDriverType(s32 type) { return type == kCarPlayer; }

int fn_801AE610(void* p, int place) { return 0; }

int HasFinishedFlag(u32 flags) { return flags & 1; }

int IsRaceResultFinished(RaceResult* result) { return HasFinishedFlag(result->flags); }

void CalculateRaceBonuses(void* p) {
    Leaders l;
    int i;
    l.best = -1;
    l.n = 0;
    for (i = 0; i < gRaceEntries.n; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r) && r->points >= l.best) {
            if (r->points > l.best) {
                l.n = 0;
            }
            l.idx[l.n++] = i;
            l.best = r->points;
        }
    }
    for (i = 0; i < gRaceEntries.n; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r)) {
            r->x10 = fn_801AE610(p, r->place);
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

int GetEntryPlayerIndex(RaceEntry* entry) { return entry->driver.player_slot_flags & 3; }

RaceResult* GetFinishedRaceResult(int i);

void CheckAndApplyBonus(int mode) {
    int ok = mode == 2 && gRaceEntries.n > 10;
    if (ok) {
        int best = 0;
        for (int i = 0; i < gRaceEntries.n; i++) {
            RaceEntry* e = &gRaceEntries.e[i];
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

void MarkResultFinished(u16* flags, int b) {
    *flags |= 1;
    if (b) {
        *flags |= 4;
    }
}

/* Helper unproven: retail creates 86400.0f (a day, "no time yet") BEFORE the literals of CalculateRaceRate, although its
   first user in the code is the later GetRaceBestLap, so an unused static function with that literal was compiled
   here (dead static functions keep their constants). */
static f32 NoTime(void) { return 86400.0f; }

void CalculateRaceRate(RaceResult* result) {
    if (result->laps > 0 && result->time > 1.0f) {
        result->rate = gRecordTimeScale * result->laps / result->time;
        result->rate *= (f32)result->laps / gRecordTotalLaps;
    } else {
        result->rate = -1.0f;
    }
}

void FinishRemainingPlayers(void) {
    int n = GetHumanPlayerCount();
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

int CompareFloatsEpsilon(f32 a, f32 b) {
    if ((f32)__fabs(a - b) <= __float_epsilon[0]) {
        return 0;
    }
    if (b < a) {
        return 1;
    }
    return -1;
}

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

f32 GetRaceEntryBestLap(int i, f32* b);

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

void DistributeLeftoverPoints(void) {
    int left = gRecordTotalLaps;
    for (int i = 0; i < gRaceEntries.n; i++) {
        left -= gRaceResults->r[i].points;
    }
    int share = left / 3;
    int rest = left % 3;
    for (int i = 0; i < gRaceEntries.n; i++) {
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

void RecordManagerBegin(void) {}

void HandleAppShutdown(void) {}

void LockRaceResults(void) {
    gRaceResultsLocked = 1;
    LockArenaResults();
}

void UnlockRaceResults(void) {
    gRaceResultsLocked = 0;
    UnlockArenaResults();
}

void ResetRecordManagers(void) {
    if (!gRaceResultsLocked) {
        gRaceResults->Reset();
        gCarLapTable->Reset();
    }
    gRecordTotalLaps = GetTotalLaps();
}

RecordMgr* CreateRecordManager(RecordSetup* s);

void BeginRaceResults(const RecordSetup* setup) {
    int i;
    gRaceResultsActive = 1;
    gCarLapTable = new ("CarLapTable") CarLapTable;
    gRaceResults = new ("RaceResultTable") RaceResultTable;
    gRecordManager = CreateRecordManager((RecordSetup*)setup);
    gRaceEntries.n = 0;
    for (i = 0; i < setup->n; i++) {
        s32 type = setup->e[i].type;
        if (!CarTypeIsReal(type, (void*)setup->car)) {
            break;
        }
        gRaceEntries.e[i].type = setup->e[i].type;
        gRaceEntries.e[i].driver = setup->e[i].driver;
        sRaceOrder[i] = i;
        gRaceEntries.n++;
        if (IsHumanDriverType(type)) {
            gCarLapTable->CreateLapTable(i);
        }
    }
    for (int i = 0; i < gRaceEntries.n; i++) {
        gRaceBestLaps[i].a = -1.0f;
        gRaceBestLaps[i].b = 1.0f;
    }
    gRaceResultsLocked = 0;
    gRecordTimeScale = 1000.0f;
    gRecordTotalLaps = -1;
    for (int i = 0; i < 4; i++) {
        memset(sRaceScratch[i], 0, sizeof(sRaceScratch[i]));
    }
}

void DeleteRecordManager(RecordMgr* manager);

void EndRaceResults(void) {
    gRaceResultsActive = 0;
    DeleteRecordManager(gRecordManager);
    gRecordManager = 0;
    delete gCarLapTable;
    gCarLapTable = 0;
    delete gRaceResults;
    gRaceResults = 0;
}

void MarkFinishedActiveResults(void) {
    for (int i = 0; i < gRaceEntries.n; i++) {
        RaceResult* r = &gRaceResults->r[i];
        if (IsRaceResultFinished(r) && *GetCarInfo(i)) {
            r->flags |= 2;
        }
    }
}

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
        for (int i = 0; i < gRaceEntries.n; i++) {
            gRaceBestLaps[i].a = GetRaceBestLap(i, &gRaceBestLaps[i].b);
        }
    }
    qsort(sRaceOrder, gRaceEntries.n, 4, (mode == 1) ? CompareBestLapOrder : CompareRaceResults);
    for (int i = 0; i < gRaceEntries.n; i++) {
        gRaceResults->r[sRaceOrder[i]].place = i + 1;
    }
    DistributeLeftoverPoints();
    CalculateRaceBonuses(GetLeagueIndex());
    if (!notRace) {
        gRecordManager->Final(gRaceResults->r, gRaceResults->n);
    }
    CheckAndApplyBonus(mode);
    if (mode == 1) {
        for (int i = 0; i < gRaceEntries.n; i++) {
            int idx = sRaceOrder[i];
            UpdateQualifyInfo(idx, i, GetRaceEntryBestLap(idx, 0));
        }
    }
}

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

struct StandingRow {
    u8 pad0[0x4];
    s32 place;  // offset 0x4
    s32 x8;     // offset 0x8
    u8 padC[0x4];
    u8 x10;     // offset 0x10
};

struct Standings {
    s32 n;     // offset 0x0
    s32 player_count;    // offset 0x4
    u8 pad8[0x4];
    u8 xC;     // offset 0xC
    u8 leader_done;     // offset 0xD
    u8 padE[0x2];
    StandingRow rows[8];  // offset 0x10
};

void FillRaceStandings(Standings* standings) {
    if (FillArenaResults(standings) == 0 && InitializeDeitySnapshot(standings) == 0) {
        int n = gRaceEntries.n;
        standings->n = n;
        standings->player_count = 0;
        standings->xC = 0;
        standings->leader_done = 1;
        for (int i = 0; i < n; i++) {
            StandingRow* row = &standings->rows[i];
            RaceResult* r = GetFinishedRaceResult(i);
            if (r) {
                row->place = r->place;
                row->x8 = 0;
                row->x10 = 0;
            } else {
                row->place = -1;
                row->x8 = 0;
                row->x10 = 0;
            }
        }
    }
}

f32 GetRaceEntryBestLap(int i, f32* b) {
    if (b) {
        *b = gRaceBestLaps[i].b;
    }
    return gRaceBestLaps[i].a;
}

RecordMgr* CreateRecordManager(RecordSetup* s) { return new ("RecordMgr") RecordMgr(-1); }

void DeleteRecordManager(RecordMgr* manager) { delete manager; }

}  // extern "C"

RecordMgr::RecordMgr(int a) { x0 = 0; }

RecordMgr::~RecordMgr(void) {}

void RecordMgr::Laps(LapResult* laps, int n) {}

void RecordMgr::Results(RaceResult* r, int n) {}

void RecordMgr::Final(RaceResult* r, int n) {}

void RecordMgr::Bonus(int place) {}
