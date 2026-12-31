// Excite Race (the career): main menu career_0/1/2 -> RunCareer(tier: 0 Excite, 1 Super Excite, 2 Mirror). Words: a
// path is a tier, a bracket a cup, a contest an event (classes in pathcareer.h; loading and rules in eventpath.cpp).
// RunCareerPath loops: evpath.cpp's cup screens pick an event, the garage a truck (FilterAvailableCars), the race runs
// (RunCareerEvent). If a run of it was not quit (out.races > 0): career points; screens for the trucks it opened (by
// lifetime score; the driven truck's _E, its star version; Mammoth when the last _E opens); the achievement count-up,
// its totals into the profile; a CareerResult for the cup screens. SaveMemCard runs after every race, quit ones too.
// CareerResult, before vs after: delta = gain in the event's best (its top high-score row), and newly[]: [0] event
// passed, [1] event at S, [2] cup passed, [3] cup all S, [4] every cup of the tier passed, [5] every event of the tier
// at S, [6] Mirror all S (career done). evpath.cpp (see its top) reads only [2], [4], [5], [6]; [0], [1], [3]: never.
// Pass = B or better on every career event (grades 0-4: S A B C D). The shown goal is that grade, or S once the
// event's cup is passed (GetCareerPassingGrade; -1 outside Excite Race). The lifetime score stops at 7500 until tier 0
// is all S. Truck lists: the career greys locked trucks, Versus (flags 6) drops them and every _E; until tier 0 is all
// S both hide trucks above 7500. Dead in the US game: AddSneakerScores (menu result 14, never returned), the list's
// flag 1 (only the unused RunPlayerRace), the vehicle_map truck (no career course has one), gCareerPathRunning (never
// read). The career points and percent saved in 'PCRR' change nothing (points reach only an unlock branch never run).
// Talks to: evpath, eventpath, unlocks, garage, gamedo, achieve, achview, eve, driver, ident, mcsys; callers: the .h.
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

// The four save slots' career points and percent: the 'PCRR' chunk (nothing uses them, see top).
static CareerSave gCareerSaves[4];
// Unused: 1 while RunCareer runs, else 0; read nowhere.
u8 gCareerPathRunning;
// The goal grade of the career race being run (see GetCareerPassingGrade); -1 between races and in other modes.
s32 gCareerPassingGrade = -1;

// Memory card chunk event: the per-slot career save blocks are cleared before a load and when a failed load left
// any chunk unloaded (kChunkNotLoaded).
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

// Recomputes the current slot's points (the top high-score rows of the three tiers' events, uncapped) and percent
// (scores capped at each event's top grade score, x 100 over the sum of those, 0 to 100). Nothing uses them (see top).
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

// The truck list for a picker: unlock.val's CAR rows that have a vehicle. Flag 4 leaves locked trucks out (else they
// are listed, greyed), flag 2 offers no _E, flag 1 treats all as unlocked. Unless flag 1 is set or tier 0 (Excite) is
// all S, trucks above MAX_EXCITE_POINTS (7500) are hidden. Mammoth (GetAllExtremesChassis) and Mammoth_E
// (GetCareerCompletedChassis) are added last once open.
// Callers: the career with 0 (LoadTrackVehicleMap), Versus with 6 (mroll.cpp); flag 1 only from unused gamedo code.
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
            // A base truck with an _E twin (flags 2 = an _E itself; base = the twin's id, else its own).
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

// Unused: only MenuDoDemo's case 14 calls it, and no menu returns 14 (see top). Reloads the slot paths with the
// sneaker high scores added (a 500-point grade-S row named SNEAKER on every event and tier), then recomputes the
// career points.
void AddSneakerScores(void) {
    UnloadAllSlotPaths();
    AddSneakerHighScores();
    LoadAllSlotPaths();
    CalculateCareerPoints();
}

// Unused: only GetCurrentSlotPoints calls it (see there). Reads a slot's saved career points.
s32 GetCareerSlotPoints(int slot) { return gCareerSaves[slot].points; }

// Unused: only unlocks.cpp's GetExcitePoints calls it, reached only from IsUnlocked's non-car branch, which never runs
// (only cars are asked). Reads the current slot's saved career points.
s32 GetCurrentSlotPoints(void) { return GetCareerSlotPoints(IdentGetCurrentSlot()); }

// The career race's goal grade: the event's passing grade, or 0 (S) when its cup is already passed; -1 between races
// and outside Excite Race. Read by GetNeededGrade (intro, score overlay, results cursor) and the loading screen.
s32 GetCareerPassingGrade(void) { return gCareerPassingGrade; }

// Empty career damage hook: ApplyDamageFactor calls it after the arena master's AdjustDamage and the event's
// damage_factor, in every mode; it does nothing.
void CareerAdjustDamage(int, struct PlayerLook*) {}

// Lets the player pick a truck and color (the garage); a track whose vehicle_map names a default vehicle offers only
// that one. No career event's course has a vehicle_map (dataindex), so the full list always shows. which (the tier)
// picks the garage's bar art. 0 when cancelled.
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

// The career loop of one tier (see top): cup screens, truck pick, race; after a race not quit, the truck unlock
// screens, then a CareerResult of what is newly passed or at S for the next cup screens. Ends when the cup screens
// return 0 (Back, or after a tier's all-S box).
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
        // Snapshot before the race: the event's, its cup's and the tier's passed and all-S state, the best, and the
        // driven truck's _E, Mammoth and Mirror-done state.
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
        // The driven truck is not itself an _E (only a base truck's _E can newly open).
        int special = !(v->flags & 2);
        bool hadSpecial = special && IsSpecialChassisUnlocked(v->chassis);
        int hadExtreme = IsExtremeChassisUnlocked();
        int hadCareer = IsCareerComplete();
        // Set up player 0, the lifetime-score cap at 7500 (AchSetScoreLimiter, on until tier 0 is all S) and the goal
        // grade (0 = S when the event's cup is already passed, else the event's passing grade), then run the event.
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
        // Each run that ran to its end with a score was offered to the event's high-score rows (best 5 kept;
        // awards.cpp), and ReturnFromRace rebuilt every path from each event's top row (eventpath.cpp: best, passed,
        // S): getPath returns the same Path, now holding the after-race state.
        path = getPath(which);
        LoadEvPathAssets();
        // If a run was not quit: points; the trucks opened (lifetime score from q.profile, saved, to q.total, which
        // adds this event's runs, held in the session until the commit), the _E, Mammoth; the achievement count-up;
        // the achievement totals into the profile (AchievementsCommitSession); then the CareerResult.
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
            // Mammoth newly open by its every-_E rule (hadExtreme also counts Mirror done). Mammoth_E is shown by
            // evpath.cpp from newly[6].
            if (!hadExtreme && AllExtremeCarsUnlocked2()) {
                list->Add(GetAllExtremesChassis(), 1, 0);
                const char* why = GetExtremeUnlockReason();
                list->SetTitle(list->Count() - 1, why);
            }
            ShowUnlockedCarsBetweenPoints(q.profile, q.total, list, &color);
            delete list;
            TallyRunAchievements();
            AchievementsCommitSession();
            // Always true: RunCareerPath gets only career paths (and both loaders set career to 1).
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
                // evpath.cpp reads only [2], [4], [5] and [6]; [0], [1] and [3] are never read.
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
