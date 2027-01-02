// Excite Race rates nine stunts per racing truck. Going backwards along the course over 16 km/h for 30 straight ticks
// resets runs and stops rating until that streak ends. Only NICE CRASH rates a wreck or starts a pop-up during one.
// Rank gives 0-5 stars. AIR, DRIFT, TREE RUN, RINGS and AIR SPIN show stars as they build. AIR and DRIFT only show past
// 30.5 m and 15 m. Queued awards survive wrecks and count after 1.25 s on display or at the finish. AI trucks score
// unseen. AIR (all wheels up) pays 1-5 stars at 122/204/286/368/450 m. DRIFT needs 50/90/130/170/210 m, truck speed
// over 5 m/s, sideways speed over 35% of that to start or 15% to continue, and under 0.5 s airborne. Both pay at the
// end or at five stars. So do these three combos. Each count restarts the timer. TREE RUN pays 1-5 stars for 2-6 close
// tree passes over 100 mph (2.5 s, quick repeats excluded). RINGS counts 1-5 for players (2 s). TRUCK THROW counts 1-5
// rivals tossed aloft for a second by your "?" bubble's rising ground (0.5 s). AIR SPIN pays 1/3/5 for 1/2/3+ spins per
// run. JUMP COMBO pays 0/1/2/3/4/5 then 1 again per Turbo Jump (tap turbo on a jump). Over 0.8 s grounded breaks the
// chain. TRUCK SMASH keeps each rival's hardest hit until that rival wrecks or goes 0.3 s without another hit. Hits
// scored on one tick share one award. The hardest sets rank (1000/4000/7000/10000/13000 for 1-5). Only the last of
// those rivals checked can force five by wrecking. NICE CRASH pays one for damage over 100 checked once just past
// 0.1 s. Wrecks and tree hits clear ongoing displays and reset runs. The first tree hit per turbo instead scores ranked
// runs and lets spins continue. Smash timers and NICE CRASH survive resets. Unused in the US: boost-area AIR (no
// event), drift sound, blips, the count-up loop, the stunt report and six of the fifteen stunt types.
#include "game/actseq.h"
#include "game/amaster.h"
#include "game/achieve.h"
#include "game/betarace.h"
#include "game/mem.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/awards.h"
#include "game/stattype.h"
#include "game/ground.h"
#include "game/replay.h"
#include "game/csreplay.h"
#include "game/tutorial.h"
#include "game/difficulty.h"
#include "game/phystask.h"
#include "game/world.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/sound.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/round.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/stopsound.h"
#include "game/deity.h"
#include "game/aicar.h"
#include "game/uidraw.h"
#include "game/heightfld.h"

// Returns the car's speed magnitude for steering input and air or drift distance accumulation.
inline f32 CarBody::Speed(void) const { return speed; }

// Returns the number of grounded wheels. Zero means airborne and the ring challenge tests for more than one.
inline s32 CarBody::Air(void) const { return groundedWheels; }

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))


// The HUD's stunt pop-up and a results line (StuntDisplay), and what hands them out (StuntFactory: the HUD,
// the results list).
#include "game/stuntdisp.h"

// Something told about every awarded stunt (the only one is the tutorial's StuntChallenge).
#include "game/stuntwatch.h"
#include "game/clamp01.h"
#include "game/cartypes.h"
#include "game/stunttype.h"
#include "game/stunts.h"

// True when x is 0 but for rounding. nearzero.h has the same test in another spelling; both exist in the game.
inline int NearZero(f32 x) {
    f64 d = __fabs(x);
    if ((f32)d <= FLT_EPSILON) {
        return 1;
    }
    return 0;
}



// Rank-table keys by stunt type (Tracker::Type). No tracker is built for types 1, 2, 5, 6, 8 or 11 (nice_landing,
// offroad, turbo_close_call, high_speed, roll, car_hit_car), so they never score (see top); a tutorial's car_hit_car
// finds 11, and tutorial.cpp counts type 12 for it.
const char* gStuntNames[15] = {
    "air", "nice_landing", "offroad", "drift", "close_call", "turbo_close_call", "high_speed", "360",
    "roll", "car_throw", "jump_combo", "car_hit_car", "car_hit_car", "crash", "ring",
};

f32 gCloseCallSpeed = 100.0f;  // close-call speed

const char* gStuntLabels[16] = {
    "Stunt:AIR",       "Stunt:LANDING_BOOST", "Stunt:OFFROAD",   "Stunt:DRIFT",       "Stunt:TREE_RUN",
    "Stunt:TURBO_TREE_RUN", "Stunt:HISPEED",  "Stunt:360",       "Stunt:ROLL",        "Stunt:CAR_THROW",
    "Stunt:JUMP_COMBO", "Stunt:CAR_HIT_CAR",  "Stunt:CAR_WRECK", "Stunt:CRASH",       "Stunt:RING",
    0,
};

const char* gSuperStuntLabels[15] = {
    "Stunt:SUPER_AIR",        "Stunt:SUPER_LANDING_BOOST", "Stunt:SUPER_OFFROAD",
    "Stunt:SUPER_DRIFT",      "Stunt:SUPER_TREE_RUN",      "Stunt:SUPER_TURBO_TREE_RUN",
    "Stunt:SUPER_HISPEED",    "Stunt:SUPER_360",           "Stunt:SUPER_ROLL",
    "Stunt:SUPER_CAR_THROW",  "Stunt:SUPER_JUMP_COMBO",    "Stunt:SUPER_CAR_HIT_CAR",
    "Stunt:SUPER_CAR_WRECK",  "Stunt:SUPER_CRASH",         "Stunt:SUPER_RING",
};

const char* gStuntFinalStatsLabels[15] = {
    "Stunt:FINAL_STATS_AIR",        "Stunt:FINAL_STATS_LANDING_BOOST", "Stunt:FINAL_STATS_OFFROAD",
    "Stunt:FINAL_STATS_DRIFT",      "Stunt:FINAL_STATS_TREE_RUN",      "Stunt:FINAL_STATS_TURBO_TREE_RUN",
    "Stunt:FINAL_STATS_HISPEED",    "Stunt:FINAL_STATS_360",           "Stunt:FINAL_STATS_ROLL",
    "Stunt:FINAL_STATS_CAR_THROW",  "Stunt:FINAL_STATS_JUMP_COMBO",    "Stunt:FINAL_STATS_CAR_HIT_CAR",
    "Stunt:FINAL_STATS_CAR_WRECK",  "Stunt:FINAL_STATS_CRASH",         "Stunt:FINAL_STATS_RING",
};

f32 gStuntScoreScale[kRaceCarSlots];  // per-car score scale
static FixedSimpleArray<StuntWatcher*, 8> gStuntWatchers;

struct Rank {
    // Zeros just the occurrence count in each reserved rank record. Rank loading fills the remaining fields.
    Rank(void) { memset(this, 0, 4); }
    // count: results at this rank; natural: those worth exactly pts. Only the unused Dump reads both.
    s32 count;       // offset 0x0
    // Results at this rank with nonzero points.
    s32 scored;      // offset 0x4
    s32 natural;     // offset 0x8
    f32 total;       // offset 0xC
    // The rank's listed points.
    f32 pts;         // offset 0x10
    // The value at which the next rank starts; -1 on the top rank (First and Last pass over negative values).
    s32 thresh;      // offset 0x14
    // The adjective and a space; only the unused Dump reads it.
    char adj[0x20];  // offset 0x18
};

void NotifyStuntWatchers(s32 type, int car, int rank);

namespace {
struct RankTable : FixedSimpleArray<struct Rank, 10> {
    // Counts every result. Of the scores that pass the nonzero test,
    // those close to the rank's listed points also count as natural.
    void Score(int rank_index, f32 points) {
        data[rank_index].count++;
        if (!NearZero(points)) {
            data[rank_index].scored++;
            if (NearZero(points - data[rank_index].pts)) {
                data[rank_index].natural++;
            }
        }
        data[rank_index].total += points;
    }
    // Sums the scored counts across ranks.
    int NumScored(void) const {
        int n = 0;
        for (int i = 0; i < count; i++) {
            n += data[i].scored;
        }
        return n;
    }
    // Sums the point totals across ranks.
    f32 TotalPoints(void) const {
        f32 total = 0.0f;
        for (int i = 0; i < count; i++) {
            total += data[i].total;
        }
        return total;
    }
    // Unused tracker dump. Would send per-rank counts, unscored counts and points, then totals, to silent DebugPrint.
    void Dump(void) {
        DebugPrint("   Rank         Count   Unscored   Natural   Score");
        DebugPrint("--------------------------------------------------");
        f32 total = 0.0f;
        int count = 0;
        int scored = 0;
        for (int i = 0; i < Count(); i++) {
            struct Rank* r = At(i);
            DebugPrint("%d: %-12.12s %3d     %4d       %3d       %10.0f", i, r->adj, r->count, r->count - r->scored,
                        r->natural, r->total);
            total += r->total;
            count += r->count;
            scored += r->scored;
        }
        DebugPrint("Total count: %d (%d unscored) (%.0f points)", count, count - scored, total);
    }
    // Zeroes the per-rank count, scored, natural and total counters for
    // all entries in the rank table.
    void Clear(void) {
        int i;
        for (i = 0; i < count; i++) {
            data[i].count = 0;
            data[i].scored = 0;
            data[i].natural = 0;
            data[i].total = 0.0f;
        }
    }
    // Returns the first non-negative threshold in the rank table, or 0 if
    // none exists.
    s32 First(void) const {
        int i;
        for (i = 0; i < count; i++) {
            if (data[i].thresh >= 0) {
                return data[i].thresh;
            }
        }
        return 0;
    }
    // Returns the last non-negative threshold in the rank table, or 0 if
    // none exists.
    s32 Last(void) const {
        int i = count;
        while (i-- > 0) {
            if (data[i].thresh >= 0) {
                return data[i].thresh;
            }
        }
        return 0;
    }
};
}  // namespace

// The count-up sounds (defined below).
struct CountSound;

