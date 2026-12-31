// Event paths: the career and challenge progressions. Each save slot holds three
// career paths and two challenge paths (ep_career.val / ep_chal.val) of brackets, each a list of contests
// ("event_goal" entries naming an event by contest_name). A reference-counted "EventPathOracle" indexes
// every bracket and contest of both files so lock/unlock state and the path texts can be looked up by name;
// contests are passed by a grade (career) or a passing grade (challenge).
// passed = meets its grade; open (the game's "unlocked") = may be played.
// pathcareer.h declares Contest, Bracket and Path; this file defines their methods.
// Talks to: eve, ident, stats, grades, driver.
#include "game/grades.h"
#include "game/stats.h"

struct HighScore;
#include "game/mem.h"
#include <string.h>
#include "game/pathevent.h"
#include "game/common.h"
#include "game/eventpath.h"
#include "game/eve.h"
#include "game/difficulty.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/cmdline.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/highscore.h"
#include "game/pathcareer.h"
#include "game/haschild.h"
#include "game/evemode.h"
#include "game/strcopy.h"


// HighScore: game/highscore.h.

// The oracle's index entries.
struct ContestRef {
    s32 type;          // offset 0x0: 0 = career, 1 = challenge
    // Id of the event whose name is contest_name; left unset if no event has it.
    s32 event;         // offset 0x4
    // Its bracket's bracket_name; set and never read.
    const char* bracket;  // offset 0x8
    // The event_goal's contest_name.
    const char* name;  // offset 0xC
    // The event_goal node; its passing_grade is read for challenge goals.
    ValueNode* node;   // offset 0x10
};

struct BracketRef {
    // 0 = career (ep_career.val), 1 = challenge (ep_chal.val).
    s32 type;          // offset 0x0
    // The node's bracket_name, a text key: a cup in career, a category (Time Attack, ...) in challenge.
    const char* name;  // offset 0x4
    // The bracket node; its children are its event_goal nodes.
    ValueNode* node;   // offset 0x8
};

struct Oracle {
    Oracle(s32 d);
    ~Oracle(void);
    void LoadBracketEventGoals(s32 type, const char* file);
    // One per event_goal of ep_career.val and ep_chal.val.
    FixedSimpleArray<ContestRef, 0x8C0> contests;  // offset 0x0
    // One per bracket node of those two files, career ones first.
    FixedSimpleArray<BracketRef, 0x14> brackets;   // offset 0xAF0C
    // The two loaded path files, kept while their nodes are referenced; freed by the destructor.
    FixedSimpleArray<ValueTable*, 2> tables;       // offset 0xB008
    // Difficulty level whose grade_table and high scores are used.
    s32 difficulty;                         // offset 0xB01C
};

SlotPaths gSlotPaths[4];
u8 gSlotPathsLoaded;
Oracle* gEventPathOracle;
s32 gEventPathOracleRefs;

// Contest and bracket searches get the first matching index,
// ignoring case, or -1 if the name is missing.
template <class A>
static inline int FindByName(const A& items, const char* name) {
    for (int i = 0; i < items.count; i++) {
        if (SameName(name, items.data[i].name)) {
            return i;
        }
    }
    return -1;
}

// Switches to the career event set, returning the previous mode so RestoreEventMode can restore it.
static inline int EnterCareerEves(void) {
    int mode = GetEveMode();
    if (mode != kEveCareer) {
        if (mode != kEveNone) {
            UnloadEves();
        }
        LoadModeEves(kEveCareer);
    }
    return mode;
}

s32 GetOracleDifficulty(void);
s32 GetEventTopGradeScore(const char* name);
int IsContestPassed(const char* name);
int IsContestOpen(const char* name);
int HasContestTopGrade(const char* name);
int IsBracketPassed(const char* name);
int IsBracketUnlocked(const char* name);
void GetBracketPathText(const char* name, char* out, int n);
bool IsPathPassed(IPath* p);

