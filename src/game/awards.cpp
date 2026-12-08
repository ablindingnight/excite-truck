// Race awards (0x801CB2D8-0x801CEC80): the "StatsModule" that watches a race's statistics. One StatHandler
// per tracked stat type (int or real) holds the player's record plus the best other event's record; pushing
// a value that beats them queues a "live update" pop-up (awards_lyt.val). It also takes the place, score,
// grade and race time once per race, feeds achievements and the high-score table, and runs the records
// animation (awards_pr.val / awardsart.art). Single-player only (Off() = more than one player). The records
// animation setup (SetupRecordAnimation) and the pop-up draw are decompiled. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/raceopts.h"
#include "game/carinfo.h"
#include "game/gamedb.h"
#include "game/highscore.h"
#include "game/gart.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/clamp01.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
}  // extern "C"
void UpdateContinueOverlay(void);
extern "C" {
void* LoadOverlayLayout(const char* name);  // layout
int SafeSprintf(char* dst, int n, const char* fmt, ...);
int GetNeededGrade(void);
int IsTutorialTaskActive(void);
void* CreateSound2D(const char* name, int a);
int GetHumanPlayerCount(void);
void GamePanic(const char* fmt, ...);  // fatal
const char* GetLocalizedString(const char* key);  // localize
void FormatIntegerBuffer(char* buf, s32 size, s32 value);  // format a score
void fn_80130978(char* buf, int size, f32 v);      // format a time
extern f32 __float_max[];  // FLT_MAX (MSL)
extern f32 __float_epsilon[];  // FLT_EPSILON
}

int OptE3Demo(void);
int GetNumPlayers(void);
int GetNumEvents(void);
int IdentGetCurrentSlot(void);
u32 StatsGetTypeFromIndex(u32 i);
void AchievementsAdd(int category, long value);
void AchievementsAddModelStat(int category, const char* model, long value);
s32 StatsGetHighScoreRank(int slot, long event, long difficulty, long score, f32 time);
void StatsAddHighScore(int slot, long event, long difficulty, const char* name, long score, long grade, f32 time);
void* operator new(size_t size, const char* name);
void operator delete(void* p);

int StatsGetHighScoreCount(int slot, long event, long difficulty);
const char* GetGradeDisplayName(int grade);
const char* IdentGetSlotName(int slot);

HighScore* StatsGetHighScore(int slot, long event, long difficulty, int a);

// CarInfo: game/carinfo.h.
extern "C" {
CarInfo* GetCarInfo(int car);
}

#include "game/statistic.h"



struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"

template <class T> void SafeDelete(T*& p) {
    if (p) {
        delete p;
        p = 0;
    }
}

struct StatDesc {
    s32 event;
    s32 difficulty;
};

struct StatHolder {
    Statistic* stat;  // offset 0x0
};

class StatHandler : public StatHolder {
public:
    StatHandler(Statistic* s) { stat = s; }
    virtual ~StatHandler(void) { SafeDelete(stat); }
    virtual int PushInt(long v);
    virtual int PushReal(f32 v);
};

class IntStatHandler : public StatHandler {
public:
    IntStatHandler(u32 type, const struct StatDesc* d);
    virtual ~IntStatHandler(void) {
        SafeDelete(best);
        SafeDelete(best2);
    }
    virtual int PushInt(long v) {
        IntStatistic* s = (IntStatistic*)stat;
        if (s->IsNewRecord(v)) {
            s->SetValue(v);
            if (!best || best->IsNewRecord(v)) {
                if (!best2 || best2->IsNewRecord(v)) {
                    return 1;
                }
            }
        }
        return 0;
    }
    IntStatistic* best;   // offset 0x8
    IntStatistic* best2;  // offset 0xC
};

class RealStatHandler : public StatHandler {
public:
    RealStatHandler(u32 type, const struct StatDesc* d);
    virtual ~RealStatHandler(void) {
        SafeDelete(best);
        SafeDelete(best2);
    }
    virtual int PushReal(f32 v) {
        RealStatistic* s = (RealStatistic*)stat;
        if (s->IsNewRecord(v)) {
            s->SetValue(v);
            if (!best || best->IsNewRecord(v)) {
                if (!best2 || best2->IsNewRecord(v)) {
                    return 1;
                }
            }
        }
        return 0;
    }
    RealStatistic* best;   // offset 0x8
    RealStatistic* best2;  // offset 0xC
};

// A queued "live update" pop-up.
struct Popup {
    u8 used;          // offset 0x0
    u8 shown;         // offset 0x1
    f32 time;         // offset 0x4
    StatHandler* h;   // offset 0x8
    s32 aC;           // offset 0xC
    Popup* next;      // offset 0x10
};

struct LayoutObj {
    u8 pad0[0x8];
    f32 speed;   // offset 0x8
    u8 padC[0x49 - 0xC];
    u8 b49;      // offset 0x49
    u8 b4A;      // offset 0x4A
    u8 b4B;      // offset 0x4B
    u8 b4C;      // offset 0x4C
    u8 dirty;    // offset 0x4D
};

class VObj {
public:
    virtual ~VObj(void);
};

// The handler list; its storage follows it in StatsModule (handlerBuf).
struct HandlerVec {
    HandlerVec(void);
    ~HandlerVec(void) {
        if (this) {
            data = 0;
            n = 0;
            cap = 0;
        }
    }
    StatHandler** data;  // offset 0x0
    s32 n;               // offset 0x4
    s32 cap;             // offset 0x8
};


