// Awards: one player's race records, high scores and lifetime counts, which the unlocks read later. Off with 2 or more
// players (Versus), in tutorials and the E3 demo (never in the US). Tier (difficulty): Excite, Super Excite, Mirror.
// 1. A normal race (event type Excite, betarace.cpp) sends the player's stunts (stunts.cpp: Air, Drift, Air Spin, Tree
//    Run, Jump Combo), then the finish place (Finish, lower wins). A value beating its record at this event and tier
//    (or stats.val's default) is kept; one also beating its best at all other events and tiers pops up "New Record".
// 2. At the end the race rules (normal race; Gate, Crush, Ring Challenge) send score, grade and time once (normal race:
//    stars + place bonus; none for a DNF), shown on the records page. A win, the score and an S grade add to the
//    lifetime wins, score and S grades, and the truck's counts get a race (and any S); held per race (achieve.cpp).
// 3. All kept only if the race ran to its end (normal race: any truck finished), not quit or restarted from the pause
//    menu (gameloop.cpp): SubmitAwards commits the records and a high-score row (score not 0; 5 per event and tier),
//    saved to the Wii after the event, and the counts join the session. A replay pauses it all: nothing counts.
// Unlocks (eventpath.cpp, popwarn.cpp, unlocks.cpp): an event passes when its top high-score row has its passing grade;
// a cup all passed opens the next, S on every event of a tier the next tier; the lifetime score unlocks trucks
// (unlock.val: Summit 750 to Wasp 20000; capped at 7500 until the Excite tier is all S); 10 races or 3 S in one truck
// unlock its _E paint job. Only career (Excite Race) saves the counts (pathcareer.cpp); Challenge drops its own. Dead:
// awards_pr.val (loaded, freed), best2 (always 0), Popup::aC, gAwardsInitialized (unread), AwardsCarCollision (empty).
#include "game/achieve.h"

struct HighScore;
#include "game/mem.h"
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/sound.h"
#include "game/ovlayout.h"
#include "game/layoutart.h"
#include "game/valvec4.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/stats.h"
#include "game/grades.h"
#include "game/eve.h"
#include "game/difficulty.h"
#include "game/racerslot.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/cmdline.h"
#include "game/stdoverlay.h"
#include "game/world.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/raceopts.h"
#include "game/carinfo.h"
#include "game/gamedb.h"
#include "game/highscore.h"
#include "game/stattype.h"
#include "game/gart.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/gradesched.h"





// CarInfo: game/carinfo.h.

#include "game/statistic.h"


struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/safedelete.h"
#include "game/eventtype.h"

struct StatDesc {
    // The race's event (from GetPhysicsRaceOpts); keys the stat records and the high-score table.
    s32 event;
    // The race's difficulty, copied with event; keys the same records and table.
    s32 difficulty;
};

class StatHandler {
public:
    // The current profile's int or real statistic for this event and difficulty; owned, deleted here.
    Statistic* stat;  // offset 0x0

    // Takes ownership of the integer or real statistic allocated for this event and difficulty.
    StatHandler(Statistic* s) { stat = s; }
    // Deleting a handler through the module's list also frees its statistic.
    virtual ~StatHandler(void) { SafeDelete(stat); }
    virtual int PushInt(long v);
    virtual int PushReal(f32 v);
};

namespace {
class IntStatHandler : public StatHandler {
public:
    IntStatHandler(u32 type, const struct StatDesc* d);
    // Deletes and clears each non-null integer record pointer, best and best2.
    virtual ~IntStatHandler(void) {
        SafeDelete(best);
        SafeDelete(best2);
    }
    // PushAwardIntStat's step: a value beating this event and tier's record (at first, stats.val's default; Finish has
    // none) is kept until SubmitAwards commits it. Returns 1 (show the pop-up) only if it also beats best.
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
    // Best record of this type from the other event and difficulty pairs, or 0; a pop-up must beat it too.
    IntStatistic* best;   // offset 0x8
    IntStatistic* best2;  // offset 0xC: always 0 (the constructor sets it to 0 and nothing else writes it)
};
}  // namespace

namespace {
class RealStatHandler : public StatHandler {
public:
    RealStatHandler(u32 type, const struct StatDesc* d);
    // Deletes and clears each non-null real record pointer, best and best2.
    virtual ~RealStatHandler(void) {
        SafeDelete(best);
        SafeDelete(best2);
    }
    // As IntStatHandler::PushInt, for Air and Drift (stats.val: jump 350, drift 250, in the shown unit) and the race
    // time (no default; lower wins in a normal race, higher in the others). PushCarRaceTime ignores the 1 (no pop-up).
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
    // Best record of this type from the other event and difficulty pairs, or 0; a pop-up must beat it too.
    RealStatistic* best;   // offset 0x8
    RealStatistic* best2;  // offset 0xC: always 0 (the constructor sets it to 0 and nothing else writes it)
};
}  // namespace

// A queued "live update" pop-up.
struct Popup {
    // 1 from ShowPopup until NextPopup drops the pop-up (or Reset clears them all): the slot is taken.
    u8 used;          // offset 0x0
    // Set before countdown. Another push gives a shown popup 2.75 s. An active camera slot can hold or drop it.
    u8 shown;         // offset 0x1
    // Seconds left (3 on queueing): it slides in during the first 0.25 s and out during the last.
    f32 time;         // offset 0x4
    // Handler whose statistic the pop-up shows; ShowPopup restarts the pop-up already up for it.
    StatHandler* h;   // offset 0x8
    s32 aC;           // offset 0xC: never read; only cleared with the whole array
    // Next pop-up in the queue, 0 for the last.
    Popup* next;      // offset 0x10
};

#include "game/fixedstr.h"
#include "game/cartypes.h"


