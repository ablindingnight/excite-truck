// Gate challenge ("zone") mode: ZoneMaster runs it, ZoneHud is its results panel (both file-local). The rules, as
// zoneconf.val, difficulty.val, the events and every shipped zone file set them: the clock starts at 6 s once the truck
// first crosses the lap line. Passing between the next gate's two posts scores 1 and adds 2 s; crossing its line
// outside them costs 4 s, but a miss never takes the clock under 1.25 s. Rings are optional: 1 point each, nothing for
// a miss. 10 scored gates finish a level. Each zone file has 10 levels on level 1's gates (looping round the lap), the
// posts 30, 26, 22, 19, 16, 14, 12, 10, 8 and 6 m apart (times 0.6 on medium and hard; in China's events times 1.2 on
// easy, 0.8 on medium and hard). The run ends at 0 s ("TIMED OUT"; while crashing the clock stays at 0.5 s or more) or
// after level 10; the whole seconds left (the results' "time bonus") are added to the score, which is graded. Timing
// out is no failure in itself. Zone events are only in Challenge (ep_chal.val), where one is passed (and done) once
// its top high-score row is at S (eventpath.cpp); awards.cpp HasEarnedRequiredGrade only decides whether the results
// and replay menus start on Retry. After a respawn the next gate ahead is the target.
// Never happens (the "Unused: (see top)" notes): sudden death, its bar, "TIME MISSED" and the low-time arc
// (gZoneSuddenDeath is only ever 0); the gate time bonus, ratings over 1, streaks and perfect levels (timeBonusStartT
// is forced to -100, so TimeBonusPoints is 0); lives (always 3); the keys s, e, tab and r (no pad key map sends them:
// joy.cpp InitKeyMaps).
// Talks to: amaster, ovlayout, stdoverlay, artanim, gradesched, model, phystask.
#include "game/amaster.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/raceload.h"
#include "game/lightwall.h"
#include "game/placecar.h"
#include "game/layoutart.h"
#include "game/modelinfo.h"
#include "game/mrender.h"
#include "game/replay.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/tunedash.h"
#include "game/stdoverlay.h"
#include "game/ovlayout.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/pathset.h"
#include "game/glow.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/centerline.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/artelem.h"
#include "game/v2.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/racesetup.h"
#include "game/raceprog.h"
#include "game/gamedb.h"
#include "game/nearzero.h"
#include <revolution/MTX/vec.h>
#include <stdlib.h>
#include "game/floatops.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/clamp01.h"
#include "game/round.h"
#include "game/stopsound.h"
#include "game/dashhelper.h"
#include "game/v2ops.h"
#include "game/floor.h"
#include "game/vec3_inl.h"
#include "game/carbody.h"
#include "game/fire.h"
// Interval timer on the race clock: length, start time.
#include "game/timer.h"
#include "game/cartypes.h"
#include "game/artplayer.h"
#include "game/resultscreen.h"
#include "game/raceresultentry.h"
#include "game/ease.h"
#include "game/valuebinding.h"
#include "game/zone.h"
#include "game/techdemo.h"



f32 GetZonePhysicsTime(void);
extern u8 gZoneSuddenDeath;

// Clamps x to [lo, hi]; ZoneMaster::UpdateCars uses it to bound
// the ring-hit index into gRingHitPitches.
static inline int ClampI(int x, int lo, int hi) {
    if (x > lo) {
        lo = x;
    }
    if (lo < hi) {
        hi = lo;
    }
    return hi;
}

// The two end posts of a gate.
struct GateSeg {
    // Post at "center" minus the turned "tan" times the width; Settle puts it on the ground at Reset.
    ZoneVec3 a;     // offset 0x0
    // Post at "center" plus the turned "tan" times the width; CheckGateProximity measures from it.
    ZoneVec3 b;     // offset 0xC

    void Settle(s16* ground_hint);  // Settles both posts onto the ground, half a unit up
};

// One gate or ring: two posts on the ground plane, or (ring set) a ring at height ringY between them.
class Gate : public GateSeg {
public:
    Gate(void);
    void Init(ValueNode* node, f32 width);
    void Scale(f32 factor);
    // Puts both gate posts on the ground, half a unit up; ZoneMaster::DrawEffects and ZoneMaster::Reset call it.
    void Settle(void) { GateSeg::Settle(&h); }
    Gate& operator=(const Gate& gate);
    void ProjectOntoLine(Gate* prev, Gate* next);
    // Midpoint of the gate's two posts; CheckGateProximity, ZoneMaster::DrawRing and ZoneMaster::Reset use it.
    ZoneVec3 Center(void) const { return ZoneVec3(Lerp(a.x, b.x, 0.5f), Lerp(a.y, b.y, 0.5f), Lerp(a.z, b.z, 0.5f)); }

    // Distance of the gate middle along the racing line; Reset sorts each level's gates by it.
    f32 t;      // offset 0x18
    // Ground hint for settling the posts.
    s16 h;      // offset 0x1C
    // Set when the "Zone" node has "ring_y" (39 gates on four shipped tracks): a ring, not posts.
    u8 ring;    // offset 0x1E
    // Ring centre height, "ring_y"; set only for a ring.
    f32 ringY;  // offset 0x20
};

namespace {

struct ZoneLevel {
    ~ZoneLevel(void);
    void Build(ZoneLevel* prev, ValueNode* child);
    void ReadScore(ValueNode* node, int lvl);

    // Gates in the level: level 1's "Zone" children; later levels copy level 1's count.
    s32 n;         // offset 0x0
    // The level's gates; later levels are level 1's resized by their first "Zone" "tan".
    Gate* gates;   // offset 0x4
    // Seconds a scored gate adds to the clock, times lifeBoostFactor (1): 2.0; ScoreGate's AddTime does nothing.
    f32 timeScale;  // offset 0x8
    // Score multiplier: scoring_level<n> "m", 1 in every shipped zone file.
    s32 mult;      // offset 0xC
    // Gate score: scoring_level<n> "flag" (1 in every race track's zone file) times score_scale (1.0).
    s32 score;     // offset 0x10
};

}  // namespace

struct ZoneLevels {
    ZoneLevels(ValueTable* table);
    // Deletes the zone level array and clears its pointer.
    ~ZoneLevels(void) {
        delete[] levels;
        levels = 0;
    }

    // "ZoneLevel" children of the zones table: 10 in every shipped zone file.
    s32 n;              // offset 0x0
    // The levels in table order; the first holds the gates the others copy.
    ZoneLevel* levels;  // offset 0x4
};

struct Tune {
    // Never read: "wide_open_speed_f", 0.9 in zoneconf.val (default 0.95).
    f32 wideOpenSpeedF;      // offset 0x0
    // Scored gates that finish a level: "levelup_gates", 10.
    s32 levelupGates;        // offset 0x4
    // Unused: (see top) timeLeft below which DrawMissed draws its low-time arc, 0.4.
    f32 lowTimeWarnT;        // offset 0x8
    // OnGate starts the combo milestone timer each time the combo is a multiple of this: 25.
    s32 awesomeComboX;       // offset 0xC
    // Never read: "wide_open_increase_t", 5.
    f32 wideOpenIncreaseT;   // offset 0x10
    // 10: level 9 (LEVEL 10) draws the last gate bar; level stops at 9 (NextLevel), so this test never ends a run.
    s32 highestLevel;        // offset 0x14
    // The clock at the start of a run: "big_life_timer", 6 in zoneconf.val (default 40).
    f32 bigLifeTimer;        // offset 0x18
    // The gate time bonus, 1: never paid (see top), but MaxBonus rounds it to 1, which TimeBonusPoints (0) never is.
    f32 timeBonus;           // offset 0x1C
    // Unused: (see top) the gate time bonus's fade length, 3.0.
    f32 timeBonusLen;        // offset 0x20
    // Always -100: LoadZoneTuneParams overwrites the loaded 0.0, so no gate earns a time bonus.
    f32 timeBonusStartT;     // offset 0x24
    // Times timeScale is the clock time each gate adds: 1, so 2 seconds.
    f32 lifeBoostFactor;     // offset 0x28
    // Unused: (see top) perfect-level points, base_perfect_score (1) times score_scale and level + 1.
    s32 basePerfectScore;    // offset 0x2C
    // Never read: "secondary_timer_len", 3 in zoneconf.val (default 5).
    f32 secondaryTimerLen;   // offset 0x30
    // Clock seconds a missed gate costs: zone_gate_penalty, 4.0; a miss never takes the clock under 1.25.
    f32 gatePenalty;         // offset 0x34
    // Bonus each ring hit queues, 1 (zoneconf.val has none); expired entries add into expired_bonus.
    f32 ringTimeBonus;       // offset 0x38

    // Fades the time bonus to zero. The loaded start of -100 puts normal gate times beyond the bonus window.
    f32 BonusAt(f32 t) const {
        return LerpRange(0.0f, timeBonusLen, timeBonus, 0.0f, t - timeBonusStartT);
    }
};

extern Tune gZoneTuning;
struct Stats {
    // The level's mult (1 in shipped data), copied at each scored gate.
    s32 mult;     // offset 0x0
    // Always 1: a factor of the gate points.
    s32 one;      // offset 0x4
    // Always 1: a second factor of the gate points.
    s32 one2;     // offset 0x8
    // The car's rating copied at the gate (always 1: no time bonus is paid); indexes hits.
    s32 rating;   // offset 0xC
    // Unused: (see top) perfect-level points at the gate; always 0.
    s32 perfect;  // offset 0x10
    // The level's score (1 in every zone file a shipped event loads), copied at each scored gate.
    s32 score;    // offset 0x14
    // Unused: (see top) TimeBonusPoints at the gate, always 0 (DrawGateBonus's bonus branch).
    s32 bonus;    // offset 0x18
};




// A car's gate-run state in the zone mode (0x12C). Was named CarState here, the name of
// carstate.cpp's 0x2B4 physics state.
struct ZoneCar {
    static const f32 kGateTimeBonus;  // Unused: (see top) 5.0, seconds in a full sudden-death time bar
    ZoneCar(void);
    // Returns 1 when the timer is inactive. While active, ramps from 0 to 1 over the second half of gate time progress.
    f32 BonusScale(void) {
        if (gate_time_scale_timer.Active()) {
            return LerpRange(0.5f, 1.0f, 0.0f, 1.0f, gate_time_scale_timer.Progress());
        }
        return 1.0f;
    }
    // For a positive combo, saves the count and end time before clearing the combo.
    void EndCombo(void) {
        if (combo > 0) {
            lastCombo = combo;
            comboEndT = GetZonePhysicsTime();
            combo = 0;
        }
    }
    // Starts the end timer only for a positive streak, then clears the streak unconditionally.
    void EndStreak(void) {
        if (streak > 0) {
            streak_end_timer.Start();
        }
        streak = 0;
    }
    // In sudden death, a drop to near zero ends the combo and streak and returns 0.
    // Outside sudden death, UpdateCars clears the bar itself when the clock expires.
    int AddTime(f32 dt) {
        int r = 1;
        if (gZoneSuddenDeath) {
            f32 old = timeLeft;
            timeLeft = Clamp(old + dt / kGateTimeBonus, 0.0f, 1.0f);
            if (old < timeLeft) {
                gainT = timeLeft - old;
            } else if (NearZero(timeLeft) && !(FAbs(old) <= FLT_EPSILON)) {
                EndCombo();
                EndStreak();
                time_missed_timer.Start();
                if (!gZoneSuddenDeath) {
                    refill = 1;
                }
                r = 0;
            }
        }
        return r;
    }
    // ZoneMaster::Reset clears the gate and combo counts for each car and
    // starts it with three lives and the configured time on its clock.
    void Reset(void) {
        memset(hits, 0, sizeof(hits));
        tC0.start = -999.0f;
        rating = 1;
        i4 = 1;
        f8 = 0.0f;
        i1C = 0;
        refill = 0;
        bonus = 0;
        bonusT = -999.9f;
        for (int n = 0; n < 10; n++) {
            i20[n] = 4;
        }
        miss_timer.start = -999.0f;
        time_missed_timer.start = -999.0f;
        gate_hit_timer.start = -999.0f;
        combo_milestone_timer.start = -999.0f;
        bonus_timer.start = -999.0f;
        gate_time_scale_timer.start = -999.0f;
        score_star_timer.start = -999.0f;
        gainT = 0.0f;
        total = -1;
        i8C = -1;
        timeLeft = 1.0f;
        combo = 0;
        maxCombo = 0;
        gates = 0;
        gate = 0;
        comboEndT = -999.9f;
        streak = 0;
        perfectLevels = 0;
        clock = gZoneTuning.bigLifeTimer;
        b92 = 0;
        b91 = 0;
        b90 = 0;
        done = 0;
        score = 0;
        ringBonus = 0;
        timeBonus = 0;
        lives = 3;
        doneT = -999.9f;
    }
    // Clears the gate count, current gate pointer and streak before the level change assigns the next gate.
    void ResetGates(void) {
        gates = 0;
        gate = 0;
        streak = 0;
    }
    // Counts the gate and combo before scoring. A pending refill adds
    // time once, and each combo milestone starts the milestone timer.
    void OnGate(void) {
        combo++;
        gates++;
        maxCombo = MaxI(maxCombo, combo);
        if (refill) {
            refill = 0;
            AddTime(kGateTimeBonus);
        }
        if (combo % gZoneTuning.awesomeComboX == 0) {
            combo_milestone_timer.Start();
        }
    }
    // Starts the miss timer and ends the combo and streak. Outside sudden death
    // the call to AddTime leaves the time bar unchanged.
    void Miss(void) {
        miss_timer.Start();
        EndCombo();
        EndStreak();
        if (!gZoneSuddenDeath) {
            AddTime(kGateTimeBonus);
        }
    }
    // Sets the car's gate width to the difference between the first two model box coordinates.
    void SetWidth(CarBody* truck) {
        const ModelInfo* model = GetModelInfo(truck->model);
        gateWidth = model->box[1] - model->box[0];
    }