#include "game/fixedstr.h"

struct Vec4 {
    f32 x, y, z, w;
};

// One high-score table row as shown.
struct RecordRow {
    FixedStr<20> score;  // offset 0x0
    FixedStr<20> grade;  // offset 0x14
    FixedStr<20> time;   // offset 0x28
};

// One ArtAnimManager binding: what a named layout element shows.
struct Cmd {
    s32 op;           // 1 text, 3 int, 5 scale
    const char* name;
    void* ptr;
};

// The records animation (awards_pr.val, "records_anim").
struct Results {
    Results(void);
    void Reset(void);
    s32 state;                  // offset 0x0
    f32 t;                      // offset 0x4
    ArtAnimManager* anim;            // offset 0x8
    LayoutObj* moveSfx;         // offset 0xC
    LayoutObj* landSfx;         // offset 0x10
    LayoutObj* failSfx;         // offset 0x14
    s32 n;                      // offset 0x18
    s32 animId;                 // offset 0x1C
    RecordRow rows[5];          // offset 0x20
    FixedStr<20> score;         // offset 0x14C
    FixedStr<20> grade;         // offset 0x160
    FixedStr<20> time;          // offset 0x174
    FixedStr<20> recordTime;    // offset 0x188
    FixedStr<100> recordTitle;  // offset 0x19C
    FixedStr<100> newRecordTitle;  // offset 0x200
    FixedStr<18> name;          // offset 0x264
    FixedStr<64> timeHeading;   // offset 0x276
    Vec4 scales[9];             // offset 0x2B8: bar, score, grade, time, then the five rows
    Vec4 nameScale;             // offset 0x348
};

static inline void StopSfx(LayoutObj* o) {
    if (o) {
        o->b4A = 1;
        o->b4C = 0;
    }
}

inline void Results::Reset(void) {
    state = 0;
    t = 0.0f;
    n = 0;
    scales[0].x = 1.0f;
    scales[0].y = 0.0f;
    scales[0].z = 0.0f;
    scales[0].w = 0.0f;
    scales[1].x = 1.0f;
    scales[1].y = 0.0f;
    scales[1].z = 0.0f;
    scales[1].w = 0.0f;
    scales[2].x = 1.0f;
    scales[2].y = 0.0f;
    scales[2].z = 0.0f;
    scales[2].w = 0.0f;
    scales[3].x = 1.0f;
    scales[3].y = 0.0f;
    scales[3].z = 0.0f;
    scales[3].w = 0.0f;
    Vec4* recordScale = scales + 4;
    int remaining = 5;
    while (remaining--) {
        recordScale->x = 1.0f;
        recordScale->y = 0.0f;
        recordScale->z = 0.0f;
        recordScale->w = 0.0f;
        ++recordScale;
    }
    nameScale.x = 1.0f;
    nameScale.y = 0.0f;
    nameScale.z = 0.0f;
    nameScale.w = 0.0f;
    if (anim) {
        anim->StopAll();
    }
    StopSfx(moveSfx);
    StopSfx(landSfx);
    StopSfx(failSfx);
}

// The popup queue: head and the link to append at.
struct PopupQueue {
    PopupQueue(void);
    Popup* head;   // offset 0x0
    Popup** tail;  // offset 0x4
};

namespace {

struct StatsModule {
    StatsModule(void);
    ~StatsModule(void);
    s32 event;                // offset 0x0
    s32 difficulty;           // offset 0x4
    LayoutObj* sfx;           // offset 0x8
    gArtSet* art;                // offset 0xC
    u8 paused;                // offset 0x10
    u8 off[4];                // offset 0x11
    HandlerVec handlers;      // offset 0x18
    StatHandler* handlerBuf[7];  // offset 0x24
    ILayout* layout;          // offset 0x40
    Popup popups[30];         // offset 0x44
    PopupQueue q;             // offset 0x29C
    ILayout* recLayout;       // offset 0x2A4
    s32 place;                // offset 0x2A8
    s32 score;                // offset 0x2AC
    s32 grade;                // offset 0x2B0
    s32 rank;                 // offset 0x2B4
    f32 time;                 // offset 0x2B8
    u8 hasTime;               // offset 0x2BC
    Results results;          // offset 0x2C0
};

}  // namespace

#define AW_VOBJ(o, i) (*(VObj**)((u8*)(o) + 0x2CC + (i) * 4))

ModuleTag lbl_8055E878;
u8 lbl_8055E880;
StatsModule* gStatsModule;


#define Disabled() (OptE3Demo() || IsTutorialTaskActive())

static inline int CarSlot(int car) {
    CarInfo* c = GetCarInfo(car);
    return c->active ? (c->setup.slot & 3) : -1;
}

static inline u8 CarOff(StatsModule* m, int car) {
    int s = CarSlot(car);
    return s >= 0 ? m->off[s] : 1;
}

