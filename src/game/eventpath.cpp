// Event paths (0x8027AD4C-0x8027D304): the career and challenge progressions. Each save slot holds three
// career paths and two challenge paths (ep_career.val / ep_chal.val) of brackets, each a list of contests
// ("event_goal" entries naming an event by contest_name). A reference-counted "EventPathOracle" indexes
// every bracket and contest of both files so lock/unlock state and the path texts can be looked up by name;
// contests are passed by a grade (career) or a passing grade (challenge). Names are guesses apart from the
// strings.
#include "game/common.h"
#include "game/highscore.h"
#include "game/pathcareer.h"

extern "C" {
int strcmp(const char* a, const char* b);
int strcasecmp(const char* a, const char* b);
ValueTable* LoadValueTable(const char* name);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
const char* GetLocalizedString(const char* key);  // localized text
int SafeSprintf(char* dst, int n, const char* fmt, ...);
int GetDifficultyLevelIndex(const char* difficulty);
const char* GetDifficultyString(const char* key, int difficulty, int event);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal
}

// HighScore: game/highscore.h.
int GetNumEvents(void);
int FindGrade(const char* name);
int IdentGetCurrentSlot(void);
void IdentSelectSlot(int slot);
HighScore* StatsGetHighScore(int slot, long event, long difficulty, int a);
void StatsAddHighScore(int slot, long event, long difficulty, const char* name, long score, long grade, f32 time);
int GetEveMode(void);
void UnloadEves(void);
void LoadModeEves(int mode);
int OptDirectToTrack(void);
void SetPlayerDriver(long a, int b);
void ClearPlayer(int i);
void* operator new(size_t size, const char* name);
void operator delete(void* p);

// The oracle's index entries.
struct ContestRef {
    s32 type;          // offset 0x0: 0 = career, 1 = challenge
    s32 event;         // offset 0x4
    const char* bracket;  // offset 0x8
    const char* name;  // offset 0xC
    ValueNode* node;   // offset 0x10
};

struct BracketRef {
    s32 type;          // offset 0x0
    const char* name;  // offset 0x4
    ValueNode* node;   // offset 0x8
};

struct Oracle {
    Oracle(s32 d);
    ~Oracle(void);
    InlineVec<ContestRef, 0x8C0> contests;  // offset 0x0
    InlineVec<BracketRef, 0x14> brackets;   // offset 0xAF0C
    InlineVec<ValueTable*, 2> tables;       // offset 0xB008
    s32 difficulty;                         // offset 0xB01C
};

// One distinct event of the career, as the event list shows it.
struct PathEvent {
    s32 event;     // offset 0x0
    s32 bracket;   // offset 0x4
    s32 index;     // offset 0x8
    s32 a0C;       // offset 0xC
    s32 a10;       // offset 0x10
    u8 unlocked;   // offset 0x14
    u8 b15;        // offset 0x15
};

struct PathEventList {
    int Find(int event) {
        for (int i = 0; i < n; i++) {
            PathEvent* e = &data[i];
            if (e->event == event) {
                return i;
            }
        }
        return -1;
    }
    PathEvent* data;  // offset 0x0
    s32 n;            // offset 0x4
};

ModuleTag lbl_8055F648;
SlotPaths gSlotPaths[4];
u8 lbl_8055F650;
Oracle* gEventPathOracle;
s32 lbl_8055F658;

static inline bool StrEq(const char* a, const char* b);

static inline int FindContestIdx(Oracle* o, const char* name) {
    for (int i = 0; i < o->contests.n; i++) {
        if (StrEq(name, o->contests.data[i].name)) {
            return i;
        }
    }
    return -1;
}

static inline bool HasChild(ValueNode* n, const char* name) { return n->FindChild(name) != 0; }

static inline bool StrEq(const char* a, const char* b) { return strcasecmp(a, b) == 0; }

static inline void StrCopyN(char* d, const char* s, int n) {
    while ((*d++ = *s++) != '\0') {
        if (--n <= 0) {
            d[-1] = '\0';
            break;
        }
    }
}

static inline int EnterCareerEves(void) {
    int mode = GetEveMode();
    if (mode != 0x130) {
        if (mode != 0x134) {
            UnloadEves();
        }
        LoadModeEves(0x130);
    }
    return mode;
}

static inline void LeaveEves(int mode) {
    int cur = GetEveMode();
    if (mode != cur) {
        if (cur != 0x134) {
            UnloadEves();
        }
        if (mode != 0x134) {
            LoadModeEves(mode);
        }
    }
}