// One high-score table row as shown.
struct RecordRow {
    // Score text of the row, "-" for an empty place; bound to record_score_1 to 5.
    FixedStr<20> score;  // offset 0x0
    // Grade name of the row, "" if it has none, "-" for an empty place; bound to record_grade_1 to 5.
    FixedStr<20> grade;  // offset 0x14
    // Race time text of the row, the empty-time string for an empty place; bound to record_time_1 to 5.
    FixedStr<20> time;   // offset 0x28
};

// One ArtAnimManager binding: what a named layout element shows.
#include "game/valuebinding.h"

// The records animation (a_records.val; its ArtAnimManager is tagged "records_anim").
struct RecordsAnimation {
    // Starts the records display with null manager and sound pointers for the reset before display setup.
    RecordsAnimation(void) : anim(0), moveSfx(0), landSfx(0), failSfx(0) {}
    void Reset(void);
    // 0 starts, 1 checks the rank on nonzero bar signals, 2 animates the result, 3 finishes.
    s32 state;                  // offset 0x0
    // Rises to 1 in 12 state-2 updates. Scales and shifts a top-five row or moves the whole table otherwise.
    f32 t;                      // offset 0x4
    // Plays a_records.val: made by SetupRecordAnimation, deleted by ClearAwardDisplayObjects, else 0.
    ArtAnimManager* anim;            // offset 0x8
    // Loops pr_recordmove.sfx only from a nonzero bar signal until the rank test stops it.
    GameSound* moveSfx;         // offset 0xC
    // pr_recordland.sfx, played when the bar stops and the player made the top five.
    GameSound* landSfx;         // offset 0x10
    // pr_fail.sfx, played instead of landSfx when the player did not make the top five.
    GameSound* failSfx;         // offset 0x14
    // Signal bound to player_score. On a nonzero signal, pause if rank is negative or the signal minus one is <= rank.
    s32 n;                      // offset 0x18
    // Index Add returned for a_records.val; Start and PauseAnim take it.
    s32 animId;                 // offset 0x1C
    // High-score places 1 to 5 as shown; UpdateRecordAnimation refills them from the table each frame it runs.
    RecordRow rows[5];          // offset 0x20
    // This race's score as text, bound to the "player_score" text.
    FixedStr<20> score;         // offset 0x14C
    // This race's grade name, "" for none (-1); bound to "player_grade".
    FixedStr<20> grade;         // offset 0x160
    // This race's time as text, the empty-time string without one; bound to "player_time".
    FixedStr<20> time;          // offset 0x174
    // Record time: this race's if it is a new record, else the stored one (or empty-time); shown per difficulty.
    FixedStr<20> recordTime;    // offset 0x188
    // TIME_RECORD title (EXTRA_ for a non-Excite event); "" when this race set a new record.
    FixedStr<100> recordTitle;  // offset 0x19C
    // NEW_TIME_RECORD title (NEW_EXTRA_ for a non-Excite event) when this race set a new record, else "".
    FixedStr<100> newRecordTitle;  // offset 0x200
    // Name of the current profile slot; bound to "player_name".
    FixedStr<18> name;          // offset 0x264
    // Time column heading, "RecordsAnim:TIME", or EXTRA_TIME for a non-Excite event.
    FixedStr<64> timeHeading;   // offset 0x276
    // offset 0x2B8: the player's bar, score, grade and time, then place numbers 1-5;
    // each read as an ArtXform (x = scale, y/z/w = offset)
    ValVec4 xforms[9];
    // Parent transform of the whole animation (x scale, y/z/w offset): identity, but z = 20 t when unranked.
    ValVec4 tableXform;            // offset 0x348
};

// Calls Stop on a nonnull record animation sound and leaves the pointer intact.
static inline void StopSfx(GameSound* o) {
    if (o) {
        o->Stop();
    }
}

// Puts the records display back to state 0 with every xform and tableXform at (1, 0, 0, 0), and stops its art
// animations and its move, land and fail sounds.
inline void RecordsAnimation::Reset(void) {
    state = 0;
    t = 0.0f;
    n = 0;
    xforms[0].Set(1.0f, 0.0f, 0.0f, 0.0f);
    xforms[1].Set(1.0f, 0.0f, 0.0f, 0.0f);
    xforms[2].Set(1.0f, 0.0f, 0.0f, 0.0f);
    xforms[3].Set(1.0f, 0.0f, 0.0f, 0.0f);
    int i = 4;
    while (i < 9) {
        xforms[i++].Set(1.0f, 0.0f, 0.0f, 0.0f);
    }
    tableXform.Set(1.0f, 0.0f, 0.0f, 0.0f);
    if (anim) {
        anim->StopAll();
    }
    StopSfx(moveSfx);
    StopSfx(landSfx);
    StopSfx(failSfx);
}

// The popup queue: head and the link to append at.
struct PopupQueue {
    // Starts an empty popup queue with tail pointing at the head link for the first insertion.
    PopupQueue(void) {
        tail = &head;
        head = 0;
    }
    // First queued pop-up, the only one drawn and timed; 0 when the queue is empty.
    Popup* head;   // offset 0x0
    // Link ShowPopup appends at: the last pop-up's next, or head when the queue is empty.
    Popup** tail;  // offset 0x4
};