extern "C" {

void CreateStatsModule(void);
void ResetStatsModule(void);
void DisableCarAwards(int car);
void EnableCarAwards(int car);
void PauseGame(void);
void ResumeStatsModule(void);
void SubmitAwardScore(void);
void FreeStatsModule(void);
void PushAwardIntStat(u32 type, int car, long v);
void PushStatReal(u32 type, int car, f32 v);
void PushFinishPlace(int car, long place);
void ProcessAwardSubmission(int car, long score, long grade);
void PushCarRaceTime(int car, int valid, f32 t);
void UpdateLivePopupAnimation(int car);
void fn_801CDDCC(void);
void DrawAwardResults(void);
int fn_801CE75C(void);
void ClearAwardDisplayObjects(void);
int fn_801CE874(int car);
int IsMultiplayer(void);
int HasEarnedRequiredGrade(void);
void DisableHumanAwards(void);
void UpdateRecordAnimation(Results* r, StatsModule* m);
void SetupRecordAnimation(Results* r);

void InitAwards(void) {
    if (Disabled()) {
        return;
    }
    lbl_8055E880 = 1;
    CreateStatsModule();
    DisableHumanAwards();
}

void ResetAwardsForRace(void) {
    if (Disabled()) {
        return;
    }
    ResetStatsModule();
    DisableHumanAwards();
}

void fn_801CB360(int car) {
    if (Disabled()) {
        return;
    }
    DisableCarAwards(car);
}

void fn_801CB3AC(int car) {
    if (Disabled()) {
        return;
    }
    EnableCarAwards(car);
}

void DisableHumanAwards(void) {
    if (Disabled()) {
        return;
    }
    int n = GetHumanPlayerCount();
    for (int i = 0; i < n; i++) {
        DisableCarAwards(i);
    }
}

void PauseAwardsIfEnabled(void) {
    if (Disabled()) {
        return;
    }
    PauseGame();
}

void ResumeAwards(void) {
    if (Disabled()) {
        return;
    }
    ResumeStatsModule();
}

void fn_801CB4DC(void) {
    if (Disabled()) {
        return;
    }
    SubmitAwardScore();
}

void ShutdownAwards(void) {
    if (Disabled()) {
        return;
    }
    lbl_8055E880 = 0;
    FreeStatsModule();
}

void fn_801CB55C(int car, long place) {
    if (Disabled()) {
        return;
    }
    if (fn_801CE874(car)) {
        PushAwardIntStat(0x22205, car, place);
        PushFinishPlace(car, place);
    }
}

void PushRaceScoreAndGrade(int car, long score, long grade) {
    if (Disabled()) {
        return;
    }
    ProcessAwardSubmission(car, score, grade);
}

void RecordAwardRaceTime(int car, int valid, f32 t) {
    if (Disabled()) {
        return;
    }
    PushCarRaceTime(car, valid, t);
}

void fn_801CB6B4(int, int, int) {
    if (Disabled()) {
        return;
    }
}

void AddAwardIntStat(u32 type, int car, long v) {
    if (Disabled()) {
        return;
    }
    PushAwardIntStat(type, car, v);
}

void RecordAwardStat(u32 type, int car, f32 v) {
    if (Disabled()) {
        return;
    }
    PushStatReal(type, car, v);
}

void fn_801CB7BC(int car) {
    if (Disabled()) {
        return;
    }
    UpdateLivePopupAnimation(car);
}

void fn_801CB808(void) {
    if (Disabled()) {
        return;
    }
    fn_801CDDCC();
}

void fn_801CB844(void) {
    if (Disabled()) {
        return;
    }
    DrawAwardResults();
}

int fn_801CB880(void) {
    if (Disabled()) {
        return 1;
    }
    return fn_801CE75C();
}

void ClearAwardDisplay(void) {
    if (Disabled()) {
        return;
    }
    ClearAwardDisplayObjects();
}

int fn_801CB8FC(void) { return HasEarnedRequiredGrade(); }

int IsStatHandlerOfType(StatHandler* h, int type) {
    int r = 0;
    if (h && type == (int)h->stat->GetType()) {
        r = 1;
    }
    return r;
}

static inline IntStatistic* NewIntStatAt(u32 type, int ev, int diff) {
    return new ("int_stat") IntStatistic(IdentGetCurrentSlot(), type, ev, diff);
}

static inline IntStatistic* NewIntStat(u32 type, const StatDesc* d) {
    return new ("int_stat") IntStatistic(IdentGetCurrentSlot(), type, d->event, d->difficulty);
}

inline IntStatHandler::IntStatHandler(u32 type, const StatDesc* d)
    : StatHandler(NewIntStat(type, d)) {
    int bestEv = -1;
    int bestD = -1;
    int diff;
    int ev;
    best = 0;
    best2 = 0;
    for (diff = 0; diff < 3; diff++) {
        for (ev = 0; ev < GetNumEvents(); ev++) {
            if (ev != d->event || diff != d->difficulty) {
                Statistic s(IdentGetCurrentSlot(), type, ev, diff);
                if (s.HasValue()) {
                    if (bestEv < 0) {
                        bestEv = ev;
                        bestD = diff;
                    } else {
                        Statistic b(IdentGetCurrentSlot(), type, bestEv, bestD);
                        if (s.IsBetterThan(&b)) {
                            bestEv = ev;
                            bestD = diff;
                        }
                    }
                }
            }
        }
    }
    if (bestEv >= 0) {
        best = NewIntStatAt(type, bestEv, bestD);
    }
}

static inline RealStatistic* NewRealStatAt(u32 type, int ev, int diff) {
    return new ("real_stat") RealStatistic(IdentGetCurrentSlot(), type, ev, diff);
}

static inline RealStatistic* NewRealStat(u32 type, const StatDesc* d) {
    return new ("real_stat") RealStatistic(IdentGetCurrentSlot(), type, d->event, d->difficulty);
}

inline RealStatHandler::RealStatHandler(u32 type, const StatDesc* d)
    : StatHandler(NewRealStat(type, d)) {
    int bestEv = -1;
    int bestD = -1;
    int diff;
    int ev;
    best = 0;
    best2 = 0;
    for (diff = 0; diff < 3; diff++) {
        for (ev = 0; ev < GetNumEvents(); ev++) {
            if (ev != d->event || diff != d->difficulty) {
                Statistic s(IdentGetCurrentSlot(), type, ev, diff);
                if (s.HasValue()) {
                    if (bestEv < 0) {
                        bestEv = ev;
                        bestD = diff;
                    } else {
                        Statistic b(IdentGetCurrentSlot(), type, bestEv, bestD);
                        if (s.IsBetterThan(&b)) {
                            bestEv = ev;
                            bestD = diff;
                        }
                    }
                }
            }
        }
    }
    if (bestEv >= 0) {
        best = NewRealStatAt(type, bestEv, bestD);
    }
}

StatHandler* StatHandler_Create(u32 type, const StatDesc* d) {
    switch (type & 0x300) {
    default:
        GamePanic("StatHandler::Create: stat type %x has invalid data type flag %x", type, type & 0x300);
    case 0x200:
        return new ("award_int") IntStatHandler(type, d);
    case 0x100:
        return new ("award_real") RealStatHandler(type, d);
    }
}

}  // extern "C"