// Returns 0 for nodes other than event_goal. Uses the first event matching contest_name and panics if none match.
// Loads the difficulty's grade table if present. Looks up the top score cutoff separately and records the
// passed, open and top-grade flags and the best score, or zero if there is no score.
int Contest::LoadEvent(ValueNode* n) {
    node = n;
    valid = 1;
    if (!strcasecmp(n->GetName(), "event_goal")) {
        const char* name = n->GetValue("contest_name");
        difficulty = GetOracleDifficulty();
        int found = 0;
        for (int i = 0; i < GetNumEvents(); i++) {
            EventInfo* e = GetEvent(i);
            if (e->node->Has("name") && !strcasecmp(e->node->GetValue("name"), name)) {
                if (found) {
                    DebugPrint("EventPathEvent: found two contests named %s, using the first one", name);
                } else {
                    found = 1;
                    s32 id = e->id;
                    event = id;
                    const char* table = GetDifficultyString("grade_table", difficulty, id);
                    if (HasChild(e->node, table)) {
                        grades.Load(e->node->FindChild(table));
                    } else {
                        DebugPrint("contest table %s has no table called \"%s\"", name, table);
                    }
                }
            }
        }
        if (!found) {
            GamePanic("EventPathEvent: there is no contest with \"name %s\"", name);
            return 0;
        }
        topGradeScore = GetEventTopGradeScore(name);
        passed = IsContestPassed(name);
        open = IsContestOpen(name);
        done = HasContestTopGrade(name);
        HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), event, difficulty, 0);
        if (h) {
            best = h->score;
            hasBest = 1;
        } else {
            best = 0;
            hasBest = 0;
        }
    } else {
        valid = 0;
    }
    return valid;
}

// Returns the contest's cached open flag, set for every loaded event. The cup can still be locked.
int Contest::Open(void) { return open; }

// Reads whether the contest passed when the path loaded, independently of its top-grade flag.
int Contest::Passed(void) { return passed; }

// Marks the contest invalid on bracket cleanup or destruction without erasing its cached scores.
void Contest::Invalidate(void) { valid = 0; }

// Fills a bracket from its node. A bracket is dropped when it has a minimum_difficulty above the current one or when
// none of its contests load. For the rest it records the passed and open states, whether all contests are at top
// grade, and the path text.
int Bracket::ValidateAndInitialize(ValueNode* n) {
    node = n;
    valid = 1;
    if (n) {
        int diff = 0;
        if (n->Has("minimum_difficulty")) {
            diff = GetDifficultyLevelIndex(n->GetValue("minimum_difficulty"));
            if (GetOracleDifficulty() < diff) {
                valid = 0;
            }
        }
        if (valid) {
            name = n->GetValue("bracket_name");
            id = n->GetValue("identifier");
            difficulty = GetOracleDifficulty();
            ValueNode* c;
            for (int i = 0; (c = n->GetChildAt(i)) != 0; i++) {
                if (!contests.Add()->LoadEvent(c)) {
                    contests.RemoveLast();
                }
            }
            if (contests.count > 0) {
                passed = IsBracketPassed(name);
                open = IsBracketUnlocked(name);
                allDone = 1;
                for (int j = 0; j < contests.count; j++) {
                    allDone &= contests[j].Done();
                }
                GetBracketPathText(name, text, 100);
                gated = diff > 0;
            } else {
                valid = 0;
            }
        }
    } else {
        valid = 0;
    }
    return valid;
}

// Reports whether the saved grade was zero at load. A missing high score leaves the contest short of top grade.
int Contest::Done(void) { return done; }

// Path::Unload and the Bracket destructor invalidate the contests and clear
// the count and name.
void Bracket::Clear(void) {
    for (int i = 0; i < contests.count; i++) {
        contests[i].Invalidate();
    }
    contests.count = 0;
    name = 0;
}