namespace {

// The awards state of a race session (gStatsModule: InitAwards makes it, ShutdownAwards frees it). Talks to: stats
// (records, high scores), achieve, gradesched, ident, ovlayout (pop-up), artanim (records page), stdoverlay (continue
// prompt), racerslot (crash camera).
struct StatsModule {
    StatsModule(void);
    void Reset(void);
    ~StatsModule(void);
    // The race's event and difficulty, read once by the constructor, for the stat handlers and high-score table.
    StatDesc desc;
    // levelup.sfx at volume 0.5, played when a pop-up is queued (not when one restarts).
    GameSound* levelUpSfx;    // offset 0x8
    // awardsart.art, which the pop-up's box draws with; forgotten by the destructor.
    gArtSet* popupArt;        // offset 0xC
    // Set by PauseStatsModule: stat and race pushes are ignored, and SubmitAwardScore and Reset do nothing.
    u8 paused;                // offset 0x10
    // Per player number (CarSlot): 1 ignores that truck's pushes. All 1 from the constructor; cleared at the race start
    // (deity.cpp ReleaseCar); set again on a reset and when a truck finishes, after its score, time and place are sent.
    u8 awardsOff[4];          // offset 0x11
    // The stat handlers for stat indices 1 to 7, made by the constructor and deleted by the destructor.
    FixedSimpleArray<StatHandler*, 7> handlers;  // offset 0x18
    // awards_lyt.val: the pop-up's box and live_update texts; DrawLivePopup draws nothing without it.
    ILayout* popupLayout;     // offset 0x40
    // Pool of 30 pop-ups queued through q; with none free ShowPopup takes the queue's head.
    Popup popups[30];         // offset 0x44
    // The pending pop-ups, in the order queued.
    PopupQueue q;             // offset 0x29C
    ILayout* recLayout;       // offset 0x2A4: awards_pr.val; loaded and freed, never used
    // First finish place pushed this race, 0 for none; read only to panic on a second push.
    s32 place;                // offset 0x2A8
    // Zero until pushed. High-score submission needs a nonzero score, a player car and single-player mode.
    s32 score;                // offset 0x2AC
    // This race's grade from PushScoreAndGrade, -1 until then; shown and stored with the high score.
    s32 grade;                // offset 0x2B0
    // High-score position after a valid time and nonnegative score. -1 pending, 0 to 4 on the board, 5 outside.
    s32 rank;                 // offset 0x2B4
    // This race's time in seconds (PushCarRaceTime), -999 until then; a negative value lets a push in.
    f32 time;                 // offset 0x2B8
    // Set with time by PushCarRaceTime; without it no player time is shown and no rank is found.
    u8 hasTime;               // offset 0x2BC
    // The after-race records display, reset with the module; its objects are freed by ClearAwardDisplayObjects.
    RecordsAnimation results; // offset 0x2C0
};

}  // namespace

// Set by InitAwards, cleared by ShutdownAwards; nothing reads it.
u8 gAwardsInitialized;
StatsModule* gStatsModule;


#define Disabled() (OptE3Demo() || IsTutorialTaskActive())

// The player number (setup flags & 3) of an active truck (a player's or a remote one: carinfo.cpp IsDriven), else -1
// (every AI truck).
static inline int CarSlot(int car) {
    CarInfo* car_info = GetCarInfo(car);
    return car_info->active ? (car_info->setup.flags & 3) : -1;
}

// Reads the slot's awardsOff flag for an active car and treats an inactive car as having awards off.
static inline u8 CarOff(StatsModule* m, int car) {
    int slot = CarSlot(car);
    return slot >= 0 ? m->awardsOff[slot] : 1;
}

void CreateStatsModule(void);
void ResetStatsModule(void);
void DisableCarAwards(int car);
void EnableCarAwards(int car);
void PauseStatsModule(void);
void ResumeStatsModule(void);
void SubmitAwardScore(void);
void FreeStatsModule(void);
void PushAwardIntStat(StatType type, int car, long v);
void PushStatReal(StatType type, int car, f32 v);
void PushFinishPlace(int car, long place);
void PushScoreAndGrade(int car, long score, long grade);
void PushCarRaceTime(int car, int valid, f32 t);
void DrawLivePopup(int car);
void StartRecordAnimation(void);
void DrawAwardResults(void);
int IsRecordAnimationDone(void);
void ClearAwardDisplayObjects(void);
int IsAwardCarActive(int car);
int IsMultiplayer(void);
int HasEarnedRequiredGrade(void);
void UpdateRecordAnimation(RecordsAnimation* r, StatsModule* m);
void SetupRecordAnimation(RecordsAnimation* r);

// Skips tutorials. Sets a write-only flag, creates the stats module
// and calls DisableHumanAwards. The E3 demo flag stays clear here.
void InitAwards(void) {
    if (Disabled()) {
        return;
    }
    gAwardsInitialized = 1;
    CreateStatsModule();
    DisableHumanAwards();
}

// ResetRacePhysics resets stats and disables human awards here outside the E3
// demo and tutorial tasks.
void ResetAwardsForRace(void) {
    if (Disabled()) {
        return;
    }
    ResetStatsModule();
    DisableHumanAwards();
}

// Outside the E3 demo and tutorial tasks, sets awardsOff for the car's slot if the car is active.
void DisableAwardsForCar(int car) {
    if (Disabled()) {
        return;
    }
    DisableCarAwards(car);
}

// Outside tutorial tasks, clears awardsOff for an active car's slot. The E3 demo switch stays off in this build.
void EnableAwardsForCar(int car) {
    if (Disabled()) {
        return;
    }
    EnableCarAwards(car);
}

// When awards are enabled, turns them off for every human truck: DisableCarAwards for each car up to the last real
// one, which sets the awardsOff of each active car's player number.
void DisableHumanAwards(void) {
    if (Disabled()) {
        return;
    }
    int n = GetRealCarSlotCount();
    for (int i = 0; i < n; i++) {
        DisableCarAwards(i);
    }
}

// Sets the stats module's pause flag unless the E3 demo or a tutorial task is active.
void PauseAwardsIfEnabled(void) {
    if (Disabled()) {
        return;
    }
    PauseStatsModule();
}

// Clears the stats module's pause flag unless a tutorial task is active. The E3 demo flag stays clear.
void ResumeAwards(void) {
    if (Disabled()) {
        return;
    }
    ResumeStatsModule();
}

// Calls SubmitAwardScore outside the E3 demo and tutorial tasks. Paused stats skip the commit.
void SubmitAwards(void) {
    if (Disabled()) {
        return;
    }
    SubmitAwardScore();
}

// CleanupRaceSession clears the awards init flag and frees the stats module
// here unless the E3 demo or a tutorial task is active.
void ShutdownAwards(void) {
    if (Disabled()) {
        return;
    }
    gAwardsInitialized = 0;
    FreeStatsModule();
}