const char* StatsGetLabel(u32 type);

extern "C" {
f32 GetWorldFrameTime(void);
int fn_8026B0C0(int player);
int GetDifficultyLevel(void);
void DrawOverlayBox(GartElem* box, u32 color, gArtSet* art);
void DrawTextElementf(TextElem* e, const char* fmt, ...);
void DrawTextElemDefault(TextElem* e);
}

// The live update element for the current difficulty.
static inline const char* LiveValueName(void) {
    const char* names[3] = {
        "live_update_value_excite",
        "live_update_value_super",
        "live_update_value_mirror",
    };
    int mode = GetDifficultyLevel();
    return names[mode];
}


extern "C" {


Cmd MakeVec4Cmd(const char* name, Vec4* v);
const char* fn_801CE698(FixedStr<18>* s);
const char* fn_801CE69C(FixedStr<64>* s);
const char* fn_801CE6A0(FixedStr<100>* s);
Cmd CreateCommandWithText(const char* name, const char* text);
const char* fn_801CE6CC(FixedStr<20>* s);
Cmd MakeIntCmd(const char* name, s32* v);
extern const Cmd lbl_802FAA40;  // list terminator


// Records animation update: fills the texts once, then plays the bar in, pauses it at the new place and
// grows the record rows.
void UpdateRecordAnimation(Results* r, StatsModule* m) {
    if (!r->anim || !gStatsModule) {
        return;
    }
    RealStatistic rec(IdentGetCurrentSlot(), 0x20507, m->event, m->difficulty);
    int normal = GetEvent(m->event)->type == 0x180302;
    const char* newTitle = normal ? GetLocalizedString("RecordsAnim:NEW_TIME_RECORD")
                                  : GetLocalizedString("RecordsAnim:NEW_EXTRA_TIME_RECORD");
    const char* title = normal ? GetLocalizedString("RecordsAnim:TIME_RECORD")
                               : GetLocalizedString("RecordsAnim:EXTRA_TIME_RECORD");
    if (normal) {
        r->timeHeading.Set(GetLocalizedString("RecordsAnim:TIME"));
    } else {
        r->timeHeading.Set(GetLocalizedString("RecordsAnim:EXTRA_TIME"));
    }
    if (gStatsModule->hasTime && rec.IsNewRecord(gStatsModule->time)) {
        r->recordTitle.Set("");
        r->newRecordTitle.Set(newTitle);
        fn_80130978(r->recordTime.s, 20, gStatsModule->time);
    } else {
        r->newRecordTitle.Set("");
        r->recordTitle.Set(title);
        if (rec.HasValue()) {
            fn_80130978(r->recordTime.s, 20, rec.GetValue());
        } else {
            fn_80130978(r->recordTime.s, 20, -__float_max[0]);
        }
    }
    FormatIntegerBuffer(r->score.s, 20, gStatsModule->score);
    r->grade.Set(gStatsModule->grade != -1 ? GetGradeDisplayName(gStatsModule->grade) : "");
    if (gStatsModule->hasTime) {
        fn_80130978(r->time.s, 20, gStatsModule->time);
    } else {
        fn_80130978(r->time.s, 20, -__float_max[0]);
    }
    StatsGetHighScoreCount(IdentGetCurrentSlot(), m->event, m->difficulty);
    for (int i = 0; i < 5; i++) {
        HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), m->event, m->difficulty, i);
        RecordRow* row = &r->rows[i];
        if (h) {
            FormatIntegerBuffer(row->score.s, 20, h->score);
            row->grade.Set(h->grade != -1 ? GetGradeDisplayName(h->grade) : "");
            fn_80130978(row->time.s, 20, h->time);
        } else {
            row->score.Set("-");
            row->grade.Set("-");
            fn_80130978(row->time.s, 20, -__float_max[0]);
        }
    }
    r->name.Set(IdentGetSlotName(IdentGetCurrentSlot()));
    int rank = gStatsModule->rank;
    int ranked = 0;
    if (rank >= 0 && rank < sizeof(r->rows) / sizeof(r->rows[0])) {
        ranked = 1;
    }
    switch (r->state) {
    case 0:
        r->anim->Start(r->animId);
        r->state = 1;
        break;
    case 1:
        if (r->n) {
            LayoutObj* o = r->moveSfx;
            if (o) {
                o->b4A = 0;
                o->b4B = 1;
                o->b49 = 1;
            }
            if (gStatsModule->rank < 0 || r->n - 1 <= gStatsModule->rank) {
                r->anim->PauseAnim(r->animId);
                o = r->moveSfx;
                if (o) {
                    o->b4A = 1;
                    o->b4C = 0;
                }
                if (ranked) {
                    LayoutObj* land = r->landSfx;
                    if (land) {
                        land->b49 = 1;
                        land->b4B = 0;
                        land->b4A = 0;
                    }
                } else {
                    LayoutObj* fail = r->failSfx;
                    if (fail) {
                        fail->b49 = 1;
                        fail->b4B = 0;
                        fail->b4A = 0;
                    }
                }
                r->state = 2;
            }
        }
        break;
    case 2: {
        r->t = MinF(1.0f, 5.0f / 59.94f + r->t);
        if (FAbs(r->t - 1.0f) <= __float_epsilon[0]) {
            r->state = 3;
        }
        break;
    }
    case 3:
        break;
    default:
        GamePanic("RecordsAnimation: invalid state %d", r->state);
        break;
    }
    if (ranked) {
        f32 s = 1.0f + 0.2f * r->t;
        r->scales[0].x = s;
        r->scales[1].x = s;
        r->scales[1].y = -19.0f * r->t;
        r->scales[2].x = s;
        r->scales[2].y = 3.0f * r->t;
        r->scales[3].x = s;
        r->scales[3].y = 27.0f * r->t;
        (r->scales + 4)[rank].x = s;
        (r->scales + 4)[rank].y = -36.0f * r->t;
    }
    r->nameScale.x = 1.0f;
    r->nameScale.y = 0.0f;
    r->nameScale.z = 0.0f;
    r->nameScale.w = 0.0f;
    if (!ranked) {
        r->nameScale.z += 20.0f * r->t;
    }
    r->anim->Update();
}

