// Career path classes and the career runner: the concrete Path / Bracket / Contest
// classes behind the abstract event-path interfaces (their constructors, destructors and accessors; the
// loading code is in eventpath.cpp), the per-slot career points save block, the vehicle list offered for an
// event, and the loop that plays career contests and reports what a run unlocked.
// The career points save chunk is 'PCRR'; RunCareer / RunCareerEvent play the contests.
// Talks to: eventpath, evpath (screens), eve, driver, ident, unlocks, achieve, gamedo.
#include "game/common.h"
#include "game/gamelistener.h"
#include "game/moduletag.h"
#include "game/pathcareer.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/haschild.h"
#include "game/evemode.h"
#include "game/identevent.h"
#include "game/mcchunk.h"

static CareerSave gCareerSaves[4];
u8 gCareerPathRunning;
s32 gCareerPassingGrade = -1;

// Memory card chunk event: the per-slot career save blocks are cleared before a load and when no chunk was found.
void CareerSaveEvent(int event) {
    switch (event) {
    case kChunkLoaded:
        break;
    case kChunkPreLoad:
    case kChunkNotLoaded:
        memset(gCareerSaves, 0, sizeof(gCareerSaves));
        break;
    }
}

// When a slot's identity is cleared, its career save block is cleared too.
void ClearCareerSlot(int slot, int event) {
    switch (event) {
    case kIdentCleared:
        DebugPrint("PathCareer: Identity called to say that %d was cleared", slot);
        memset(&gCareerSaves[slot], 0, sizeof(CareerSave));
        break;
    }
}

// Recomputes the current slot's points (sum of the uncapped scores of the three difficulties) and its percent
// (capped scores over their maximums, 0 to 100).
void CalculateCareerPoints(void) {
    CareerSave* s = &gCareerSaves[IdentGetCurrentSlot()];
    s->points = 0;
    for (int i = 0; i < 3; i++) {
        s32 total, max;
        CalculateUncappedDifficultyScores(i, &total, &max);
        s->points += total;
    }
    int got = 0;
    int all = 0;
    for (int i = 0; i < 3; i++) {
        s32 total, max;
        CalculateCappedDifficultyScores(i, &total, &max);
        got += total;
        all += max;
    }
    s->percent = MinI(MaxI(got * 100 / all, 0), 100);
}

// Adds the 'PCRR' memory card chunk for the four slots' career saves and hooks the identity clear callback.
void RegisterCareerCallbacks(void) {
    AddMemCardChunk('PCRR', 1, gCareerSaves, sizeof(gCareerSaves), CareerSaveEvent);
    IdentRegisterCallback(ClearCareerSlot);
}

// Builds the list of cars offered for an event, from the unlockables of type CAR. Flag 1 treats every car as unlocked
// flag 4 leaves locked cars out of the list, and flag 2 also changes the special-chassis check. Unless the career is
// done
// or flag 1 is set, cars needing more than GetMaxExcitePoints are hidden. The extreme and career-completed chassis
// are added at the end when unlocked.
SessionScreen* FilterAvailableCars(u32 flags) {
    bool limit;
    int unlocked;
    int showAll;
    int all;
    int n;
    int i;
    all = flags & 1;
    showAll = (flags >> 1) & 1;
    int lockedOut = (flags >> 2) & 1;
    if (IsUnlockAll()) {
        all = 1;
    }
    int maxPoints = GetMaxExcitePoints();
    limit = !all && !IsCareerDone(0);
    // Size the list before filtering out locked cars, including space for each unlocked bonus chassis.
    n = 0;
    for (i = 0; i < GetUnlockableCount(); i++) {
        Unlockable* u = GetUnlockable(i);
        if (limit && u->points > maxPoints) {
            continue;
        }
        if (u && !strcasecmp(u->type, "CAR") && CountVehiclesNamed(u->name) > 0) {
            n++;
        }
    }
    if (IsExtremeChassisUnlocked()) {
        n++;
    }
    if (IsCareerComplete()) {
        n++;
    }
    SessionScreen* list = CreateChassisList(n);
    // Flag special variants when all is set or when showAll is clear and the variant is unlocked.
    bool checkSpecial = !showAll;
    for (int j = 0; j < GetUnlockableCount(); j++) {
        Unlockable* w = GetUnlockable(j);
        if (limit && w->points > maxPoints) {
            continue;
        }
        if (w && !strcasecmp(w->type, "CAR") && CountVehiclesNamed(w->name) > 0) {
            VehicleInfo* v = FindVehicleNamed(w->name, 0);
            unlocked = 1;
            if (!all && !IsCarUnlocked(w->name)) {
                unlocked = 0;
            }
            bool special = !(v->flags & 2) && v->base != v->id;
            if (!unlocked && lockedOut) {
                continue;
            }
            int sp = special && (all || (checkSpecial && IsSpecialChassisUnlocked(w->name)));
            list->Add(w->name, unlocked, sp);
        }
    }
    if (IsExtremeChassisUnlocked()) {
        list->Add(GetAllExtremesChassis(), 1, 0);
    }
    if (IsCareerComplete()) {
        list->Add(GetCareerCompletedChassis(), 1, 0);
    }
    return list;
}