    // 1 to 3 by gate time bonus; always 1 (see top).
    s32 rating;  // offset 0x0
    // Set to 1 by Reset; never read.
    s32 i4;      // offset 0x4
    // Set to 0 by Reset; never read.
    f32 f8;      // offset 0x8
    // Gates by rating: [0] misses, [1] scored ones (all rate 1); ZoneHud shows the sum of [1] to [3].
    s32 hits[4];  // offset 0xC
    // Set to 0 by Reset; never read.
    s32 i1C;      // offset 0x1C
    // Each set to 4 by Reset; never read.
    s32 i20[10];  // offset 0x20
    // The last scored gate's breakdown (ScoreGate); copied to prev at a level change.
    Stats stats;  // offset 0x48
    // stats as of the last level change; DrawLevel draws prev.perfect stars (always 0).
    Stats prev;   // offset 0x64
    // Points of the last scored gate, mult * score + bonus + perfect: 1; DrawScore's count-up needs over 50.
    s32 bonus;   // offset 0x80
    // Zone time of the last scored gate; -999.9 until the first gate check sets it to now.
    f32 bonusT;  // offset 0x84
    // The final score, set by SetTotal; -1 until then. ZoneHud::Update reads it.
    s32 total;   // offset 0x88
    // Set to -1 by Reset; never read.
    s32 i8C;     // offset 0x8C
    // Set to 0 by Reset; never read.
    u8 b90;      // offset 0x90
    // Set to 0 by Reset; never read.
    u8 b91;      // offset 0x91
    // Set to 0 by Reset; never read.
    u8 b92;      // offset 0x92
    // The time bar, 0 to 1; without sudden death AddTime leaves it, so it is 1 until the clock reaches 0.
    f32 timeLeft;  // offset 0x94
    // 1 s from each scored gate; DrawScore counts the score up over it when bonus is over 50 (never).
    Timer bonus_timer;  // offset 0x98
    // 1.25 s from each missed gate; DrawMissedFlag draws the missed text while it runs.
    Timer miss_timer;  // offset 0xA0
    // Unused: (see top) 1.25 s of "TIME MISSED", started only by AddTime in sudden death.
    Timer time_missed_timer;  // offset 0xA8
    // 1.25 s from each scored gate; never read.
    Timer gate_hit_timer;  // offset 0xB0
    // 1.65 s from each 25th gate of a combo; never read.
    Timer combo_milestone_timer;  // offset 0xB8
    // 1 s; Reset sets its start to -999 and nothing starts or reads it.
    Timer tC0;  // offset 0xC0
    // 0.5 s from each scored gate; BonusScale sets the gate star to size 0, then regrows it over the second half.
    Timer gate_time_scale_timer;  // offset 0xC8
    // Unused: (see top) 0.5 s when a positive streak ends; never read.
    Timer streak_end_timer;  // offset 0xD0
    // 0.5 s from each scored gate; DrawGateBonus flies a fading gate star into score_star_art in the first half.
    Timer score_star_timer;  // offset 0xD8
    // Longest combo this run; never read.
    s32 maxCombo;   // offset 0xE0
    // Gates scored in a row; a miss ends it (EndCombo keeps lastCombo and comboEndT).
    s32 combo;      // offset 0xE4
    // Gates scored this level; at levelupGates (10) ResetGates clears it and the level goes up or the run ends.
    s32 gates;      // offset 0xE8
    // Unused: (see top) bar gain of the last sudden-death AddTime; never read.
    f32 gainT;      // offset 0xEC
    // Zone time the last combo ended; never read.
    f32 comboEndT;  // offset 0xF0
    // Combo count EndCombo saves when a positive combo ends (miss or respawn); never read.
    s32 lastCombo;  // offset 0xF4
    // Always 0: AddTime sets it only in its sudden-death branch under !gZoneSuddenDeath, so no refill ever runs.
    u8 refill;      // offset 0xF8
    // Unused: (see top) perfect levels (all levelupGates gates in one streak) this run; never read.
    s32 perfectLevels;  // offset 0xFC
    // Unused: (see top) gates in a row each paid the full time bonus; always 0.
    s32 streak;     // offset 0x100
    // The gate to cross next: FirstGate sets it once the car's lap is over 0; 0 after Reset and a respawn.
    Gate* gate;  // offset 0x104
    // Seconds left: 6 (big_life_timer), +2 a scored gate, -4 a miss (not under 1.25), min 0.5 in a crash; 0 times out.
    f32 clock;   // offset 0x108
    // Points: 1 a ring, bonus (1) a scored gate, + timeBonus at the end; graded, copied to total and the results.
    s32 score;   // offset 0x10C
    // Rings passed this run (one point each); the results show it as ring_bonus.
    s32 ringBonus;  // offset 0x110
    // Floor(clock) when the run ends, added to score; 0 before. The results count it up; DrawScore takes it off.
    s32 timeBonus;   // offset 0x114
    // 1 for a player car (kCarPlayer). Only human cars run gates, count for IsDone and draw the effects.
    bool human;  // offset 0x118
    // 1 once the run ends; UpdateCars then skips the car, and IsCarActive says 0 (perfect_level_timer never runs).
    s32 done;    // offset 0x11C
    // Zone time the run ended; -999.9 from Reset; never read.
    f32 doneT;   // offset 0x120
    // Unused: (see top) lives, always 3, so the end test's lives < 0 never fires.
    s32 lives;   // offset 0x124
    // Truck width, model box max x minus min x (SetWidth at the first gate); half of it extends the gate's nearer end.
    f32 gateWidth;  // offset 0x128
};


struct GateHit {
    // A gate near the camera that DrawEffects found ("hit" means near, not touched by the truck); MarkHitGates sets
    // fire at its posts (not rings), DrawHits draws it.
    Gate* gate;
    // Camera distance of the gate (sqrt of CheckGateProximity's d2); set, never read.
    f32 dist;
};

struct ArtXform;  // artanim.cpp

// Writes three lowercase z characters followed by a null terminator.
static inline void InitText(char* text) {
    memset(text, 'z', 3);
    text[3] = 0;
}