void RevertAllStats(StatsModule* m);
void fn_801CC768(LayoutObj* l, f32 speed);
StatHandler** fn_801CC784(HandlerVec* v);

inline StatsModule::StatsModule(void) {
    layout = (ILayout*)LoadOverlayLayout("awards_lyt.val");
    recLayout = (ILayout*)LoadOverlayLayout("awards_pr.val");
    paused = 0;
    EventDesc* s = GetPhysicsRaceOpts();
    event = s->event;
    difficulty = s->difficulty;
    for (int i = 0; i < sizeof(off) / sizeof(off[0]); i++) {
        off[i] = 1;
    }
    for (int i = 1; i <= 7; i++) {
        StatDesc* d = (StatDesc*)this;
        StatHandler* h = StatHandler_Create(StatsGetTypeFromIndex(i), d);
        *fn_801CC784(&handlers) = h;
    }
    sfx = (LayoutObj*)CreateSound2D("levelup.sfx", 1);
    if (sfx) {
        fn_801CC768(sfx, 0.5f);
    }
    art = gArtGet("awardsart.art");
    RevertAllStats(this);
}

void CreateStatsModule(void) {
    gStatsModule = new ("StatsModule") StatsModule;
}

/* Helper name unproven */
static inline void ResetAwardState(StatsModule* m) {
    m->q.head = 0;
    m->q.tail = &m->q.head;
    memset(m->popups, 0, sizeof(m->popups));
    m->place = 0;
    m->score = 0;
    m->grade = -1;
    m->rank = -1;
    m->time = -999.0f;
    m->hasTime = 0;
    m->results.Reset();
}

static inline void ResetAwards(StatsModule* m) {
    if (!m->paused) {
        for (int i = 0; i < m->handlers.n; i++) {
            if (m->handlers.data[i]) {
                m->handlers.data[i]->stat->Revert();
            }
        }
        ResetAwardState(m);
    }
}

void RevertAllStats(StatsModule* m) {
    if (!m->paused) {
        for (int i = 0; i < m->handlers.n; i++) {
            if (m->handlers.data[i]) {
                m->handlers.data[i]->stat->Revert();
            }
        }
        ResetAwardState(m);
    }
}

void fn_801CC768(LayoutObj* l, f32 speed) {
    if (speed != l->speed) {
        l->speed = speed;
        l->dirty = 1;
    }
}

StatHandler** fn_801CC784(HandlerVec* v) { return &v->data[v->n++]; }

Results::Results(void) : anim(0), moveSfx(0), landSfx(0), failSfx(0) {}

PopupQueue::PopupQueue(void) {
    tail = &head;
    head = 0;
}

HandlerVec::HandlerVec(void) {
    data = (StatHandler**)(this + 1);
    cap = 7;
    n = 0;
}

void ResetStatsModule(void) {
    StatsModule* m = gStatsModule;
    ResetAwards(m);
}

void DisableCarAwards(int car) {
    StatsModule* m = gStatsModule;
    int s = CarSlot(car);
    if (s >= 0) {
        m->off[s] = 1;
    }
}

void EnableCarAwards(int car) {
    StatsModule* m = gStatsModule;
    int s = CarSlot(car);
    if (s >= 0) {
        m->off[s] = 0;
    }
}