extern "C" {

s32 GetOracleDifficulty(void);
s32 GetEventTopGrade(const char* name);
int IsContestPassed(const char* name);
int fn_8027CE4C(const char* name);
int HasContestTopGrade(const char* name);
int IsBracketPassed(const char* name);
int IsBracketUnlocked(const char* name);
void GetBracketPathText(const char* name, char* out, int n);
int IsPathFullyUnlocked(IPath* p);
int IsEventPathDone(IPath* p);

int LoadContestEvent(Contest* c, ValueNode* n) {
    c->node = n;
    c->valid = 1;
    if (!strcasecmp(n->GetName(), "event_goal")) {
        const char* name = n->GetValue("contest_name");
        c->difficulty = GetOracleDifficulty();
        int found = 0;
        for (int i = 0; i < GetNumEvents(); i++) {
            EventInfo* e = GetEvent(i);
            if (e->node->Has("name") && !strcasecmp(e->node->GetValue("name"), name)) {
                if (found) {
                    DebugPrint("EventPathEvent: found two contests named %s, using the first one", name);
                } else {
                    found = 1;
                    s32 id = e->id;
                    c->event = id;
                    const char* table = GetDifficultyString("grade_table", c->difficulty, id);
                    if (HasChild(e->node, table)) {
                        c->grades.Load(e->node->FindChild(table));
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
        c->bestGrade = GetEventTopGrade(name);
        c->unlocked = IsContestPassed(name);
        c->open = fn_8027CE4C(name);
        c->done = HasContestTopGrade(name);
        HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), c->event, c->difficulty, 0);
        if (h) {
            c->best = h->score;
            c->hasBest = 1;
        } else {
            c->best = 0;
            c->hasBest = 0;
        }
    } else {
        c->valid = 0;
    }
    return c->valid;
}

int Contest::Open(void) { return open; }

int Contest::Unlocked(void) { return unlocked; }

void fn_8027AF94(Contest* c) { c->valid = 0; }

int ValidateAndInitializeBracket(Bracket* b, ValueNode* n) {
    b->node = n;
    b->valid = 1;
    if (n) {
        int diff = 0;
        if (n->Has("minimum_difficulty")) {
            diff = GetDifficultyLevelIndex(n->GetValue("minimum_difficulty"));
            if (GetOracleDifficulty() < diff) {
                b->valid = 0;
            }
        }
        if (b->valid) {
            b->name = n->GetValue("bracket_name");
            b->id = n->GetValue("identifier");
            b->difficulty = GetOracleDifficulty();
            ValueNode* c;
            for (int i = 0; (c = n->GetChildAt(i)) != 0; i++) {
                if (!LoadContestEvent(&b->contests.data[b->contests.n++], c)) {
                    b->contests.RemoveAt(b->contests.n - 1);
                }
            }
            if (b->contests.n > 0) {
                b->unlocked = IsBracketPassed(b->name);
                b->open = IsBracketUnlocked(b->name);
                b->allDone = 1;
                for (int j = 0; j < b->contests.n; j++) {
                    b->allDone &= b->contests.data[j].Done();
                }
                GetBracketPathText(b->name, b->text, 100);
                b->gated = diff > 0;
            } else {
                b->valid = 0;
            }
        }
    } else {
        b->valid = 0;
    }
    return b->valid;
}

int Contest::Done(void) { return done; }

void ClearBracket(Bracket* b) {
    for (int i = 0; i < b->contests.n; i++) {
        fn_8027AF94(&b->contests.data[i]);
    }
    b->contests.n = 0;
    b->name = 0;
}

void LoadPathBrackets(Path* p, const char* file, u8 career) {
    p->career = career;
    p->table = TryLoadValueTable(file);
    if (p->table) {
        ValueNode* c;
        for (int i = 0; (c = p->table->GetChild(i)) != 0; i++) {
            if (!strcmp(c->GetName(), "bracket")) {
                if (!ValidateAndInitializeBracket(&p->brackets.data[p->brackets.n++], c)) {
                    p->brackets.RemoveAt(p->brackets.n - 1);
                }
            }
        }
        if (p->brackets.n <= 0) {
            FreeValueTable(p->table);
            p->table = 0;
        }
    }
}

void UnloadPath(Path* p) {
    if (p->table) {
        for (int i = 0; i < p->brackets.n; i++) {
            ClearBracket(&p->brackets.data[i]);
        }
        p->brackets.n = 0;
        FreeValueTable(p->table);
        p->table = 0;
    }
}

void LoadCareerEventPath(Path* p, int slot, int difficulty);
void SetupCareerChallenge(Path* p, int slot, int difficulty);

void InitializeCareerEvents(void) {
    int mode = EnterCareerEves();
    for (int s = 0; s < 4; s++) {
        SlotPaths* sp = &gSlotPaths[s];
        for (u32 i = 0; i < 3; i++) {
            LoadCareerEventPath(&sp->career[i], s, i);
        }
        for (u32 i = 0; i < 2; i++) {
            SetupCareerChallenge(&sp->chal[i], s, i);
        }
    }
    lbl_8055F650 = 1;
    LeaveEves(mode);
}

void UnloadAllSlotPaths(void) {
    if (OptDirectToTrack() && !lbl_8055F650) {
        return;
    }
    for (u32 s = 0; s < 4; s++) {
        SlotPaths* sp = &gSlotPaths[s];
        for (u32 i = 0; i < 3; i++) {
            UnloadPath(&sp->career[i]);
        }
        for (u32 i = 0; i < 2; i++) {
            UnloadPath(&sp->chal[i]);
        }
    }
    lbl_8055F650 = 0;
}

Path* GetCareerPath(int i) { return &gSlotPaths[IdentGetCurrentSlot()].career[i]; }

Path* GetChallengePath(int i) { return &gSlotPaths[IdentGetCurrentSlot()].chal[i]; }

int IsCareerPathFullyUnlocked(int i) { return IsPathFullyUnlocked(GetCareerPath(i)); }

int IsCareerPathDoneInSlot(int i, int slot) {
    int cur = IdentGetCurrentSlot();
    IdentSelectSlot(slot);
    int r = IsEventPathDone(GetCareerPath(i));
    IdentSelectSlot(cur);
    return r;
}

int IsCareerPathDone(int i) { return IsCareerPathDoneInSlot(i, IdentGetCurrentSlot()); }

int IsChallengePathDoneInSlot(int i, int slot) {
    int cur = IdentGetCurrentSlot();
    IdentSelectSlot(slot);
    int r = IsEventPathDone(GetChallengePath(i));
    IdentSelectSlot(cur);
    return r;
}

int IsChallengePathDone(int i) { return IsChallengePathDoneInSlot(i, IdentGetCurrentSlot()); }

int IsPathFullyUnlocked(IPath* p) {
    for (int i = 0; i < p->Count(); i++) {
        if (!p->Get(i)->Unlocked()) {
            return 0;
        }
    }
    return 1;
}

int IsEventPathDone(IPath* p) {
    for (int i = 0; i < p->Count(); i++) {
        if (!p->Get(i)->AllDone()) {
            return 0;
        }
    }
    return 1;
}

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
                    s32 m = c->MaxGrade();
                    s32 s = h->score;
                    if (m < s) {
                        s = m;
                    }
                    sum += s;
                } else {
                    sum += h->score;
                }
            }
            most += c->MaxGrade();
        }
    }
    if (total) {
        *total = sum;
    }
    if (max) {
        *max = most;
    }
}