// Results panel state owned by the master (0x134 in ZoneMaster).
namespace {
struct ZoneHud : public ResultsScreen {
    void Open(void);
    // ZoneMaster starts its HUD with no layout or sounds and initializes the
    // text for the score, bonuses and results.
    ZoneHud(void) {
        layout = 0;
        timeBonusSound = 0;
        noTimeBonusSound = 0;
        resultSound = 0;
        transitionSound = 0;
        levelupSound = 0;
        timeoutSound = 0;
        InitText(score);
        InitText(bonus);
        InitText(bonusTitle);
        InitText(ringBonusText);
        InitText(finalScoreText);
        InitText(grade);
        InitText(noBonusText);
        InitText(timeLeft);
        InitText(challengeComplete1);
        InitText(challengeComplete2);
        InitText(failText);
    }
    // Clears the HUD (Clear) as its ZoneMaster is destroyed.
    ~ZoneHud(void) { Clear(); }
    // Deletes and clears the gate-challenge ArtAnimManager layout and all six
    // result sound handles for ~ZoneHud and ZoneMaster::UnloadOverlays.
    void Clear(void) {
        if (layout) {
            delete layout;
            layout = 0;
        }
        if (timeBonusSound) {
            delete timeBonusSound;
            timeBonusSound = 0;
        }
        if (noTimeBonusSound) {
            delete noTimeBonusSound;
            noTimeBonusSound = 0;
        }
        if (resultSound) {
            delete resultSound;
            resultSound = 0;
        }
        if (transitionSound) {
            delete transitionSound;
            transitionSound = 0;
        }
        if (levelupSound) {
            delete levelupSound;
            levelupSound = 0;
        }
        if (timeoutSound) {
            delete timeoutSound;
            timeoutSound = 0;
        }
    }
    // Sets start and clears loop and stop for any non-null sound, even one already playing.
    static void Play(GameSound* it) {
        if (it) {
            it->start = 1;
            it->loop = 0;
            it->stop = 0;
        }
    }
    // Sets start and clears loop and stop only for a non-null sound that is not playing.
    static void Show(GameSound* it) {
        if (it && !it->playing) {
            it->start = 1;
            it->loop = 0;
            it->stop = 0;
        }
    }
    int Update(ZoneCar* zone_car);
    // Copies both localized challenge completion lines into the HUD and clears the failure text.
    void SetComplete(void) {
        SafeStrCopy(challengeComplete1, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"), 0x14);
        SafeStrCopy(challengeComplete2, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"), 0x14);
        SafeStrCopy(failText, "", 0x14);
    }
    // Sets the localized timeout message and clears both challenge completion lines.
    void SetTimedOut(void) {
        SafeStrCopy(failText, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
        SafeStrCopy(challengeComplete1, "", 0x14);
        SafeStrCopy(challengeComplete2, "", 0x14);
    }
    // ZoneMaster and ZoneHud both reset the display here. The result flags
    // clear, the layout stops if present and the HUD sounds stop.
    void ResetState(void) {
        state = 0;
        start = -1.0f;
        accept_skip = 1;
        continue_pressed = 0;
        noBonus = 0;
        show_time_left = 0;
        show_time_bonus = 0;
        show_grade = 0;
        show_final_score = 0;
        if (layout) {
            layout->StopAll();
        }
        StopSound(timeBonusSound);
        StopSound(noTimeBonusSound);
        StopSound(resultSound);
        resultSoundPlayed = 0;
        StopSound(transitionSound);
        StopSound(levelupSound);
        StopSound(timeoutSound);
    }
    void Reset(void);
    void Init(void);

    // A reader: HandleKey re-reads the state through it after testing it directly.
    int State(void) const { return state; }

    // pr_gatechal1.sfx: played as the results start when the end time bonus is over 0; the X skip stops it.
    GameSound* timeBonusSound;    // offset 0x14
    // pr_gatechal1_nobonus.sfx: played as the results start when the end time bonus is 0; the X skip stops it.
    GameSound* noTimeBonusSound;  // offset 0x18
    // pr_gatechal2.sfx: played once when show_time_bonus reaches 2 (a_zone_finish 4.9 s, the tally's end).
    GameSound* resultSound;       // offset 0x1C
    // 1 once resultSound has played this showing; ResetState clears it.
    u8 resultSoundPlayed;         // offset 0x20
    u8 pad21[0x3];
    // pr_transition.sfx: played when the player continues from the grade (state 2 to 3).
    GameSound* transitionSound;  // offset 0x24
    // levelup.sfx: started (if not playing) as the results start when the run did not time out.
    GameSound* levelupSound;     // offset 0x28
    // timeout.sfx: started (if not playing) as the results start when the run timed out (failText set).
    GameSound* timeoutSound;     // offset 0x2C
    // "gate_count" text: gates scored, the sum of hits[1] to [3] ("zzz" until the first Update).
    char score[0x14];        // offset 0x30
    // "time_bonus" text: the time bonus counted up from 0 over 1 s after show_time_bonus starts ("50" sample).
    char bonus[0x14];        // offset 0x44
    // "time_bonus_title_caps" text: ResultsOverlay:TIME_BONUS_CAPS; empty once the X skip sets noBonus.
    char bonusTitle[0x14];   // offset 0x58
    // "ring_bonus" text: ringBonus, the rings passed.
    char ringBonusText[0x14];   // offset 0x6C
    // "final_score" text: total, the car's final score (-1 until SetTotal), by FormatIntegerBuffer ("150" sample).
    char finalScoreText[0x14];  // offset 0x80
    // "grade" text, 9 characters at most: the grade name for total, or "-" when FindGradeForScore gives -1.
    char grade[0xA];         // offset 0x94
    // "final_score_no_time_bonus" text: total minus the end time bonus ("100" sample).
    char noBonusText[0x14];  // offset 0x9E
    // "time_left" text: end clock seconds not yet counted (time_bonus minus shown); empty once the X skip sets noBonus.
    char timeLeft[0x14];     // offset 0xB2
    // "challenge_complete_1" text: ResultsOverlay:CHALLENGE_COMPLETE_1 when the run ends in time, else empty.
    char challengeComplete1[0x14]; // offset 0xC6
    // "challenge_complete_2" text: ResultsOverlay:CHALLENGE_COMPLETE_2 when the run ends in time, else empty.
    char challengeComplete2[0x14]; // offset 0xDA
    // "out_of_time_message" text: ResultsOverlay:TIMED_OUT on a time-out, else empty; picks timeout.sfx.
    char failText[0x14];     // offset 0xEE
    u8 pad102[0x104 - 0x102];
    // "difficulty_level": GetDifficultyLevel() + 1 (1 easy to 3 hard), the group of pr_scorebar.mod drawn.
    s32 level;   // offset 0x104
    // a_zone_finish.val handle: Update starts it, pauses at the grade until continue, then at final_score.
    s32 animId;  // offset 0x108
    // Signal of the "#time_left" path: 1 from a_zone_finish 3.0 s; then Update clears accept_skip.
    s32 show_time_left;    // offset 0x10C
    // Signal of the "#time_bonus" path: 1 from 3.9 s starts the count-up, 2 from 4.9 s plays resultSound.
    s32 show_time_bonus;    // offset 0x110
    // Signal of the "#grade" path: 1 from a_zone_finish 7.2 s; Update then pauses there until continue.
    s32 show_grade;    // offset 0x114
    // Signal of the "#final_score" path: 1 from 7.5 s; Update then pauses the animation for good (state 4).
    s32 show_final_score;    // offset 0x118
};
}

// Ring of recent events (0xC bytes each).
struct EventRing {
    // Starts an empty ring on the eight internal slots with head and tail both at zero.
    EventRing(void) {
        tail = 0;
        cap = 8;
        data = storage;
        head = 0;
    }
    // Sets data to 0; the slots are the ring's own storage, so nothing is freed.
    ~EventRing(void) { data = 0; }
    struct Entry {
        // 1 once the entry is 1 s old; ZoneMaster::UpdateCars drops expired entries from the head.
        int Expired(f32 now) { return now - time >= 1.0f; }
        // The entry's age as a fraction of life; ZoneMaster::DrawTimer flies the ring star by it (life 1).
        f32 Age(f32 now, f32 life) { return (now - time) / life; }
        // Zone time the ring was passed; the entry expires 1 s later, and DrawTimer flies its star by the age.
        f32 time;   // offset 0x0
        // ringTimeBonus (1) at the push; added to expired_bonus when the entry expires.
        f32 bonus;  // offset 0x4
        // The ring gate passed; DrawHits draws its ring (mask 4) while the entry lasts.
        Gate* gate;  // offset 0x8
    };
    // Entries in the ring; Get and ZoneMaster::UpdateCars (the ring-hit pitch) use it.
    int Count(void) const { return (cap + (tail - head)) % cap; }
    // For a nonnegative index, returns the entry relative to the head with wraparound, or null at or beyond Count().
    Entry* Get(int i) const {
        if (i >= Count()) {
            return 0;
        }
        return &data[(head + i + cap) % cap];
    }
    // Returns the tail slot and drops the oldest event if necessary to keep at most seven.
    Entry* Push(void) {
        Entry* entry = &data[tail];
        tail = (tail + 1) % cap;
        if (tail == head) {
            head = (head + 1) % cap;
        }
        return entry;
    }
    // Returns the head entry and advances with wraparound. An empty ring returns null without advancing.
    Entry* Pop(void) {
        Entry* entry = Get(0);
        if (entry) {
            head = (head + 1) % cap;
        }
        return entry;
    }
    // The slots: storage (constructor), 0 in the destructor.
    Entry* data;  // offset 0x0
    // Slot count, 8; one stays empty, so Push keeps at most 7 entries by dropping the oldest.
    s32 cap;      // offset 0x4
    // Slot Push fills next; ZoneMaster::Reset zeroes it.
    s32 tail;     // offset 0x8
    // Oldest entry's slot; Pop and a Push into a full ring advance it, ZoneMaster::Reset zeroes it.
    s32 head;     // offset 0xC
    // The 8 slots data points at.
    Entry storage[8];
};

// Owned list of HUD layouts.
struct LayoutList : FixedSimpleArray<ILayout*, 16> {
    // Deletes each layout in list order without clearing the stored pointers or count.
    void DeleteAll(void) {
        for (int i = 0; i < count; i++) {
            delete data[i];
        }
    }
};

template <typename T>
struct Wrap {
    // The wrapped value; the only Wrap is ZoneMaster::events (an EventRing, used as events.a).
    T a;
};


Gate* FindGateBefore(ZoneLevel* level_data, f32 path_distance);
u32 GetZoneLevelColor(u32 i);

// Ideal-path walker from the track map unit.
struct IdealLineRes;

// Whether the truck has damage; ZoneMaster::UpdateCars holds the clock at 0.5 s or more while it does.
static inline int IsCrashing(CarBody* truck) { return !NearZero(truck->damage); }

namespace {
class ZoneMaster : public GameMode {
public:
    static const f32 kArcFullSegments;  // 100: segments of the full low-time arc
    void MarkHitGates(FixedSimpleArray<GateHit, 8>& hits);
    void SetHumanRating(int car);
public:
    ZoneMaster(const RaceSetup* race);
    virtual ~ZoneMaster(void);
    virtual int IsCarActive(int car) const;
    virtual int IsDone(void) const;
    virtual void DrawEffects(void);
    virtual void DrawOverlay(int view) const;
    virtual int DrawClosure(int view) const;
    virtual int CanContinue(void) const;
    virtual void Update(void);
    virtual void Reset(void);
    virtual void DrawReplayOverlay(int view);
    virtual void FillResults(RaceStandings* results);
    virtual void LockResults(void);
    virtual void UnlockResults(void);
    virtual int GetOverlayFlags(int p);
    virtual CSubTaskMgr* CreateDeityTaskMgr(void);
    virtual int GetStartPosition(Respawn* respawn, int idx, int c);
    virtual void RespawnCar(int car);
    virtual void RespawnCarNearPlace(int car, int b);
    virtual int HandleKey(int p, int key);
    virtual int DrawIntro(int view);
    virtual f32 GetIntroTime(void);
    virtual int HasClosure(void);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);

    // Advances to the next gate in the current level, wrapping from
    // the last gate back to the first.
    Gate* NextGate(Gate* gate) const {
        Gate* first = CurLevel()->gates;
        if (gate == CurLevel()->gates + CurLevel()->n - 1) {
            gate = first;
        } else {
            gate++;
        }
        return gate;
    }
    void DrawGateBar(const ValVec3& from, const ValVec3& to, f32 t);
    void DrawNextGate(void);
    void DrawBonus(int p, ZoneCar* zone_car) const;
    void DrawLevel(int p, ZoneCar* zone_car) const;
    void DrawMissed(int p, ZoneCar* zone_car) const;
    void DrawGateStar(int p, ZoneCar* zone_car) const;
    void DrawHud(int view) const;
    void DrawNothing(int p, ZoneCar* c) const;
    void DrawTimer(int p, ZoneCar* zone_car) const;
    void DrawScore(int view, ZoneCar* zone_car) const;
    void DrawMissedFlag(int p, ZoneCar* zone_car) const;
    void DrawGateBonus(int p, ZoneCar* zone_car) const;
    void DrawRing(const Gate* gate, int c) const;
    // Zone car i; DrawNextGate, UpdateCars and DrawIntro use it.
    ZoneCar* GetCar(int i) { return &cars[i]; }
    void UpdateCars(void);
    // Always 0; UpdateCars tests it before giving a car on lap 1 or later its first gate.
    int Paused(f32 now) { return 0; }
    // The current level, levels[level]; 10 uses in zone.cpp, from gate lookups to scoring.
    ZoneLevel* CurLevel(void) const { return &levels->levels[level]; }
    // Returns the first current-level gate beyond the car's ideal path travel, wrapping to the first if none is ahead.
    Gate* FirstGate(int car) const {
        CarBody* truck = GetRaceCarRec(car);
        f32 path_distance = truck->src->Ideal()->travel;
        return NextGate(FindGateBefore(CurLevel(), path_distance));
    }
    // Advances the level, starts its timer and changes its color.
    // At the last level it returns zero so the gate check marks a finish.
    int NextLevel(void) {
        int r = 0;
        if (level < levels->n - 1) {
            level++;
            level_timer.Start();
            level_color = GetZoneLevelColor(level);
            r = 1;
        }
        return r;
    }
    // Returns the rounded product of the time bonus setting, the level score and its multiplier.
    int MaxBonus(int lvl) const {
        f32 bonus = gZoneTuning.timeBonus * levels->levels[lvl].score;
        return Round(bonus * levels->levels[lvl].mult);
    }
    // Returns the rounded bonus while BonusAt is positive. The shipped start of -100 leaves no bonus at the gate.
    int TimeBonusPoints(ZoneCar* zone_car) {
        if (gZoneTuning.BonusAt(GetZonePhysicsTime() - zone_car->bonusT) > 0.0f) {
            return Round(gZoneTuning.timeBonus);
        }
        return 0;
    }
    // Scores a passed gate (only caller ZoneMaster::UpdateCars, which then adds 2 s to the clock): adds the level's
    // gate points (1 on every race track) to the score, fills stats, counts hits[1] and starts the gate star and score
    // timers. The time-bonus rating (always 1), streak points (always 0) and AddTime (no sudden death) change nothing.
    void ScoreGate(ZoneCar* zone_car) {
        int bonus_points;
        int max_bonus;
        int bonus;
        zone_car->gate_hit_timer.Start();
        bonus_points = TimeBonusPoints(zone_car);
        max_bonus = MaxBonus(level);
        if (bonus_points == max_bonus) {
            zone_car->rating = 3;
        } else if (bonus_points > 0) {
            zone_car->rating = 2;
        } else {
            zone_car->rating = 1;
        }
        zone_car->stats.score = CurLevel()->score;
        zone_car->stats.mult = CurLevel()->mult;
        zone_car->stats.one = 1;
        if (zone_car->streak == gZoneTuning.levelupGates) {
            zone_car->stats.perfect = (level + 1) * gZoneTuning.basePerfectScore;
        } else {
            zone_car->stats.perfect = 0;
        }
        zone_car->stats.one2 = 1;
        zone_car->stats.rating = zone_car->rating;
        bonus = TimeBonusPoints(zone_car);
        zone_car->stats.bonus = bonus;
        zone_car->bonus = zone_car->stats.mult * zone_car->stats.one * (zone_car->stats.score * zone_car->stats.one2) +
                          (bonus + zone_car->stats.perfect);
        zone_car->bonusT = GetZonePhysicsTime();
        zone_car->score_star_timer.Start();
        zone_car->gate_time_scale_timer.Start();
        zone_car->score += zone_car->bonus;
        zone_car->bonus_timer.Start();
        zone_car->AddTime(CurLevel()->timeScale);
        zone_car->hits[zone_car->stats.rating]++;
    }
    // Copies the car's score into its total; ZoneMaster::UpdateCars calls it.
    void SetTotal(int car) { cars[car].total = cars[car].score; }
    void DrawHits(const FixedSimpleArray<GateHit, 8>* hits);

    // Unused: (see top) flipped 0/1 by HandleKey's tab key (9); never read.
    s32 tabToggle;                                         // offset 0x4
    // mainLyt, closureLyt and resultLyt; ~ZoneMaster deletes them.
    LayoutList layouts;  // offset 0x8
    void SaveLayouts(void);
    void ToggleLayoutEdit(void);
    // zlmain.val, the HUD layout: clock, bonus pie, stars, level and missed texts and the pre-race intro.
    ILayout* mainLyt;     // offset 0x54
    // zlclosure.val: loaded and kept in layouts; nothing draws it or looks anything up in it.
    ILayout* closureLyt;  // offset 0x58
    // zlresult.val: loaded and kept in layouts; nothing draws it or looks anything up in it.
    ILayout* resultLyt;   // offset 0x5C
    // TriggerMaster made for every zone event (no shipped event sets use_triggers, default 1); ~ZoneMaster deletes it.
    TriggerMaster* triggers;  // offset 0x60
    // Levels from the event's zonefile .va0 (default "zones"), 10 in every shipped one; a missing file is a GamePanic.
    ZoneLevels* levels;  // offset 0x64
    // Current level, 0 to 9 (LEVEL 1 to 10): NextLevel steps it; at 9 it returns 0, so that level's 10th gate
    // completes the run. highest_level 10 is never reached.
    s32 level;           // offset 0x68
    // 0.8 s from each level-up; DrawLevel shows "LEVEL n" over it, shrinking and fading in its last 40%.
    Timer level_timer;  // offset 0x6C
    // Unused: (see top) 0.8 s from a perfect level.
    Timer perfect_level_timer;  // offset 0x74
    // 1 s from a scored gate (a new one adds to time_gain instead); DrawTimer moves the "+N" text over it.
    Timer time_gain_timer;  // offset 0x7C
    // 1 s from a missed gate (a new one adds to time_penalty instead); DrawTimer moves the "-N" text over it.
    Timer time_penalty_timer;  // offset 0x84
    // 2 s, restarted each frame the ring has entries and expired_bonus is over 0; expired_bonus clears after it.
    Timer expired_bonus_timer;  // offset 0x8C
    // Sum of the bonus (1) of expired ring entries; cleared 2 s after the ring empties. Nothing shows it.
    f32 expired_bonus;  // offset 0x94
    // Seconds the "+N" text shows: 2.0 a scored gate, summed while time_gain_timer runs.
    f32 time_gain;  // offset 0x98
    // Seconds the "-N" text shows: 4.0 a miss, summed while time_penalty_timer runs, even when the clock lost less.
    f32 time_penalty;  // offset 0x9C
    // zonetex sudden-death bar, zonetex2 gate bar, zonelowt low-time arc, betatex2 stars, zonetex5 bonus pie; the
    // first, third and fifth never show (see top).
    s32 tex[5];      // offset 0xA0
    // unitring.mod; DrawRing draws it at a ring gate, scaled by post distance / 20.
    s32 ringModel;   // offset 0xB4
    // One ZoneCar per race car (nCars), new in the constructor.
    ZoneCar* cars;  // offset 0xB8
    // race->cars.count, the length of cars.
    s32 nCars;       // offset 0xBC
    // Rings passed in the last 1 s (7 at most); their count picks the ringhit pitch, and each flies a star.
    Wrap<EventRing> events;  // offset 0xC0
    // Player cars; IsDone waits for this many to be inactive. FillResults gives it as player_count.
    s32 nHumans;     // offset 0x130
    // The results panel (a_zone_finish.val): Update runs it for player 0's car once results_delay is 0.
    ZoneHud hud;     // offset 0x134
    // 1.5 s from Reset; counts down once IsDone, and at 0 the results panel updates and draws.
    f32 results_delay;         // offset 0x250
    // chal_prerace.sfx: played once when the green flag is under 6.75 s away, unless the replay screen is up.
    GameSound* prerace;   // offset 0x254
    // 1 once the green flag is under 6.75 s away, even if prerace did not play; Reset clears it.
    u8 prerace_started;          // offset 0x258
    u8 pad259[0x268 - 0x259];
    // The effects_volume option (GetOrSetOptionFloat stores 1.0 when it is missing); never read.
    f32 volume;      // offset 0x268
    // Set by LockResults, cleared by UnlockResults (LockRaceResults / UnlockRaceResults); never read.
    u8 results_locked;         // offset 0x26C
    // fcount.sfx: played at each scored gate that does not end the level.
    GameSound* fcount;   // offset 0x270
    // ringhit.sfx: played at each ring passed, pitch gRingHitPitches[rings in events - 1, up to 4] (0.7932 to 1).
    GameSound* ringhit;  // offset 0x274
    // levelup.sfx: played at each level's 10th scored gate (levelupGates), the last level too; hud has its own handle.
    GameSound* levelup;  // offset 0x278
    // missflag.sfx: played at each missed gate; AddTime's 0 return (sudden death only) never plays it.
    GameSound* missflag;  // offset 0x27C
    // Light wall (zonelite.tex, zoneglow.tex); DrawHits draws each run of plain gate posts with it in level_color.
    Glow glow;       // offset 0x280
    // Gate wall colour, GetZoneLevelColor(level): 6 cycling (0xFF00FF00 first); -1 until Reset.
    s32 level_color;        // offset 0x288
    // The level-up gate DrawNextGate draws the bar over, kept once it came within 200 of the camera.
    Gate* nextGate;  // offset 0x28C
    // Zone time nextGate was first shown; DrawNextGate fades the bar in by the time since.
    f32 nextT;       // offset 0x290
    // Set by X while the results can continue, cleared by Reset; never read.
    u8 debugContinue;  // offset 0x294
    u8 pad295[0x298 - 0x295];
};
}

#define LOAD_SOUND(sound, file)                         \
    {                                                   \
        const char* name = file;                        \
        sound = CreateSound2D(name, kSndClassCountdown); \
        if (!sound) {                                   \
            GamePanic("%s does not exist", name);       \
        }                                               \
    }


u8 gZoneSuddenDeath;
ZoneMaster* gZoneMaster;
extern const u32 gZoneTimerColor = ARGB(0xFF, 0x2A, 0x85, 0xF0);
Tune gZoneTuning;

// Whether physics runs in slow motion (p unused); ZoneMaster::DrawHud draws its main items only when it is 0.
int IsSlowMotionPhysics(int p) { return GetPhysicsSpeedMode() == kPhysicsSlowMotion; }

// The physics clock (gPhysicsTime); 10 calls in zone.cpp.
f32 GetZonePhysicsTime(void) { return gPhysicsTime; }

// Whether node is named name; ZoneLevel::Build, the ZoneLevels constructor and two child counters use it.
int IsZoneNodeNamed(const char* name, ValueNode* node) { return strcmp(node->GetName(), name) == 0; }

// Shifts the art position by minus half its width and height so its old position becomes the center.
void CenterArtElem(ArtElem* art_elem) {
    art_elem->pos.x -= art_elem->w / 2;
    art_elem->pos.y -= art_elem->h / 2;
}


/* The 2D helpers below are invented. */

// Take the 2D dot product. Its sign tells which side of the gate line a point lies on, with zero on the line.
static inline f32 Dot(const V2& a, const V2& b) { return SumProd(a.x, b.x, a.y, b.y); }
/* Dot of a turned a quarter (a.y, -a.x) with b. */
static inline f32 Cross(const V2& a, const V2& b) { return SumProd(a.y, b.x, -a.x, b.y); }
// Adds the scaled X and Y components of the source vector to the destination in place.
static inline void AddScaled(V2& d, const V2& v, f32 s) {
    d.x += v.x * s;
    d.y += v.y * s;
}
// Multiplies both components of the 2D vector by the supplied scale in place.
static inline void Scale(V2& v, f32 s) {
    v.x *= s;
    v.y *= s;
}
// Writes the 2D point plus the direction multiplied by the signed scale.
static inline void Offset(V2& q, const V2& p, const V2& d, f32 s) {
    q.x = p.x + d.x * s;
    q.y = p.y + d.y * s;
}
/* The point 5 frames of the truck's velocity behind p. */
static inline void TailPoint(V2& q, const V2& p, CarBody* truck) {
    V2C dir(truck->vel.x, truck->vel.z);
    Offset(q, p, dir, -5.0f * kFrameTime);
}

// Unused: (see top) a full sudden-death time bar is 5 s; AddTime(kGateTimeBonus) refills it.
const f32 ZoneCar::kGateTimeBonus = 5.0f;

// Did the truck cross the car's gate line between q (5 frames back along its velocity) and p (its nose now)?
// 0 = no, 1 = crossed the line outside the posts (or missed the ring), 2 = through the gate.
int CheckGateCrossing(ZoneCar* zone_car, int car) {
    Gate* gate = zone_car->gate;
    int r = 0;
    CarBody* truck = GetRaceCarRec(car);
    ZoneVec3 mid;
    ZoneVec3 pos;
    V2C p;
    V2 q;
    V2C a;
    V2C b;
    V2 ab;
    AddScaledVec3(&pos, truck->world.pos, truck->mtx.rot.z, truck->front_extent_z);
    p.SetXZ(pos);
    TailPoint(q, p, truck);
    a.SetXZ(gate->a);

    b.SetXZ(gate->b);
    ab.x = a.x - b.x;
    ab.y = a.y - b.y;
    // Add half the truck's width (gateWidth) to the nearer end's 0.65 extension. Ties favor B.
    int nearA = DistanceSquared2D(a, p) < DistanceSquared2D(b, p);
    f32 wa = nearA ? zone_car->gateWidth * 0.5f : 0.0f;
    f32 wb = !nearA ? zone_car->gateWidth * 0.5f : 0.0f;
    f32 len = sqrt(Len2(ab.x, ab.y));
    len = MaxF(0.01f, len);
    Scale(ab, 1.0f / len);
    AddScaled(a, ab, 0.65f + wa);
    AddScaled(b, ab, -(0.65f + wb));
    V2 n = ab;
    Perpendicular(&n);
    V2 pa;
    pa.x = p.x - a.x;
    pa.y = p.y - a.y;
    V2 qa;
    qa.x = q.x - a.x;
    qa.y = q.y - a.y;
    if (Dot(n, pa) * Dot(n, qa) <= 0.0f) {
        r = 1;
        if (Cross(n, pa) > 0.0f || Cross(n, qa) > 0.0f) {
            V2 pb;
            pb.x = p.x - b.x;
            pb.y = p.y - b.y;
            V2 qb;
            qb.x = q.x - b.x;
            qb.y = q.y - b.y;
            if (Cross(pb, n) > 0.0f || Cross(qb, n) > 0.0f) {
                r = 2;
            }
        }
    }
    // For a ring, test the nose in 3D using half the original post spacing as the radius.
    if (r == 2 && gate->ring) {
        mid.Set(Lerp(gate->a.x, gate->b.x, 0.5f), Lerp(gate->a.y, gate->b.y, 0.5f), Lerp(gate->a.z, gate->b.z, 0.5f));
        ZoneVec3 at;
        ZoneVec3 ring;
        f32 half = PSVECDistance(&gate->a, &gate->b) / 2.0f;
        ring.y = gate->ringY;
        f32 zv = mid.z;
        ring.x = mid.x;
        ring.z = zv;
        AddScaledVec3(&at, truck->world.pos, truck->mtx.rot.z, truck->front_extent_z);
        if (PSVECSquareDistance(&at, &ring) > half * half) {
            r = 1;
        }
    }
    return r;
}








// Returns 1 when the gate's centre is under 525 units from car_frame's pos and the offset to the centre, or else to
// post b, dotted with rot.z is above -0.1; then sets *distance_squared (if given) to the centre's squared distance.
int CheckGateProximity(const Gate* gate, const ValMatrix* car_frame, f32* distance_squared) {
    ZoneVec3 mid = gate->Center();
    ZoneVec3 d;
    SubtractVec3(&d, mid, car_frame->pos);
    f32 dist2 = PSVECDotProduct(&d, &d);
    int r = 0;
    if (dist2 < 525.0f * 525.0f) {
        r = PSVECDotProduct(&d, &car_frame->rot.z) > -0.1f;
        if (!r) {
            SubtractVec3(&d, gate->b, car_frame->pos);
            r = PSVECDotProduct(&d, &car_frame->rot.z) > -0.1f;
        }
        if (r && distance_squared) {
            *distance_squared = dist2;
        }
    }
    return r;
}

// Returns the gate before the level's first gate whose t is above path_distance, or the level's last gate when that
// is the first gate or no gate's t is above it.
Gate* FindGateBefore(ZoneLevel* level_data, f32 path_distance) {
    Gate* previous_gate = level_data->gates + level_data->n - 1;
    int i;
    for (i = 0; i < level_data->n; i++) {
        if (level_data->gates[i].t > path_distance) {
            return previous_gate;
        }
        previous_gate = &level_data->gates[i];
    }
    return previous_gate;
}

// Selects a packed color by cycling through six entries with the level index.
u32 GetZoneLevelColor(u32 i) {
    u32 colors[6] = {0xFF00FF00, 0xFFFF4040, 0xFF00FFFF, 0xFFFFFF00, 0xFFFF00FF, 0xFFFF7F00};
    return colors[i % 6];
}



// Ring-hit pitch per ring in the current chain.
const f32 gRingHitPitches[5] = {0.7932f, 0.8904f, 0.9433f, 0.9994f, 1.0f};

// Car i's lap from its deity state; ZoneSubTask::CanCountLaps and ZoneMaster::UpdateCars read it.
int GetCarLap(int i) { return GetDeityCarByIndex(i)->State()->lap; }


// Compare two floats: 0 when (nearly) equal, else the sign of a - b.
int CompareFloats(f32 a, f32 b) {
    f32 d = a - b;
    f32 m = (f32)__fabs(d);
    if (m <= FLT_EPSILON) {
        return 0;
    }
    return d > 0.0f ? 1.0f : -1.0f;
}

// Orders gates by t; ZoneMaster::Reset sorts each level's gates with it.
int CompareGateTimes(Gate* gate, Gate* other_gate) { return CompareFloats(gate->t, other_gate->t); }

class ZoneSubTask : public CSubTaskMgr {
public:
    // Does nothing; FreeDeity deletes the zone task manager through it.
    virtual ~ZoneSubTask(void) {}
    // Returns 0 and leaves pos and speed alone; DeityCar::GetDriveTarget forwards to it in zone events.
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) { return 0; }
    // Returns 0 and leaves pos and speed alone; DeityCar::GetGridTarget forwards to it in zone events.
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) { return 0; }
    // True below lap 10; CanCountCarLapCrossings asks it.
    virtual int CanCountLaps(int car, s32 ai) { return GetCarLap(car) < 10; }
    // Unused: nothing calls a task manager's vf1C slot. Returns x.
    virtual int vf1C(int x) { return x; }
};