void PauseGame(void) { gStatsModule->paused = 1; }

void ResumeStatsModule(void) { gStatsModule->paused = 0; }

static inline void CommitHandlers(StatsModule* m) {
    for (int i = 0; i < m->handlers.n; i++) {
        if (m->handlers.data[i]) {
            m->handlers.data[i]->stat->Commit();
        }
    }
}

static inline void CommitAndRecordScore(StatsModule* m) {
    CommitHandlers(m);
    if (!IsMultiplayer() && m->score != 0) {
        for (int i = 0; i < GetHumanPlayerCount(); i++) {
            CarInfo* c = GetCarInfo(i);
            if (c->setup.type == 0x50) {
                StatsAddHighScore(IdentGetCurrentSlot(), m->event, m->difficulty, c->setup.name, m->score, m->grade,
                                  m->time);
                break;
            }
        }
    }
}

void SubmitAwardScore(void) {
    StatsModule* m = gStatsModule;
    if (!m->paused) {
        CommitAndRecordScore(m);
    }
}

inline StatsModule::~StatsModule(void) {
    if (art) {
        gArtForget(art);
    }
    art = 0;
    if (sfx) {
        delete (VObj*)sfx;
    }
    SafeDelete<ILayout>(layout);
    SafeDelete<ILayout>(recLayout);
    for (int i = 0; i < handlers.n; i++) {
        delete handlers.data[i];
    }
    handlers.n = 0;
}

void FreeStatsModule(void) {
    delete gStatsModule;
    gStatsModule = 0;
}

static inline int FindHandlerIndex(StatsModule* m, u32 type) {
    for (int i = 0; i < m->handlers.n; i++) {
        if (IsStatHandlerOfType(m->handlers.data[i], type)) {
            return i;
        }
    }
    return -1;
}

static inline int FindHandler(StatsModule* m, u32 type) {
    int i = FindHandlerIndex(m, type);
    if (i < 0) {
        GamePanic("Awards: can't find stat info for type %d!", type);
    }
    return i;
}

static inline Popup* PopQueue(StatsModule* m) {
    Popup* r = 0;
    if (m->q.head) {
        r = m->q.head;
        m->q.head = r->next;
        if (!m->q.head) {
            m->q.tail = &m->q.head;
        }
        r->next = 0;
    }
    return r;
}

static inline void ShowPopup(StatsModule* m, StatHandler* h) {
    Popup* found = 0;
    Popup* free = 0;
    for (int i = 0; i < 30; i++) {
        if (!m->popups[i].used) {
            free = &m->popups[i];
        } else if (m->popups[i].h == h) {
            found = &m->popups[i];
            break;
        }
    }
    if (found) {
        found->time = 3.0f;
        if (found->shown) {
            found->time = found->time - 0.25f;
        }
    } else {
        if (!free) {
            free = PopQueue(m);
        }
        free->used = 1;
        free->shown = 0;
        free->time = 3.0f;
        free->h = h;
        LayoutObj* fx = m->sfx;
        if (fx) {
            fx->b49 = 1;
            fx->b4B = 0;
            fx->b4A = 0;
        }
        *m->q.tail = free;
        m->q.tail = &free->next;
        free->next = 0;
    }
}

void PushAwardIntStat(u32 type, int car, long v) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->paused) {
        return;
    }
    if (CarOff(m, car)) {
        return;
    }
    StatHandler* h = m->handlers.data[FindHandler(m, type)];
    if (h && h->PushInt(v)) {
        ShowPopup(m, h);
    }
}

}  // extern "C"

int StatHandler::PushInt(long v) {
    GamePanic("StatHandler: data type \"int\" is not accepted here!");
    return 0;
}

extern "C" {

void PushStatReal(u32 type, int car, f32 v) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->paused) {
        return;
    }
    if (CarOff(m, car)) {
        return;
    }
    StatHandler* h = m->handlers.data[FindHandler(m, type)];
    if (h && h->PushReal(v)) {
        ShowPopup(m, h);
    }
}

}  // extern "C"

int StatHandler::PushReal(f32 v) {
    GamePanic("StatHandler: data type \"real\" is not accepted here!");
    return 0;
}

static inline void UpdateRank(StatsModule* m) {
    if (m->rank < 0 && m->hasTime) {
        if (m->score >= 0) {
            m->rank = StatsGetHighScoreRank(IdentGetCurrentSlot(), m->event, m->difficulty, m->score, m->time);
        }
    }
}

extern "C" {

void PushFinishPlace(int car, long place) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->paused) {
        return;
    }
    if (CarOff(m, car)) {
        return;
    }
    if (!GetCarInfo(car)->active) {
        return;
    }
    if (m->place == 0) {
        m->place = place;
        if (place == 1) {
            AchievementsAdd(1, 1);
        }
    } else {
        GamePanic("Awards: place was pushed to me twice!");
    }
}

void ProcessAwardSubmission(int car, long score, long grade) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->paused) {
        return;
    }
    if (CarOff(m, car)) {
        return;
    }
    if (!GetCarInfo(car)->active) {
        return;
    }
    if (m->score == 0) {
        m->score = score;
        m->grade = grade;
        AchievementsAdd(0, score);
        if (m->grade == 0) {
            AchievementsAdd(2, 1);
        }
        const char* model = GetCarInfo(car)->setup.paint;
        AchievementsAddModelStat(0, model, 1);
        if (grade == 0) {
            AchievementsAddModelStat(1, model, 1);
        }
        UpdateRank(m);
    } else {
        GamePanic("Awards: score and grade were pushed to me twice!");
    }
}