void fn_8027BCC0(int difficulty, s32* total, s32* max) { CalculateDifficultyScores(difficulty, total, max, 0); }

void fn_8027BCC8(int difficulty, s32* total, s32* max) { CalculateDifficultyScores(difficulty, total, max, 1); }

void BuildPathEventList(PathEventList* list) {
    for (int k = 0; k < 3; k++) {
        IPath* p = GetCareerPath(k);
        for (int i = 0; i < p->Count(); i++) {
            IBracket* b = p->Get(i);
            for (int j = 0; j < b->Count(); j++) {
                IContest* c = b->Get(j);
                int idx = list->Find(c->EventId());
                if (idx == -1) {
                    PathEvent* e = &list->data[list->n++];
                    e->event = c->EventId();
                    e->bracket = (s32)b->Name();
                    e->index = i;
                    e->a0C = (s32)c->TrackName();
                    e->a10 = (s32)c->FriendlyName();
                    int u = 0;
                    if (b->Open() && c->Open()) {
                        u = 1;
                    }
                    e->unlocked = u;
                    e->b15 = b->Gated();
                } else {
                    PathEvent* e = &list->data[idx];
                    int u = 0;
                    if (b->Open() && c->Open()) {
                        u = 1;
                    }
                    e->unlocked = (e->unlocked | u) != 0;
                }
            }
        }
    }
}

void AddSneakerHighScores(void) {
    int mode = EnterCareerEves();
    SetPlayerDriver(0, 0);
    for (int d = 0; d < 3; d++) {
        for (int ev = 0; ev < GetNumEvents(); ev++) {
            StatsAddHighScore(IdentGetCurrentSlot(), ev, d, "SNEAKER", 500, 0, 1.1f);
        }
    }
    ClearPlayer(0);
    LeaveEves(mode);
}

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