// Makes the zone task manager; ZoneMaster::CreateDeityTaskMgr calls it.
CSubTaskMgr* CreateZoneSubTask(void) { return new ("zstm") ZoneSubTask; }

extern Tune gZoneTuning;
void LoadZoneTuneParams(Tune* tuning, ValueNode* node);

// Sets up the gate challenge for CreateZoneMaster, including the levels,
// race and results overlays and one ZoneCar per entry.
ZoneMaster::ZoneMaster(const RaceSetup* race)
    : level_timer(0.8f), perfect_level_timer(0.8f), time_gain_timer(1.0f), time_penalty_timer(1.0f),
      expired_bonus_timer(2.0f) {
    ValueTable* conf;
    int i;
    int n;
    ValueNode* node;
    ValueTable* t;
    const char* file;

    char buf[0x100];
    mainLyt = LoadOverlayLayout("zlmain.val");
    layouts.Push(mainLyt);
    closureLyt = LoadOverlayLayout("zlclosure.val");
    layouts.Push(closureLyt);
    resultLyt = LoadOverlayLayout("zlresult.val");
    layouts.Push(resultLyt);
    tex[0] = LoadTextureByName("zonetex.tex", 0);
    tex[1] = LoadTextureByName("zonetex2.tex", 0);
    tex[2] = LoadTextureByName("zonelowt.tex", 0);
    tex[3] = LoadTextureByName("betatex2.tex", 0);
    tex[4] = LoadTextureByName("zonetex5.tex", 0);
    n = race->cars.count;
    gZoneMaster = this;
    nCars = n;
    cars = new ("ZoneMaster::tab") ZoneCar[n];
    nHumans = 0;
    for (i = 0; i < nCars; i++) {
        cars[i].human = race->cars.defs[i].type == kCarPlayer;
        if (cars[i].human) {
            nHumans++;
        }
    }
    triggers = 0;
    if (GetEvent(GetPhysicsRaceOpts()->event)->node->GetBool("use_triggers", 1)) {
        triggers = CreateTriggerMaster();
    }
    // Build levels from the track file and take optional tuning from zoneconf.val
    file = GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("zonefile", "zones");
    SafeSprintf(buf, sizeof(buf), "*%s/%s.va0", GetTrackResourceFileName(), file);
    t = TryLoadValueTable(buf);
    conf = TryLoadValueTable("zoneconf.val");
    if (t) {
        node = 0;
        if (conf && conf->HasChild("config")) {
            node = conf->FindChild("config");
        }
        LoadZoneTuneParams(&gZoneTuning, node);
        levels = new ("zonelevels") ZoneLevels(t);
        if (conf) {
            FreeValueTable(conf);
        }
        FreeValueTable(t);
    } else {
        GamePanic("zone: no zones file (%s)", buf);
        levels = 0;
    }
    AddTuneFloat("Time-Bonus Freeze", &gZoneTuning.timeBonusStartT, 0.5f, 4.0f, 0.1f);
    AddTuneFloat("Time-Bonus Fadeout", &gZoneTuning.timeBonusLen, 0.1f, 2.0f, 0.1f);
    AddTuneFloat("Time-Bonus X", &gZoneTuning.timeBonus, 0.1f, 3.0f, 0.1f);
    AddTuneFloat("Start Time", &gZoneTuning.bigLifeTimer, 2.0f, 60.0f, 2.0f);
    volume = 1.0f;
    GetOrSetOptionFloat(4, "effects_volume", &volume);
    LOAD_SOUND(fcount, "fcount.sfx");
    LOAD_SOUND(levelup, "levelup.sfx");
    LOAD_SOUND(missflag, "missflag.sfx");
    LOAD_SOUND(ringhit, "ringhit.sfx");
    level_color = -1;
    results_locked = 0;
    ringModel = mrModelLoad("unitring.mod", 0, 0);
    prerace = CreateSound2D("chal_prerace.sfx", kSndClassCountdown);
    prerace_started = 0;
}

int CountMatchingChildren(ValueTable* table, const char* name);
int CountZoneChildren(ValueNode* node, const char* name);
f32 V2Length(const V2* v);


/* The texts of Build and ReadScore are shared with the rest of the file, so the class stands in the
   unnamed namespace, like ZoneMaster. */
inline void ZoneLevel::Build(ZoneLevel* prev, ValueNode* child) {
    if (prev) {
        s32 j;
        n = prev->n;
        gates = new ("zone[]") Gate[n];
        ValPoint pt = child->FindChild("Zone")->GetPoint("tan");
        f32 w = V2Length(&pt) * 2.0f * GetDifficultyFloat("zone_gate_scale");
        for (j = 0; j < n; j++) {
            gates[j] = prev->gates[j];
            gates[j].Scale(w);
        }
    } else {
        s32 j;
        int k;
        f32 w;
        ValueNode* node;
        n = CountZoneChildren(child, "Zone");
        gates = new ("Zone[]") Gate[n];
        w = GetDifficultyFloat("zone_gate_scale") * child->FindChild("config")->GetFloat("gate_scale", 1.0f);
        k = 0;
        for (j = 0; child->GetChildAt(j) != 0; j++) {
            node = child->GetChildAt(j);
            if (IsZoneNodeNamed("Zone", node)) {
                gates[k].Init(node, w);
                k++;
            }
        }
    }
    s32 j;
    for (j = 0; j < n; j++) {
        Gate* gate = &gates[j];
        if (gate->ring) {
            int gate_count = n;
            Gate* a = 0;
            int k;
            for (k = 1; k < gate_count; k++) {
                a = &gates[(gate_count + (j - k)) % gate_count];
                if (!a->ring) {
                    break;
                }
            }
            Gate* b = 0;
            for (k = 1; k < gate_count; k++) {
                b = &gates[(j + (gate_count + k)) % gate_count];
                if (!b->ring) {
                    break;
                }
            }
            gate->ProjectOntoLine(a, b);
        }
    }
    timeScale = GetDifficultyFloat("zone_time_scale");
    mult = 1;
    score = 10;
}
// Sets mult and score from the scoring node's "m" (default lvl + 1) and "flag" (default 10), or lvl + 1 and 10 when
// there is no node; then multiplies score by the "score_scale" difficulty value.
inline void ZoneLevel::ReadScore(ValueNode* node, int lvl) {
    if (node) {
        mult = node->GetInt("m", lvl + 1);
        score = node->GetInt("flag", 10);
    } else {
        mult = lvl + 1;
        score = 10;
    }
    score = score * GetDifficultyFloat("score_scale");
}
// Builds a level for each "ZoneLevel" child of the zones table: the first from its "Zone" gates, each later one from
// the first level's gates resized by its own first "Zone" "tan". Each takes mult and score from "m" and "flag" of the
// table's "scoring_level%d" child (from 1; defaults the level number and 10), the score times "score_scale".
ZoneLevels::ZoneLevels(ValueTable* table) {
    int i;
    int lvl;
    ValueNode* child;
    n = CountMatchingChildren(table, "ZoneLevel");
    levels = new ("ZoneLevel[]") ZoneLevel[n];
    i = 0;
    lvl = 0;
    for (; table->GetChild(i) != 0; i++) {
        child = table->GetChild(i);
        if (IsZoneNodeNamed("ZoneLevel", child)) {
            char buf[32];
            levels[lvl].Build(lvl > 0 ? levels : 0, child);
            sprintf(buf, "scoring_level%d", lvl + 1);
            if (table->HasChild(buf)) {
                levels[lvl].ReadScore(table->FindChild(buf), lvl);
            } else {
                levels[lvl].ReadScore(0, lvl);
            }
            lvl++;
        }
    }
}