// Loads a path's value file and builds its brackets; the table is freed again when no bracket is valid.
void Path::LoadBrackets(const char* file, u8 is_career) {
    career = is_career;
    table = TryLoadValueTable(file);
    if (table) {
        ValueNode* c;
        for (int i = 0; (c = table->GetChild(i)) != 0; i++) {
            if (!strcmp(c->GetName(), "bracket")) {
                if (!brackets.Add()->ValidateAndInitialize(c)) {
                    brackets.RemoveLast();
                }
            }
        }
        if (brackets.count <= 0) {
            FreeValueTable(table);
            table = 0;
        }
    }
}

// Clears a path's brackets and frees its value table, when it has one (~Path and UnloadAllSlotPaths call it).
void Path::Unload(void) {
    if (table) {
        for (int i = 0; i < brackets.count; i++) {
            brackets[i].Clear();
        }
        brackets.count = 0;
        FreeValueTable(table);
        table = 0;
    }
}

void LoadCareerEventPath(Path* p, int slot, int difficulty);
void LoadChallengeEventPath(Path* p, int slot, int difficulty);

// Loads, for each of the four save slots, the three career paths (one per difficulty) and two challenge paths.
void LoadAllSlotPaths(void) {
    int mode = EnterCareerEves();
    for (int s = 0; s < 4; s++) {
        SlotPaths* sp = &gSlotPaths[s];
        for (u32 i = 0; i < 3; i++) {
            LoadCareerEventPath(&sp->career[i], s, i);
        }
        for (u32 i = 0; i < 2; i++) {
            LoadChallengeEventPath(&sp->chal[i], s, i);
        }
    }
    gSlotPathsLoaded = 1;
    RestoreEventMode(&mode);
}

// Unloads all four save slots' career and challenge paths; with OptDirectToTrack on, only when they are loaded.
void UnloadAllSlotPaths(void) {
    if (OptDirectToTrack() && !gSlotPathsLoaded) {
        return;
    }
    for (u32 s = 0; s < 4; s++) {
        SlotPaths* sp = &gSlotPaths[s];
        for (u32 i = 0; i < 3; i++) {
            sp->career[i].Unload();
        }
        for (u32 i = 0; i < 2; i++) {
            sp->chal[i].Unload();
        }
    }
    gSlotPathsLoaded = 0;
}

// Returns one of the current save slot's three career paths, indexed by difficulty.
Path* GetCareerPath(int i) { return &gSlotPaths[IdentGetCurrentSlot()].career[i]; }

// Selects one of the two challenge paths stored for the current save slot.
Path* GetChallengePath(int i) { return &gSlotPaths[IdentGetCurrentSlot()].chal[i]; }

// Checks that all cups in career path 1 passed for the next difficulty's menu state and the options credits prompt.
bool IsCareerPathPassed(int i) { return IsPathPassed(GetCareerPath(i)); }

// Checks the path in another slot by switching the current slot for the duration of the call.
int IsCareerPathDoneInSlot(int i, int slot) {
    int cur = IdentGetCurrentSlot();
    IdentSelectSlot(slot);
    int r = IsEventPathDone(GetCareerPath(i));
    IdentSelectSlot(cur);
    return r;
}

// Tests whether every bracket of this career difficulty has all its top grades in the current slot.
int IsCareerPathDone(int i) { return IsCareerPathDoneInSlot(i, IdentGetCurrentSlot()); }

// The challenge check switches profile slots and restores the old slot.
// Both selections notify listeners and rebind the registered fields.
int IsChallengePathDoneInSlot(int i, int slot) {
    int cur = IdentGetCurrentSlot();
    IdentSelectSlot(slot);
    int r = IsEventPathDone(GetChallengePath(i));
    IdentSelectSlot(cur);
    return r;
}

// Checks the current slot for top grades throughout a challenge path, including every bracket.
int IsChallengePathDone(int i) { return IsChallengePathDoneInSlot(i, IdentGetCurrentSlot()); }