// Tracker: one stunt kind, with its rank table, point tally and HUD pop-up. Meter is one car's stunt meter
// (game/stuntdisp.h): the tracker array below and every tracker implement it.
namespace {
class Tracker : public Meter {
public:
    // Starts with no ranks or popup and stores the car index and the HUD factory.
    Tracker(StuntFactory* factory, int car_index) {
        ranks.count = 0;
        car = car_index;
        hud = factory;
        popup = 0;
    }
    // Allows virtual deletion of each stunt tracker without adding cleanup in the common base.
    virtual ~Tracker(void) {}
    // Clears each loaded rank's tally and point total while keeping its threshold, point value and label.
    virtual void Init(void) { ranks.Clear(); }

    // Counts loaded ranks including the negative threshold row, so the last rank index is one less.
    int NumRanks(void) const { return ranks.count; }
    // Sets rank 1 as the first rank eligible for base points and the display's ready flag.
    virtual int FirstRank(void) const { return 1; }  // 0x4C
    // Returns zero below FirstRank and the indexed rank's points otherwise, without checking the upper bound.
    virtual f32 Points(int rank) const {             // 0x50
        if (rank >= FirstRank()) {
            return ranks.data[rank].pts;
        }
        return 0.0f;
    }
    // Finds the first rank whose threshold exceeds the score or is negative, falling back to rank zero if none matches.
    virtual int FindRank(s32 score) const { return Find(score); }  // 0x54
    // Returns the first rank index whose threshold exceeds score or is
    // negative, or 0 if no entry matches.
    int Find(s32 score) const {
        for (int i = 0; i < ranks.count; i++) {
            s32 t = ranks.data[i].thresh;
            if (score < t || t < 0) {
                return i;
            }
        }
        return 0;
    }
    virtual s32 Value(void) const = 0;                          // 0x58
    // Looks up the current rank from the tracker's integer stunt value.
    virtual int Rank(void) const { return FindRank(Value()); }  // 0x5C
    // Refresh, Score and Fill use the rank plus the fraction of the way to
    // the next threshold. The last rank has no fractional part.
    virtual f32 Progress(void) const {                          // 0x60
        int r = Rank();
        f32 f = 0.0f;
        if (r < ranks.count - 1) {
            s32 lo = r > 0 ? ranks.data[r - 1].thresh : 0;
            s32 v = Value();
            f32 cur = v - lo;
            f32 span = ranks.data[r].thresh - lo;
            if (span > 0.0f) {
                f = cur / span;
            }
        }
        return r + f;
    }
    // Looks up the localized stunt name for the regular popup text using the tracker's stunt type.
    virtual const char* Label(void) const { return GetLocalizedString(gStuntLabels[Type()]); }       // 0x64
    // Looks up the localized super label by stunt type for a popup when the scaled score is not near zero.
    virtual const char* SuperLabel(void) const { return GetLocalizedString(gSuperStuntLabels[Type()]); }  // 0x68
    // Looks up the localized stunt label for a row of final race statistics.
    virtual const char* StatsLabel(void) const { return GetLocalizedString(gStuntFinalStatsLabels[Type()]); }  // 0x6C
    // Returns the rank table key by stunt type. Both car hit and car wreck map to car_hit_car.
    virtual const char* Name(void) const { return gStuntNames[Type()]; }                     // 0x70
    // Unused without boost areas. Would give the first nonnegative threshold (122 for air), or zero if none.
    virtual s32 MinThresh(void) const { return ranks.First(); }  // 0x74
    // Unused without boost areas. Would give the last nonnegative threshold (450 for air), or zero if none.
    virtual s32 MaxThresh(void) const { return ranks.Last(); }  // 0x78
    virtual s32 Type(void) const = 0;  // 0x7C
    // Requests a HUD popup only when the tracker has none, keeping any current handle.
    virtual void Show(void) {    // 0x80
        if (!popup) {
            popup = hud->Alloc();
        }
    }
    // Calls Stop on the current popup if present and clears the tracker pointer to it.
    virtual void Hide(void) {  // 0x84
        if (popup) {
            popup->Stop();
            popup = 0;
        }
    }
    // Updates an existing stunt popup's label, type and progress. Reaching
    // the first rank marks it ready. Falling below it leaves readiness alone.
    virtual void Refresh(void) {  // 0x88
        if (popup) {
            popup->Text1("%s", Label());
            popup->SetType(Type());
            popup->SetValue(Progress());
            if (Rank() >= FirstRank()) {
                popup->SetReady(1);
            }
        }
    }
    // Scales the points by score_scale and gStuntScoreScale (both 1 in the US, so stars = rank) and puts them on the
    // pop-up. Rank scoring and watcher notification also run without a popup.
    virtual void Score(f32* pts) {  // 0x8C
        *pts *= GetDifficultyFloat("score_scale");
        *pts *= gStuntScoreScale[car];
        if (popup && !NearZero(*pts)) {
            char buf[0x10];
            popup->Text2("%s", FormatNumberWithCommas(buf, sizeof(buf), *pts));
            popup->SetType(Type());
            popup->SetPoints(*pts);
            popup->Text1("%s", Label());
            popup->Text0("%s", SuperLabel());
            popup->SetValue(Progress());
            if (Rank() >= FirstRank()) {
                popup->SetReady(1);
            }
        }
        ranks.Score(Rank(), *pts);
        NotifyStuntWatchers(Type(), car, Rank());
    }
    // Unused tracker dump. Sends the label and rank details to DebugPrint, which produces no output here.
    void Dump(void) {
        DebugPrint("\r\n%s:", Label());
        ranks.Dump();
    }
    // TrackerArray requests a results line for each stunt. An available line
    // gets the scored count, total points and rank progress.
    virtual void Fill(StuntFactory* factory) const {
        int n = ranks.NumScored();
        StuntDisplay* line = factory->Alloc();
        if (line) {
            char buf[0x10];
            line->Text0("%s", StatsLabel());
            line->Text1("%d", n);
            line->SetType(Type());
            s32 pts = ranks.TotalPoints();
            line->Text2("%s", FormatNumberWithCommas(buf, sizeof(buf), pts));
            line->SetPoints(pts);
            line->SetValue(Progress());
            if (Rank() >= FirstRank()) {
                line->SetReady(1);
            }
        }
    }
    // Provides an empty start hook before the meter resets for sustained backward travel.
    virtual void Start(const CarBody* rc) {}
    // Skips rating a damaged car by default. The crash score tracker opts in.
    virtual int RatesWhileWrecked(void) const { return 0; }  // 0x90
    // Contributes false to the meter's turbo reentry check unless the tracker overrides it.
    virtual s32 Total(void) const { return 0; }

    s32 car;                                 // offset 0x4
    RankTable ranks;                         // offset 0x8
    StuntFactory* hud;                           // offset 0x244
    // The HUD line while shown, else 0.
    StuntDisplay* popup;                          // offset 0x248
};
}  // namespace

struct Blip {
    // Unused because neither timed tracker installs a blip. Would clear the word at offset 8 after a ranked distance.
    void Clear(void) { x8 = 0; }
    u8 pad0[0x8];
    // Only ever cleared, and no Blip is made: every blip pointer stays 0.
    s32 x8;  // offset 0x8
};

// Leaves the car pointer unchanged before timed and counted stunts settle at race finish.
inline void Unused(const CarBody** p) {}

// A stunt that lasts: air, drift. Scored by the distance covered during it (speed times the frame time each frame, so
// metres) when it ends, or at once on reaching the top rank.
namespace {
class TimedTracker : public Tracker {
public:
    void StopTimed(const CarBody* race_car, int achievement);
    // AirTracker and DriftTracker supply the minimum distance and stat. Both start
    // with a multiplier of one.
    TimedTracker(StuntFactory* h, int c, f32 min, StatType stat) : Tracker(h, c) {
        this->stat = stat;
        minDistance = min;
        mult = 1.0f;
        sound_volume = 305.0f;
        popup = 0;
        blip = 0;
    }
    // Adds no shared cleanup when an air or drift tracker is destroyed.
    virtual ~TimedTracker(void) {}
    // AirTracker and DriftTracker clear the distance counters and hide any popup here.
    virtual void Init(void) {
        Tracker::Init();
        distance = 0.0f;
        unreported_distance = 0.0f;
        since = 0.0f;
        stuntDist = 0.0f;
        Hide();
    }
    // Calls Finish only for a positive tracked distance, leaving the scoring threshold to Finish.
    virtual void Stop(const CarBody* rc) {
        if (distance > 0.0f) {
            Finish(rc);
        }
    }
    // Rate and Reset clear pending distance above the minimum and record it if a stat is set.
    void FlushStat(void) {
    if (unreported_distance > minDistance) {
        if (stat) {
            RecordAwardStat(stat, car, unreported_distance);
        }
        unreported_distance = 0.0f;
    }
}
    // Stop, Rate, Crash and StopTimed finish a timed stunt here. Both distances
    // clear even when the stunt earns no points.
    f32 Finish(const CarBody* rc) {
    f32 pts = 0.0f;
    if (distance > minDistance && Rank() > 0) {
        pts = Points(Rank()) * mult;
        Score(&pts);
        Hide();
    }
    if (!NearZero(pts)) {
        Ended(distance);
    }
    distance = 0.0f;
    stuntDist = 0.0f;
    since += kFrameTime;
    return pts;
}
    // Clears distance, calls FlushStat, then clears stuntDist.
    virtual void Reset(void) {
        Hide();
        distance = 0.0f;
        FlushStat();
        stuntDist = 0.0f;
        since = kFrameTime;
    }
    // Truncates the accumulated air or drift distance to an integer for ranking and progress.
    virtual s32 Value(void) const { return distance; }
    virtual int InProgress(const CarBody* rc) = 0;  // 0x94
    // Does nothing when a drift earns points. The air tracker overrides this hook to remember the distance.
    virtual void Ended(f32 d) {}               // 0x98