void RunCareerPath(Path* (*getPath)(int), int which);

// Runs the career path for difficulty which: loads the career event set first and puts the previous mode's back after.
void RunCareer(int which) {
    gCareerPathRunning = 1;
    int mode = GetEveMode();
    if (mode != kEveCareer) {
        if (mode != kEveNone) {
            UnloadEves();
        }
        LoadModeEves(kEveCareer);
    }
    RunCareerPath(GetCareerPath, which);
    gCareerPathRunning = 0;
    int cur = GetEveMode();
    if (mode != cur) {
        if (cur != kEveNone) {
            UnloadEves();
        }
        if (mode != kEveNone) {
            LoadModeEves(mode);
        }
    }
}

// Reports whether the current profile has every top grade in every bracket of the requested career path.
int IsCareerDone(int i) { return IsCareerPathDone(i); }

// Reloads the slot paths with the sneaker high scores added, then recomputes the career points.
void AddSneakerScores(void) {
    UnloadAllSlotPaths();
    AddSneakerHighScores();
    LoadAllSlotPaths();
    CalculateCareerPoints();
}

// Unused. Would read a slot's saved career points for the non-car unlock test.
s32 GetCareerSlotPoints(int slot) { return gCareerSaves[slot].points; }

// Would read the current profile's career points for a non-car unlock. The game checks only cars here.
s32 GetCurrentSlotPoints(void) { return GetCareerSlotPoints(IdentGetCurrentSlot()); }

// The grade needed to pass the career event being run (-1 when none is running).
s32 GetCareerPassingGrade(void) { return gCareerPassingGrade; }

// Empty career damage hook called after the arena adjustments.
void CareerAdjustDamage(int, struct PlayerLook*) {}

// Lets the player pick a car and color; a track whose vehicle_map names a default vehicle offers only that one.
int LoadTrackVehicleMap(s32* vehicle, u32* color, int track, int which) {
    SetNumPlayers(1);
    Track* t = GetTrack(track);
    const char* def = 0;
    if (t && t->node && HasChild(t->node, "vehicle_map")) {
        def = t->node->FindChild("vehicle_map")->GetString("default_vehicle", 0);
    }
    SessionScreen* list;
    if (!def) {
        list = FilterAvailableCars(0);
    } else {
        list = CreateChassisList(1);
        list->Add(def, 1, 0);
    }
    int r = SelectVehicleAndColor(vehicle, color, 0, list, which);
    delete list;
    return r;
}

// Starts the given event, looking up its position in its track's event list.
void RunCareerEvent(RaceStandings* out, int event, int which) {
    CareerRun run;
    run.track = GetEvent(event)->track;
    run.index = -1;
    for (int i = GetTrack(run.track)->events; i-- > 0;) {
        if (event == FindTrackEvent(run.track, i)->id) {
            run.index = i;
        }
    }
    run.difficulty = which;
    run.out = out;
    RunEventStart(&run);
}