// IsCareerPathPassed succeeds if every bracket passes, including when the path is empty.
bool IsPathPassed(IPath* p) {
    for (int i = 0; i < p->Count(); i++) {
        if (!p->Get(i)->Passed()) {
            return 0;
        }
    }
    return 1;
}

// A path is done when every bracket in it has all its contests at top grade.
int IsEventPathDone(IPath* p) {
    for (int i = 0; i < p->Count(); i++) {
        if (!p->Get(i)->AllDone()) {
            return 0;
        }
    }
    return 1;
}

// Adds up the player's best scores over all contests of the career path for a difficulty, and the top-grade scores.
// With clamp set, each score is limited to its contest's maximum.
void CalculateDifficultyScores(int difficulty, s32* total, s32* max, int clamp) {
    s32 sum = 0;
    s32 most = 0;
    IPath* p = GetCareerPath(difficulty);
    for (int i = 0; i < p->Count(); i++) {
        IBracket* b = p->Get(i);
        for (int j = 0; j < b->Count(); j++) {
            IContest* c = b->Get(j);
            HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), c->EventId(), difficulty, 0);
            if (h) {
                if (clamp) {
                    s32 m = c->TopGradeScore();
                    s32 s = h->score;
                    if (m < s) {
                        s = m;
                    }
                    sum += s;
                } else {
                    sum += h->score;
                }
            }
            most += c->TopGradeScore();
        }
    }
    if (total) {
        *total = sum;
    }
    if (max) {
        *max = most;
    }
}

// Sums uncapped career high scores and separately totals the top grade scores for this difficulty.
void CalculateUncappedDifficultyScores(int difficulty, s32* total, s32* max) {
    CalculateDifficultyScores(difficulty, total, max, 0);
}

// Totals career high scores capped at each contest's top grade score and sums those caps for the maximum.
void CalculateCappedDifficultyScores(int difficulty, s32* total, s32* max) {
    CalculateDifficultyScores(difficulty, total, max, 1);
}

// Lists every event that appears on any career path once, noting if it is open on at least one of them.
void BuildPathEventList(PathEventList* list) {
    for (int k = 0; k < 3; k++) {
        IPath* p = GetCareerPath(k);
        for (int i = 0; i < p->Count(); i++) {
            IBracket* b = p->Get(i);
            for (int j = 0; j < b->Count(); j++) {
                IContest* c = b->Get(j);
                int idx = list->Find(c->EventId());
                if (idx == -1) {
                    PathEvent* e = list->Add();
                    e->id = c->EventId();
                    e->bracket = b->Name();
                    e->index = i;
                    e->track = c->TrackName();
                    e->name = c->FriendlyName();
                    int u = b->Open() && c->Open();
                    e->unlocked = u;
                    e->gated = b->Gated();
                } else {
                    PathEvent* e = list->At(idx);
                    int u = b->Open() && c->Open();
                    e->unlocked = (e->unlocked | u) != 0;
                }
            }
        }
    }
}

// Gives every event a 500 point "SNEAKER" high score at each difficulty.
void AddSneakerHighScores(void) {
    int mode = EnterCareerEves();
    SetPlayerDriver(0, 0);
    for (int d = 0; d < 3; d++) {
        for (int ev = 0; ev < GetNumEvents(); ev++) {
            StatsAddHighScore(IdentGetCurrentSlot(), ev, d, "SNEAKER", 500, 0, 1.1f);
        }
    }
    ClearPlayer(0);
    RestoreEventMode(&mode);
}

// Fills a contest reference and finds its event by matching contest_name to the event's name.
void MatchContestNameToEventId(ContestRef* r, s32 type, const char* bracket, ValueNode* n) {
    r->type = type;
    r->bracket = bracket;
    r->node = n;
    r->name = n->GetValue("contest_name");
    for (int i = 0; i < GetNumEvents(); i++) {
        EventInfo* e = GetEvent(i);
        if (!strcasecmp(e->node->GetString("name", ""), r->name)) {
            r->event = e->id;
        }
    }
}