    // TimedTracker adds speed times frame time while the stunt continues without damage.
    // At the end or top rank, Finish scores only above the minimum distance with a positive rank.
    virtual f32 Rate(const CarBody* race_car) {
        f32 r = 0.0f;
        if (NearZero(((CarBody*)race_car)->Damage()) && InProgress(race_car)) {
            if (distance > minDistance) {
                Show();
            }
            f32 d = kFrameTime * race_car->Speed();
            distance += d;
            unreported_distance += d;
            stuntDist += d;
            Refresh();
            if (distance > minDistance && Rank() > 0) {
                since = 0.0f;
                if (blip) {
                    blip->Clear();
                }
            }
            r = 0.0f;
        } else if (NearZero(since)) {
            r = Finish(race_car);
        } else {
            Hide();
            since += kFrameTime;
            FlushStat();
        }
        if (Rank() == NumRanks() - 1) {
            r = Finish(race_car);
        }
        return r;
    }
    // Finishes air or drift on a tree hit flagged to affect the meter. Distance and rank gate scoring.
    virtual void Crash(const CarBody* rc) { Finish(rc); }

    // A stunt shows and scores only past this distance.
    f32 minDistance; // offset 0x24C
    // Always 1.
    f32 mult;    // offset 0x250
    // Never heard: only DriftTracker reads it, under a snd that is null.
    f32 sound_volume;    // offset 0x254
    // 0 while a ranked stunt has yet to be finished, else it counts seconds up.
    f32 since;   // offset 0x258
    f32 distance; // offset 0x25C
    // Distance not yet given to stat; flushed once it passes minDistance.
    f32 unreported_distance;    // offset 0x260
    // Never read.
    f32 stuntDist;  // offset 0x264
    // The award stat fed with the distance; 0 for none.
    StatType stat;  // offset 0x268
    // Always 0, so never cleared.
    Blip* blip;  // offset 0x26C
};
}  // namespace

int IsAiCar(int car);

// AIR: metres covered with no wheel down. Only with event type bit 0x200000 (in no US event: see top) would it score
// just on a boost-area landing, doubled by a good one (kAwardGoodLanding).
namespace {
class AirTracker : public TimedTracker {
public:
    AirTracker(StuntFactory* h, int c, struct CountSound* cs);
    // With race type bit 0x200000, only a boost-area landing earns air
    // points. The good landing bonus doubles those points.
    virtual f32 Points(int rank) const {
        f32 p = Tracker::Points(rank);
        if (GetPhysicsRaceOpts()->type & 0x200000) {
            if (landed_in_boost_area) {
                return p * (landing_bonus ? 2.0f : 1.0f);
            }
            return 0.0f;
        }
        return p;
    }
    // Counts the car as airborne for the air stunt when no wheels are grounded.
    virtual int InProgress(const CarBody* race_car) { return race_car->groundedWheels == 0; }
    // Identifies the air stunt for rank loading, display text and score notifications.
    virtual s32 Type(void) const { return kStuntAir; }
    // Saves the scored air distance and marks the jump ended so Rate can test for a boost-area landing.
    virtual void Ended(f32 d) {
        last = d;
        ended = 1;
    }
    // Clears both landing flags before running TimedTracker::Init.
    virtual void Init(void) {
        pending = 0;
        landing_bonus = 0;
        landed_in_boost_area = 0;
        ended = 0;
        TimedTracker::Init();
    }
    virtual f32 Rate(const CarBody* race_car);
    virtual void Stop(const CarBody* race_car);
    // Sets the landing bonus flag on a good landing or the boost area flag on a boost area jump.
    virtual void Award(f32 v, CarBody* rc, int kind) {
        if (kind == kAwardGoodLanding) {
            landing_bonus = 1;
        } else if (kind == kAwardBoostAreaJump) {
            landed_in_boost_area = 1;
        }
    }
    // Reports a positive air rank to SetPlayerBoostFlag. No shipped event type enables its boost manager.
    virtual int AirRanked(void) const { return Rank() > 0; }
    // Returns 1 for a pending air stunt and 0 otherwise. While pending,
    // it writes last scaled to [0, 1] between rank thresholds if out is set.
    virtual int Pending(f32* out) const {
        if (pending) {
            if (out) {
                *out = LerpRange(MinThresh(), MaxThresh(), 0.0f, 1.0f, last);
            }
            return 1;
        }
        return 0;
    }

    // Unused: landing_bonus, landed_in_boost_area, ended and pending matter only with type bit 0x200000.
    u8 landing_bonus;   // offset 0x270
    u8 landed_in_boost_area;   // offset 0x271
    u8 ended;   // offset 0x272
    u8 pending;   // offset 0x273
    // Unused: the last finished jump's distance; only Pending reads it, after a boost-area landing that can't happen.
    f32 last;  // offset 0x274
    // Never read.
    s32 car2;  // offset 0x278
};
}  // namespace

void Unused2(f32** p);

// TrackerArray::Rate gets the timed result. A landing in a boost area sets pending
// only when the stunt ends.
inline f32 AirTracker::Rate(const CarBody* race_car) {
    ended = 0;
    f32 r = TimedTracker::Rate(race_car);
    pending = ended && landed_in_boost_area;
    landing_bonus = 0;
    landed_in_boost_area = 0;
    return r;
}

// Ends the stunt, then adds the number of top-rank scores to an achievement category.
inline void TimedTracker::StopTimed(const CarBody* race_car, int achievement) {
    s32 n;
    const CarBody* p = race_car;
    Unused(&p);
    if (distance > 0.0f) {
        Finish(p);
    }
    int last = ranks.count - 1;
    n = ranks.data[last].scored;
    if (n > 0 && GetPhysPlayerCount() == 1 && race_car->def.type == kCarPlayer && !IsReplayPlaying()) {
        AchievementsAdd(achievement, n);
    }
}
// Settles air distance and credits top-rank scores to achievement 3 (Super Air) for a solo player outside replay.
inline void AirTracker::Stop(const CarBody* race_car) { StopTimed(race_car, 3); }

// Requests a single play by setting start and clearing loop and stop.
inline void PlaySound(GameSound* sound) {
    sound->start = 1;
    sound->loop = 0;
    sound->stop = 0;
}

// Sets loop and start and clears stop. The only caller skips this because the drift sound stays null.
inline void LoopSound(GameSound* sound) {
    sound->stop = 0;
    sound->loop = 1;
    sound->start = 1;
}

// Drift; its skid sound never plays: the constructor sets snd to 0 and nothing sets it, so the if (snd) blocks
// never run.
namespace {
class DriftTracker : public TimedTracker {
    // Computes drift intensity in [0, 1] from sideways speed ratio (0.15
    // threshold if already sliding, else 0.35), fading to 0 over 0.125 s of air.
    f32 DriftAmount(const CarBody* race_car, u8 was) const {
        f32 spd = race_car->speed;
        f32 side = AbsD(PSVECDotProduct(&race_car->vel, &race_car->mtx.rot.x));
        f32 k = was ? 0.15f : 0.35f;
        f32 fade = 1.0f - 8.0f * airTime;
        fade = MaxF(fade, 0.0f);
        f32 clamped = Clamp(5.0f * (side / (spd * k) - 1.0f), 0.0f, 1.0f);
        return clamped * fade;
    }

public:
    DriftTracker(StuntFactory* h, int c, struct CountSound* cs);
    // Checks whether the car is drifting for TimedTracker::Rate and tracks air time. The drift-sound part never
    // runs: snd is always 0.
    virtual int InProgress(const CarBody* race_car) {
        u8 was;
        f32 amount;
        if (race_car->groundedWheels == 0) {
            airTime += kFrameTime;
        } else {
            airTime = 0.0f;
        }
        amount = 0.0f;
        was = sliding;
        sliding = Sliding(race_car, was, race_car->speed);
        if (sliding) {
            amount = DriftAmount(race_car, was);
        }
        if (snd) {
            if (!NearZero(amount)) {
                snd->SetVolume(0.4f * amount);
                LoopSound(snd);
            } else {
                snd->Stop();
            }
        }
        return sliding;
    }
    // Identifies the drift stunt for rank loading, popup text and final statistics.
    virtual s32 Type(void) const { return kStuntDrift; }
    // Deletes the drift sound if present. The constructor here leaves it null.
    virtual ~DriftTracker(void) {
        if (snd) {
            delete snd;
        }
    }
    // Resets the timed tracker. StopSound does nothing because the drift sound stays null.
    virtual void Reset(void) {
        TimedTracker::Reset();
        StopSound(snd);
    }
    // Runs the timed tracker initialization, sets sliding to 1, clears airTime and requests a stop for the drift sound.
    virtual void Init(void) {
        TimedTracker::Init();
        sliding = 1;
        airTime = 0.0f;
        StopSound(snd);
    }
    virtual void Stop(const CarBody* race_car);
    // On TrackerArray::Start, a failed Sliding test stops the drift sound if present.
    virtual void Start(const CarBody* race_car) {
        if (snd) {
            u8 was = sliding;
            if (!Sliding(race_car, was, race_car->speed)) {
                snd->Stop();
            }
        }
    }

    // Requires near-zero damage, speed above 5 and airTime below 0.5.
    // Side speed must exceed 15% of speed if already sliding, 35% otherwise.
    int Sliding(const CarBody* race_car, u8 was, f32 spd) {
        if (NearZero(race_car->damage) && spd > 5.0f && airTime < 0.5f) {
            f32 side = AbsD(PSVECDotProduct(&race_car->vel, &race_car->mtx.rot.x));
            return side > spd * (was ? 0.15f : 0.35f);
        }
        return 0;
    }

    // Seconds off the ground; drifting needs under 0.5.
    f32 airTime; // offset 0x270
    // Drifting now; starts 1, so the first drift needs only the lower side speed (15% of speed).
    u8 sliding;  // offset 0x274
    // Always null (only ever set to 0), so no drift sound plays.
    GameSound* snd;  // offset 0x278
};
}  // namespace

// Calls StopTimed with achievement ID 5 (Super Drifts). StopSound does nothing because the drift sound stays null.
inline void DriftTracker::Stop(const CarBody* race_car) {
    StopTimed(race_car, 5);
    StopSound(snd);
}

struct CloseCallSlot {
    // other: the body passed, not counted again for 5 s; time: when (-1000 none); done: already counted.
    void* other;  // offset 0x0
    f32 time;     // offset 0x4
    u8 done;      // offset 0x8
};

extern f32 gCloseCallSpeed;  // close-call speed