// Passes the place to the Finish stat and to PushFinishPlace for an active (human) truck. Only deity.cpp calls it, when
// a truck finishes, which only normal races do.
void RecordFinishPlace(int car, long place) {
    if (Disabled()) {
        return;
    }
    if (IsAwardCarActive(car)) {
        PushAwardIntStat(kStatFinish, car, place);
        PushFinishPlace(car, place);
    }
}

// Forwards score and grade to PushScoreAndGrade unless the E3 demo or a tutorial task is active.
void PushRaceScoreAndGrade(int car, long score, long grade) {
    if (Disabled()) {
        return;
    }
    PushScoreAndGrade(car, score, grade);
}

// Outside tutorial tasks, forwards the flag and time to PushCarRaceTime, which ignores times when valid is zero.
void RecordAwardRaceTime(int car, int valid, f32 t) {
    if (Disabled()) {
        return;
    }
    PushCarRaceTime(car, valid, t);
}

// Checks whether awards are disabled and returns either way without recording a collision.
void AwardsCarCollision(int, int, int) {
    if (Disabled()) {
        return;
    }
}

// Outside tutorial tasks, forwards the integer stat to PushAwardIntStat, which skips multiplayer.
void AddAwardIntStat(StatType type, int car, long v) {
    if (Disabled()) {
        return;
    }
    PushAwardIntStat(type, car, v);
}

// Outside tutorial tasks, forwards the floating-point stat to PushStatReal, which skips multiplayer.
void RecordAwardStat(StatType type, int car, f32 v) {
    if (Disabled()) {
        return;
    }
    PushStatReal(type, car, v);
}

// Calls DrawLivePopup with the car index unless the E3 demo or a tutorial task is active.
void DrawAwardPopup(int car) {
    if (Disabled()) {
        return;
    }
    DrawLivePopup(car);
}

// Requests record setup outside the E3 demo and tutorial tasks. Multiplayer skips setup.
void StartAwardRecordAnimation(void) {
    if (Disabled()) {
        return;
    }
    StartRecordAnimation();
}

// Requests the results draw outside the E3 demo and tutorial tasks. Multiplayer skips the draw.
void DrawAwards(void) {
    if (Disabled()) {
        return;
    }
    DrawAwardResults();
}

// In this build, reports done during a tutorial task or in multiplayer. Otherwise requires results state 3.
int IsAwardRecordAnimationDone(void) {
    if (Disabled()) {
        return 1;
    }
    return IsRecordAnimationDone();
}

// Requests results cleanup outside the E3 demo and tutorial tasks. Multiplayer skips cleanup.
void ClearAwardDisplay(void) {
    if (Disabled()) {
        return;
    }
    ClearAwardDisplayObjects();
}

// Accepts a qualifying saved or current grade for results and replay. Multiplayer always passes.
int HasEarnedGrade(void) { return HasEarnedRequiredGrade(); }

// Returns false for a null handler, otherwise compares the handler's stat type with the requested type.
int IsStatHandlerOfType(StatHandler* handler, StatType type) {
    return handler && type == (StatType)handler->stat->GetType();
}