void GetAwardScoreAndGrade(s32* score, s32* grade) {
    if (IsMultiplayer()) {
        if (score) {
            *score = 0;
        }
        if (grade) {
            *grade = -1;
        }
    } else {
        if (score) {
            *score = gStatsModule->score;
        }
        if (grade) {
            *grade = gStatsModule->grade;
        }
    }
}

/* Helper name unproven */
static inline void PushRaceTime(StatsModule* m, f32 t) {
    if (m->time < 0.0f) {
        u32 type = 0x20507;
        int i = FindHandlerIndex(m, 0x20507);
        if (i < 0) {
            GamePanic("Awards: can't find stat info for type %d!", type);
        }
        m->handlers.data[i]->PushReal(t);
        m->time = t;
        m->hasTime = 1;
        UpdateRank(m);
    } else {
        GamePanic("Awards: race time was pushed to me twice: first %.2f, then %.2f!", m->time, t);
    }
}

#pragma push
#pragma opt_propagation off  // exact with it, 94 rows without: retail keeps the stat type in a register for the message
void PushCarRaceTime(int car, int valid, f32 t) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->paused) {
        return;
    }
    if (CarOff(m, car)) {
        return;
    }
    if (!GetCarInfo(car)->active) {
        return;
    }
    if (!valid) {
        return;
    }
    PushRaceTime(m, t);
}
#pragma pop

// Live-update pop-up draw: the head of the queue slides in from the right for its first quarter second and
// out for its last, showing the stat's label, its value (the art for the difficulty) and the title.

static inline Popup* NextPopup(StatsModule* m, int car, f32 dt) {
    while (m->q.head) {
        Popup* p = m->q.head;
        if (fn_8026B0C0(car)) {
            if (p->shown) {
                if (p->time < 0.25f) {
                    PopQueue(m);
                    p->time = -1.0f;
                    p->used = 0;
                } else {
                    p->time = 2.75f;
                }
            }
            return 0;
        }
        p->shown = 1;
        p->time -= dt;
        if (p->time < 0.0f) {
            PopQueue(m);
            p->used = 0;
        } else {
            return p;
        }
    }
    return 0;
}

// x mapped from lo..hi to 0..1 and clamped (the shape betarace, carbody and actseq use).
/* Helper name unproven */
static inline f32 Ramp(f32 x, f32 lo, f32 hi) { return Clamp01((x - lo) / (hi - lo)); }

void UpdateLivePopupAnimation(int car) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (!m->layout) {
        return;
    }
    if (!m->q.head) {
        return;
    }
    f32 dt = GetWorldFrameTime();
    Popup* p = NextPopup(m, car, dt);
    if (!p) {
        return;
    }
    TextElem e;
    GartElem* box = m->layout->FindBox("live_update_box");
    if (!box) {
        return;
    }
    f32 t = p->time < 0.25f ? p->time : 3.0f - p->time;
    f32 out = box->w + (640.0f - (box->pos.x + box->w));
    f32 k = Ramp(t, 0.0f, 0.25f);
    f32 slide = Lerp(out, 0.0f, k);
    if (box) {
        GartElem b;
        b = *box;
        b.pos.x += slide;
        DrawOverlayBox(&b, -1, m->art);
    }
    TextElem* msg = m->layout->Find("live_update_message");
    TextElem* val = m->layout->Find(LiveValueName());
    TextElem* title = m->layout->Find("live_update_title");
    if (msg && val && title) {
        char num[0x14];
        char label[0x40];
        char value[0x10];
        e = *msg;
        e.pos.x += slide;
        StatHandler* h = p->h;
        h->stat->Format(num, sizeof(num));
        SafeSprintf(label, sizeof(label), "%s", StatsGetLabel(h->stat->GetType()));
        SafeSprintf(value, sizeof(value), "%s", num);
        DrawTextElementf(&e, "%s", label);
        e = *val;
        e.pos.x += slide;
        DrawTextElementf(&e, "%s", value);
        e = *title;
        e.pos.x += slide;
        DrawTextElemDefault(&e);
    }
}

void fn_801CDDCC(void) {
    if (IsMultiplayer()) {
        return;
    }
    SetupRecordAnimation(&gStatsModule->results);
}