// A stunt that is counted: tree runs, truck throws, jump combos, air spins, rings. Each count restarts the window;
// the count scores when it runs out or at the top rank (jump combos: a 0.001 s window, so at once; air spins: 999 s,
// scored when the spin run ends).
namespace {
class CountTracker : public Tracker {
public:
    // Stores the statistic and display window for the count tracker, then clears blip and popup.
    CountTracker(StuntFactory* h, int c, f32 w, StatType stat) : Tracker(h, c) {
        this->stat = stat;
        window = w;
        blip = 0;
        popup = 0;
    }
    // Adds no cleanup for the five count trackers. The tracker array deletes the shared CountSound separately.
    virtual ~CountTracker(void) {}
    // CountTracker subclasses reset counts, timer, multiplier and popup here.
    virtual void Init(void) {
        Tracker::Init();
        count = 0;
        unreportedCount = 0;
        timer = 0.0f;
        mult = 1.0f;
        Hide();
    }
    // CountTracker collects a nonempty combo when time runs out or a capped stunt reaches top rank.
    // It skips the stat flush at the cap and refreshes the display while the combo continues.
    virtual f32 Rate(const CarBody* race_car) {
        f32 r;
        int full;
        timer = MaxF(0.0f, timer - kFrameTime);
        if (!race_car->Air() && !Grounded()) {
            timer = MaxF(timer, 2.0f * kFrameTime);
        }
        r = 0.0f;
        full = 0;
        if (Capped() && Rank() == NumRanks() - 1) {
            full = 1;
        }
        if (NearZero(timer) || full) {
            if (count > 0) {
                r = Collect(race_car);
            }
            if (!full) {
                FlushStat();
            }
        } else if (count > 0) {
            Refresh();
        }
        return r;
    }
    // Counts one more stunt: restarts the display window and resets the HUD blip.
    void CountOne(void) {
        count++;
        unreportedCount++;
        Restart();
    }
    // Restarts the display window and resets the HUD blip.
    void Restart(void) {
        timer = window;
        mult = 1.0f;
        Show();
        if (popup && blip) {
            blip->x8 = 0;
        }
    }
    // Rate and Reset clear positive pending counts here, adding them to the stat if set.
    void FlushStat(void) {
    if (unreportedCount > 0) {
        if (stat) {
            AddAwardIntStat(stat, car, unreportedCount);
        }
        unreportedCount = 0;
    }
}
    // Rate, Stop and Crash score the current rank with its multiplier, then hide the
    // popup and reset the count and multiplier.
    f32 Collect(const CarBody* rc) {
    f32 pts = Points(Rank()) * mult;
    Score(&pts);
    Hide();
    count = 0;
    mult = 1.0f;
    return pts;
}
    // Collects a positive count, passing the car to Collect, which scores the run and resets count and multiplier.
    virtual void Stop(const CarBody* race_car) {
        Unused(&race_car);
        if (count > 0) {
            Collect(race_car);
        }
    }
    // Returns true for every count tracker, so being airborne does not extend the collection timer.
    virtual int Grounded(void) const { return 1; }  // 0x94
    // Supplies the current stunt count for rank lookup and progress within the rank.
    virtual s32 Value(void) const { return count; }
    // Unused display query that would return the current count. Rank and progress use Value.
    virtual s32 Shown(void) const { return count; }  // 0x98
    // Lets a positive count collect at the last rank before the timer expires. The spin tracker opts out.
    virtual int Capped(void) const { return 1; }    // 0x9C

    // Clears count before calling FlushStat and restores the multiplier to 1.
    virtual void Reset(void) {
        count = 0;
        FlushStat();
        timer = 0.0f;
        mult = 1.0f;
        Hide();
    }
    // Collects and clears the count on Crash (the first tree hit of a turbo). Even zero records a rank and notifies.
    virtual void Crash(const CarBody* race_car) { Collect(race_car); }

    u8 pad24C[0x250 - 0x24C];
    // Seconds the count stays open after each addition; timer is what is left of them.
    f32 window;   // offset 0x250
    f32 timer;    // offset 0x254
    // The award stat unreportedCount is added to; 0 for none.
    StatType stat;   // offset 0x258
    // Always 1.
    f32 mult;     // offset 0x25C
    s32 unreportedCount;  // offset 0x260
    s32 count;    // offset 0x264
    // Always 0.
    Blip* blip;   // offset 0x268
};

}  // namespace

// Tree runs ("Stunt:TREE_RUN"): close passes at speed (hits above gCloseCallSpeed mph on the tree-run volume,
// surface 1003, that tree.cpp adds round tree-run trees), each object counted at most once in 5 s.
namespace {
class CloseCallTracker : public CountTracker {
public:
    CloseCallTracker(StuntFactory* h, int c, struct CountSound* cs);
    // Looks up the regular tree run popup label using the same stunt label table as the base tracker.
    virtual const char* Label(void) const { return GetLocalizedString(gStuntLabels[Type()]); }
    // Identifies the tree run stunt, whose rank settings use the close_call key.
    virtual s32 Type(void) const { return kStuntTreeRun; }
    // Deletes the close call tracker sound if the constructor supplied one.
    virtual ~CloseCallTracker(void) {
        if (snd) {
            delete snd;
        }
    }
    // Returns the flag set on a tree hit during turbo. Rating clears it after 10 seconds or when turbo ends.
    virtual s32 Total(void) const { return turbo; }
    virtual f32 Rate(const CarBody* race_car);
    // Resets the close-call count and turbo state. Each car slot starts
    // marked done with no other car attached.
    virtual void Init(void) {
        int i;
        CountTracker::Init();
        for (i = 0; i < kRaceCarSlots; i++) {
            slots[i].other = 0;
            slots[i].time = -1000.0f;
            slots[i].done = 1;
        }
        flags = 0;
        turbo = 0;
        turboTime = -100.0f;
    }
    virtual void Stop(const CarBody* race_car);
    virtual void Bump(const CarBody* race_car, int kind, void* other);
    // Run on every tree hit (BetaMaster::b2Body, surface 's'), not a landing: in turbo it sets the flag and its time.
    virtual void Land(const CarBody* race_car) {
        if (!turbo && race_car->IsTurboOn()) {
            turbo = 1;
            turboTime = gPhysicsTime;
        }
    }

    CloseCallSlot slots[kRaceCarSlots];  // offset 0x26C
    // flags and b2D0 are kept up by Rate (flags bits 1 and 2) but never read.
    s32 flags;               // offset 0x2CC
    u8 b2D0;                 // offset 0x2D0
    // Set by a tree hit in turbo (Land; a Star token's, or Mammoth_E's endless one): no close calls count until the
    // turbo ends or 10 s have passed.
    u8 turbo;                // offset 0x2D1
    f32 turboTime;           // offset 0x2D4
    // missflag.sfx, played with each counted close call.
    GameSound* snd;              // offset 0x2D8
};
}  // namespace

// Clears the turbo flag (set by Land; no close calls count while it is set) 10 s after it was set, or once the car's
// turbo is off. A close call Bump stamped is marked done 0.1 s later; only one per update counts (any others that
// update are lost), with missflag.sfx and a fresh window. Then CountTracker::Rate. Kept up but never read: flags
// (zeroed while the count is 0, then flag 2 if boosting or airborne; a call marked done on the ground without boost
// clears flag 2; flag 1 once the count ranks; its top-rank clear never fires, the count being collected by then) and
// b2D0 (1 while the count is 0; later cleared when a grounded car has a wheel at groundH 0).
inline f32 CloseCallTracker::Rate(const CarBody* race_car) {
    f32 now = gPhysicsTime;
    f32 r;
    int any;
    CloseCallSlot* s;
    int n;
    // Expire old turbo state, reset the airborne/boost flags until the first close call, then track wheel contact.
    if (turbo) {
        f32 turboLimit = 10.0f;
        if ((now - turboTime) > turboLimit || !race_car->IsTurboOn()) {
            turbo = 0;
        }
    }
    if (count == 0) {
        int boost;
        flags = 0;
        b2D0 = 1;
        boost = 1;
        if (!race_car->IsBoosting() && race_car->usingBoost == 0) {
            boost = 0;
        }
        if (boost || race_car->groundedWheels == 0) {
            flags |= 2;
        } else {
            flags &= ~2;
        }
    } else if (race_car->groundedWheels > 0) {
        for (int i = 0; i < 4; i++) {
            if (race_car->wheels[i].groundH == 0) {
                b2D0 = 0;
                break;
            }
        }
    }
    n = 0;
    any = 0;
    s = slots;
    // Mark close-call slots done after the 0.1s delay; the first one plays feedback and bumps the count.
    for (int i = 0; i < kRaceCarSlots; i++, s++) {
        if (!s->done && now - s->time > 0.1f) {
            s->done = 1;
            if (!any) {
                if (snd) {
                    snd->SetVolume(0.8f);
                    PlaySound(snd);
                }
                CountOne();
            }
            any = 1;
            n++;
        }
    }
    if (n > 0) {
        int boost = 1;
        if (!race_car->IsBoosting() && race_car->usingBoost == 0) {
            boost = 0;
        }
        if (!boost && race_car->groundedWheels > 0) {
            flags &= ~2;
        }
    }
    if (count > 0 && Rank() > 0) {
        flags |= 1;
    }
    r = CountTracker::Rate(race_car);
    n = ranks.count;
    int rankValue = Rank();
    if (rankValue == n - 1) {
        flags = 0;
    }
    return r;
}

// TrackerArray::Stop credits achievement 4 (Super Tree Runs) with the top rank's positive count
// for a player car in single player outside replay.
inline void CloseCallTracker::Stop(const CarBody* race_car) {
    CountTracker::Stop(race_car);
    int last = ranks.count - 1;
    s32 n = ranks[last].scored;
    if (n > 0 && GetPhysPlayerCount() == 1 && race_car->def.type == kCarPlayer && !IsReplayPlaying()) {
        AchievementsAdd(4, n);
    }
}