// Tests one candidate: when the statistic for event ev at difficulty diff has a value and is better than the best so
// far (or there is none yet), it becomes the best.
static inline void UpdateBestAward(u32 type, int ev, int diff, int& bestEv, int& bestD) {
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

// StatHandler_Create uses this to find the profile's best recorded integer result
// across all event and difficulty pairs except the current pair.
inline IntStatHandler::IntStatHandler(u32 type, const StatDesc* d)
    : StatHandler(new ("int_stat") IntStatistic(IdentGetCurrentSlot(), type, d->event, d->difficulty)) {
    int bestEv = -1;
    int bestD = -1;
    int diff;
    int ev;
    best = 0;
    best2 = 0;
    for (diff = 0; diff < 3; diff++) {
        for (ev = 0; ev < GetNumEvents(); ev++) {
            if (ev != d->event || diff != d->difficulty) {
                UpdateBestAward(type, ev, diff, bestEv, bestD);
            }
        }
    }
    if (bestEv >= 0) {
        best = new ("int_stat") IntStatistic(IdentGetCurrentSlot(), type, bestEv, bestD);
    }
}



// StatHandler_Create uses this to find the profile's best recorded floating-point result
// across all event and difficulty pairs except the current pair.
inline RealStatHandler::RealStatHandler(u32 type, const StatDesc* d)
    : StatHandler(new ("real_stat") RealStatistic(IdentGetCurrentSlot(), type, d->event, d->difficulty)) {
    int bestEv = -1;
    int bestD = -1;
    int diff;
    int ev;
    best = 0;
    best2 = 0;
    for (diff = 0; diff < 3; diff++) {
        for (ev = 0; ev < GetNumEvents(); ev++) {
            if (ev != d->event || diff != d->difficulty) {
                UpdateBestAward(type, ev, diff, bestEv, bestD);
            }
        }
    }
    if (bestEv >= 0) {
        best = new ("real_stat") RealStatistic(IdentGetCurrentSlot(), type, bestEv, bestD);
    }
}

// Makes the int or real handler for stat type at desc's event and difficulty (StatsModule's constructor calls it).
StatHandler* StatHandler_Create(u32 type, const StatDesc* desc) {
    switch (type & 0x300) {
    default:
        GamePanic("StatHandler::Create: stat type %x has invalid data type flag %x", type, type & 0x300);
    case 0x200:
        return new ("award_int") IntStatHandler(type, desc);
    case 0x100:
        return new ("award_real") RealStatHandler(type, desc);
    }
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


// Records animation update, run every frame: refills the texts, starts the animation, and when the player's bar reaches
// the player's high-score place pauses it and plays the land or fail sound; then grows the player's row when ranked, or
// shifts the whole table by 20 when not.
void UpdateRecordAnimation(RecordsAnimation* r, StatsModule* m) {
    if (!r->anim || !gStatsModule) {
        return;
    }
    RealStatistic rec(IdentGetCurrentSlot(), kStatRaceTime, m->desc.event, m->desc.difficulty);
    int normal = GetEvent(m->desc.event)->type == kEventExcite;
    const char* newTitle = normal ? GetLocalizedString("RecordsAnim:NEW_TIME_RECORD")
                                  : GetLocalizedString("RecordsAnim:NEW_EXTRA_TIME_RECORD");
    const char* title = normal ? GetLocalizedString("RecordsAnim:TIME_RECORD")
                               : GetLocalizedString("RecordsAnim:EXTRA_TIME_RECORD");
    if (normal) {
        r->timeHeading.Set(GetLocalizedString("RecordsAnim:TIME"));
    } else {
        r->timeHeading.Set(GetLocalizedString("RecordsAnim:EXTRA_TIME"));
    }
    // Populate the race-time record banner and top-five high-score rows for this event.
    if (gStatsModule->hasTime && rec.IsNewRecord(gStatsModule->time)) {
        r->recordTitle.Set("");
        r->newRecordTitle.Set(newTitle);
        FormatRaceTime(r->recordTime.s, 20, gStatsModule->time);
    } else {
        r->newRecordTitle.Set("");
        r->recordTitle.Set(title);
        if (rec.HasValue()) {
            FormatRaceTime(r->recordTime.s, 20, rec.GetValue());
        } else {
            FormatRaceTime(r->recordTime.s, 20, -FLT_MAX);
        }
    }
    FormatIntegerBuffer(r->score.s, 20, gStatsModule->score);
    r->grade.Set(gStatsModule->grade != -1 ? GetGradeDisplayName(gStatsModule->grade) : "");
    if (gStatsModule->hasTime) {
        FormatRaceTime(r->time.s, 20, gStatsModule->time);
    } else {
        FormatRaceTime(r->time.s, 20, -FLT_MAX);
    }
    StatsGetHighScoreCount(IdentGetCurrentSlot(), m->desc.event, m->desc.difficulty);
    for (int i = 0; i < 5; i++) {
        HighScore* h = StatsGetHighScore(IdentGetCurrentSlot(), m->desc.event, m->desc.difficulty, i);
        RecordRow* row = &r->rows[i];
        if (h) {
            FormatIntegerBuffer(row->score.s, 20, h->score);
            row->grade.Set(h->grade != -1 ? GetGradeDisplayName(h->grade) : "");
            FormatRaceTime(row->time.s, 20, h->time);
        } else {
            row->score.Set("-");
            row->grade.Set("-");
            FormatRaceTime(row->time.s, 20, -FLT_MAX);
        }
    }
    r->name.Set(IdentGetSlotName(IdentGetCurrentSlot()));
    int rank = gStatsModule->rank;
    int ranked = 0;
    if (rank >= 0 && rank < sizeof(r->rows) / sizeof(r->rows[0])) {
        ranked = 1;
    }
    // Step the slide-in animation state machine, stopping the loop SFX and playing land/fail cues.
    switch (r->state) {
    case 0:
        r->anim->Start(r->animId);
        r->state = 1;
        break;
    case 1:
        if (r->n) {
            GameSound* move_sound = r->moveSfx;
            if (move_sound) {
                move_sound->PlayLoop();
            }
            if (gStatsModule->rank < 0 || r->n - 1 <= gStatsModule->rank) {
                r->anim->PauseAnim(r->animId);
                move_sound = r->moveSfx;
                if (move_sound) {
                    move_sound->Stop();
                }
                if (ranked) {
                    GameSound* land = r->landSfx;
                    if (land) {
                        land->Play();
                    }
                } else {
                    GameSound* fail = r->failSfx;
                    if (fail) {
                        fail->Play();
                    }
                }
                r->state = 2;
            }
        }
        break;
    case 2: {
        r->t = MinF(1.0f, 5.0f / kFramesPerSecond + r->t);
        if (FAbs(r->t - 1.0f) <= FLT_EPSILON) {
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
    // When ranked: grows the bar, score, grade, time and the rank's place number to 1.2 times and slides all but the
    // bar sideways as t goes to 1.
    if (ranked) {
        f32 s = 1.0f + 0.2f * r->t;
        r->xforms[0].x = s;
        r->xforms[1].x = s;
        r->xforms[1].y = -19.0f * r->t;
        r->xforms[2].x = s;
        r->xforms[2].y = 3.0f * r->t;
        r->xforms[3].x = s;
        r->xforms[3].y = 27.0f * r->t;
        (r->xforms + 4)[rank].x = s;
        (r->xforms + 4)[rank].y = -36.0f * r->t;
    }
    r->tableXform.x = 1.0f;
    r->tableXform.y = 0.0f;
    r->tableXform.z = 0.0f;
    r->tableXform.w = 0.0f;
    if (!ranked) {
        r->tableXform.z += 20.0f * r->t;
    }
    r->anim->Update();
}


// Stores the new volume and sets volumeDirty only if the volume differs.
inline void SetGameSoundVolume(GameSound* sound, f32 volume) {
    if (volume != sound->volume) {
        sound->volume = volume;
        sound->volumeDirty = 1;
    }
}

// Unless paused (a replay): puts each record back to its saved value (dropping uncommitted ones), empties the pop-ups,
// clears the race result and resets the records page.
inline void StatsModule::Reset(void) {
    if (!paused) {
        for (int i = 0; i < handlers.count; i++) {
            if (handlers[i]) {
                handlers[i]->stat->Revert();
            }
        }
        q.head = 0;
        q.tail = &q.head;
        memset(popups, 0, sizeof(popups));
        place = 0;
        score = 0;
        grade = -1;
        rank = -1;
        time = -999.0f;
        hasTime = 0;
        results.Reset();
    }
}

// Loads the awards layouts and art, makes levelup.sfx and the stat handlers (indices 1 to 7), takes the race's
// event and difficulty and turns awards off in all four slots; then Resets.
inline StatsModule::StatsModule(void) {
    popupLayout = LoadOverlayLayout("awards_lyt.val");
    recLayout = LoadOverlayLayout("awards_pr.val");
    paused = 0;
    EventDesc* race_opts = GetPhysicsRaceOpts();
    desc.event = race_opts->event;
    desc.difficulty = race_opts->difficulty;
    for (int i = 0; i < sizeof(awardsOff) / sizeof(awardsOff[0]); i++) {
        awardsOff[i] = 1;
    }
    for (int i = 1; i <= 7; i++) {
        StatHandler* handler = StatHandler_Create(StatsGetTypeFromIndex(i), &desc);
        *handlers.Add() = handler;
    }
    levelUpSfx = CreateSound2D("levelup.sfx", kSndClassCountdown);
    if (levelUpSfx) {
        SetGameSoundVolume(levelUpSfx, 0.5f);
    }
    popupArt = gArtGet("awardsart.art");
    Reset();
}

// Allocates a StatsModule and stores it in the global stats module pointer.
void CreateStatsModule(void) {
    gStatsModule = new ("StatsModule") StatsModule;
}

// Outside tutorials and E3 mode, a race reset reverts stats and clears award displays unless paused.
void ResetStatsModule(void) { gStatsModule->Reset(); }

// DisableAwardsForCar and DisableHumanAwards turn off awards for an active
// car's slot. Inactive cars leave the slot flags alone.
void DisableCarAwards(int car) {
    StatsModule* m = gStatsModule;
    int slot = CarSlot(car);
    if (slot >= 0) {
        m->awardsOff[slot] = 1;
    }
}

// EnableAwardsForCar clears awardsOff for an active car's slot and ignores inactive cars.
void EnableCarAwards(int car) {
    StatsModule* m = gStatsModule;
    int slot = CarSlot(car);
    if (slot >= 0) {
        m->awardsOff[slot] = 0;
    }
}

// Outside tutorials and E3 mode, pauses statistics after replay starts and race results lock.
void PauseStatsModule(void) { gStatsModule->paused = 1; }

// Outside tutorials and E3 mode, resumes statistics after replay ends and before race results unlock.
void ResumeStatsModule(void) { gStatsModule->paused = 0; }

// Commits each handler's stat and, outside multiplayer with a nonzero score, adds the race to the high-score table
// (5 rows per event and tier, by score, then time) under the first kCarPlayer human's driver name.
static inline void CommitAndRecordScore(StatsModule* m) {
    for (int i = 0; i < m->handlers.count; i++) {
        if (m->handlers[i]) {
            m->handlers[i]->stat->Commit();
        }
    }
    if (!IsMultiplayer() && m->score != 0) {
        for (int i = 0; i < GetRealCarSlotCount(); i++) {
            CarInfo* c = GetCarInfo(i);
            if (c->setup.type == kCarPlayer) {
                StatsAddHighScore(IdentGetCurrentSlot(), m->desc.event, m->desc.difficulty, c->setup.driverName,
                                  m->score, m->grade, m->time);
                break;
            }
        }
    }
}

// Calls CommitAndRecordScore only when the stats module is unpaused.
void SubmitAwardScore(void) {
    StatsModule* m = gStatsModule;
    if (!m->paused) {
        CommitAndRecordScore(m);
    }
}

// Frees what the constructor made; the records animation and its sounds are left to ClearAwardDisplayObjects.
inline StatsModule::~StatsModule(void) {
    if (popupArt) {
        gArtForget(popupArt);
    }
    popupArt = 0;
    if (levelUpSfx) {
        delete levelUpSfx;
    }
    SafeDelete<ILayout>(popupLayout);
    SafeDelete<ILayout>(recLayout);
    for (int i = 0; i < handlers.count; i++) {
        delete handlers[i];
    }
    handlers.Clear();
}

// Deletes the stats module and clears the global pointer.
void FreeStatsModule(void) {
    delete gStatsModule;
    gStatsModule = 0;
}

// Lets the handler array's own Find search by stat type.
inline int operator==(StatHandler* handler, StatType type) { return IsStatHandlerOfType(handler, type); }

// PushAwardIntStat, PushStatReal and PushCarRaceTime get the handler index
// for a stat type. A missing handler calls GamePanic.
static inline int FindHandler(StatsModule* m, StatType type) {
    int i = m->handlers.Find(type);
    if (i < 0) {
        GamePanic("Awards: can't find stat info for type %d!", type);
    }
    return i;
}

// Unlinks and returns the pop-up queue's head, or 0 when it is empty (ShowPopup and NextPopup call it).
static inline Popup* PopQueue(StatsModule* m) {
    Popup* popup = 0;
    if (m->q.head) {
        popup = m->q.head;
        m->q.head = popup->next;
        if (!m->q.head) {
            m->q.tail = &m->q.head;
        }
        popup->next = 0;
    }
    return popup;
}

// Shows handler's 3 s pop-up: one already up for it restarts (at 2.75 s once shown); else a free slot, or the
// queue's head when none is free, is queued and levelup.sfx plays.
static inline void ShowPopup(StatsModule* m, StatHandler* handler) {
    Popup* found = 0;
    Popup* free = 0;
    for (int i = 0; i < 30; i++) {
        if (!m->popups[i].used) {
            free = &m->popups[i];
        } else if (m->popups[i].h == handler) {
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
        free->h = handler;
        GameSound* fx = m->levelUpSfx;
        if (fx) {
            fx->Play();
        }
        *m->q.tail = free;
        m->q.tail = &free->next;
        free->next = 0;
    }
}

// Offers car's value v to stat type's handler, unless in multiplayer, paused, or car is inactive or has awards off:
// a new record is kept; one also beating the best other event-and-difficulty record (if any) shows its pop-up.
void PushAwardIntStat(StatType type, int car, long v) {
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
    StatHandler* handler = m->handlers[FindHandler(m, type)];
    if (handler && handler->PushInt(v)) {
        ShowPopup(m, handler);
    }
}

// Calls GamePanic when a handler has no override for integer stats.
int StatHandler::PushInt(long v) {
    GamePanic("StatHandler: data type \"int\" is not accepted here!");
    return 0;
}

// Offers car's real value v to stat type's handler, unless in multiplayer, paused, or car is inactive or has awards
// off: a new record is kept; one also beating the best other event-and-difficulty record (if any) shows its pop-up.
void PushStatReal(StatType type, int car, f32 v) {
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
    StatHandler* handler = m->handlers[FindHandler(m, type)];
    if (handler && handler->PushReal(v)) {
        ShowPopup(m, handler);
    }
}

// Calls GamePanic when a handler has no override for real stats.
int StatHandler::PushReal(f32 v) {
    GamePanic("StatHandler: data type \"real\" is not accepted here!");
    return 0;
}

// PushScoreAndGrade and PushCarRaceTime compute m->rank once via
// StatsGetHighScoreRank after both hasTime and a non-negative score exist.
static inline void UpdateRank(StatsModule* m) {
    if (m->rank < 0 && m->hasTime) {
        if (m->score >= 0) {
            m->rank =
                StatsGetHighScoreRank(IdentGetCurrentSlot(), m->desc.event, m->desc.difficulty, m->score, m->time);
        }
    }
}

// Notes car's finish place while none is set (not in multiplayer, while paused, or for a car with awards off or not
// active); first place adds achievement 1 (lifetime wins). A second push panics.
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

// Notes car's score and grade while score is 0 (same skips as PushFinishPlace): the score to achievement 0 (lifetime
// score), an S (grade 0) to 2 (S grades), a race (and an S) to the truck's model stats; updates the rank. Else panics.
void PushScoreAndGrade(int car, long score, long grade) {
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
        const char* model = GetCarInfo(car)->setup.vehicleName;
        AchievementsAddModelStat(0, model, 1);
        if (grade == 0) {
            AchievementsAddModelStat(1, model, 1);
        }
        UpdateRank(m);
    } else {
        GamePanic("Awards: score and grade were pushed to me twice!");
    }
}

// Writes this race's score and grade (as PushScoreAndGrade noted them) through the non-null pointers; in multiplayer
// 0 and -1 (no grade). HasEarnedRequiredGrade calls it.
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

// Notes car's race time t while none is set (same skips as PushFinishPlace, plus valid 0), pushing it to the
// kStatRaceTime handler (no pop-up) and updating the rank; otherwise it panics.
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
    if (m->time < 0.0f) {
        m->handlers[FindHandler(m, kStatRaceTime)]->PushReal(t);
        m->time = t;
        m->hasTime = 1;
        UpdateRank(m);
    } else {
        GamePanic("Awards: race time was pushed to me twice: first %.2f, then %.2f!", m->time, t);
    }
}

// The pop-up to draw: counts the head's time down by dt and drops spent ones. While the crash camera is on for
// car it returns none; a head already shown is then dropped in its last quarter second, else held at 2.75 s.
static inline Popup* NextPopup(StatsModule* m, int car, f32 dt) {
    while (m->q.head) {
        Popup* popup = m->q.head;
        if (IsCameraRacerSlotActive(car)) {
            if (popup->shown) {
                if (popup->time < 0.25f) {
                    PopQueue(m);
                    popup->time = -1.0f;
                    popup->used = 0;
                } else {
                    popup->time = 2.75f;
                }
            }
            return 0;
        }
        popup->shown = 1;
        popup->time -= dt;
        if (popup->time < 0.0f) {
            PopQueue(m);
            popup->used = 0;
        } else {
            return popup;
        }
    }
    return 0;
}

// Live-update pop-up draw: the head of the queue slides in from the right for its first quarter second and
// out for its last, showing the stat's label, its value (in the difficulty's value text) and the title.
void DrawLivePopup(int car) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (!m->popupLayout) {
        return;
    }
    if (!m->q.head) {
        return;
    }
    f32 dt = GetWorldFrameTime();
    Popup* popup = NextPopup(m, car, dt);
    if (!popup) {
        return;
    }
    TextElem draw_text;
    GartElem* box = m->popupLayout->FindGart("live_update_box");
    if (!box) {
        return;
    }
    f32 t = popup->time < 0.25f ? popup->time : 3.0f - popup->time;
    f32 out = box->w + (640.0f - (box->pos.x + box->w));
    f32 slide = LerpRange(0.0f, 0.25f, out, 0.0f, t);
    if (box) {
        GartElem draw_box;
        draw_box = *box;
        draw_box.pos.x += slide;
        draw_box.DrawOverlayBox(-1, m->popupArt);
    }
    TextElem* msg = m->popupLayout->Find("live_update_message");
    TextElem* val = m->popupLayout->Find(LiveValueName());
    TextElem* title = m->popupLayout->Find("live_update_title");
    if (msg && val && title) {
        char num[0x14];
        char label[0x40];
        char value[0x10];
        draw_text = *msg;
        draw_text.pos.x += slide;
        StatHandler* h = popup->h;
        h->stat->Format(num, sizeof(num));
        SafeSprintf(label, sizeof(label), "%s", StatsGetLabel(h->stat->GetType()));
        SafeSprintf(value, sizeof(value), "%s", num);
        DrawTextElementf(&draw_text, "%s", label);
        draw_text = *val;
        draw_text.pos.x += slide;
        DrawTextElementf(&draw_text, "%s", value);
        draw_text = *title;
        draw_text.pos.x += slide;
        DrawTextElemDefault(&draw_text);
    }
}

// Sets up the stats module's record animation only outside multiplayer.
void StartRecordAnimation(void) {
    if (IsMultiplayer()) {
        return;
    }
    SetupRecordAnimation(&gStatsModule->results);
}

// Binds the record texts and xforms to a_records.val; returns the animation id.
static inline int BindRecords(RecordsAnimation* r, int diff) {
    ValueBinding bindings[36] = {
        MakeIntCmd("player_score", &r->n),
        CreateCommandWithText("record_score_1", r->rows[0].score.Get()),
        CreateCommandWithText("record_grade_1", r->rows[0].grade.Get()),
        CreateCommandWithText("record_time_1", r->rows[0].time.Get()),
        CreateCommandWithText("record_score_2", r->rows[1].score.Get()),
        CreateCommandWithText("record_grade_2", r->rows[1].grade.Get()),
        CreateCommandWithText("record_time_2", r->rows[1].time.Get()),
        CreateCommandWithText("record_score_3", r->rows[2].score.Get()),
        CreateCommandWithText("record_grade_3", r->rows[2].grade.Get()),
        CreateCommandWithText("record_time_3", r->rows[2].time.Get()),
        CreateCommandWithText("record_score_4", r->rows[3].score.Get()),
        CreateCommandWithText("record_grade_4", r->rows[3].grade.Get()),
        CreateCommandWithText("record_time_4", r->rows[3].time.Get()),
        CreateCommandWithText("record_score_5", r->rows[4].score.Get()),
        CreateCommandWithText("record_grade_5", r->rows[4].grade.Get()),
        CreateCommandWithText("record_time_5", r->rows[4].time.Get()),
        CreateCommandWithText("player_score", r->score.Get()),
        CreateCommandWithText("player_grade", r->grade.Get()),
        CreateCommandWithText("player_time", r->time.Get()),
        CreateCommandWithText("time_record_excite", diff == 0 ? r->recordTime.Get() : ""),
        CreateCommandWithText("time_record_super", diff == 1 ? r->recordTime.Get() : ""),
        CreateCommandWithText("time_record_mirror", diff == 2 ? r->recordTime.Get() : ""),
        CreateCommandWithText("time_record_title", r->recordTitle.Get()),
        CreateCommandWithText("new_time_record_title", r->newRecordTitle.Get()),
        CreateCommandWithText("time_heading", r->timeHeading.Get()),
        CreateCommandWithText("player_name", r->name.Get()),
        MakeVec4Cmd("player_bar", &r->xforms[0]),
        MakeVec4Cmd("player_score", &r->xforms[1]),
        MakeVec4Cmd("player_grade", &r->xforms[2]),
        MakeVec4Cmd("player_time", &r->xforms[3]),
        MakeVec4Cmd("1", &r->xforms[4]),
        MakeVec4Cmd("2", &r->xforms[5]),
        MakeVec4Cmd("3", &r->xforms[6]),
        MakeVec4Cmd("4", &r->xforms[7]),
        MakeVec4Cmd("5", &r->xforms[8]),
        gBindingEnd,
    };
    return r->anim->Add("a_records.val", bindings);
}

// Records animation setup: binds the layout, loads the sounds and resets.
void SetupRecordAnimation(RecordsAnimation* r) {
    r->anim = new ("records_anim") ArtAnimManager(16);
    int diff = GetDifficultyLevel();
    r->animId = BindRecords(r, diff);
    r->moveSfx = CreateSound2D("pr_recordmove.sfx", kSndClassCountdown);
    r->landSfx = CreateSound2D("pr_recordland.sfx", kSndClassCountdown);
    r->failSfx = CreateSound2D("pr_fail.sfx", kSndClassCountdown);
    r->Reset();
}

// Steps and draws the records animation, adding the continue overlay once it is done (state 3); nothing in
// multiplayer. ResultsOverlay's second page draws it through DrawAwards.
void DrawAwardResults(void) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    UpdateRecordAnimation(&m->results, m);
    if (m->results.anim) {
        m->results.anim->Draw((ArtXform*)&m->results.tableXform);
    }
    if (m->results.state == 3) {
        DrawContinueOverlay();
    }
}

// Returns 1 in multiplayer. Otherwise reports whether the results state is 3.
int IsRecordAnimationDone(void) {
    if (IsMultiplayer()) {
        return 1;
    }
    return gStatsModule->results.state == 3;
}

// Outside multiplayer, deletes the records animation's ArtAnimManager and its move, land and fail sounds (made by
// SetupRecordAnimation) and clears the pointers. ClearAwardDisplay calls it.
void ClearAwardDisplayObjects(void) {
    if (IsMultiplayer()) {
        return;
    }
    StatsModule* m = gStatsModule;
    if (m->results.anim) {
        delete m->results.anim;
        m->results.anim = 0;
    }
    if (m->results.moveSfx) {
        delete m->results.moveSfx;
        m->results.moveSfx = 0;
    }
    if (m->results.landSfx) {
        delete m->results.landSfx;
        m->results.landSfx = 0;
    }
    if (m->results.failSfx) {
        delete m->results.failSfx;
        m->results.failSfx = 0;
    }
}

// Checks the car is active before requesting both the finish statistic and the finishing place.
int IsAwardCarActive(int car) { return GetCarInfo(car)->active; }

// Uses player count to gate solo records and award displays and to waive the required grade in multiplayer.
int IsMultiplayer(void) { return GetNumPlayers() > 1; }

// True in multiplayer, or when the first high score's grade (race's event and difficulty) or the race's grade is
// GetNeededGrade() or better (lower). It only moves the cursor: when false, the results and replay menus start on
// Retry (row 1). Passing an event is eventpath.cpp's test of the high-score table.
int HasEarnedRequiredGrade(void) {
    if (IsMultiplayer()) {
        return 1;
    }
    int need = GetNeededGrade();
    HighScore* h =
        StatsGetHighScore(IdentGetCurrentSlot(), GetPhysicsRaceOpts()->event, GetPhysicsRaceOpts()->difficulty, 0);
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