// Stores the bracket type, the original node and its bracket_name value in the new reference.
void InitBracketRef(BracketRef* r, s32 type, ValueNode* n) {
    r->type = type;
    r->node = n;
    r->name = n->GetValue("bracket_name");
}

// Six callers, all in eventpath.cpp. Returns the first contest reference
// matching the name, or NULL if absent.
ContestRef* GetContestByString(Oracle* o, const char* name) {
    int idx = FindByName(o->contests, name);
    if (idx < 0) {
        return 0;
    }
    return &o->contests[idx];
}

// Returns the first bracket index matching the name without regard to case, or -1 if none matches.
int FindEventPathBracketIndex(Oracle* o, const char* name) {
    return FindByName(o->brackets, name);
}

// Finds the previous bracket by array position for the career unlock check after the first cup.
BracketRef* GetBracketRefByIndex(Oracle* o, int i) { return &o->brackets[i]; }

// Four callers, all in eventpath.cpp. Returns the first bracket reference
// matching the name, or NULL if absent.
BracketRef* FindBracketRefByName(Oracle* o, const char* name) {
    int i = FindEventPathBracketIndex(o, name);
    if (i < 0) {
        return 0;
    }
    return &o->brackets[i];
}

// Indexes every bracket and event_goal in a path file in the oracle.
void Oracle::LoadBracketEventGoals(s32 type, const char* file) {
    BracketRef* br;
    ValueNode* b;
    ValueTable* t = LoadValueTable(file);
    if (t) {
        ValueTable** slot = tables.Add();
        *slot = t;
        for (int i = 0; (b = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(b->GetName(), "bracket")) {
                br = brackets.Add();
                InitBracketRef(br, type, b);
                ValueNode* c;
                for (int j = 0; (c = b->GetChildAt(j)) != 0; j++) {
                    if (!strcasecmp(c->GetName(), "event_goal")) {
                        MatchContestNameToEventId(contests.Add(), type, br->name, c);
                    }
                }
            }
        }
    }
}

// Saves the difficulty, then tries to load career goals as type 0 and challenge goals as type 1.
Oracle::Oracle(s32 d) {
    difficulty = d;
    LoadBracketEventGoals(0, "ep_career.val");
    LoadBracketEventGoals(1, "ep_chal.val");
}

// On the last ReleaseEventPathOracle, clears the contest and bracket counts and frees the value tables.
Oracle::~Oracle(void) {
    contests.count = 0;
    brackets.count = 0;
    for (int i = 0; i < tables.count; i++) {
        FreeValueTable(tables[i]);
    }
    tables.count = 0;
}

// The oracle is reference counted, but it only lives while a path loads: LoadCareerEventPath and
// LoadChallengeEventPath take it and drop it around one LoadBrackets, so the lookups below work only inside
// Contest::LoadEvent and Bracket::ValidateAndInitialize. The first caller creates it for the given difficulty.
void AcquireEventPathOracle(s32 difficulty) {
    if (!gEventPathOracle) {
        gEventPathOracle = new ("EventPathOracle") Oracle(difficulty);
        gEventPathOracleRefs = 1;
    } else {
        gEventPathOracleRefs++;
    }
}

// Drops one oracle reference. If the new count is zero, deletes the oracle and clears its pointer.
void ReleaseEventPathOracle(void) {
    if (--gEventPathOracleRefs == 0) {
        delete gEventPathOracle;
        gEventPathOracle = 0;
    }
}

// Career rule: passed when the best grade is as good as or better than the table's passing grade (grade <= passing).
int IsCareerContestPassed(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    if (h) {
        const char* table = GetDifficultyString("grade_table", gEventPathOracle->difficulty, -1);
        Grades g(GetEvent(r->event)->node->FindChild(table));
        return h->grade <= g.passing;
    }
    return 0;
}

// True when the best grade is 0 (S), the top grade.
int IsCareerContestDone(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    return h && h->grade == 0;
}