// A hit on the tree-run volume (surface 1003) above Mph(gCloseCallSpeed), outside the turbo state, stamps the slot
// with the oldest time with the other body and the physics time, unless a slot holds that body from under 5 s ago;
// it starts done when some slot already has this time. Rate counts the slot 0.1 s later.
inline void CloseCallTracker::Bump(const CarBody* race_car, int kind, void* other) {
    if (race_car->speed > Mph(gCloseCallSpeed) && kind == 1003 && !turbo) {
        f32 now = gPhysicsTime;
        int recent = 0;
        CloseCallSlot* oldest;
        for (int i = 0; i < kRaceCarSlots; i++) {
            CloseCallSlot* s = &slots[i];
            if (NearZero(s->time - now)) {
                recent = 1;
            }
            if (s->other == other && now - s->time < 5.0f) {
                return;
            }
        }
        oldest = 0;
        for (int i = 0; i < kRaceCarSlots; i++) {
            CloseCallSlot* s = &slots[i];
            if (!oldest || s->time < oldest->time) {
                oldest = s;
            }
        }
        oldest->time = now;
        oldest->done = recent;
        oldest->other = other;
    }
}

struct ThrowTarget {
    // Initializes only the current and previous throw target states to zero.
    ThrowTarget(void) {
        state = 0;
        prev = 0;
    }
    int Update(ActionSequence* seq, int alive);

    // 0 not a target, 1 just marked, 2 airborne, 3 on the ground, 4 thrown, 5 counted (after 1 s aloft).
    s32 state;  // offset 0x0
    // The state before the last Update; Rate counts the change to 5.
    s32 prev;   // offset 0x4
    // Car slot; -1 for the truck that took the "?" bubble.
    s32 car;    // offset 0x8
    // Seconds still to stay aloft in state 4.
    f32 timer;  // offset 0xC
};

// TRUCK THROW: another truck lifted off by the moving ground (terrain morph over 10 mph) of a "?" bubble this one
// took (code: star) and kept up 1 s counts.
namespace {
class ThrowTracker : public CountTracker {
public:
    ThrowTracker(StuntFactory* h, int c);
    // Selects the car throw ranks and labels for trucks launched by a "?" bubble's action sequence.
    virtual s32 Type(void) const { return kStuntCarThrow; }
    // Initializes the count tracker, then clears the throw sequence handle and active flag.
    virtual void Init(void) {
        CountTracker::Init();
        handle = 0;
        active = 0;
    }
    virtual f32 Rate(const CarBody* race_car);
    // On a "?" bubble's sequence award (kAwardStarSequence), the throw tracker saves
    // the sequence and targets every car slot except the one that earned it.
    virtual void Award(f32 v, CarBody* race_car, int kind) {
        if (kind == kAwardStarSequence) {
            int i;
            // The sequence handle arrives in the float argument; the union reads its bits back.
            union {
                f32 value;
                ActionSequence* sequence;
            } payload;
            payload.value = v;
            active = 1;
            handle = payload.sequence;
            for (i = 0; i < kRaceCarSlots; i++) {
                if (i == race_car->index) {
                    targets[i].car = -1;
                    targets[i].state = 0;
                    targets[i].prev = 0;
                } else {
                    targets[i].car = i;
                    targets[i].state = 1;
                    targets[i].prev = 1;
                }
            }
        }
    }

    // The "?" bubble's action sequence; 0 when no throw runs.
    ActionSequence* handle;              // offset 0x26C
    ThrowTarget targets[kRaceCarSlots];  // offset 0x270
    // Set while the sequence runs or a thrown car is still aloft.
    u8 active;               // offset 0x2F0
};
}  // namespace

// JUMP COMBO: a chain of Turbo Jumps (kAwardJumpBoost). The Nth jump counts N and, with a 0.001 s window, scores at
// once (N-1 stars); over 0.8 s on the ground ends the chain, and the top rank sets it back to one jump.
namespace {
class JumpComboTracker : public CountTracker {
public:
    JumpComboTracker(StuntFactory* h, int c);
    // Selects the jump combo rank table entry and display labels.
    virtual s32 Type(void) const { return kStuntJumpCombo; }
    // Destroys the jump combo tracker without reporting any remaining jumps.
    virtual ~JumpComboTracker(void) {}
    virtual f32 Rate(const CarBody* race_car);
    // Clears the jump count and ground timer. Any unreported jumps
    // go to the jump combo stat before their count resets.
    virtual void Reset(void) {
        CountTracker::Reset();
        jumped = 0;
        groundedTime = 0.0f;
        jumps = 0;
        if (unreportedJumps > 0) {
            AddAwardIntStat(kStatJumpCombo, car, unreportedJumps);
            unreportedJumps = 0;
        }
    }
    // After CountTracker::Init, sets jumped to 1 and clears groundedTime.
    virtual void Init(void) {
        CountTracker::Init();
        jumped = 1;
        groundedTime = 0.0f;
        jumps = 0;
        unreportedJumps = 0;
    }
    // Sets jumped on a jump boost award. Rate counts the jump and clears the flag.
    virtual void Award(f32 v, CarBody* rc, int kind) {
        if (kind == kAwardJumpBoost) {
            jumped = 1;
        }
    }

    // A jump to count: set by the jump boost award and also by Init, so the first Rate counts one.
    u8 jumped;    // offset 0x26C
    // Seconds on the ground; over 0.8 ends the combo.
    f32 groundedTime; // offset 0x270
    // The combo's length: each new jump adds this many counts (1, 2, 3...).
    s32 jumps;    // offset 0x274
    s32 unreportedJumps;  // offset 0x278
};
}  // namespace

struct CarHit {
    // Starts each of eight car hit windows inactive. The first accepted hit supplies the magnitude.
    CarHit(void) { timer = 0.0f; }
    // Tests whether the hit timer exceeds FLT_EPSILON. An accepted hit restarts it at 0.3 seconds.
    bool Active(void) const { return timer > FLT_EPSILON; }
    // timer: the 0.3 s window a hit keeps open (0 closed); mag: the largest hit in it.
    f32 timer;  // offset 0x0
    f32 mag;    // offset 0x4
};

// TRUCK SMASH, hitting another truck: rated by the hit's size; the top rank when it wrecks within 0.3 s of the hit.
// No Reset, but a Wipe drops its HUD entry, so a hit still open then never banks (later writes go to a freed entry).
namespace {
class CarHitTracker : public Tracker {
public:
    CarHitTracker(StuntFactory* h, int c);
    // Returns 0x7FFFFFFF when wrecked, else the completed hit magnitude if
    // above FLT_EPSILON, otherwise the active hit magnitude (truncated to s32).
    virtual s32 Value(void) const {
        if (wrecked) {
            return 0x7FFFFFFF;
        }
        if (completed_hit_magnitude > FLT_EPSILON) {
            return completed_hit_magnitude;
        }
        return active_hit_magnitude;
    }
    // Uses the car wreck label and car_hit_car ranks even for a hit that expires without a wreck.
    virtual s32 Type(void) const { return kStuntCarWreck; }
    // Hides the hit display and clears the wreck flag and both
    // hit magnitudes. Only the timer resets in each car's hit record.
    virtual void Init(void) {
        int i;
        Tracker::Init();
        Hide();
        wrecked = 0;
        completed_hit_magnitude = 0.0f;
        active_hit_magnitude = 0.0f;
        for (i = 0; i < kRaceCarSlots; i++) {
            hits[i].timer = 0.0f;
        }
    }
    // TrackerArray rates truck hits here. A wreck or an expired hit timer ends a hit.
    // The strongest completed hit sets the rank used for scoring.
    virtual f32 Rate(const CarBody* rc) {
        f32 r;
        int i;
        wrecked = 0;
        completed_hit_magnitude = 0.0f;
        active_hit_magnitude = 0.0f;
        for (i = 0; i < kRaceCarSlots; i++) {
            if (hits[i].Active()) {
                int w;
                active_hit_magnitude = MaxF(active_hit_magnitude, hits[i].mag);
                if (hits[i].Active()) {
                    hits[i].timer -= kFrameTime;
                }
                w = Wrecked(i);
                if (w || !hits[i].Active()) {
                    hits[i].timer = 0.0f;
                    wrecked = w;
                    completed_hit_magnitude = MaxF(completed_hit_magnitude, hits[i].mag);
                }
            }
        }
        r = 0.0f;
        if (active_hit_magnitude > FLT_EPSILON) {
            Show();
            Refresh();
            if (completed_hit_magnitude > FLT_EPSILON) {
                f32 pts = Points(Rank());
                Score(&pts);
                Hide();
                r = pts;
            }
        }
        return r;
    }
    // Scores and hides any active hit. In solo play outside replays, the player's
    // last rank entry also supplies the count for achievement 7 (Super Truck Smashes).
    virtual void Stop(const CarBody* race_car) {
        s32 n;
        if (active_hit_magnitude > FLT_EPSILON) {
            f32 pts = Points(Rank());
            Score(&pts);
            Hide();
        }
        n = ranks[ranks.count - 1].scored;
        if (n > 0 && GetPhysPlayerCount() == 1 && race_car->def.type == kCarPlayer && !IsReplayPlaying()) {
            AchievementsAdd(7, n);
        }
    }
    // Scores the current rank and hides the popup even when active hit magnitude is zero. Rank still calls Value.
    virtual void Crash(const CarBody* rc) {
        f32 pts = Points(Rank());
        Score(&pts);
        Hide();
    }
    // Ignores wrecked cars. Each hit restarts that car's 0.3-second
    // window and keeps the larger hit while the window is open.
    virtual void Hit(f32 mag, int other) {
        if (!Wrecked(other)) {
            CarHit* h = &hits[other];
            if (NearZero(h->timer)) {
                h->mag = mag;
            } else {
                h->mag = MaxF(mag, h->mag);
            }
            h->timer = 0.3f;
        }
    }

    // Returns false for a missing car and otherwise tests whether its damage is outside the NearZero range.
    int Wrecked(int i) {
        CarBody* race_car = GetRaceCarRec(i);
        return race_car ? !NearZero(race_car->damage) : 0;
    }

    CarHit hits[kRaceCarSlots];  // offset 0x24C
    // Largest hit with a window open; completed_hit_magnitude, set as windows close, is what scores.
    f32 active_hit_magnitude;        // offset 0x28C
    f32 completed_hit_magnitude;        // offset 0x290
    // Set when a hit car is damaged; Value then returns the largest int.
    u8 wrecked;      // offset 0x294
    // Never read.
    s32 car2;        // offset 0x298
};
}  // namespace