// Returns how many children of the table have the given name.
int CountMatchingChildren(ValueTable* table, const char* name) {
    int n = 0;
    int i;
    for (i = 0; table->GetChild(i) != 0; i++) {
        if (IsZoneNodeNamed(name, table->GetChild(i))) {
            n++;
        }
    }
    return n;
}

// Returns how many children of the node have the given name.
int CountZoneChildren(ValueNode* node, const char* name) {
    int n = 0;
    int i;
    for (i = 0; node->GetChildAt(i) != 0; i++) {
        if (IsZoneNodeNamed(name, node->GetChildAt(i))) {
            n++;
        }
    }
    return n;
}

// Moves each post of the gate (a, then b) onto the line through the same post of prev and next, projecting in x/z and
// setting the height to 0. ZoneLevel::Build calls it for each ring gate, with the nearest non-ring gates around it.
void Gate::ProjectOntoLine(Gate* prev, Gate* next) {
    ZoneVec3* from = &prev->a;
    ZoneVec3* to = &next->a;
    ZoneVec3* p = &a;
    u32 i;
    for (i = 0; i < 2; i++) {
        V2 pa;
        V2C pb;
        V2 d;
        V2C r;
        V2 e;
        f32 len;
        f32 inv;
        f32 along;
        pa.x = from->x;
        pa.y = from->z;
        pb.SetXZ(*to);

        d.x = pb.x - pa.x;
        d.y = pb.y - pa.y;
        len = sqrt(Len2(d.x, d.y));
        inv = 1.0f / len;
        ScaleVector2f(&d, &d, inv);
        r.SetXZ(*p);
        e.x = r.x - pa.x;
        e.y = r.y - pa.y;
        along = Dot2D(d.x, d.y, e.x, e.y);
        r.x = pa.x + d.x * along;
        r.y = pa.y + d.y * along;
        FromGround(p, &r);
        p++;
        from++;
        to++;
    }
}

// Puts post b at "center" + width * the quarter-turned "tan" and post a at "center" minus that, both at height 0.
// Resets the ground hint; ring is whether the node has "ring_y", which then sets ringY.
void Gate::Init(ValueNode* node, f32 width) {
    V2C center = node->GetPoint("center");
    V2C tangent = node->GetPoint("tan");
    ValPoint q;
    Perpendicular(&tangent);
    Offset(q, center, tangent, width);
    b.y = 0.0f;
    a.y = 0.0f;
    b.x = q.x;
    b.z = q.y;
    Offset(q, center, tangent, -width);
    a.x = q.x;
    a.z = q.y;
    ResetGroundHint(&h);
    ring = node->Has("ring_y");
    if (ring) {
        ringY = node->GetFloat("ring_y");
    }
}

// Sets both posts to height 0 and moves each toward or away from the gate's centre so the distance between them is
// factor.
void Gate::Scale(f32 factor) {
    f32 d;
    b.y = 0.0f;
    a.y = 0.0f;
    d = PSVECDistance(&a, &b);
    ZoneVec3 mid(Lerp(a.x, b.x, 0.5f), Lerp(a.y, b.y, 0.5f), Lerp(a.z, b.z, 0.5f));
    a = ZoneVec3(Lerp(mid.x, a.x, factor / d), Lerp(mid.y, a.y, factor / d),
                 Lerp(mid.z, a.z, factor / d));
    b = ZoneVec3(Lerp(mid.x, b.x, factor / d), Lerp(mid.y, b.y, factor / d),
                 Lerp(mid.z, b.z, factor / d));
}

// Copies the previous gate's posts, t, ground hint and ring fields before ZoneLevel::Build scales the copy.
Gate& Gate::operator=(const Gate& gate) {
    GateSeg::operator=(gate);
    t = gate.t;
    h = gate.h;
    ring = gate.ring;
    ringY = gate.ringY;
    return *this;
}

// Length of a 2D vector; ZoneLevel::Build sizes a gate's width with it.
f32 V2Length(const V2* v) { return sqrt(Len2(v->x, v->y)); }

// Does nothing; ZoneLevel::Build makes each level's gates with it.
Gate::Gate(void) {}

// Deletes the level's gate array and clears the gates pointer.
ZoneLevel::~ZoneLevel(void) {
    delete[] gates;
    gates = 0;
}

// Fills the tuning from the keys of node (each with a default, used for all of them when node is 0), takes gatePenalty
// from "zone_gate_penalty" and scales basePerfectScore by "score_scale". Ends by setting timeBonusStartT to -100.0f.
void LoadZoneTuneParams(Tune* tuning, ValueNode* node) {
    tuning->awesomeComboX = node ? node->GetInt("awesome_combo_x", 25) : 25;
    tuning->levelupGates = node ? node->GetInt("levelup_gates", 10) : 10;
    tuning->wideOpenSpeedF = node ? node->GetFloat("wide_open_speed_f", 0.95f) : 0.95f;
    tuning->lowTimeWarnT = node ? node->GetFloat("low_time_warn_t", 0.4f) : 0.4f;
    tuning->wideOpenIncreaseT = node ? node->GetFloat("wide_open_increase_t", 5.0f) : 5.0f;
    tuning->highestLevel = node ? node->GetInt("highest_level", 10) : 10;
    tuning->bigLifeTimer = node ? node->GetFloat("big_life_timer", 40.0f) : 40.0f;
    tuning->timeBonus = node ? node->GetFloat("time_bonus", 1.0f) : 1.0f;
    tuning->timeBonusStartT = node ? node->GetFloat("time_bonus_start_t", 2.22f) : 2.22f;
    tuning->timeBonusLen = node ? node->GetFloat("time_bonus_len", 1.0f) : 1.0f;
    tuning->lifeBoostFactor = node ? node->GetFloat("life_boost_factor", 0.7f) : 0.7f;
    tuning->secondaryTimerLen = node ? node->GetFloat("secondary_timer_len", 5.0f) : 5.0f;
    tuning->basePerfectScore = node ? node->GetInt("base_perfect_score", 100000) : 100000;
    tuning->ringTimeBonus = node ? node->GetFloat("ring_time_bonus", 1.0f) : 1.0f;
    tuning->gatePenalty = GetDifficultyFloat("zone_gate_penalty");
    tuning->basePerfectScore = tuning->basePerfectScore * GetDifficultyFloat("score_scale");
    tuning->timeBonusStartT = -100.0f;
}

// Initializes the zone car timers with durations from half a second to 1.65 seconds.
ZoneCar::ZoneCar(void)
    : bonus_timer(1.0f), miss_timer(1.25f), time_missed_timer(1.25f), gate_hit_timer(1.25f),
      combo_milestone_timer(1.65f), tC0(1.0f), gate_time_scale_timer(0.5f), streak_end_timer(0.5f),
      score_star_timer(0.5f) {}

// Frees what the mode holds: the prerace sound, ring model, layouts, the five textures, the levels, the missflag,
// levelup, fcount and ringhit sounds, the triggers and the car states; then clears gZoneMaster.
ZoneMaster::~ZoneMaster(void) {
    if (prerace) {
        delete prerace;
    }
    mrModelUnload(ringModel);
    layouts.DeleteAll();
    gxForgetTexture(tex[0]);
    gxForgetTexture(tex[1]);
    gxForgetTexture(tex[2]);
    gxForgetTexture(tex[3]);
    gxForgetTexture(tex[4]);
    delete levels;
    levels = 0;
    delete missflag;
    missflag = 0;
    delete levelup;
    levelup = 0;
    delete fcount;
    fcount = 0;
    delete ringhit;
    ringhit = 0;
    if (triggers) {
        delete triggers;
        triggers = 0;
    }
    delete[] cars;
    cars = 0;
    gZoneMaster = 0;
}

// Sets a human car's rating to 1 and leaves other ratings unchanged.
void ZoneMaster::SetHumanRating(int car) {
    ZoneCar* zone_car = &cars[car];
    if (zone_car->human) {
        zone_car->rating = 1;
    }
}


/* Puts both posts on the ground, half a unit up. */
inline void GateSeg::Settle(s16* ground_hint) {
    for (u32 k = 0; k < 2; k++) {
        ZoneVec3* p = &a + k;
        SnapToGroundWithHint(ground_hint, p);
        p->y += 0.5f;
    }
}

// The level-up gate's bar: raises both points to 10 above the higher one (DrawGateBarSegment adds 10 more, so the bar
// sits 20 up) and draws it with rows 0 to 0x48 of the bar texture (0x48 to 0x72 on the last level), fading in by t.
inline void ZoneMaster::DrawGateBar(const ValVec3& from, const ValVec3& to, f32 t) {
    ValVec3 a = from;
    ValVec3 b = to;
    f32 y = (MaxF(a.y, b.y)) + 10.0f;
    const s32 currentLevel = level;
    int lo;
    int hi;
    b.y = y;
    a.y = y;
    lo = 0;
    hi = 0x48;
    if (currentLevel == gZoneTuning.highestLevel - 1) {
        lo = 0x48;
        hi = 0x72;
    }
    DrawGateBarSegment(&a, &b, tex[1], t, 0, lo, 0x100, hi);
}

// When view 0's car has a gate and is fewer than 3 gates from levelupGates, finds the gate that will be number
// levelupGates (rings skipped) and, once it is within 200 of the camera or already shown, draws the gate bar over it
// with the time since it was first shown (nextT). DrawHits calls it.
void ZoneMaster::DrawNextGate(void) {
    f32 t = GetZonePhysicsTime() - nextT;
    ZoneCar* zone_car = GetCar(GetViewCar(0));
    Gate* gate = zone_car->gate;
    if (gate && gZoneTuning.levelupGates - zone_car->gates < 3) {
        int i;
        while (gate->ring) {
            gate = NextGate(gate);
        }
        for (i = zone_car->gates + 1; i < gZoneTuning.levelupGates; i++) {
            do {
                gate = NextGate(gate);
            } while (gate->ring);
        }
        if (gate == nextGate || PSVECSquareDistance(&gate->a, (WatcherPos())) < 40000.0f) {
            if (nextGate != gate) {
                nextGate = gate;
                nextT = GetZonePhysicsTime();
            }
            DrawGateBar(gate->a, gate->b, t);
        }
    }
}


// The "hits" are the gates near the camera that DrawEffects found, not gates the truck touched: unless the world frame
// time is 0, burns a torch fire (SpawnFireAt) at both posts of each one that is not a ring.
inline void ZoneMaster::MarkHitGates(FixedSimpleArray<GateHit, 8>& hits) {
    Gate* hit_gate;
    ZoneVec3* endpoint;
    if (!(FAbs(GetWorldFrameTime()) <= FLT_EPSILON)) {
        int i;
        for (i = 0; i < hits.count; i++) {
            hit_gate = hits[i].gate;
            if (!hit_gate->ring) {
                endpoint = &hit_gate->a;
                u32 k;
                for (k = 0; k < 2; k++) {
                    SpawnFireAt(endpoint);
                    endpoint++;
                }
            }
        }
    }
}

// For a human view car with a gate, walks 10 gates from its current one, taking up to 5 rings and 2 plain gates, and
// keeps (up to 8) those within 525 of the camera and not behind it, settling each on the ground; then MarkHitGates sets
// fire at the plain ones' posts (unless the frame time is 0) and DrawHits draws them.
void ZoneMaster::DrawEffects(void) {
    ZoneCar* zone_car;
    int i;
    f32 d2;
    ValMatrix* w;
    int nRing;
    GateHit* h;
    int nPlain;
    Gate* gate;

    FixedSimpleArray<GateHit, 8> hits;
    int ci = GetViewCar(-1);
    zone_car = &cars[ci];
    gate = zone_car->gate;
    if (zone_car->human && gate) {

        nPlain = 0;
        nRing = 0;
        w = GetCameraMatrix();

        for (i = 0; i < 10; i++) {
            int ok = 1;
            u8 ring = gate->ring;

            if (ring && nRing < 5) {
                nRing++;
            } else if (!ring && nPlain < 2) {
                nPlain++;
            } else {
                ok = 0;
            }
            if (ok && CheckGateProximity(gate, w, &d2)) {
                if (!hits.HasRoom()) {
                    break;
                }
                gate->Settle();
                h = hits.Add();
                h->gate = gate;
                h->dist = sqrt(d2);
            }
            gate = NextGate(gate);
        }
    }
    if (hits.count > 0) {
        MarkHitGates(hits);
        DrawHits(&hits);
    }
}

// Stripped by the linker.
f32 fn_zone_StubM2(f32 x) { return x * -2.0f; }

// Unused: only DrawTimer's sudden-death bar calls it (never on). x - 320, the screen x from the centre.
f32 ScreenToCenteredX(f32 x) { return x - 320.0f; }

// Unused: only sudden-death drawing calls it, in DrawMissed and DrawTimer. 240 - y, screen y up from the centre.
f32 ScreenToCenteredY(f32 y) { return 240.0f - y; }

// When results_delay is 0 (within FLT_EPSILON), runs DrawOverlay if hud.accept_skip and then draws the hud layout (if
// any); otherwise only DrawOverlay. Then DrawContinueOverlay when CanContinue; returns 0 when hud.state is 4, else 1.
int ZoneMaster::DrawClosure(int view) const {
    if (FAbs(results_delay) <= FLT_EPSILON) {
        if (hud.accept_skip) {
            DrawOverlay(view);
        }
        if (hud.layout) {
            hud.layout->Draw(0);
        }
    } else {
        DrawOverlay(view);
    }
    if (CanContinue()) {
        DrawContinueOverlay();
    }
    return hud.state != 4;
}

// The HUD's CanContinue; DrawClosure, HandleKey and ClosureOverlay::DrawContinue ask it.
int ZoneMaster::CanContinue(void) const { return hud.CanContinue(); }