// Binds the record texts and scales to a_records.val; returns the animation id.
static inline int BindRecords(Results* r, int diff) {
    Cmd b[36] = {
        MakeIntCmd("player_score", &r->n),
        CreateCommandWithText("record_score_1", fn_801CE6CC(&r->rows[0].score)),
        CreateCommandWithText("record_grade_1", fn_801CE6CC(&r->rows[0].grade)),
        CreateCommandWithText("record_time_1", fn_801CE6CC(&r->rows[0].time)),
        CreateCommandWithText("record_score_2", fn_801CE6CC(&r->rows[1].score)),
        CreateCommandWithText("record_grade_2", fn_801CE6CC(&r->rows[1].grade)),
        CreateCommandWithText("record_time_2", fn_801CE6CC(&r->rows[1].time)),
        CreateCommandWithText("record_score_3", fn_801CE6CC(&r->rows[2].score)),
        CreateCommandWithText("record_grade_3", fn_801CE6CC(&r->rows[2].grade)),
        CreateCommandWithText("record_time_3", fn_801CE6CC(&r->rows[2].time)),
        CreateCommandWithText("record_score_4", fn_801CE6CC(&r->rows[3].score)),
        CreateCommandWithText("record_grade_4", fn_801CE6CC(&r->rows[3].grade)),
        CreateCommandWithText("record_time_4", fn_801CE6CC(&r->rows[3].time)),
        CreateCommandWithText("record_score_5", fn_801CE6CC(&r->rows[4].score)),
        CreateCommandWithText("record_grade_5", fn_801CE6CC(&r->rows[4].grade)),
        CreateCommandWithText("record_time_5", fn_801CE6CC(&r->rows[4].time)),
        CreateCommandWithText("player_score", fn_801CE6CC(&r->score)),
        CreateCommandWithText("player_grade", fn_801CE6CC(&r->grade)),
        CreateCommandWithText("player_time", fn_801CE6CC(&r->time)),
        CreateCommandWithText("time_record_excite", diff == 0 ? fn_801CE6CC(&r->recordTime) : ""),
        CreateCommandWithText("time_record_super", diff == 1 ? fn_801CE6CC(&r->recordTime) : ""),
        CreateCommandWithText("time_record_mirror", diff == 2 ? fn_801CE6CC(&r->recordTime) : ""),
        CreateCommandWithText("time_record_title", fn_801CE6A0(&r->recordTitle)),
        CreateCommandWithText("new_time_record_title", fn_801CE6A0(&r->newRecordTitle)),
        CreateCommandWithText("time_heading", fn_801CE69C(&r->timeHeading)),
        CreateCommandWithText("player_name", fn_801CE698(&r->name)),
        MakeVec4Cmd("player_bar", &r->scales[0]),
        MakeVec4Cmd("player_score", &r->scales[1]),
        MakeVec4Cmd("player_grade", &r->scales[2]),
        MakeVec4Cmd("player_time", &r->scales[3]),
        MakeVec4Cmd("1", &r->scales[4]),
        MakeVec4Cmd("2", &r->scales[5]),
        MakeVec4Cmd("3", &r->scales[6]),
        MakeVec4Cmd("4", &r->scales[7]),
        MakeVec4Cmd("5", &r->scales[8]),
        lbl_802FAA40,
    };
    return r->anim->Add("a_records.val", (int)b);
}

// Records animation setup: binds the layout, loads the sounds and resets.
void SetupRecordAnimation(Results* r) {
    r->anim = new ("records_anim") ArtAnimManager(16);
    int diff = GetDifficultyLevel();
    r->animId = BindRecords(r, diff);
    r->moveSfx = (LayoutObj*)CreateSound2D("pr_recordmove.sfx", 1);
    r->landSfx = (LayoutObj*)CreateSound2D("pr_recordland.sfx", 1);
    r->failSfx = (LayoutObj*)CreateSound2D("pr_fail.sfx", 1);
    r->Reset();
}

Cmd MakeVec4Cmd(const char* name, Vec4* v) {
    Cmd c;
    c.op = 5;
    c.name = name;
    c.ptr = v;
    return c;
}

const char* fn_801CE698(FixedStr<18>* s) { return s->s; }

const char* fn_801CE69C(FixedStr<64>* s) { return s->s; }

const char* fn_801CE6A0(FixedStr<100>* s) { return s->s; }

Cmd CreateCommandWithText(const char* name, const char* text) {
    Cmd c;
    c.op = 1;
    c.name = name;
    c.ptr = (void*)text;
    return c;
}

const char* fn_801CE6CC(FixedStr<20>* s) { return s->s; }

Cmd MakeIntCmd(const char* name, s32* v) {
    Cmd c;
    c.op = 3;
    c.name = name;
    c.ptr = v;
    return c;
}

void DrawAwardResults(void) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    UpdateRecordAnimation(&m->results, m);
    if (m->results.anim) {
        m->results.anim->Draw((ArtXform*)&m->results.nameScale);
    }
    if (m->results.state == 3) {
        UpdateContinueOverlay();
    }
}

int fn_801CE75C(void) {
    if (IsMultiplayer()) {
        return 1;
    }
    return gStatsModule->results.state == 3;
}

void ClearAwardDisplayObjects(void) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->results.anim) {
        delete m->results.anim;
        m->results.anim = 0;
    }
    if (AW_VOBJ(m, 0)) {
        delete AW_VOBJ(m, 0);
        AW_VOBJ(m, 0) = 0;
    }
    if (AW_VOBJ(m, 1)) {
        delete AW_VOBJ(m, 1);
        AW_VOBJ(m, 1) = 0;
    }
    if (AW_VOBJ(m, 2)) {
        delete AW_VOBJ(m, 2);
        AW_VOBJ(m, 2) = 0;
    }
}

int fn_801CE874(int car) { return GetCarInfo(car)->active; }

int IsMultiplayer(void) { return GetNumPlayers() > 1; }

int HasEarnedRequiredGrade(void) {
    if (IsMultiplayer()) {
        return 1;
    }
    int need = GetNeededGrade();
    HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), GetPhysicsRaceOpts()->event, GetPhysicsRaceOpts()->difficulty, 0);
    if (h && h->grade >= 0 && h->grade <= need) {
        return 1;
    }
    s32 grade = -1;
    s32 score = 0;
    GetAwardScoreAndGrade(&score, &grade);
    if (grade >= 0 && grade <= need) {
        return 1;
    }
    return 0;
}

}  // extern "C"