// One-shot stunts reported with a value (crashes).
namespace {
class ValueTracker : public Tracker {
public:
    // Initializes the common tracker and keeps a second copy of the car index for matching incoming awards.
    ValueTracker(StuntFactory* h, int c) : Tracker(h, c) { car2 = c; }
    // Adds no cleanup for the stored score and car index when the crash tracker is destroyed.
    virtual ~ValueTracker(void) {}
    // Runs Tracker::Refresh, then sends the label to Text1 again if a popup is present.
    virtual void Refresh(void) {
        Tracker::Refresh();
        if (popup) {
            popup->Text1("%s", Label());
        }
    }
    // After Tracker::Score, repeats the popup label if the popup exists and the adjusted points fail NearZero.
    virtual void Score(f32* pts) {
        Tracker::Score(pts);
        if (popup && !NearZero(*pts)) {
            popup->Text1("%s", Label());
        }
    }
    // Rounds the stored crash score to the nearest integer for ranking, with halves rounded away from zero.
    virtual s32 Value(void) const { return Round(value); }
    virtual int Kind(void) const = 0;            // 0x94
    // Unused setter for the pending stunt value. Matching crash awards write the value directly.
    virtual void Set(f32 v) { value = v; }  // 0x98
    // Initializes the base tracker, hides any popup and sets the pending value to -999.0f.
    virtual void Init(void) {
        Tracker::Init();
        Hide();
        value = -999.0f;
    }
    // Leaves the pending crash score intact on reset. Initialization and rating clear it to -999.
    virtual void Reset(void) {}
    // Scores a positive value and hides the display again. Every rating
    // clears the value to -999, even when it earns no points.
    virtual f32 Rate(const CarBody* rc) {
        f32 pts = 0.0f;
        if (value > 0.0f) {
            Show();
            Refresh();
            pts = Points(Rank());
            Score(&pts);
            Hide();
        }
        value = -999.0f;
        return pts;
    }
    // Ignores the meter's tree hit signal, preserving any pending crash score for the next rating pass.
    virtual void Crash(const CarBody* rc) {}
    // Replaces the pending value only when both the car index and the tracker's award kind match.
    virtual void Award(f32 v, CarBody* race_car, int kind) {
        if (car2 == race_car->index && kind == Kind()) {
            value = v;
        }
    }

    // The car index again; Award compares it.
    s32 car2;   // offset 0x24C
    // The pending value, from Award or Set; -999 none. Rate scores a positive one once.
    f32 value;  // offset 0x250
};
}  // namespace

// AIR SPIN (the 360 stunt). A run is spins within one jump: carbody sends kAwardAirSpins once none is turning and 0.6 s
// have passed since the last (so one jump can hold two runs), or on landing (a spin still turning then does not count).
// The run scores at once.
namespace {
class SpinTracker : public CountTracker {
public:
    SpinTracker(StuntFactory* h, int c);
    // Identifies the 360 stunt for rank settings and the labels shown with spin degrees.
    virtual s32 Type(void) const { return kStunt360; }
    // Scores the spin. If the popup exists and absolute points exceed
    // FLT_EPSILON, both labels show the angle in degrees (spins * 360).
    virtual void Score(f32* pts) {
        int deg;
        Tracker::Score(pts);
        deg = spins * 360;
        if (popup && !NearZero(*pts)) {
            popup->Text1("%s %d", Label(), deg);
            popup->Text0("%s %d", SuperLabel(), deg);
        }
    }
    // Keeps the last rank from triggering early collection so the spin count can continue to grow.
    virtual int Capped(void) const { return 0; }
    // Destroys the spin tracker without adding any more spins to the player's statistics.
    virtual ~SpinTracker(void) {}
    // Zeros spins, endedSpins and runSpins.
    virtual void Init(void) {
        CountTracker::Init();
        spins = 0;
        endedSpins = 0;
        runSpins = 0.0f;
        grounded_time = 0.0f;
    }
    // Credits positive spins to the air spin stat before clearing them.
    // The run total, ended spins and ground timer reset on every call.
    virtual void Reset(void) {
        CountTracker::Reset();
        if (spins > 0) {
            AddAwardIntStat(kStatAirSpin, car, spins);
            spins = 0;
        }
        endedSpins = 0;
        runSpins = 0.0f;
        grounded_time = 0.0f;
    }
    virtual f32 Rate(const CarBody* race_car);
    // TrackerArray forwards both spin awards. Only the final award sets the rounded count
    // for the matching car.
    virtual void Award(f32 spinCount, CarBody* race_car, int kind) {
        if (car2 == race_car->index && (kind == kAwardAirSpins || kind == kAwardAirSpinProgress)) {
            runSpins = spinCount;
            if (kind == kAwardAirSpins) {
                endedSpins = Round(runSpins);
            }
        }
    }
    virtual void Crash(const CarBody* race_car);
    // Rounds the run's spin count before Crash. A positive count then
    // goes to the air spin stat and clears both spin counters.
    virtual void Stop(const CarBody* race_car) {
        spins = Round(runSpins);
        Crash(race_car);
        if (spins > 0) {
            if (spins > 0) {
                AddAwardIntStat(kStatAirSpin, car, spins);
                spins = 0;
            }
            runSpins = 0.0f;
        }
    }

    // Turns of finished jumps still to go to kStatAirSpin.
    s32 spins;  // offset 0x26C
    // The car index again; Award compares it.
    s32 car2;   // offset 0x270
    // A jump's final turn count, held from the AirSpins award to the next Rate, which scores it.
    s32 endedSpins;  // offset 0x274
    // Turns of the jump in progress, as the last spin award gave them.
    f32 runSpins;  // offset 0x278
    // Seconds on the ground; over 0.75 the run is given to the stat and cleared.
    f32 grounded_time;   // offset 0x27C
};
}  // namespace

// A crash, scored by crash mode's damage score (kAwardCrashScore); rated while wrecked.
namespace {
class CrashTracker : public ValueTracker {
public:
    CrashTracker(StuntFactory* h, int c);
    // Accepts CrashMode's score award (kind 4) for the same car. The crash stunt itself has type 13.
    virtual int Kind(void) const { return kAwardCrashScore; }
    // Identifies the crash stunt for rank loading, display labels and score notifications.
    virtual s32 Type(void) const { return kStuntCrash; }
    // Runs ValueTracker::Refresh and sends the crash label to Text1 once more if the popup exists.
    virtual void Refresh(void) {
        ValueTracker::Refresh();
        if (popup) {
            popup->Text1("%s", Label());
        }
    }
    // After ValueTracker::Score, repeats the crash label for an existing popup when the adjusted points fail NearZero.
    virtual void Score(f32* pts) {
        ValueTracker::Score(pts);
        if (popup && !NearZero(*pts)) {
            popup->Text1("%s", Label());
        }
    }
    // Destroys the crash tracker without scoring a pending award.
    virtual ~CrashTracker(void) {}
    // Allows crash scoring while the car is damaged, subject to the meter's race and tutorial checks.
    virtual int RatesWhileWrecked(void) const { return 1; }
};
}  // namespace

static const f32 gRingPitches[6] = {0.7932f, 0.8904f, 0.9433f, 0.9994f, 1.0f, 0.0f};

// Flying through rings.
namespace {
class RingTracker : public CountTracker {
public:
    RingTracker(StuntFactory* h, int c);
    // Selects ring ranks and labels for Excite race awards when a player enters a live ring's scoring radius.
    virtual s32 Type(void) const { return kStuntRing; }
    // Deletes the ring sound if present. AI cars start with no ring sound.
    virtual ~RingTracker(void) {
        if (snd) {
            delete snd;
        }
    }
    // TrackerArray::Init clears the ring counts and stops the sound. If the
    // sound exists, it uses pan 0 on the replay screen and 2 otherwise.
    virtual void Init(void) {
        int pan;
        int mono;
        CountTracker::Init();
        pending = 0;
        queued = 0;
        StopSound(snd);
        mono = IsReplayScreenActive();
        pan = 2;
        if (mono) {
            pan = 0;
        }
        if (snd) {
            snd->RouteToPlayer(car2, pan);
        }
    }
    virtual f32 Rate(const CarBody* race_car);
    virtual void Stop(const CarBody* race_car);
    // Adds the rounded award value to the pending count only for ring awards.
    virtual void Award(f32 v, CarBody* rc, int kind) {
        if (kind == kAwardRings) {
            pending += Round(v);
        }
    }

    // Rings awarded since the last Rate.
    s32 pending;  // offset 0x26C
    // ringhit.sfx chimes still to play, one at a time; never counts for AI cars.
    s32 queued;   // offset 0x270
    // The car index again, to route the sound.
    s32 car2;     // offset 0x274
    // ringhit.sfx; null for AI cars.
    GameSound* snd;   // offset 0x278
};
}  // namespace

// Counts time with any wheel down. If jumped is set by Init or kAwardJumpBoost, Rate increments jumps and
// unreportedJumps, then adds jumps counts, each restarting the window; jumps drops to 1 at the top rank and to 0
// after 0.8 s down, when unreportedJumps go to the kStatJumpCombo stat. Ends with CountTracker::Rate.
inline f32 JumpComboTracker::Rate(const CarBody* race_car) {
    f32 r;
    int n;
    if (race_car->groundedWheels > 0) {
        groundedTime += kFrameTime;
    } else {
        groundedTime = 0.0f;
    }
    if (jumped) {
        int i;
        jumps++;
        unreportedJumps++;
        jumped = 0;
        for (i = 0; i < jumps; i++) {
            CountOne();
        }
    }
    n = ranks.count;
    int rank = Rank();
    if (rank == n - 1) {
        jumps = 1;
    }
    if (groundedTime > 0.8f) {
        jumps = 0;
        if (unreportedJumps > 0) {
            AddAwardIntStat(kStatJumpCombo, car, unreportedJumps);
            unreportedJumps = 0;
        }
    }
    jumped = 0;
    r = CountTracker::Rate(race_car);
    return r;
}