// Draws the HUD (DrawHud); DrawClosure, DrawArenaOverlay and DrawReplayOverlay call it.
void ZoneMaster::DrawOverlay(int view) const { DrawHud(view); }

// Stripped by the linker.
void fn_zone_TextElem(int len, const char* fmt) {
    GamePanic(" oversized text elem (len %d, fmt \"%s\")", len, fmt);
}

// Stripped by the linker.
void fn_zone_WideOpen(ILayout* layout, int mode, int mult, f32* out) {
    out[0] = out[1] * 0.25f;
    out[2] = out[3] * 255.0f;
    const char* msg;
    if (mode == 0) {
        msg = "HURRY UP!";
    } else if (mode == 1) {
        msg = "GREAT SPEED";
    } else {
        msg = "WIDE OPEN";
    }
    PrintLayoutText(layout, "wideopen_msg", "%s", msg);
    PrintLayoutText(layout, "wideopen_mult", "%d", mult);
}

// Never shows in the US game: loading sets timeBonusStartT to -100, so a is always 0, no pie is drawn and the star
// is drawn with alpha 0. For a car with a gate it would draw the time-bonus pie at "bonus_pie": a green arc of
// a * 360 degrees from 90 (a falls from 1 to 0 over timeBonusLen, timeBonusStartT after bonusT) with black ticks at
// both ends, and "bonus_star_art" over it; both are sized by BonusScale, and the star fades out as a drops below 0.2.
void ZoneMaster::DrawBonus(int p, ZoneCar* zone_car) const {
    if (zone_car->gate) {
        f32 k = zone_car->BonusScale();
        f32 a = LerpRange(0.0f, gZoneTuning.timeBonusLen, 1.0f, 0.0f,
                          GetZonePhysicsTime() - zone_car->bonusT - gZoneTuning.timeBonusStartT);
        ArtElem* pie = mainLyt->FindArt("bonus_pie");
        f32 r = pie->w * k;
        f32 x = pie->pos.x;
        f32 y = pie->pos.y;
        int n = a * 360.0f;
        if (n > 0) {
            DrawOverlayArc(x, y, r, 0.0f, 0xFF00FF00, n, DegToRad(90.0f), DegToRad(1.0f), tex[4], 0.0f, 0.0f, 1.0f,
                           1.0f);
            DrawOverlayArc(x, y, r, 0.0f, 0xFF000000, 1, DegToRad(90.0f), DegToRad(4.0f), tex[4], 0.0f, 0.0f, 1.0f,
                        1.0f);
            DrawOverlayArc(x, y, r, 0.0f, 0xFF000000, 1, DegToRad(90.0f) + DegToRad(n), DegToRad(4.0f), tex[4], 0.0f,
                           0.0f, 1.0f, 1.0f);
        }
        mainLyt->FindArt("score_star_art");
        ArtElem star;
        star = *mainLyt->FindArt("bonus_star_art");
        star.pos = pie->pos;
        CenterArtElem(&star);
        star.ScaleAroundCenter(k);
        DrawArtElem(&star, LerpPackedColor(0xFFFFFF, 0xFFFFFFFF, LerpRange(0.2f, 0.0f, 1.0f, 0.0f, a)),
                    tex[3]);
    }
}

// Does nothing; ZoneMaster::DrawHud calls it.
void ZoneMaster::DrawNothing(int p, ZoneCar* c) const {}

// Unused: alpha of TIME MISSED, which never shows (sudden death is never on). 200 at progress 0.2, 0 at 0.8.
int GetMissedTextAlpha(f32 t) { return LerpRange(0.2f, 0.8f, 200.0f, 0.0f, t); }

// Sets from and to to the ends of a slanted line centred at x 0: half width s falls from 150 to 50 and centre y rises
// from 0 to 50 (by t * t) as t goes 0 to 1; from is (-s, y + s / 4) and to is (s, y - s / 4).
void GetZoneGateEnds(f32 t, V2* from, V2* to) {
    f32 s = LerpRange(0.0f, 1.0f, 150.0f, 50.0f, t);
    f32 h = s / 4;
    V2 c;
    V2 d1;
    V2 d2;
    f32 y = LerpRange(0.0f, 1.0f, 0.0f, 50.0f, t * t);
    c.x = 0.0f;
    c.y = y;
    d1.x = -s;
    d1.y = h;
    d2.x = s;
    from->x = c.x + d1.x;
    from->y = c.y + d1.y;
    d2.y = -h;
    to->x = c.x + d2.x;
    to->y = c.y + d2.y;
}

// Stripped by the linker.
void fn_zone_LevelTitle(ILayout* layout) {
    layout->Find("level_title");
    layout->Find("level_fade_in");
    layout->Find("level_number");
    layout->Find("level_fade_out");
}

// From the second level on, while level_timer runs: "LEVEL %d" in "middle_message"; in the timer's last 40% the text
// shrinks to 0.3 and fades out. The perfect_level_timer branch ("PERFECT LEVEL" and a row of prev.perfect stars
// moving to "score_star_art") never runs (see top).
void ZoneMaster::DrawLevel(int p, ZoneCar* zone_car) const {
    if (level > 0) {
        if (perfect_level_timer.Active()) {
            f32 a = LerpRange(0.6f, 1.0f, 0.0f, 1.0f, perfect_level_timer.Progress());
            TextElem* it = mainLyt->Find("middle_message");
            if (it) {
                TextElem m;
                m = *it;
                m.scale *= 0.3f;
                m.color = 0xFFFFFF;  // transparent white
                it->DrawBlendedElement(&m, a, "PERFECT LEVEL");
            }
            ArtElem* star = mainLyt->FindArt("perfect_star_art");
            ArtElem* score = mainLyt->FindArt("score_star_art");
            if (star) {
                ArtElem s;
                int i;
                s = *star;
                s.pos.x -= s.w / 2 * zone_car->prev.perfect;
                for (i = 0; i < zone_car->prev.perfect; i++) {
                    s.DrawLerped(score, -1, -1, tex[3], a);
                    s.pos.x += s.w;
                }
            }
        } else if (level_timer.Active()) {
            f32 a = LerpRange(0.6f, 1.0f, 0.0f, 1.0f, level_timer.Progress());
            TextElem* it = mainLyt->Find("middle_message");
            if (it) {
                TextElem m;
                m = *it;
                m.scale *= 0.3f;
                m.color = 0xFFFFFF;
                it->DrawBlendedElement(&m, a, "LEVEL %d", level + 1);
            }
        }
    }
}


// Shows nothing (see top). While time_missed_timer runs, draws "TIME MISSED" in orange with fading alpha, its y
// following GetZoneGateEnds; when timeLeft is under lowTimeWarnT, an arc at (320, 160) whose alpha rises as time falls.
void ZoneMaster::DrawMissed(int p, ZoneCar* zone_car) const {
    if (zone_car->time_missed_timer.Active()) {
        f32 t = zone_car->time_missed_timer.Progress();
        u32 col = (GetMissedTextAlpha(t) << 24) | 0xFF7F00;
        V2 a;
        V2 b;
        f32 s;
        GetZoneGateEnds(t, &a, &b);
        s = LerpRange(0.4f, 0.9f, 1.8f, 1.0f, t);
        DrawFormattedString(s, col, 12, 0.0f, ScreenToCenteredY(a.y), "TIME MISSED");
    }
    if (zone_car->timeLeft < gZoneTuning.lowTimeWarnT) {
        f32 f = 1.0f - zone_car->timeLeft / gZoneTuning.lowTimeWarnT;
        DrawOverlayArc(320.0f, 160.0f, 50.0f, 0.0f, ((int)(255.0f * f) << 24) | 0xFFFFFF, kArcFullSegments * (1.0f - f),
                    DegToRad(90.0f), 2.0f * M_PI / 100.0f, tex[2], 0.0f, 0.0f, 1.0f, 1.0f);
    }
}

// Full segment count for the time-warning arc.
const f32 ZoneMaster::kArcFullSegments = 100.0f;

// For a car with a gate, while IsDone() is 0: draws "gate_star_art" (if the layout has it) centred and scaled around
// its centre by BonusScale, then draws "next_gate" with DrawTextElemDefault.
void ZoneMaster::DrawGateStar(int p, ZoneCar* zone_car) const {
    if (zone_car->gate && !IsDone()) {
        f32 k = zone_car->BonusScale();
        ArtElem* art_elem = mainLyt->FindArt("gate_star_art");
        if (art_elem) {
            ArtElem star;
            star = *art_elem;
            CenterArtElem(&star);
            star.ScaleAroundCenter(k);
            DrawArtElem(&star, -1, tex[3]);
        }
        DrawTextElemDefault(mainLyt->Find("next_gate"));
    }
}

// Returns 1 once the number of human cars that are not active has reached nHumans, else 0.
int ZoneMaster::IsDone(void) const {
    int n = 0;
    int i;
    for (i = 0; i < nCars; i++) {
        if (cars[i].human && !IsCarActive(i)) {
            if (++n >= nHumans) {
                return 1;
            }
        }
    }
    return 0;
}

// Returns 0 for a car whose done flag is set while perfect_level_timer is not running; otherwise 1.
int ZoneMaster::IsCarActive(int car) const {
    ZoneCar* zone_car = &cars[car];
    int r = 1;
    if (zone_car->done) {
        if (!perfect_level_timer.Active()) {
            r = 0;
        }
    }
    return r;
}



// Formats the seconds into the main layout's big timer and draws the stopwatch.
static inline void DrawClock(const ZoneMaster* master, f32 seconds) {
    char buf[0x14];
    FormatTime(buf, 0x14, 3, seconds);
    PrintLayoutText(master->mainLyt, "big_timer", "%s", buf);
    DrawLayoutArtByName(master->mainLyt, "stop_watch_art", "stop_watch_artset", 0);
}

// Draws the gate challenge clock for a car: in sudden death (never) a timer_bar strip filled by the time left; else
// the clock in big_timer with the stop watch, the "+N" and "-N" texts while their timers run, and for each ring passed
// in the last second (events) a star flying from ring_bonus_star_0 to ring_bonus_star_1, then into score_star_art.
void ZoneMaster::DrawTimer(int p, ZoneCar* zone_car) const {
    f32 age;
    if (gZoneSuddenDeath) {
        BeginTexturedDrawWorld(tex[0]);
        if (BeginStripDraw(0x10)) {
            ArtElem* bar = mainLyt->FindArt("timer_bar");
            f32 x = ScreenToCenteredX(bar->pos.x);
            f32 y = ScreenToCenteredY(bar->pos.y);
            f32 h = bar->h;
            f32 w = bar->w;
            u32 col;
            // Draw the full bar, the time left and then the border with fixed 14-unit ends
            AddStripDrawVertex(x, y, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, -1, 0);
            AddStripDrawVertex(x, y - h, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, -1, 0);
            AddStripDrawVertex(x + w, y, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, -1, 1);
            AddStripDrawVertex(x + w, y - h, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, -1, 1);
            col = gZoneTimerColor;
            AddStripDrawVertex(x, y, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, col, 0);
            AddStripDrawVertex(x, y - h, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, col, 0);
            AddStripDrawVertex(x + w * zone_car->timeLeft, y, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, col, 1);
            AddStripDrawVertex(x + w * zone_car->timeLeft, y - h, 0.0f, 119.0f / 256.0f, 253.0f / 256.0f, col, 1);
            AddStripDrawVertex(x, y, 0.0f, 232.0f / 256.0f, 237.0f / 256.0f, -1, 0);
            AddStripDrawVertex(x, y - h, 0.0f, 232.0f / 256.0f, 1.0f, -1, 0);
            AddStripDrawVertex(14.0f + x, y, 0.0f, 246.0f / 256.0f, 237.0f / 256.0f, -1, 1);
            AddStripDrawVertex(14.0f + x, y - h, 0.0f, 246.0f / 256.0f, 1.0f, -1, 1);
            AddStripDrawVertex(x + w - 14.0f, y, 0.0f, 246.0f / 256.0f, 237.0f / 256.0f, -1, 1);
            AddStripDrawVertex(x + w - 14.0f, y - h, 0.0f, 246.0f / 256.0f, 1.0f, -1, 1);
            AddStripDrawVertex(x + w, y, 0.0f, 1.0f, 237.0f / 256.0f, -1, 1);
            AddStripDrawVertex(x + w, y - h, 0.0f, 1.0f, 1.0f, -1, 1);
            EndStripDraw();
        }
        EndTexturedDraw();
    } else {
        int i;
        f32 now;
        DrawClock(this, zone_car->clock);
        if (time_gain_timer.Active()) {
            f32 t = Ease(time_gain_timer.Progress());
            TextElem* a = mainLyt->Find("timer_increase_0");
            TextElem item;
            item.InterpolateElement(a, mainLyt->Find("timer_increase_1"), t);
            PrintTextElem(&item, "+%.0f", time_gain);
        }
        if (time_penalty_timer.Active()) {
            f32 t = Ease(time_penalty_timer.Progress());
            TextElem* a = mainLyt->Find("timer_decrease_0");
            TextElem item;
            item.InterpolateElement(a, mainLyt->Find("timer_decrease_1"), t);
            PrintTextElem(&item, "-%.0f", time_penalty);
        }
        // Start fading the star toward the score only past age 0.7
        now = GetZonePhysicsTime();
        for (i = 0; events.a.Get(i); i++) {
            age = events.a.Get(i)->Age(now, 1.0f);
            ArtElem* art_elem = mainLyt->FindArt("ring_bonus_star_0");
            ArtElem* s1 = mainLyt->FindArt("ring_bonus_star_1");
            ArtElem* s2 = mainLyt->FindArt("score_star_art");
            ArtElem* arts[3];
            arts[0] = art_elem;
            arts[1] = s1;
            arts[2] = s2;
            f32 keys[3] = {0.0f, 0.7f, 1.0f};
            u32 col = -1;
            u32 k;
            for (k = 1; age > keys[k] && k < 2; k++) {
            }
            if (k == 2) {
                col = 0xFFFFFF;
            }
            arts[k - 1]->DrawLerped(arts[k], -1, col, tex[3], Ease(LerpRange(keys[k - 1], keys[k], 0.0f, 1.0f, age)));
        }
    }
}

// Draws score minus timeBonus. With an active bonus timer and bonus over 50,
// subtracts int(bonus * (1 - progress)) instead.
void ZoneMaster::DrawScore(int view, ZoneCar* zone_car) const {
    int score = zone_car->score - zone_car->timeBonus;
    if (zone_car->bonus_timer.Active() && zone_car->bonus > 50) {
        f32 f = 1.0f - zone_car->bonus_timer.Progress();
        score = zone_car->score - (int)(zone_car->bonus * f);
    }
    DrawScoreOverlays(GetViewCar(view), score);
}