void InitBracketRef(BracketRef* r, s32 type, ValueNode* n) {
    r->type = type;
    r->node = n;
    r->name = n->GetValue("bracket_name");
}

ContestRef* GetContestByString(Oracle* o, const char* name) {
    int idx = FindContestIdx(o, name);
    if (idx < 0) {
        return 0;
    }
    return &o->contests.data[idx];
}

static inline int FindBracketIdx(Oracle* o, const char* name) {
    for (int i = 0; i < o->brackets.n; i++) {
        if (StrEq(name, o->brackets.data[i].name)) {
            return i;
        }
    }
    return -1;
}
int fn_8027C1C8(Oracle* o, const char* name) {
    return FindBracketIdx(o, name);
}

BracketRef* GetBracketRefByIndex(Oracle* o, int i) { return &o->brackets.data[i]; }

BracketRef* FindBracketRefByName(Oracle* o, const char* name) {
    int i = fn_8027C1C8(o, name);
    if (i < 0) {
        return 0;
    }
    return &o->brackets.data[i];
}

void LoadBracketEventGoals(Oracle* o, s32 type, const char* file) {
    BracketRef* br;
    ValueNode* b;
    ValueTable* t = LoadValueTable(file);
    if (t) {
        ValueTable** slot = &o->tables.data[o->tables.n++];
        *slot = t;
        for (int i = 0; (b = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(b->GetName(), "bracket")) {
                br = &o->brackets.data[o->brackets.n++];
                InitBracketRef(br, type, b);
                ValueNode* c;
                for (int j = 0; (c = b->GetChildAt(j)) != 0; j++) {
                    if (!strcasecmp(c->GetName(), "event_goal")) {
                        MatchContestNameToEventId(&o->contests.data[o->contests.n++], type, br->name, c);
                    }
                }
            }
        }
    }
}

}  // extern "C"

Oracle::Oracle(s32 d) {
    difficulty = d;
    LoadBracketEventGoals(this, 0, "ep_career.val");
    LoadBracketEventGoals(this, 1, "ep_chal.val");
}

Oracle::~Oracle(void) {
    contests.n = 0;
    brackets.n = 0;
    for (int i = 0; i < tables.n; i++) {
        FreeValueTable(tables.data[i]);
    }
    tables.n = 0;
}

extern "C" {

void AcquireEventPathOracle(s32 difficulty) {
    if (!gEventPathOracle) {
        gEventPathOracle = new ("EventPathOracle") Oracle(difficulty);
        lbl_8055F658 = 1;
    } else {
        lbl_8055F658++;
    }
}

void ReleaseEventPathOracle(void) {
    if (--lbl_8055F658 == 0) {
        delete gEventPathOracle;
        gEventPathOracle = 0;
    }
}

int CheckGradeRequirement(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    if (h) {
        const char* table = GetDifficultyString("grade_table", gEventPathOracle->difficulty, -1);
        Grades g(GetEvent(r->event)->node->FindChild(table));
        return h->grade <= g.passing;
    }
    return 0;
}

int CheckIfEventDone(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    int done = 0;
    if (h && h->grade == 0) {
        done = 1;
    }
    return done;
}

int ValidateEventGoal(BracketRef* b) {
    ValueNode* c;
    for (int i = 0; (c = b->node->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(c->GetName(), "event_goal")) {
            if (!CheckGradeRequirement(GetContestByString(gEventPathOracle, c->GetValue("contest_name")))) {
                return 0;
            }
        }
    }
    return 1;
}

int IsCareerBracketUnlocked(const BracketRef* b) {
    const char* name = b->name;
    int i = fn_8027C1C8(gEventPathOracle, name);
    if (i == 0) {
        return 1;
    }
    return ValidateEventGoal(FindBracketRefByName(gEventPathOracle, GetBracketRefByIndex(gEventPathOracle, i - 1)->name));
}

int fn_8027C8B0(ContestRef* r) { return 1; }

void GetCareerPathString(BracketRef* b, char* out, int n) {
    if (ValidateEventGoal(b)) {
        StrCopyN(out, GetLocalizedString("EventPath:COMPLETED"), n);
        out[0] = '\0';
    } else if (IsCareerBracketUnlocked(b)) {
        StrCopyN(out, GetLocalizedString("EventPath:CAREER_UNLOCKED_PATH"), n);
        out[0] = '\0';
    } else {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:CAREER_LOCKED_PATH_%s", b->node->GetValue("identifier"));
        StrCopyN(out, GetLocalizedString(buf), n);
    }
}

int CheckContestPassStatus(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    int passed = 0;
    if (h) {
        if (h->grade <= FindGrade(r->node->GetValue("passing_grade"))) {
            passed = 1;
        }
    }
    return passed;
}

int CheckEventCompleted(ContestRef* r) {
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), r->event, GetOracleDifficulty(), 0);
    int done = 0;
    if (h && h->grade == 0) {
        done = 1;
    }
    return done;
}