// A career bracket is passed when every one of its contests meets its grade requirement.
int IsCareerBracketPassed(BracketRef* b) {
    ValueNode* c;
    for (int i = 0; (c = b->node->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(c->GetName(), "event_goal")) {
            if (!IsCareerContestPassed(GetContestByString(gEventPathOracle, c->GetValue("contest_name")))) {
                return 0;
            }
        }
    }
    return 1;
}

// The first bracket is always unlocked; each later one needs the bracket before it to be passed.
int IsCareerBracketUnlocked(const BracketRef* b) {
    const char* name = b->name;
    int i = FindEventPathBracketIndex(gEventPathOracle, name);
    if (i == 0) {
        return 1;
    }
    return IsCareerBracketPassed(
        FindBracketRefByName(gEventPathOracle, GetBracketRefByIndex(gEventPathOracle, i - 1)->name));
}

// Marks each career contest open regardless of its score. The bracket has its own unlock test.
int IsCareerContestOpen(ContestRef* r) { return 1; }

// Text for a bracket: empty when passed (COMPLETED) or open (CAREER_UNLOCKED_PATH); only the locked case gives a
// message (by the bracket's identifier).
void GetCareerPathString(BracketRef* b, char* out, int n) {
    if (IsCareerBracketPassed(b)) {
        SafeStrCopy(out, GetLocalizedString("EventPath:COMPLETED"), n);
        out[0] = '\0';
    } else if (IsCareerBracketUnlocked(b)) {
        SafeStrCopy(out, GetLocalizedString("EventPath:CAREER_UNLOCKED_PATH"), n);
        out[0] = '\0';
    } else {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:CAREER_LOCKED_PATH_%s", b->node->GetValue("identifier"));
        SafeStrCopy(out, GetLocalizedString(buf), n);
    }
}

// Challenge rule: passed when the best grade is as good as or better than the contest's passing_grade (grade <=
// passing).
int IsChallengeContestPassed(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    int passed = 0;
    if (h) {
        if (h->grade <= FindGrade(r->node->GetValue("passing_grade"))) {
            passed = 1;
        }
    }
    return passed;
}

// Returns true only if the current slot's first high score for this event and difficulty has grade zero.
int IsChallengeContestDone(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    return h && h->grade == 0;
}

// Always allows the challenge contest itself, even when it has never been passed.
int IsChallengeContestOpen(ContestRef* r) { return 1; }

// Unused reconstruction for the retained contest strings. Would select a grade message or the locked message.
void ContestDescribe(ContestRef* r, char* out, int n) {
    if (IsChallengeContestPassed(r)) {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:GOAL_GRADE_%s", r->node->GetValue("passing_grade"));
        SafeStrCopy(out, GetLocalizedString(buf), n);
    } else {
        SafeStrCopy(out, GetLocalizedString("EventPath:LOCKED_CHALLENGE"), n);
    }
}

// Challenge rule: b is passed when each event_goal contest in it reaches its passing_grade (IsChallengeContestPassed).
int IsChallengeBracketPassed(BracketRef* b) {
    ValueNode* c;
    for (int i = 0; (c = b->node->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(c->GetName(), "event_goal")) {
            if (!IsChallengeContestPassed(GetContestByString(gEventPathOracle, c->GetValue("contest_name")))) {
                return 0;
            }
        }
    }
    return 1;
}

// Treats each accepted challenge bracket as unlocked without checking a previous bracket.
int IsChallengeBracketUnlocked(BracketRef* b) { return 1; }

// The challenge twin of GetCareerPathString: COMPLETED when its contests are passed, else CHALLENGE_UNLOCKED_PATH.
void GetChallengePathString(BracketRef* b, char* out, int n) {
    if (IsChallengeBracketPassed(b)) {
        SafeStrCopy(out, GetLocalizedString("EventPath:COMPLETED"), n);
    } else {
        SafeStrCopy(out, GetLocalizedString("EventPath:CHALLENGE_UNLOCKED_PATH"), n);
    }
}