// The career menu loop: browse events, choose a vehicle, run the race, then compare the path's state before and
// after to report what changed (new best, newly unlocked contests, brackets, paths, chassis and career completion).
void RunCareerPath(Path* (*getPath)(int), int which) {
    s32 sel = -1;
    s32 driver = GetDriver(0)->id;
    s32 vehicle = GetVehicle(GetDriver(0)->vehicle)->id;
    u32 color = GetDriver(0)->color;
    IPath* path = getPath(which);
    LoadEvPathAssets();
    CareerResult res;
    memset(&res, 0, sizeof(res));
    while (BrowseCareerEvent(&sel, path, &res)) {
        memset(&res, 0, sizeof(res));
        if (!LoadTrackVehicleMap(&vehicle, &color, GetEvent(sel)->track, which)) {
            continue;
        }
        // Snapshot the selected contest's passed and top-grade state before launching the event.
        int bi = -1;
        int ci = -1;
        int wasPassed = 0;
        int wasDone = 0;
        int bracketPassed = 0;
        int bracketDone = 0;
        int wasPathPassed = 1;
        for (int i = 0; i < path->Count(); i++) {
            IBracket* b = path->Get(i);
            int passed = b->Passed();
            wasPathPassed = wasPathPassed && passed;
            for (int k = 0; k < b->Count(); k++) {
                IContest* c = b->Get(k);
                if (sel == c->EventId()) {
                    bi = i;
                    ci = k;
                    wasPassed = c->Passed();
                    wasDone = c->Done();
                    bracketPassed = passed;
                    bracketDone = b->AllDone();
                }
            }
        }
        int oldBest = path->Get(bi)->Get(ci)->Best();
        int oldPaths = IsEventPathDone(path);
        VehicleInfo* v = FindVehicle(vehicle);
        int special = !(v->flags & 2);
        bool hadSpecial = special && IsSpecialChassisUnlocked(v->chassis);
        int hadExtreme = IsExtremeChassisUnlocked();
        int hadCareer = IsCareerComplete();
        // Configure player slot, score limiter, and passing grade (0 when the event's bracket is already passed,
        // else the
        // contest's own passing grade), then run the selected career event.
        FreeEvPathAssets();
        SetPlayer(0, driver, vehicle, color);
        SetPlayerName(IdentGetSlotName(IdentGetCurrentSlot()), 0);
        SetPlayerController(GetLastKeyChannel(), 0);
        int lim = IsCareerDone(0) == 0;
        AchSetScoreLimiter(lim);
        if (path->Get(bi)->Passed()) {
            gCareerPassingGrade = 0;
        } else {
            gCareerPassingGrade = path->Get(bi)->Get(ci)->Passing();
        }
        RaceStandings out;
        memset(&out, 0, sizeof(out));
        RunCareerEvent(&out, sel, which);
        gCareerPassingGrade = -1;
        ClearPlayer(0);
        AchSetScoreLimiter(0);
        path = getPath(which);
        LoadEvPathAssets();
        // After any completed race, show newly unlocked vehicles, commit achievements, and record progress deltas.
        if (out.races > 0) {
            CalculateCareerPoints();
            int newBest = path->Get(bi)->Get(ci)->Best();
            bool hasSpecial = special && IsSpecialChassisUnlocked(v->chassis);
            AchQuery q;
            q.category = 0;
            q.profile = 0;
            q.total = 0;
            AchievementsQuery(&q);
            SessionScreen* list = CreateChassisList(2);
            if (!hadSpecial && hasSpecial) {
                list->Add(GetSpecialChassis(v->chassis), 1, 0);
                const char* why = GetUnlockReason(v->chassis);
                list->SetTitle(list->Count() - 1, why);
            }
            if (!hadExtreme && AllExtremeCarsUnlocked2()) {
                list->Add(GetAllExtremesChassis(), 1, 0);
                const char* why = GetExtremeUnlockReason();
                list->SetTitle(list->Count() - 1, why);
            }
            ShowUnlockedCarsBetweenPoints(q.profile, q.total, list, &color);
            delete list;
            TallyRunAchievements();
            AchievementsCommitSession();
            if (path->IsCareer()) {
                int nowPassed = path->Get(bi)->Get(ci)->Passed();
                int nowDone = path->Get(bi)->Get(ci)->Done();
                int nowBracketPassed = path->Get(bi)->Passed();
                int nowBracketDone = path->Get(bi)->AllDone();
                int nowPaths = IsEventPathDone(path);
                int nowPathPassed = 1;
                for (int i = 0; i < path->Count(); i++) {
                    nowPathPassed = nowPathPassed && path->Get(i)->Passed();
                }
                int nowCareer = IsCareerComplete();
                res.delta = newBest - oldBest;
                res.improved = res.delta > 0;
                res.event = sel;
                res.newly[0] = !wasPassed && nowPassed;
                res.newly[1] = !wasDone && nowDone;
                res.newly[2] = !bracketPassed && nowBracketPassed;
                res.newly[3] = !bracketDone && nowBracketDone;
                res.newly[4] = !wasPathPassed && nowPathPassed;
                res.newly[5] = !oldPaths && nowPaths;
                res.newly[6] = !hadCareer && nowCareer;
            }
        }
        SaveMemCard();
    }
    FreeEvPathAssets();
}