int fn_8027CB20(ContestRef* r) { return 1; }

// NOTE (legitimate source: invented name and body, linker-stripped in retail): linker-stripped contest describer (the contest twin of GetEventPathCompletionString), reconstructed only so its
// literals keep their .data pool slots; the body is a guess.
void ContestDescribe(ContestRef* r, char* out, int n) {
    if (CheckContestPassStatus(r)) {
        char buf[100];
        SafeSprintf(buf, 100, "EventPath:GOAL_GRADE_%s", r->node->GetValue("passing_grade"));
        StrCopyN(out, GetLocalizedString(buf), n);
    } else {
        StrCopyN(out, GetLocalizedString("EventPath:LOCKED_CHALLENGE"), n);
    }
}

int AreBracketContestsPassed(BracketRef* b) {
    ValueNode* c;
    for (int i = 0; (c = b->node->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(c->GetName(), "event_goal")) {
            if (!CheckContestPassStatus(GetContestByString(gEventPathOracle, c->GetValue("contest_name")))) {
                return 0;
            }
        }
    }
    return 1;
}

int fn_8027CBF0(BracketRef* b) { return 1; }

void GetEventPathCompletionString(BracketRef* b, char* out, int n) {
    if (AreBracketContestsPassed(b)) {
        StrCopyN(out, GetLocalizedString("EventPath:COMPLETED"), n);
    } else {
        StrCopyN(out, GetLocalizedString("EventPath:CHALLENGE_UNLOCKED_PATH"), n);
    }
}

void LoadCareerEventPath(Path* p, int slot, int difficulty) {
    int mode = EnterCareerEves();
    int cur = IdentGetCurrentSlot();
    if (cur != slot) {
        IdentSelectSlot(slot);
    }
    AcquireEventPathOracle(difficulty);
    LoadPathBrackets(p, "ep_career.val", 1);
    if (cur != slot) {
        IdentSelectSlot(cur);
    }
    ReleaseEventPathOracle();
    LeaveEves(mode);
}

void SetupCareerChallenge(Path* p, int slot, int difficulty) {
    int mode = EnterCareerEves();
    int cur = IdentGetCurrentSlot();
    if (cur != slot) {
        IdentSelectSlot(slot);
    }
    AcquireEventPathOracle(difficulty);
    LoadPathBrackets(p, "ep_chal.val", 1);
    if (cur != slot) {
        IdentSelectSlot(cur);
    }
    ReleaseEventPathOracle();
    LeaveEves(mode);
}

int fn_8027CE4C(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return fn_8027C8B0(r);
    case 1:
        return fn_8027CB20(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

int IsContestPassed(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return CheckGradeRequirement(r);
    case 1:
        return CheckContestPassStatus(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

int HasContestTopGrade(const char* name) {
    ContestRef* r = GetContestByString(gEventPathOracle, name);
    switch (r->type) {
    case 0:
        return CheckIfEventDone(r);
    case 1:
        return CheckEventCompleted(r);
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, r->type);
        return 1;
    }
}

s32 GetEventTopGrade(const char* name) {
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

int IsBracketUnlocked(const char* name) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        return IsCareerBracketUnlocked(b);
    case 1:
        return fn_8027CBF0(b);
    default:
        GamePanic("eventpath: bracket %s has unknown event-path type %d", name, b->type);
        return 1;
    }
}

int IsBracketPassed(const char* name) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        return ValidateEventGoal(b);
    case 1:
        return AreBracketContestsPassed(b);
    default:
        GamePanic("eventpath: bracket %s has unknown event-path type %d", name, b->type);
        return 1;
    }
}

void GetBracketPathText(const char* name, char* out, int n) {
    BracketRef* b = FindBracketRefByName(gEventPathOracle, name);
    switch (b->type) {
    case 0:
        GetCareerPathString(b, out, n);
        break;
    case 1:
        GetEventPathCompletionString(b, out, n);
        break;
    default:
        GamePanic("eventpath: contest %s has unknown event-path type %d", name, b->type);
        break;
    }
}

s32 GetOracleDifficulty(void) { return gEventPathOracle->difficulty; }

}  // extern "C"