// Loads one slot's career path for a difficulty from ep_career.val, with that slot selected and the oracle ready.
void LoadCareerEventPath(Path* p, int slot, int difficulty) {
    int mode = EnterCareerEves();
    int cur = IdentGetCurrentSlot();
    if (cur != slot) {
        IdentSelectSlot(slot);
    }
    AcquireEventPathOracle(difficulty);
    p->LoadBrackets("ep_career.val", 1);
    if (cur != slot) {
        IdentSelectSlot(cur);
    }
    ReleaseEventPathOracle();
    RestoreEventMode(&mode);
}

// Same for a challenge path, from ep_chal.val.
void LoadChallengeEventPath(Path* p, int slot, int difficulty) {
    int mode = EnterCareerEves();
    int cur = IdentGetCurrentSlot();
    if (cur != slot) {
        IdentSelectSlot(slot);
    }
    AcquireEventPathOracle(difficulty);
    p->LoadBrackets("ep_chal.val", 1);  // 1 as for career paths, so IsCareer() is true here too
    if (cur != slot) {
        IdentSelectSlot(cur);
    }
    ReleaseEventPathOracle();
    RestoreEventMode(&mode);
}

// The next functions look up a contest or bracket by name and answer by its type: 0 for career, 1 for challenge.
int IsContestOpen(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return IsCareerContestOpen(r);
    case 1:
        return IsChallengeContestOpen(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

// Whether the contest called name is passed, by its career or challenge rule; Contest::LoadEvent stores it in the
// contest's passed.
int IsContestPassed(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return IsCareerContestPassed(r);
    case 1:
        return IsChallengeContestPassed(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

// Whether the best grade on the contest called name is 0 (S), the top one, for either kind
// (Contest::LoadEvent stores it in the contest's done).
int HasContestTopGrade(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return IsCareerContestDone(r);
    case 1:
        return IsChallengeContestDone(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

// The first score cutoff in the event's grade table that is set (0 or above); a score, not a grade.
s32 GetEventTopGradeScore(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    const char* table = GetDifficultyString("grade_table", gEventPathOracle->difficulty, -1);
    Grades g(GetEvent(r->event)->node->FindChild(table));
    for (int i = 0; i < 5; i++) {
        int t = g.GetThreshold(i);
        if (t >= 0) {
            return t;
        }
    }
    return 0;
}

// Whether the bracket called name is open: career brackets after the first need the one before passed; challenge
// brackets always are (Bracket::ValidateAndInitialize stores it in the bracket's open).
int IsBracketUnlocked(const char* name) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        return IsCareerBracketUnlocked(b);
    case 1:
        return IsChallengeBracketUnlocked(b);
    default:
        GamePanic("eventpath: bracket %s has unknown event-path type %d", name, b->type);
        return 1;
    }
}

// Whether every contest of the bracket called name is passed; Bracket::ValidateAndInitialize stores it in the
// bracket's passed.
int IsBracketPassed(const char* name) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        return IsCareerBracketPassed(b);
    case 1:
        return IsChallengeBracketPassed(b);
    default:
        GamePanic("eventpath: bracket %s has unknown event-path type %d", name, b->type);
        return 1;
    }
}

// Writes the path text of bracket name to out: empty for a career bracket unless locked and not passed; for a challenge
// one, localized EventPath:COMPLETED when its contests are passed, else EventPath:CHALLENGE_UNLOCKED_PATH.
void GetBracketPathText(const char* name, char* out, int n) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        GetCareerPathString(b, out, n);
        break;
    case 1:
        GetChallengePathString(b, out, n);
        break;
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, b->type);
        break;
    }
}

// Reads the active path oracle's difficulty for loading goals and looking up career or challenge scores.
s32 GetOracleDifficulty(void) { return gEventPathOracle->difficulty; }