// Moves this car one step through being thrown: contact, lift-off, time aloft, counted.
// Returns whether the throw still runs.
inline int ThrowTarget::Update(ActionSequence* seq, int alive) {
    prev = state;
    if (state == 0) {
        return 0;
    }
    CarBody* race_car = GetRaceCarRec(car);
    if (!race_car) {
        return 0;
    }
    int grounded = race_car->groundedWheels > 0;
    switch (state) {
    case 1:
        if (race_car) {
            int next = 2;
            if (grounded) {
                next = 3;
            }
            state = next;
        } else {
            state = 0;
        }
        break;
    case 2:
        if (grounded) {
            state = 3;
        }
        break;
    case 3:
        if (!grounded) {
            s16 q[4];
            int at[10];
            state = 2;
            ResetGroundHint(q);
            f32 g = GetTerrainMorphSpeedAt(q, race_car->mtx.pos.x, race_car->mtx.pos.z);
            if (g > Mph(10.0f) && race_car->vel.y - g > Mph(1.0f)) {
                ResetGroundHint(q);
                int n = FindGroundLayersAt(q, race_car->mtx.pos.x, race_car->mtx.pos.z, at, 1e-7f, ARRAY_COUNT(at));
                if (ActSeqFindHandle(seq, at, n)) {
                    state = 4;
                    timer = 1.0f;
                }
            }
        }
        break;
    case 4:
        timer -= kFrameTime;
        if (timer < 0.0f) {
            state = 5;
        } else if (grounded) {
            state = 3;
        }
        break;
    case 5:
        break;
    }
    return alive || state == 4;
}

// While a throw is active, steps each car's ThrowTarget; one reaching state 5 adds a count (restarting the window) and
// calls OnAiCarThrown. The throw ends, clearing handle, once its action sequence stops and no target is in state 4.
// Ends with CountTracker::Rate.
inline f32 ThrowTracker::Rate(const CarBody* race_car) {
    f32 r;
    if (active) {
        int i;
        int alive = ActSeqIsRunning(handle);
        active = alive;
        for (i = 0; i < kRaceCarSlots; i++) {
            active = (active | targets[i].Update(handle, alive)) != 0;
            int fire = targets[i].state == 5 && targets[i].prev != 5;
            if (fire) {
                CountOne();
                OnAiCarThrown(i);
            }
        }
        if (!active) {
            handle = 0;
        }
    }
    r = CountTracker::Rate(race_car);
    return r;
}

// When runSpins exceeds FLT_EPSILON in magnitude, adds endedSpins to spins. For positive rounded progress,
// restarts the count at spins plus that progress, or spins alone if endedSpins is set. After CountTracker::Rate,
// positive endedSpins scores the run (Crash). On that condition or after more than 0.75 seconds grounded, posts
// positive spins to kStatAirSpin and clears runSpins. Always clears endedSpins.
inline f32 SpinTracker::Rate(const CarBody* race_car) {
    f32 r;
    if (!(FAbs(runSpins) <= FLT_EPSILON)) {
        spins += endedSpins;
        if (Round(runSpins) > 0) {
            int add = endedSpins ? 0 : Round(runSpins);
            unreportedCount = count = spins + add;
            Restart();
        }
    }
    r = CountTracker::Rate(race_car);
    if (endedSpins > 0) {
        Crash(race_car);
    }
    if (endedSpins > 0 || race_car->groundedWheels > 0) {
        grounded_time += GetWorldFrameTime();
        if (endedSpins > 0 || grounded_time > 0.75f) {
            if (spins > 0) {
                AddAwardIntStat(kStatAirSpin, car, spins);
                spins = 0;
            }
            runSpins = 0.0f;
        }
    } else if (race_car->groundedWheels == 0) {
        grounded_time = 0.0f;
    }
    endedSpins = 0;
    return r;
}

// Delegates crash collection to CountTracker only when spins is positive.
inline void SpinTracker::Crash(const CarBody* race_car) {
    if (spins > 0) {
        CountTracker::Crash(race_car);
    }
}

// Adds pending (summed from kAwardRings) to the count, each one restarting the window. While any are queued it plays
// snd whenever it is not already playing, one queued per play, pitched from gRingPitches by the earlier count (0 to 4).
// Ends with CountTracker::Rate.
inline f32 RingTracker::Rate(const CarBody* race_car) {
    f32 r;
    int play = 0;
    int i;
    if (snd && (queued += pending) > 0) {
        int n = MaxI(count, 0);
        n = MinI(n, 4);
        snd->SetPitch(gRingPitches[n]);
        play = 1;
    }
    for (i = 0; i < pending; i++) {
        CountOne();
    }
    pending = 0;
    if (play && !snd->playing) {
        queued--;
        PlaySound(snd);
    }
    r = CountTracker::Rate(race_car);
    return r;
}

// TrackerArray::Stop credits achievement 6 (Super Rings) with the top rank's positive count
// for a player car in single player outside replay.
inline void RingTracker::Stop(const CarBody* race_car) {
    CountTracker::Stop(race_car);
    int last = ranks.count - 1;
    s32 n = ranks[last].scored;
    if (n > 0 && GetPhysPlayerCount() == 1 && race_car->def.type == kCarPlayer && !IsReplayPlaying()) {
        AchievementsAdd(6, n);
    }
}

// The two count-up sounds of the score counter; the loop never plays: nothing sets idle to 0.
struct CountSound {
    CountSound(const char* loop_name, const char* end_name, int car);
    // TrackerArray releases the end and loop sounds here after deleting the trackers.
    ~CountSound(void) {
        if (count_end) {
            delete count_end;
        }
        if (count_loop) {
            delete count_loop;
        }
    }
    // TrackerArray::Rate and Stop update the count loop here. The end cue
    // plays only on the transition from counting to idle.
    void Update(void) {
        if (count_loop) {
            if (idle == 0) {
                count_loop->PlayLoop();
            } else {
                if (count_end && wasIdle == 0) {
                    count_end->Play();
                }
                count_loop->Stop();
            }
        }
        wasIdle = idle;
        idle = 1;
    }
    // counter.sfx and fcount.sfx (TrackerArray); only count_end can sound.
    GameSound* count_loop;  // offset 0x0
    GameSound* count_end;  // offset 0x4
    s32 idle;     // offset 0x8
    // Not set by the constructor: if it starts 0, the first Update plays count_end once.
    s32 wasIdle;  // offset 0xC
};

// Leaves the high speed threshold pointer untouched during stunt tracker construction.
inline void Unused2(f32** p) {}

// Builds a count tracker with a 2.0f window and kStatNone for car c, remembering car2 = c. For a car that is not AI it
// creates snd with CreateSoundDash("ringhit.sfx", kSndClassCountdown, c, 2); for an AI car snd is 0.
inline RingTracker::RingTracker(StuntFactory* h, int c) : CountTracker(h, c, 2.0f, kStatNone) {
    int ok;
    car2 = c;
    ok = !IsAiCar(c);
    if (ok) {
        snd = CreateSoundDash("ringhit.sfx", kSndClassCountdown, c, 2);
    } else {
        snd = 0;
    }
}

// Passes the car's stunt display factory and index to the value tracker that handles crash awards.
inline CrashTracker::CrashTracker(StuntFactory* h, int c) : ValueTracker(h, c) {}

// Builds a tracker for car c with car2 = c, both hit magnitudes 0.0f, wrecked 0 and every hits[] timer set to 0.0f.
inline CarHitTracker::CarHitTracker(StuntFactory* h, int c) : Tracker(h, c) {
    int i;
    car2 = c;
    completed_hit_magnitude = 0.0f;
    active_hit_magnitude = 0.0f;
    wrecked = 0;
    for (i = 0; i < kRaceCarSlots; i++) {
        hits[i].timer = 0.0f;
    }
}

// Sets a 0.001-second collection window and disables generic count stats because jumps are reported separately.
inline JumpComboTracker::JumpComboTracker(StuntFactory* h, int c) : CountTracker(h, c, 0.001f, kStatNone) {}

// Starts with no terrain change to watch and no trucks being tracked for a Car Throw.
// Each throw restarts a half-second window for grouping throws. The game scores the group
// without adding a separate throw count to the award statistics here.
inline ThrowTracker::ThrowTracker(StuntFactory* h, int c) : CountTracker(h, c, 0.5f, kStatNone) {
    handle = 0;
    active = 0;
}

// Starts a count tracker with a 999 window and kStatNone, saves the car index in car2 and zeros grounded_time.
inline SpinTracker::SpinTracker(StuntFactory* h, int c) : CountTracker(h, c, 999.0f, kStatNone) {
    car2 = c;
    grounded_time = 0.0f;
}

// Starts a close call counter with a 2.5f window, requests its own sound and clears the flags.
inline CloseCallTracker::CloseCallTracker(StuntFactory* h, int c, CountSound* cs)
    : CountTracker(h, c, 2.5f, kStatCloseCall) {
    snd = CreateSoundDash("missflag.sfx", kSndClassCountdown, car, 0);
    flags = 0;
}

// Starts with snd null, so the guarded volume change is skipped.
inline DriftTracker::DriftTracker(StuntFactory* h, int c, CountSound* cs) : TimedTracker(h, c, 15.0f, kStatDrift) {
    snd = 0;
    if (snd) {
        snd->SetVolume(sound_volume);
    }
    blip = 0;
}

// Starts a jump tracker with minimum distance 30.5. The extra car2 copy is unread and cs is unused.
inline AirTracker::AirTracker(StuntFactory* h, int c, CountSound* cs) : TimedTracker(h, c, 30.5f, kStatJump) {
    car2 = c;
}

// Starts with no sounds; for a car that is not AI it creates count_loop from loop_name and count_end from end_name
// (kSndClassCountdown), each at pitch 1.2f and volume 1.0f when created. Sets idle to 1.
inline CountSound::CountSound(const char* loop_name, const char* end_name, int car) {
    int ok = !IsAiCar(car);
    count_end = 0;
    count_loop = 0;
    if (ok) {
        count_loop = CreateSoundDash(loop_name, kSndClassCountdown, car, 0);
        if (count_loop) {
            count_loop->SetPitch(1.2f);
            count_loop->SetVolume(1.0f);
        }
        count_end = CreateSoundDash(end_name, kSndClassCountdown, car, 0);
        if (count_end) {
            count_end->SetPitch(1.2f);
            count_end->SetVolume(1.0f);
        }
    }
    idle = 1;
}