// Blends the missed flag using squared miss progress only while the miss timer is active
// and the time-missed timer is inactive.
void ZoneMaster::DrawMissedFlag(int p, ZoneCar* zone_car) const {
    if (!zone_car->time_missed_timer.Active() && zone_car->miss_timer.Active()) {
        TextElem* text_elem = mainLyt->Find("missed_start");
        TextElem* missed_end = mainLyt->Find("missed_end");
        f32 t = zone_car->miss_timer.Progress();
        text_elem->DrawBlendedColoredElement(missed_end, Sq(t), text_elem->defText);
    }
}

// While score_star_timer runs, flies the scored stars into "score_star_art", fading out: with a time bonus (stats.bonus
// > 0, never), "bonus_star_art" in the first half of the timer and "gate_star_art" in the second; without, only the
// gate star, in the first half.
void ZoneMaster::DrawGateBonus(int p, ZoneCar* zone_car) const {
    if (zone_car->score_star_timer.Active()) {
        ArtElem* art_elem;
        ArtElem* gate_star;
        ArtElem* score_star;
        zone_car->score_star_timer.Progress();
        art_elem = mainLyt->FindArt("bonus_star_art");
        gate_star = mainLyt->FindArt("gate_star_art");
        score_star = mainLyt->FindArt("score_star_art");
        if (art_elem && gate_star && score_star) {
            ArtElem s0;
            ArtElem s1;
            ArtElem s2;
            s0 = *art_elem;
            s1 = *gate_star;
            s2 = *score_star;
            CenterArtElem(&s1);
            CenterArtElem(&s0);
            if (zone_car->stats.bonus > 0) {
                s0.DrawLerped(&s2, -1, 0xFFFFFF, tex[3], LerpRange(0.0f, zone_car->score_star_timer.len / 2, 0.0f, 1.0f,
                                            GetZonePhysicsTime() - zone_car->score_star_timer.start));
                s1.DrawLerped(&s2, -1, 0xFFFFFF, tex[3],
                              LerpRange(zone_car->score_star_timer.len / 2, zone_car->score_star_timer.len, 0.0f,
                                        1.0f, GetZonePhysicsTime() - zone_car->score_star_timer.start));
            } else {
                s1.DrawLerped(&s2, -1, 0xFFFFFF, tex[3],
                              Clamp(zone_car->score_star_timer.Progress() * 2.0f, 0.0f, 1.0f));
            }
        }
    }
}

// Unless the physics runs in slow motion, draws the view car's HUD: the bonus pie, "TIME MISSED" text and low-time arc
// (all never visible), level message, gate star, timer, score, gate bonus stars and missed flag. The "sudden_death" art
// would need sudden death, which never starts.
void ZoneMaster::DrawHud(int view) const {
    int i = GetViewCar(view);
    ZoneCar* zone_car = &cars[i];
    if (!IsSlowMotionPhysics(view)) {
        DrawBonus(view, zone_car);
        DrawNothing(view, zone_car);
        DrawLevel(view, zone_car);
        DrawGateStar(view, zone_car);
        DrawTimer(view, zone_car);
        DrawMissed(view, zone_car);
        DrawScore(view, zone_car);
        DrawGateBonus(view, zone_car);
        DrawMissedFlag(view, zone_car);
        if (gZoneSuddenDeath) {
            ArtElem* art_elem = mainLyt->FindArt("sudden_death");
            if (art_elem) {
                DrawArtElem(art_elem, -1, tex[0]);
            }
        }
    }
}

// Draws ringModel (mask c) at the gate's centre at height ringY, its x axis pointing from post b to post a and y up,
// all scaled by the distance between the posts divided by 20.
void ZoneMaster::DrawRing(const Gate* gate, int c) const {
    ValMatrix m;
    f32 s;
    m.pos = gate->Center();
    SubtractVec3(&m.rot.x, gate->a, gate->b);
    PSVECNormalize(&m.rot.x, &m.rot.x);
    m.rot.y.Set(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&m.rot.x, &m.rot.y, &m.rot.z);
    f32 size = 20.0f;
    s = PSVECDistance(&gate->a, &gate->b) / size;
    ScaleVector(&m.rot.x, m.rot.x, s);
    ScaleVector(&m.rot.y, m.rot.y, s);
    ScaleVector(&m.rot.z, m.rot.z, s);
    m.pos.y = gate->ringY;
    DrawModelMasked(ringModel, &m, -1, c);
}

// Draws the next level-up gate's bar, then the collected gates from last to first: the posts of each run of plain gates
// as one glow wall in level_color and each ring gate as the ring model (group mask 2); then the ring of each gate in
// events (rings passed, kept for 1 s) with mask 4.
void ZoneMaster::DrawHits(const FixedSimpleArray<GateHit, 8>* hits) {
    DrawNextGate();
    FixedSimpleArray<ZoneVec3, 32> pts;
    int i = hits->count - 1;
    for (; i >= 0; i--) {
        GateHit* data = hits->data;
        Gate* g = data[i].gate;
        if (g->ring) {
            if (pts.count > 0) {
                glow.Draw(pts.data, pts.count, level_color);
                pts.Clear();
            }
            DrawRing(data[i].gate, 2);
        } else {
            pts.Push(g->a);
            pts.Push(data[i].gate->b);
        }
    }
    if (pts.count > 0) {
        glow.Draw(pts.data, pts.count, level_color);
        pts.Clear();
    }
    for (int j = 0; events.a.Get(j); j++) {
        DrawRing(events.a.Get(j)->gate, 4);
    }
}


class LocString;


// Fills the results strings (gates scored, time bonus counting up over 1 s, time left, ring bonus, totals, grade) and
// steps a_zone_finish: it starts with the level-up or timeout sound, time_bonus starts the count, grade pauses until
// continue_pressed starts the outro, final_score holds it. Returns 1 until then.
int ZoneHud::Update(ZoneCar* zone_car) {
    int shown;
    int left;
    int ring_bonus;
    int total;
    int time_bonus;
    if (!layout) {
        return 0;
    }
    time_bonus = zone_car->timeBonus;
    shown = 0;
    ring_bonus = zone_car->ringBonus;
    left = time_bonus;
    total = zone_car->total;
    // Sum gate hits, animate the time-bonus countdown, and format total score and grade strings.
    int hits = 0;
    for (int k = 1; k < 4; k++) {
        hits += zone_car->hits[k];
    }
    SafeSprintf(score, 0x14, "%d", hits);
    if (time_bonus && start > 0.0f) {
        f32 now = gPhysicsTime;
        shown = LerpRange(0.0f, 1.0f, 0.0f, time_bonus + 0.5f, now - start);
        left = time_bonus - shown;
    }
    SafeSprintf(bonus, 0x14, "%d", shown);
    if (noBonus) {
        SafeStrCopy(timeLeft, "", 0x14);
        SafeStrCopy(bonusTitle, "", 0x14);
    } else {
        static LocString caps("ResultsOverlay:TIME_BONUS_CAPS");
        FormatTime(timeLeft, 0x14, 2, left);
        SafeStrCopy(bonusTitle, caps.Get(), 0x14);
    }
    SafeSprintf(ringBonusText, 0x14, "%d", ring_bonus);
    FormatIntegerBuffer(finalScoreText, 0x14, total);
    FormatIntegerBuffer(noBonusText, 0x14, total - time_bonus);
    int grade_index = FindGradeForScore(total);
    if (grade_index != -1) {
        SafeStrCopy(grade, GetGradeDisplayName(grade_index), 10);
    } else {
        SafeStrCopy(grade, "-", 10);
    }
    if (show_time_left) {
        accept_skip = 0;
    }
    // Pause on the grade until the player continues, then stop the outro on the final score.
    switch (state) {
    case 0:
        layout->Start(animId);
        if (strlen(failText)) {
            Show(timeoutSound);
        } else {
            Show(levelupSound);
        }
        if (time_bonus > 0) {
            Play(timeBonusSound);
        } else {
            Play(noTimeBonusSound);
        }
        state = 1;
        break;
    case 1:
        if (show_time_bonus && start < 0.0f) {
            start = gPhysicsTime;
        }
        if (show_time_bonus == 2 && !resultSoundPlayed) {
            resultSoundPlayed = 1;
            Play(resultSound);
        }
        if (show_grade) {
            layout->PauseAnim(animId);
            state = 2;
        }
        break;
    case 2:
        if (continue_pressed) {
            layout->Resume(animId);
            Play(transitionSound);
            state = 3;
        }
        break;
    case 3:
        if (show_final_score) {
            layout->PauseAnim(animId);
            state = 4;
        }
        break;
    case 4:
        break;
    }
    layout->Update();
    return state != 4;
}

// Does nothing; AppInit calls it.
void ZoneInit(void) {}

// Does nothing; AppShutdown calls it.
void ZoneShutdown(void) {}

// Makes the gate challenge master; CreateArenaMaster calls it for zone events.
GameMode* CreateZoneMaster(const RaceSetup* race) { return new ("ZoneMaster") ZoneMaster(race); }

// Loads the zonelite and zoneglow textures for the light wall.
Glow::Glow(void) {
    lite = LoadTextureByName("zonelite.tex", 0);
    glow = LoadTextureByName("zoneglow.tex", 0);
}

// Releases both light wall texture handles, lite first and glow second.
Glow::~Glow(void) {
    gxForgetTexture(lite);
    gxForgetTexture(glow);
}

// Draws a light wall through n points in color (zonelite.tex, zoneglow.tex); ZoneMaster::DrawHits calls it.
void Glow::Draw(ZoneVec3* pts, int n, int color) { DrawLightWall(pts, n, color, lite, glow); }


// Advances each active human car's gate progression, time bonuses, and completion state.
inline void ZoneMaster::UpdateCars(void) {
    for (int i = 0; i < nCars; i++) {
        ZoneCar* zone_car = GetCar(i);
        f32 now = GetZonePhysicsTime();
        if (zone_car->human && zone_car->done != 1 && GetTimeToGreenFlag() <= 0.0f) {
            if (!Paused(now) && !zone_car->gate && GetCarLap(i) > 0) {
                zone_car->gate = FirstGate(i);
                zone_car->SetWidth(GetRaceCarRec(i));
            }
            int finished = 0;
            if (zone_car->gate) {
                if (zone_car->bonusT < 0.0f) {
                    zone_car->bonusT = now;
                }
                // Check either bonus-ring gates or standard score gates (advancing level on quota).
                if (zone_car->gate->ring) {
                    switch (CheckGateCrossing(zone_car, i)) {
                    case 0:
                        break;
                    case 1:
                        zone_car->gate = NextGate(zone_car->gate);
                        break;
                    case 2: {
                        EventRing::Entry* e = events.a.Push();
                        e->bonus = gZoneTuning.ringTimeBonus;
                        e->time = now;
                        e->gate = zone_car->gate;
                        zone_car->ringBonus++;
                        zone_car->score++;
                        zone_car->gate = NextGate(zone_car->gate);
                        int k = ClampI(events.a.Count() - 1, 0, 4);
                        ringhit->SetPitch(gRingHitPitches[k]);
                        ringhit->Play();
                        break;
                    }
                    }
                } else {
                    switch (CheckGateCrossing(zone_car, i)) {
                    case 0:
                        break;
                    // A miss cannot drop the clock below 1.25 seconds or shorten a clock already below it
                    case 1:
                        zone_car->Miss();
                        zone_car->clock = MaxF(MinF(zone_car->clock, 1.25f), zone_car->clock - gZoneTuning.gatePenalty);
                        zone_car->gate = NextGate(zone_car->gate);
                        zone_car->hits[0]++;
                        if (!zone_car->time_missed_timer.Active()) {
                            missflag->Play();
                        }
                        if (time_penalty_timer.Active()) {
                            time_penalty += gZoneTuning.gatePenalty;
                        } else {
                            time_penalty_timer.Start();
                            time_penalty = gZoneTuning.gatePenalty;
                        }
                        break;
                    case 2: {
                        f32 add;
                        if (zone_car->gates == zone_car->streak && TimeBonusPoints(zone_car) == MaxBonus(level)) {
                            zone_car->streak++;
                        } else {
                            if (zone_car->streak > 0) {
                                zone_car->streak_end_timer.Start();
                            }
                            zone_car->streak = 0;
                        }
                        zone_car->OnGate();
                        ScoreGate(zone_car);
                        // Carry the gate index across the level change before stepping to the next gate
                        if (zone_car->gates == gZoneTuning.levelupGates) {
                            int idx = zone_car->gate - CurLevel()->gates;
                            finished = !NextLevel();
                            if (zone_car->streak == gZoneTuning.levelupGates) {
                                zone_car->perfectLevels++;
                                perfect_level_timer.Start();
                            }
                            zone_car->prev = zone_car->stats;
                            levelup->Play();
                            zone_car->ResetGates();
                            zone_car->gate = &CurLevel()->gates[idx];
                            zone_car->gate = NextGate(zone_car->gate);
                        } else {
                            zone_car->gate = NextGate(zone_car->gate);
                            fcount->Play();
                        }
                        add = gZoneTuning.lifeBoostFactor * CurLevel()->timeScale;
                        zone_car->clock += add;
                        if (time_gain_timer.Active()) {
                            time_gain += add;
                        } else {
                            time_gain_timer.Start();
                            time_gain = add;
                        }
                        break;
                    }
                    }
                }
                // Tick down the clock, never below 0.5 s while the truck is crashing (IsCrashing), so the time can't
                // run out in a crash; drain the time bar if sudden death is on; outside sudden death, empty the time
                // bar when the clock reaches 0. Then pop expired ring bonuses.
                zone_car->clock = MaxF(IsCrashing(GetRaceCarRec(i)) ? 0.5f : 0.0f, zone_car->clock - kFrameTime);
                if (!zone_car->AddTime(-kFrameTime) && !missflag->Playing()) {
                    missflag->Play();
                }
                if (!gZoneSuddenDeath && NearZero(zone_car->clock)) {
                    zone_car->timeLeft = 0.0f;
                }
                if (events.a.Get(0)) {
                    while (events.a.Get(0) && events.a.Get(0)->Expired(now)) {
                        expired_bonus += events.a.Get(0)->bonus;
                        events.a.Pop();
                    }
                    if (expired_bonus > 0.0f) {
                        expired_bonus_timer.Start();
                    }
                } else if (!expired_bonus_timer.Active()) {
                    expired_bonus = 0.0f;
                }
            }
            if (perfect_level_timer.Active() && level_timer.Active()) {
                level_timer.Start();
            }
            // The run ends if NextLevel failed, level equals highestLevel or timeLeft is near zero. The
            // score gains Floor(clock). The lives check cannot fire because lives stays at 3.
            if (finished || NearZero(zone_car->timeLeft) || gZoneTuning.highestLevel == level || zone_car->lives < 0) {
                if (NearZero(zone_car->timeLeft)) {
                    hud.SetTimedOut();
                } else {
                    hud.SetComplete();
                }
                zone_car->done = 1;
                zone_car->doneT = now;
                zone_car->timeBonus = Floor(zone_car->clock);
                zone_car->score += zone_car->timeBonus;
                PushRaceScoreAndGrade(i, zone_car->score, FindGradeForScore(zone_car->score));
                RecordAwardRaceTime(i, 1, zone_car->clock);
                if (zone_car->human) {
                    SetTotal(i);
                }
            }
        }
        SetHumanRating(i);
    }
}