// Fills the tracker's ranks from its node (named by Name()) in stunts.val (not on the disc), else in stuntdef.val, else
// stuntdef's "default": each child fills ranks[rank] with thresh, pts (a negative pts takes the matching "default"
// child's) and adj plus a space, its counts cleared. Run for each tracker a TrackerArray builds.
static inline void LoadStuntRankData(Tracker* t) {
    ValueTable* table = TryLoadValueTable("stunts.val");
    ValueTable* def = LoadValueTable("stuntdef.val");
    ValueNode* node;
    const char* name;
    // Fall back from stunts.val to stuntdef.val and look up the tracker's child node (or "default").
    if (!table) {
        table = def;
    }
    name = t->Name();
    if (table->HasChild(name)) {
        node = table->FindChild(name);
    } else if (def->HasChild(name)) {
        node = def->FindChild(name);
    } else {
        node = def->FindChild("default");
    }
    // Populate each rank slot's threshold, points (inheriting default if negative), and adjective string.
    if (node) {
        ValueNode* r;
        int i;
        for (r = node->GetChildAt(0), i = 0; r; r = node->GetChildAt(++i)) {
            s32 rank = r->GetIntValue("rank");
            const char* adj = r->GetString("adj", "");
            s32 thresh = r->GetInt("thresh", 0);
            f32 pts = r->GetFloat("pts", 0.0f);
            struct Rank* e;
            if (pts < 0.0f) {
                pts = def->FindChild("default")->GetChildAt(i)->GetFloat("pts");
            }
            t->ranks.count++;
            e = &t->ranks[rank];
            e->count = 0;
            e->scored = 0;
            e->natural = 0;
            e->total = 0.0f;
            e->pts = pts;
            e->thresh = thresh;
            SafeSprintf(e->adj, sizeof(e->adj), "%s ", adj);
        }
    }
    if (table != def) {
        FreeValueTable(table);
    }
    FreeValueTable(def);
}

// All of a car's trackers behind one Meter. Talks to: amaster and betarace (scoring), awards, tutorial, sound, locale.
namespace {
class TrackerArray : public Meter {
public:
    // CreateTrackerArray builds nine stunt trackers for one car and loads their
    // rank data. Air, drift and close calls are passed the count sound but ignore it.
    TrackerArray(StuntFactory* hud, int car_index, f32* hispeed) {
        int i;
        Unused2(&hispeed);
        cnt = new ("cntsound") CountSound("counter.sfx", "fcount.sfx", car_index);
        list.Push(new ("airtracker") AirTracker(hud, car_index, cnt));
        list.Push(new ("drifttracker") DriftTracker(hud, car_index, cnt));
        list.Push(new ("ccalltracker") CloseCallTracker(hud, car_index, cnt));
        list.Push(new ("360tracker") SpinTracker(hud, car_index));
        list.Push(new ("throwtracker") ThrowTracker(hud, car_index));
        list.Push(new ("jmpcmbtracker") JumpComboTracker(hud, car_index));
        list.Push(new ("carhittracker") CarHitTracker(hud, car_index));
        list.Push(new ("crashtracker") CrashTracker(hud, car_index));
        list.Push(new ("ringtracker") RingTracker(hud, car_index));
        for (i = 0; i < list.Count(); i++) {
            LoadStuntRankData(*list.At(i));
        }
        active = 1;
        car = car_index;
    }
    // Deletes all trackers before deleting the array's CountSound.
    virtual ~TrackerArray(void) {
        int i;
        for (i = 0; i < list.count; i++) {
            delete list[i];
        }
        delete cnt;
    }
    // BetaCar::Reset activates the meter, restores the car's score scale to one
    // and initializes every stunt tracker.
    virtual void Init(void) {
        int i;
        active = 1;
        gStuntScoreScale[car] = 1.0f;
        for (i = 0; i < list.count; i++) {
            list[i]->Init();
        }
    }
    // Calls Reset on each tracker in list order, leaving the array's active flag and score scale alone. On the
    // wrong-way reset (no Wipe first) a ranked entry is stopped with 0 points: it takes the pop-up slot but shows
    // nothing.
    virtual void Reset(void) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Reset();
        }
    }
    // Returns the points scored this frame; BetaCar::Update adds them, scaled, to BetaCar::meter, which decides nothing
    // (betarace.cpp). Unless damage is near zero, only trackers that rate while wrecked run.
    virtual f32 Rate(const CarBody* race_car) {
        f32 sum = 0.0f;
        if (active && !IsCarFinished(race_car->index) && IsCarRacing(race_car->index) && !IsTutorialDone() &&
            TutorialAllowsStunts()) {
            int i;
            for (i = 0; i < list.count; i++) {
                if (NearZero(race_car->damage) || list[i]->RatesWhileWrecked()) {
                    sum += list[i]->Rate(race_car);
                }
            }
        }
        cnt->Update();
        return sum;
    }
    // Gates stunt rating, hits, bumps and awards for the car. Crash and finish handling still run.
    virtual void SetActive(u8 on) { active = on; }
    // The active meter passes each tracker the hit magnitude and other car index
    // from OnCarContact.
    virtual void Hit(f32 mag, int other) {
        if (active) {
            int i;
            for (i = 0; i < list.count; i++) {
                list[i]->Hit(mag, other);
            }
        }
    }
    // While active, the meter forwards bumps from OnCarHitVolume to every tracker.
    virtual void Bump(const CarBody* race_car, int kind, void* other) {
        if (active) {
            int i;
            for (i = 0; i < list.count; i++) {
                list[i]->Bump(race_car, kind, other);
            }
        }
    }
    // Forwards the same car to Crash on every listed tracker, without checking active or damage.
    virtual void Crash(const CarBody* race_car) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Crash(race_car);
        }
    }
    // Calls Stop on each tracker with the same car, then updates CountSound once.
    virtual void Stop(const CarBody* race_car) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Stop(race_car);
        }
        cnt->Update();
    }
    // While active, forwards the award amount, car and kind to every tracker in the list.
    virtual void Award(f32 v, CarBody* race_car, int kind) {
        if (active) {
            int i;
            for (i = 0; i < list.count; i++) {
                list[i]->Award(v, race_car, kind);
            }
        }
    }
    // Calls Start on each listed tracker in order with the same car.
    virtual void Start(const CarBody* race_car) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Start(race_car);
        }
    }
    // Returns 1 if any tracker in the array reports a ranked air stunt,
    // else 0.
    virtual int AirRanked(void) const {
        int i;
        for (i = 0; i < list.count; i++) {
            if (list.data[i]->AirRanked()) {
                return 1;
            }
        }
        return 0;
    }
    // Returns 1 on the first tracker in the array with a pending stunt
    // (forwarding out to it), else 0.
    virtual int Pending(f32* out) const {
        int i;
        for (i = 0; i < list.count; i++) {
            if (list.data[i]->Pending(out)) {
                return 1;
            }
        }
        return 0;
    }
    // Passes the results factory to each listed tracker's Fill, even if an earlier tracker got no display line.
    virtual void Fill(StuntFactory* factory) const {
        int i;
        for (i = 0; i < list.count; i++) {
            list.data[i]->Fill(factory);
        }
    }
    // Passes the car to Land on every listed tracker without testing the array's active flag.
    virtual void Land(const CarBody* race_car) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Land(race_car);
        }
    }
    // Returns 1 if any tracker in the array has a nonzero Total(), else 0
    // (boolean presence check, not a sum).
    virtual s32 Total(void) const {
        int i;
        for (i = 0; i < list.count; i++) {
            if (list.data[i]->Total()) {
                return 1;
            }
        }
        return 0;
    }
    // Calls Dump on each listed tracker. The debug calls for labels, ranks and totals produce no output in this build.
    virtual void Dump(void) {
        int i;
        for (i = 0; i < list.count; i++) {
            list[i]->Dump();
        }
    }

    FixedSimpleArray<Tracker*, 16> list;  // offset 0x4
    // The count sounds; the trackers that are passed it ignore it.
    CountSound* cnt;               // offset 0x50
    // 0 skips Rate, Hit, Bump and Award.
    u8 active;                     // offset 0x54
    // Car slot; Init sets its gStuntScoreScale back to 1.
    s32 car;                       // offset 0x58
};
}  // namespace

// Checks the car body's ACAR tag so AI cars skip ring and stunt counter sound creation.
int IsAiCar(int car) { return (u32)gCarBodies[car]->type == 'ACAR'; }

// Sets the car's stunt score scale to 1 and creates its HUD trackers. The constructor ignores hispeed.
Meter* CreateTrackerArray(StuntFactory* hud, int car, f32* hispeed) {
    gStuntScoreScale[car] = 1.0f;
    return new ("arraytracker") TrackerArray(hud, car, hispeed);
}

// Passes the stunt type, car and rank to Notify in watcher list order, checking the count on each iteration.
void NotifyStuntWatchers(s32 type, int car, int rank) {
    int i;
    for (i = 0; i < gStuntWatchers.count; i++) {
        gStuntWatchers[i]->Notify(type, car, rank);
    }
}

// Appends the watcher pointer to the eight-slot stunt notification list without checking for duplicates.
void AddStuntWatcher(StuntWatcher* w) {
    gStuntWatchers.Push(w);
}

// Removes the watcher only if Find returns an index other than -1.
void RemoveStuntWatcher(StuntWatcher* w) {
    int k = gStuntWatchers.Find(w);
    if (k == -1) {
        return;
    }
    gStuntWatchers.RemoveAt(k);
}

// Case-insensitively looks up name in gStuntNames and returns its stunt
// type index, or -1 if not found.
int FindStuntTypeByName(const char* name) {
    int i;
    for (i = 0; i < ARRAY_COUNT(gStuntNames); i++) {
        if (strcasecmp(gStuntNames[i], name) == 0) {
            return i;
        }
    }
    return -1;
}