// The first update under 6.75 s to green sets prerace_started even if replay or a missing sound blocks play. Then runs
// UpdateCars, or once done counts results_delay down to 0 and, at 0, updates the hud for the car of player 0.
inline void ZoneMaster::Update(void) {
    f32 t = GetTimeToGreenFlag();
    if (!prerace_started && t < 6.75f) {
        prerace_started = 1;
        if (prerace && !IsReplayScreenActive()) {
            prerace->Play();
        }
    }
    if (!IsDone()) {
        UpdateCars();
    } else {
        results_delay = MaxF(0.0f, results_delay - kFrameTime);
        if (FAbs(results_delay) <= FLT_EPSILON) {
            int car = GetPlayerCarIndex(0);
            hud.Update(&cars[car]);
        }
    }
}


// Clears sudden death, debugContinue and nextGate; settles each level's gates on the ground, sets each gate's t to its
// centre's distance along the centerline and sorts them by t; then goes back to level 0, clears the timers, resets
// each car, the ring events and the HUD, sets results_delay to 1.5 and stops the prerace sound.
inline void ZoneMaster::Reset(void) {
    IdealFollower* centerline;
    int level_index;
    ZoneLevel* level_data;
    int j;
    Gate* gate;
    gZoneSuddenDeath = 0;
    debugContinue = 0;
    nextGate = 0;
    for (level_index = 0; level_index < levels->n; level_index++) {
        level_data = &levels->levels[level_index];
        for (j = 0; j < level_data->n; j++) {
            gate = &level_data->gates[j];
            gate->Settle();
            ZoneVec3 mid = gate->Center();
            centerline = GetUtilCenterline();
            V2C q(mid.x, mid.z);
            gate->t = LocateOnRacingLine(centerline, &q).Dist();
        }
        qsort(level_data->gates, level_data->n, sizeof(Gate), (int (*)(const void*, const void*))CompareGateTimes);
    }
    level = 0;
    level_timer.start = -999.0f;
    perfect_level_timer.start = -999.0f;
    time_gain_timer.start = -999.0f;
    time_penalty_timer.start = -999.0f;
    expired_bonus_timer.start = -999.0f;
    level_color = GetZoneLevelColor(0);
    for (int i = 0; i < nCars; i++) {
        cars[i].Reset();
    }
    events.a.tail = 0;
    events.a.head = 0;
    hud.ResetState();
    results_delay = 1.5f;
    StopSound(prerace);
    prerace_started = 0;
}

// Draws the HUD as in the race; DrawArenaReplayOverlay calls it.
inline void ZoneMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

// Sets the standings' count to nCars, player_count to nHumans, leader_done to IsDone() and isRingChallenge to 0; each
// car's entry gets status 0, its place from the deity car state and its zone score.
inline void ZoneMaster::FillResults(RaceStandings* results) {
    int i;
    results->count = nCars;
    results->player_count = nHumans;
    results->leader_done = IsDone();
    results->isRingChallenge = 0;
    for (i = 0; i < nCars; i++) {
        RaceResultEntry* entry = &results->entries[i];
        entry->status = 0;
        entry->place = GetDeityCarByIndex(i)->State()->place;
        entry->score = cars[i].score;
    }
}

// Sets results_locked, which nothing reads; LockArenaResults (from LockRaceResults) calls it.
inline void ZoneMaster::LockResults(void) { results_locked = 1; }

// Clears results_locked, which nothing reads; UnlockArenaResults calls it.
inline void ZoneMaster::UnlockResults(void) { results_locked = 0; }

// Overlay flags 0x1008 for every player; GetArenaOverlayFlags returns them.
inline int ZoneMaster::GetOverlayFlags(int p) { return 0x1008; }

// Makes the zone task manager; InitDeity stores it in gDeityAI.
inline CSubTaskMgr* ZoneMaster::CreateDeityTaskMgr(void) { return CreateZoneSubTask(); }

// Puts respawn on racing line 0 at len[0] - 25.0f - 35.0f along it, with velocity Mph(10.0f) along its facing and
// mode 1; returns 1. idx and c are not used.
inline int ZoneMaster::GetStartPosition(Respawn* respawn, int idx, int c) {
    CenterLine it;
    IdealLineRes* path;
    it.SetLine(GetRacingLines()->GetRacingLine(0));
    path = it.line;
    PlaceCarAtLineOffset(respawn, &it, 0.0f, path->len[0] - 25.0f - 35.0f);
    ScaleVector(&respawn->vel, respawn->place.rot.z, Mph(10.0f));
    respawn->mode = 1;
    return 1;
}

// Only active human cars lose their gate, combo and streak here.
// Every car passes through to GameMode::RespawnCar.
inline void ZoneMaster::RespawnCar(int car) {
    ZoneCar* zone_car = &cars[car];
    if (zone_car->human && IsCarActive(car)) {
        zone_car->gate = 0;
        zone_car->EndCombo();
        zone_car->EndStreak();
    }
    GameMode::RespawnCar(car);
}

// Respawns the car with RespawnCar, ignoring place; PhysPath_ASE and CrashMode::Update call it.
inline void ZoneMaster::RespawnCarNearPlace(int car, int b) { RespawnCar(car); }

// Unused: (see top) calls Save on each layout in order, for 's'; the game key map sends uppercase 'S' instead.
inline void ZoneMaster::SaveLayouts(void) {
    for (int i = 0; i < layouts.count; i++) {
        layouts[i]->Save();
    }
}

// Unused: (see top) calls ToggleEdit on each layout in order, for 'e', which no pad sends.
inline void ZoneMaster::ToggleLayoutEdit(void) {
    for (int i = 0; i < layouts.count; i++) {
        layouts[i]->ToggleEdit();
    }
}

// Of its keys only 'X' arrives: it sets debugContinue and continue_pressed (HUD state 2) when the results can continue,
// or, in HUD state 1 within 1 s of the time-bonus count starting, skips the results to their end. Returns 0.
// Unused (see top): 's' saves the layouts, 'e' toggles their editing, tab flips tabToggle, 'r' DebugPrints a "Zone"
// entry at car 0.
inline int ZoneMaster::HandleKey(int p, int key) {
    if (key == 's') {
        SaveLayouts();
    } else if (key == 'e') {
        ToggleLayoutEdit();
    } else if (key == 9) {
        tabToggle = (tabToggle + 1) % 2;
    }
    if (CanContinue() && key == 'X') {
        debugContinue = 1;
    }
    if (key == 'r') {
        CarBody* truck = GetRaceCarRec(0);
        V2C tan;
        f32 half;
        f32 len;
        DebugPrint(";;;ring loc @ %d", gPhysicsFrame);
        DebugPrint("table Zone");
        DebugPrint("\tring_y %.2f", truck->mtx.pos.y);
        DebugPrint("\tcenter %.2f,%.2f", truck->mtx.pos.x, truck->mtx.pos.z);
        tan.SetXZ(truck->vel);
        half = PSVECDistance(&levels->levels->gates->a, &levels->levels->gates->b) * 0.5f;
        len = sqrt(Len2(tan.x, tan.y));
        f32 mag = (f32)__fabs(len);
        if (!(mag <= FLT_EPSILON)) {
            ScaleVector2f(&tan, &tan, half / len);
        }
        DebugPrint("\ttan %.2f, %.2f", tan.x, tan.y);
        DebugPrint("end");
    }
    if (key == 'X') {
        if (CanContinue()) {
            if (hud.State() == 2) {
                hud.continue_pressed = 1;
            }
        } else if (hud.state != 0) {
            f32 now = gPhysicsTime;
            if (hud.State() == 1 && !hud.noBonus && hud.start > 0.0f && now - hud.start < 1.0f) {
                hud.noBonus = 1;
                if (hud.layout) {
                    hud.layout->SkipToEnd();
                }
                StopSound(hud.timeBonusSound);
                StopSound(hud.noTimeBonusSound);
                StopSound(hud.levelupSound);
                StopSound(hud.timeoutSound);
                hud.start = gPhysicsTime - 1.0f;
                hud.accept_skip = 0;
            }
        }
    }
    return 0;
}

// Pre-race intro by the time to the green flag: below 6.75 s the score overlays, the "STARS_NEEDED" heading and the
// passing grade's score (blended in from 5.95 to 5.65 s); below 5.5 s the stop watch, "TIME_LIMIT" and view car 0's
// clock (blended in from 4.7 to 4.4 s); none while a tutorial task runs. Below 4.4 s it also updates the dash helper.
inline int ZoneMaster::DrawIntro(int view) {
    f32 t = GetRaceProgress()->time;
    f32 t0 = 6.75f;
    f32 t1 = t0 - 0.8f;
    f32 t2 = t1 - 0.3f;
    f32 t3 = t2 - 0.15f;
    f32 t4 = t3 - 0.8f;
    f32 t5 = t4 - 0.3f;
    TextElem* text_elem = mainLyt->Find("intro_head_0");
    TextElem* intro_head = mainLyt->Find("intro_head_1");
    if (t < t5) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
        if (t < t0) {
            f32 a = LerpRange(t1, t2, 0.0f, 1.0f, t);
            TextElem* star_body_start = mainLyt->Find("star_body_0");
            TextElem* star_body_end = mainLyt->Find("star_body_1");
            DrawScoreOverlays(GetViewCar(view), 0);
            if (text_elem && intro_head && star_body_start && star_body_end) {
                char buf[0x14];
                TextElem it;
                text_elem->DrawBlendedElement(intro_head, Ease(a), GetLocalizedString("PreRaceOverlay:STARS_NEEDED"));
                FormatIntegerBuffer(buf, 0x14, GetGradeScoreThreshold(GetPassingGrade()));
                it = *star_body_start;
                it.pos.x -= GetTextElemWidth(&it, buf) * 0.5f;
                it.DrawBlendedElement(star_body_end, Ease(a), buf);
            }
        }
        if (t < t3) {
            f32 a;
            TextElem* time_body;
            TextElem* big_timer;
            DrawLayoutArtByName(mainLyt, "stop_watch_art", "stop_watch_artset", 0);
            a = LerpRange(t4, t5, 0.0f, 1.0f, t);
            time_body = mainLyt->Find("time_body_0");
            big_timer = mainLyt->Find("big_timer");
            if (text_elem && intro_head && time_body && big_timer) {
                char buf[0x14];
                TextElem it;
                text_elem->DrawBlendedElement(intro_head, Ease(a), GetLocalizedString("PreRaceOverlay:TIME_LIMIT"));
                f32 t = GetCar(GetViewCar(0))->clock;
                FormatRaceTime(buf, 0x14, t);
                it = *time_body;
                it.pos.x += GetTextElemWidth(&it, buf) * 0.5f;
                it.DrawBlendedElement(big_timer, Ease(a), buf);
            }
        }
    }
    return 1;
}

// 7.75 s of intro; GetArenaIntroTime returns it.
inline f32 ZoneMaster::GetIntroTime(void) { return 7.75f; }

// 1, so ClosureOverlay::Draw and DrawContinue treat the event as having a closure screen.
inline int ZoneMaster::HasClosure(void) { return 1; }

// Opens the gate-challenge HUD overlay and loads its ArtAnim layout.
inline void ZoneHud::Open(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Init();
    Reset();
}

// Opens the HUD; InitRaceOverlays calls it.
inline void ZoneMaster::LoadOverlays(void) { hud.Open(); }

// Resets the HUD state (ResetState); ZoneHud::Open calls it.
inline void ZoneHud::Reset(void) { ResetState(); }


// Binds the a_zone_finish.val animation fields, seeds default text strings
// and requests the six gate-challenge result sounds for ZoneHud::Open.
inline void ZoneHud::Init(void) {
    ValueBinding b[] = {
        MakeIntCmd("time_left", &show_time_left),
        MakeIntCmd("time_bonus", &show_time_bonus),
        MakeIntCmd("grade", &show_grade),
        MakeIntCmd("final_score", &show_final_score),
        CreateCommandWithText("gate_count", score),
        CreateCommandWithText("time_bonus", bonus),
        CreateCommandWithText("time_bonus_title_caps", bonusTitle),
        CreateCommandWithText("ring_bonus", ringBonusText),
        CreateCommandWithText("final_score", finalScoreText),
        CreateCommandWithText("grade", grade),
        CreateCommandWithText("final_score_no_time_bonus", noBonusText),
        CreateCommandWithText("time_left", timeLeft),
        CreateCommandWithText("challenge_complete_1", challengeComplete1),
        CreateCommandWithText("challenge_complete_2", challengeComplete2),
        CreateCommandWithText("out_of_time_message", failText),
        MakeModelIntCmd("difficulty_level", &level),
        gBindingEnd,
    };
    SafeStrCopy(noBonusText, "100", 0x14);
    SafeStrCopy(bonus, "50", 0x14);
    SafeStrCopy(finalScoreText, "150", 0x14);
    FormatTime(timeLeft, 0x14, 2, 15.0f);
    level = GetDifficultyLevel() + 1;
    animId = layout->Add("a_zone_finish.val", b);
    timeBonusSound = CreateSound2D("pr_gatechal1.sfx", kSndClassCountdown);
    noTimeBonusSound = CreateSound2D("pr_gatechal1_nobonus.sfx", kSndClassCountdown);
    resultSound = CreateSound2D("pr_gatechal2.sfx", kSndClassCountdown);
    transitionSound = CreateSound2D("pr_transition.sfx", kSndClassCountdown);
    levelupSound = CreateSound2D("levelup.sfx", kSndClassCountdown);
    timeoutSound = CreateSound2D("timeout.sfx", kSndClassCountdown);
}

// Deletes the HUD layout and its six result sounds (ZoneHud::Clear); ShutdownRaceOverlays calls it.
inline void ZoneMaster::UnloadOverlays(void) { hud.Clear(); }
