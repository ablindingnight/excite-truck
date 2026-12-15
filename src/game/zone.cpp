// Gate challenge ("zone") mode (0x8013CB10-0x801444C4): ZoneMaster drives the timed ring/gate
// challenge - levels of gates read from the event's zones file, crossing tests per car, the timer,
// time bonuses, the HUD layouts and the pre-race and results overlays. Names are guesses apart from
// the allocation tags, keys and messages.
// Talks to: amaster, ovlayout, stdoverlay, artanim, gradesched, model, phystask.
//
// ZoneHud and ZoneMaster live in an anonymous namespace and ZoneMaster's virtuals from Update on are inline:
// CodeWarrior emits them at the end of the unit after the ZoneSubTask/ZoneMaster vtables, with their
// literals pooled behind them (the original .data layout; see betarace.cpp).
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "game/common.h"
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
#include "game/artelemcopy.h"
#include "game/v2.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/racesetup.h"
#include "game/raceprog.h"
#include "game/gamedb.h"
#include <revolution/MTX/vec.h>
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/clamp01.h"
#include "game/round.h"
#include "game/stopsound.h"

const char* GetTrackResourceFileName(void);
extern "C" {
void* CreateTriggerMaster(void);
}


void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
extern "C" f32 GetZonePhysicsTime(void);
extern u8 gZoneSuddenDeath;

extern f32 gPhysicsTime;     // current race time
extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)

extern "C" ILayout* LoadOverlayLayout(const char* name);

extern "C" GameSound* CreateSound2D(const char* name, int flags);

class TruckPath {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual struct TrackPos* GetPos(void);  // 0x18
};

struct TrackPos {
    u8 pad0[0x48];
    f32 dist;  // offset 0x48
};

struct Truck {
    u8 pad0[0x54];
    ZoneVec3 vel;  // offset 0x54
    ZoneVec3 p60;  // offset 0x60
    u8 pad6C[0x94 - 0x6C];
    ZoneVec3 pos;  // offset 0x94
    u8 padA0[0x118 - 0xA0];
    f32 dirX;  // offset 0x118
    u8 pad11C[0x4];
    f32 dirZ;  // offset 0x120
    u8 pad124[0x270 - 0x124];
    TruckPath* path;  // offset 0x270
    u8 pad274[0x59C - 0x274];
    s32 model;  // offset 0x59C
    u8 pad5A0[0x5BC - 0x5A0];
    f32 dt;  // offset 0x5BC
    u8 pad5C0[0x2690 - 0x5C0];
    f32 boost;  // offset 0x2690
};
extern "C" Truck* GetRaceCarRec(int index);

static inline ValPoint GetPt(ValueNode* node, const char* key) { return node->GetPoint(key); }
static inline int ClampI(int x, int lo, int hi) {
    if (x > lo) {
        lo = x;
    }
    if (lo < hi) {
        hi = lo;
    }
    return hi;
}
inline f32 Max(f32 a, f32 b) { return a > b ? a : b; }
inline f32 Min(f32 a, f32 b) { return a < b ? a : b; }
#include "game/floor.h"

// One gate: two posts on the ground plane, an optional ring height.
// The end points: retail copies them as one 24-byte block in Gate::operator=, so they form one struct.
struct GateSeg {
    ZoneVec3 a;     // offset 0x0
    ZoneVec3 b;     // offset 0xC

    void Settle(s16* ground_hint);  // name unproven: both posts onto the ground, half a unit up
};

class Gate : public GateSeg {
public:
    Gate(void);
    void Init(ValueNode* node, f32 width);
    void Scale(f32 factor);
    void Settle(void) { GateSeg::Settle(&h); }
    Gate& operator=(const Gate& gate);
    ZoneVec3 Center(void) const { return ZoneVec3(Lerp(a.x, b.x, 0.5f), Lerp(a.y, b.y, 0.5f), Lerp(a.z, b.z, 0.5f)); }

    f32 t;      // offset 0x18
    s16 h;      // offset 0x1C
    u8 ring;    // offset 0x1E
    f32 ringY;  // offset 0x20
};

struct ZoneLevel {
    ~ZoneLevel(void);

    s32 n;         // offset 0x0
    Gate* gates;   // offset 0x4
    f32 timeScale;  // offset 0x8
    s32 mult;      // offset 0xC
    s32 score;     // offset 0x10
};

struct ZoneLevels {
    ZoneLevels(ValueTable* t);
    ~ZoneLevels(void) {
        delete[] levels;
        levels = 0;
    }

    s32 n;              // offset 0x0
    ZoneLevel* levels;  // offset 0x4
};

struct Tune {
    f32 wideOpenSpeedF;      // offset 0x0
    s32 levelupGates;        // offset 0x4
    f32 lowTimeWarnT;        // offset 0x8
    s32 awesomeComboX;       // offset 0xC
    f32 wideOpenIncreaseT;   // offset 0x10
    s32 highestLevel;        // offset 0x14
    f32 bigLifeTimer;        // offset 0x18
    f32 timeBonus;           // offset 0x1C
    f32 timeBonusLen;        // offset 0x20
    f32 timeBonusStartT;     // offset 0x24
    f32 lifeBoostFactor;     // offset 0x28
    s32 basePerfectScore;    // offset 0x2C
    f32 secondaryTimerLen;   // offset 0x30
    f32 gatePenalty;         // offset 0x34
    f32 ringTimeBonus;       // offset 0x38

    f32 BonusAt(f32 t) const {
        return LerpRange(0.0f, timeBonusLen, timeBonus, 0.0f, t - timeBonusStartT);
    }
};

// Interval timer on the race clock (0x8001DAE0..): length, start time.
#include "game/timer.h"
#include "game/cartypes.h"

template <typename T, int N>
class FixedArray {
public:
    FixedArray(void) {
        data = storage;
        max = N;
        count = 0;
    }
    ~FixedArray(void) {
        data = 0;
        count = 0;
        max = 0;
    }
    void Add(const T& v) {
        T* p = &data[count++];
        *p = v;
    }
    // Name from ArrayBase (arraybase.h).
    T& AppendSlot(void) { return data[count++]; }
    void DeleteAll(void) {
        int i;
        for (i = 0; i < count; i++) {
            delete data[i];
        }
    }
    T* data;    // offset 0x0
    s32 count;  // offset 0x4
    s32 max;    // offset 0x8
    T storage[N];
};

extern Tune gZoneTuning;
extern "C" void* GetModelInfo(int id);
struct Shape {
    u8 pad0[0x2C];
    f32 left;   // offset 0x2C
    f32 right;  // offset 0x30
};

struct Stats {
    s32 mult;     // offset 0x0
    s32 one;      // offset 0x4
    s32 one2;     // offset 0x8
    s32 rating;   // offset 0xC
    s32 perfect;  // offset 0x10
    s32 score;    // offset 0x14
    s32 bonus;    // offset 0x18
};

inline int NearZero(f32 x) {
    return FAbs(x) <= __float_epsilon[0];
}


extern "C" const f32 kGateTimeBonus;  // 5.0: seconds a gate adds

// A car's gate-run state in the zone mode (0x12C); class name unproven. Was named CarState here, the name of
// carstate.cpp's 0x2B4 physics state.
struct ZoneCar {
    ZoneCar(void);
    f32 BonusScale(void) {
        if (gate_time_scale_timer.Active()) {
            return LerpRange(0.5f, 1.0f, 0.0f, 1.0f, gate_time_scale_timer.Progress());
        }
        return 1.0f;
    }
    void EndCombo(void) {
        if (combo > 0) {
            lastCombo = combo;
            comboEndT = GetZonePhysicsTime();
            combo = 0;
        }
    }
    void EndStreak(void) {
        if (streak > 0) {
            tD0.Start();
        }
        streak = 0;
    }
    int AddTime(f32 dt) {
        int r = 1;
        if (gZoneSuddenDeath) {
            f32 old = timeLeft;
            timeLeft = Clamp01(old + dt / kGateTimeBonus);
            if (old < timeLeft) {
                gainT = timeLeft - old;
            } else if (NearZero(timeLeft) && !(FAbs(old) <= __float_epsilon[0])) {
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
        tB0.start = -999.0f;
        tB8.start = -999.0f;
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
        finalScore = 0;
        timeBonus = 0;
        lives = 3;
        doneT = -999.9f;
    }
    void ResetGates(void) {
        gates = 0;
        gate = 0;
        streak = 0;
    }
    void OnGate(void) {
        combo++;
        gates++;
        maxCombo = maxCombo > combo ? maxCombo : combo;
        if (refill) {
            refill = 0;
            AddTime(kGateTimeBonus);
        }
        if (combo % gZoneTuning.awesomeComboX == 0) {
            tB8.Start();
        }
    }
    void Miss(void) {
        miss_timer.Start();
        EndCombo();
        EndStreak();
        if (!gZoneSuddenDeath) {
            AddTime(kGateTimeBonus);
        }
    }
    void SetWidth(Truck* truck) {
        Shape* model_shape = (Shape*)GetModelInfo(truck->model);
        gateWidth = model_shape->right - model_shape->left;
    }

    s32 rating;  // offset 0x0
    s32 i4;      // offset 0x4
    f32 f8;      // offset 0x8
    s32 hits[4];  // offset 0xC
    s32 i1C;      // offset 0x1C
    s32 i20[10];  // offset 0x20
    Stats stats;  // offset 0x48
    Stats prev;   // offset 0x64
    s32 bonus;   // offset 0x80
    f32 bonusT;  // offset 0x84
    s32 total;   // offset 0x88
    s32 i8C;     // offset 0x8C
    u8 b90;      // offset 0x90
    u8 b91;      // offset 0x91
    u8 b92;      // offset 0x92
    f32 timeLeft;  // offset 0x94
    Timer bonus_timer;  // offset 0x98
    Timer miss_timer;  // offset 0xA0
    Timer time_missed_timer;  // offset 0xA8
    Timer tB0;  // offset 0xB0
    Timer tB8;  // offset 0xB8
    Timer tC0;  // offset 0xC0
    Timer gate_time_scale_timer;  // offset 0xC8
    Timer tD0;  // offset 0xD0
    Timer score_star_timer;  // offset 0xD8
    s32 maxCombo;   // offset 0xE0
    s32 combo;      // offset 0xE4
    s32 gates;      // offset 0xE8
    f32 gainT;      // offset 0xEC
    f32 comboEndT;  // offset 0xF0
    s32 lastCombo;  // offset 0xF4
    u8 refill;      // offset 0xF8
    s32 perfectLevels;  // offset 0xFC
    s32 streak;     // offset 0x100
    Gate* gate;  // offset 0x104
    f32 clock;   // offset 0x108
    s32 score;   // offset 0x10C
    s32 finalScore;  // offset 0x110
    s32 timeBonus;   // offset 0x114
    bool human;  // offset 0x118
    s32 done;    // offset 0x11C
    f32 doneT;   // offset 0x120
    s32 lives;   // offset 0x124
    f32 gateWidth;  // offset 0x128
};

class ISubTaskMgr {
public:
    virtual ~ISubTaskMgr(void) = 0;
    virtual int GetDriveTarget(void) = 0;
    virtual int vf10(void) = 0;
    virtual int vf14(int car) = 0;
    virtual void vf18(void) = 0;
    virtual int vf1C(int x) = 0;
    virtual void Update(void) = 0;
    virtual void Reset(void) = 0;
    virtual int GetRespawn(void) = 0;
};

inline ISubTaskMgr::~ISubTaskMgr(void) {}

class CSubTaskMgr : public ISubTaskMgr {
public:
    virtual ~CSubTaskMgr(void) {}
    virtual int GetDriveTarget(void);
    virtual int vf10(void);
    virtual int vf14(int car);
    virtual void vf18(void);
    virtual int vf1C(int x);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(void);
};

class Deletable {
public:
    virtual ~Deletable(void);
};

struct GateHit {
    Gate* gate;
    f32 dist;
};

// Plays a list of art animations (artanim.cpp); allocated with the "ArtAnimManager" tag.
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/resultscreen.h"

// Result panel animation item.
class AnimItem {
public:
    virtual ~AnimItem(void);
    u8 pad4[0x19 - 0x4];
    u8 active;  // offset 0x19
    u8 pad1A[0x49 - 0x1A];
    u8 play;  // offset 0x49
    u8 b4A;   // offset 0x4A
    u8 b4B;   // offset 0x4B
};



static inline void InitText(char* text) {
    memset(text, 'z', 3);
    text[3] = 0;
}

// Results panel state owned by the master (0x134 in ZoneMaster).
namespace {
struct ZoneHud : public ResultsScreen {
    void Open(void);
    ZoneHud(void) {
        layout = 0;
        timeBonusAnim = 0;
        noTimeBonusAnim = 0;
        ringAnim = 0;
        outro = 0;
        complete1 = 0;
        complete2 = 0;
        InitText(score);
        InitText(bonus);
        InitText(bonusTitle);
        InitText(finalText);
        InitText(totalText);
        InitText(grade);
        InitText(noBonusText);
        InitText(timeLeft);
        InitText(textC6);
        InitText(textDA);
        InitText(failText);
    }
    ~ZoneHud(void) { Clear(); }
    void Clear(void) {
        if (layout) {
            delete layout;
            layout = 0;
        }
        if (timeBonusAnim) {
            delete timeBonusAnim;
            timeBonusAnim = 0;
        }
        if (noTimeBonusAnim) {
            delete noTimeBonusAnim;
            noTimeBonusAnim = 0;
        }
        if (ringAnim) {
            delete ringAnim;
            ringAnim = 0;
        }
        if (outro) {
            delete outro;
            outro = 0;
        }
        if (complete1) {
            delete complete1;
            complete1 = 0;
        }
        if (complete2) {
            delete complete2;
            complete2 = 0;
        }
    }
    static void Play(GameSound* it) {
        if (it) {
            it->start = 1;
            it->loop = 0;
            it->stop = 0;
        }
    }
    static void Show(GameSound* it) {
        if (it && !it->playing) {
            it->start = 1;
            it->loop = 0;
            it->stop = 0;
        }
    }
    int Update(ZoneCar* zone_car);
    void SetComplete(void) {
        SafeStrCopy(textC6, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"), 0x14);
        SafeStrCopy(textDA, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"), 0x14);
        SafeStrCopy(failText, "", 0x14);
    }
    void SetTimedOut(void) {
        SafeStrCopy(failText, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
        SafeStrCopy(textC6, "", 0x14);
        SafeStrCopy(textDA, "", 0x14);
    }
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
        StopSound(timeBonusAnim);
        StopSound(noTimeBonusAnim);
        StopSound(ringAnim);
        ringShown = 0;
        StopSound(outro);
        StopSound(complete1);
        StopSound(complete2);
    }
    void Reset(void);
    void Init(void);

    // Reader whose name is ours: HandleKey re-reads the state through it after testing it directly.
    int State(void) const { return state; }

    GameSound* timeBonusAnim;    // offset 0x14
    GameSound* noTimeBonusAnim;  // offset 0x18
    GameSound* ringAnim;         // offset 0x1C
    u8 ringShown;               // offset 0x20
    u8 pad21[0x3];
    GameSound* outro;      // offset 0x24
    GameSound* complete1;  // offset 0x28
    GameSound* complete2;  // offset 0x2C
    char score[0x14];        // offset 0x30
    char bonus[0x14];        // offset 0x44
    char bonusTitle[0x14];   // offset 0x58
    char finalText[0x14];    // offset 0x6C
    char totalText[0x14];    // offset 0x80
    char grade[0xA];         // offset 0x94
    char noBonusText[0x14];  // offset 0x9E
    char timeLeft[0x14];     // offset 0xB2
    char textC6[0x14];       // offset 0xC6
    char textDA[0x14];       // offset 0xDA
    char failText[0x14];     // offset 0xEE
    u8 pad102[0x104 - 0x102];
    s32 level;   // offset 0x104
    s32 animId;  // offset 0x108
    s32 show_time_left;    // offset 0x10C
    s32 show_time_bonus;    // offset 0x110
    s32 show_grade;    // offset 0x114
    s32 show_final_score;    // offset 0x118
};
}

// Ring of recent events (0xC bytes each).
struct EventRing {
    EventRing(void) {
        tail = 0;
        cap = 8;
        data = storage;
        head = 0;
    }
    ~EventRing(void) { data = 0; }
    struct Entry {
        int Expired(f32 now) { return now - time >= 1.0f; }
        f32 Age(f32 now, f32 life) { return (now - time) / life; }
        f32 time;   // offset 0x0
        f32 bonus;  // offset 0x4
        Gate* gate;  // offset 0x8
    };
    int Count(void) const { return (cap + (tail - head)) % cap; }
    Entry* Get(int i) const {
        if (i >= Count()) {
            return 0;
        }
        return &data[(head + i + cap) % cap];
    }
    Entry* Push(void) {
        Entry* entry = &data[tail];
        tail = (tail + 1) % cap;
        if (tail == head) {
            head = (head + 1) % cap;
        }
        return entry;
    }
    Entry* Pop(void) {
        Entry* entry = Get(0);
        if (entry) {
            head = (head + 1) % cap;
        }
        return entry;
    }
    Entry* data;  // offset 0x0
    s32 cap;      // offset 0x4
    s32 tail;     // offset 0x8
    s32 head;     // offset 0xC
    Entry storage[8];
};

template <typename T>
struct Wrap {
    T a;
};


extern "C" int HasGreenFlagStarted(void);  // amaster.cpp: nonzero while the race is running

extern "C" Gate* FindGateBefore(ZoneLevel* level_data, f32 path_distance);
extern "C" u32 GetZoneLevelColor(u32 i);


#include "game/zoneresults.h"
#include "game/ease.h"
#include "game/tscale.h"

// Ideal-path walker from the track map unit (0x801352B8..).
struct CenterLine;
extern "C" void fn_801B8048(Respawn* placement, LineFollower* follower, f32 side, f32 dist);  // placecar.cpp

static inline int Boosting(Truck* truck) { return !NearZero(truck->boost); }

namespace {
class ZoneMaster : public GameMode {
public:
    void MarkHitGates(FixedArray<GateHit, 8>& hits);
public:
    ZoneMaster(RaceSetup* race);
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
    virtual void FillResults(ZoneResults* results);
    virtual void LockResults(void);
    virtual void UnlockResults(void);
    virtual int GetOverlayFlags(int p);
    virtual void* CreateDeityTaskMgr(void);
    virtual int GetStartPosition(Respawn* respawn, int idx, int c);
    virtual void RespawnCar(int car);
    virtual void RespawnCarNearPlace(int car, int b);
    virtual int HandleKey(int p, int key);
    virtual int DrawIntro(int view);
    virtual f32 GetIntroTime(void);
    virtual int HasClosure(void);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);

    Gate* NextGate(Gate* gate) const {
        Gate* first = CurLevel()->gates;
        if (gate == CurLevel()->gates + CurLevel()->n - 1) {
            gate = first;
        } else {
            gate++;
        }
        return gate;
    }
    void DrawGateBar(const PlainVec3& from, const PlainVec3& to, f32 t);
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
    ZoneCar* GetCar(int i) { return &cars[i]; }
    void UpdateCars(void);  /* Helper name unproven */
    int Paused(f32 now) { return 0; }
    ZoneLevel* CurLevel(void) const { return &levels->levels[level]; }
    Gate* FirstGate(int car) const {
        Truck* truck = GetRaceCarRec(car);
        f32 path_distance = truck->path->GetPos()->dist;
        return NextGate(FindGateBefore(CurLevel(), path_distance));
    }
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
    int MaxBonus(int lvl) const {
        f32 bonus = gZoneTuning.timeBonus * levels->levels[lvl].score;
        return Round(bonus * levels->levels[lvl].mult);
    }
    int TimeBonusPoints(ZoneCar* zone_car) {
        if (gZoneTuning.BonusAt(GetZonePhysicsTime() - zone_car->bonusT) > 0.0f) {
            return Round(gZoneTuning.timeBonus);
        }
        return 0;
    }
    void ScoreGate(ZoneCar* zone_car) {
        int bonus_points;
        int max_bonus;
        int bonus;
        zone_car->tB0.Start();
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
        zone_car->bonus = zone_car->stats.mult * zone_car->stats.one * (zone_car->stats.score * zone_car->stats.one2) + (bonus + zone_car->stats.perfect);
        zone_car->bonusT = GetZonePhysicsTime();
        zone_car->score_star_timer.Start();
        zone_car->gate_time_scale_timer.Start();
        zone_car->score += zone_car->bonus;
        zone_car->bonus_timer.Start();
        zone_car->AddTime(CurLevel()->timeScale);
        zone_car->hits[zone_car->stats.rating]++;
    }
    void SetTotal(int car) { cars[car].total = cars[car].score; }
    void DrawHits(FixedArray<GateHit, 8>* hits);

    s32 unk4;                                         // offset 0x4
    Wrap<Wrap<FixedArray<ILayout*, 16> > > layouts;  // offset 0x8
    void SaveLayouts(void);
    void ToggleLayoutEdit(void);
    ILayout* mainLyt;     // offset 0x54
    ILayout* closureLyt;  // offset 0x58
    ILayout* resultLyt;   // offset 0x5C
    Deletable* triggers;  // offset 0x60
    ZoneLevels* levels;  // offset 0x64
    s32 level;           // offset 0x68
    Timer level_timer;  // offset 0x6C
    Timer perfect_level_timer;  // offset 0x74
    Timer time_gain_timer;  // offset 0x7C
    Timer time_penalty_timer;  // offset 0x84
    Timer expired_bonus_timer;  // offset 0x8C
    f32 expired_bonus;  // offset 0x94
    f32 time_gain;  // offset 0x98
    f32 time_penalty;  // offset 0x9C
    s32 tex[5];      // offset 0xA0
    s32 ringModel;   // offset 0xB4
    ZoneCar* cars;  // offset 0xB8
    s32 nCars;       // offset 0xBC
    Wrap<EventRing> events;  // offset 0xC0
    s32 nHumans;     // offset 0x130
    ZoneHud hud;     // offset 0x134
    f32 results_delay;         // offset 0x250
    GameSound* prerace;   // offset 0x254
    u8 prerace_started;          // offset 0x258
    u8 pad259[0x268 - 0x259];
    f32 volume;      // offset 0x268
    u8 results_locked;         // offset 0x26C
    GameSound* fcount;   // offset 0x270
    GameSound* ringhit;  // offset 0x274
    GameSound* levelup;  // offset 0x278
    GameSound* missflag;  // offset 0x27C
    Glow glow;       // offset 0x280
    s32 level_color;        // offset 0x288
    Gate* nextGate;  // offset 0x28C
    f32 nextT;       // offset 0x290
    u8 b294;         // offset 0x294
    u8 pad295[0x298 - 0x295];
};
}

static inline void LoadSound(GameSound*& sound, const char* name) {
    sound = CreateSound2D(name, 1);
    if (!sound) {
        GamePanic("%s does not exist", name);
    }
}


u8 gZoneSuddenDeath;
ZoneMaster* gZoneMaster;
extern const u32 gZoneTimerColor = ARGB(0xFF, 0x2A, 0x85, 0xF0);
Tune gZoneTuning;

extern "C" {

int IsSlowMotionPhysics(int p) { return GetPhysicsSpeedMode() == 2; }

f32 GetZonePhysicsTime(void) { return gPhysicsTime; }

int IsZoneNodeNamed(const char* name, ValueNode* node) { return strcmp(node->GetName(), name) == 0; }

void CenterArtElem(ArtElem* art_elem) {
    art_elem->pos.x -= art_elem->w / 2;
    art_elem->pos.y -= art_elem->h / 2;
}


/* The 2D helpers below are invented (names unproven); their SHAPES are what retail's code fixes:
   scalar parameters passed by value (arguments evaluated right to left, each expression argument is its own
   object) for the sum of two products and for the squared length, and a V2C built from two differences inside
   the distance helper, as CheckGateCrossing uses it. */

static inline f32 Dot(const V2& a, const V2& b) { return SumProd(a.x, b.x, a.y, b.y); }
/* Dot of a turned a quarter (a.y, -a.x) with b. */
static inline f32 Cross(const V2& a, const V2& b) { return SumProd(a.y, b.x, -a.x, b.y); }
static inline void AddScaled(V2& d, const V2& v, f32 s) {
    d.x += v.x * s;
    d.y += v.y * s;
}
static inline void Scale(V2& v, f32 s) {
    v.x *= s;
    v.y *= s;
}
static inline void Offset(V2& q, const V2& p, const V2& d, f32 s) {
    q.x = p.x + d.x * s;
    q.y = p.y + d.y * s;
}
/* The point a little behind the truck along its heading. */
static inline void TailPoint(V2& q, const V2& p, Truck* truck) {
    V2C dir(truck->dirX, truck->dirZ);
    Offset(q, p, dir, -0.083416760f);
}

// Seconds a gate adds (declared extern above). Defined here, between the first function that pools 0.5f and
// CheckGateCrossing: retail holds it as the second .sdata2 entry, separate from the pooled 5.0f literal of the tuning
// loader. Defining it above its users would let the compiler fold it into them.
const f32 kGateTimeBonus = 5.0f;

// Did the truck's step (p = predicted position, q = a little behind it) cross the car's gate line?
// 0 = no, 1 = crossed the line outside the posts (or missed the ring), 2 = through the gate.
int CheckGateCrossing(ZoneCar* zone_car, int car) {
    Gate* gate = zone_car->gate;
    int r = 0;
    Truck* truck = GetRaceCarRec(car);
    ZoneVec3 mid;  // declared ahead of pos: retail's frame has it above
    ZoneVec3 pos;
    V2 p;
    V2 q;
    V2 a;
    V2 b;
    V2 ab;
    f32 dt = truck->dt;
    pos.x = truck->pos.x + truck->vel.x * dt;
    pos.y = truck->pos.y + truck->vel.y * dt;
    pos.z = truck->pos.z + truck->vel.z * dt;
    p.x = pos.x;
    p.y = pos.z;
    TailPoint(q, p, truck);
    a.x = gate->a.x;
    a.y = gate->a.z;
    b.x = gate->b.x;
    b.y = gate->b.z;
    ab.x = a.x - b.x;
    ab.y = a.y - b.y;
    int nearA = DistanceSquared2D(a, p) < DistanceSquared2D(b, p);
    f32 wa = nearA ? zone_car->gateWidth * 0.5f : 0.0f;
    f32 wb = !nearA ? zone_car->gateWidth * 0.5f : 0.0f;
    f32 len = sqrt(Len2(ab.x, ab.y));
    len = 0.01f > len ? 0.01f : len;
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
    if (r == 2 && gate->ring) {
        mid.Set(Lerp(gate->a.x, gate->b.x, 0.5f), Lerp(gate->a.y, gate->b.y, 0.5f), Lerp(gate->a.z, gate->b.z, 0.5f));
        ZoneVec3 at;
        ZoneVec3 ring;
        f32 half = PSVECDistance(&gate->a, &gate->b) / 2.0f;
        ring.y = gate->ringY;
        f32 zv = mid.z;
        ring.x = mid.x;
        ring.z = zv;
        f32 dtv = truck->dt;
        at.x = truck->pos.x + truck->vel.x * dtv;
        at.y = truck->pos.y + truck->vel.y * dtv;
        at.z = truck->pos.z + truck->vel.z * dtv;
        if (PSVECSquareDistance(&at, &ring) > half * half) {
            r = 1;
        }
    }
    return r;
}








int CheckGateProximity(const Gate* gate, const PlainValMatrix* car_frame, f32* distance_squared) {
    ZoneVec3 mid = gate->Center();
    ZoneVec3 d;
    d.x = mid.x - car_frame->origin.x;
    d.y = mid.y - car_frame->origin.y;
    d.z = mid.z - car_frame->origin.z;
    f32 dist2 = PSVECDotProduct(&d, &d);
    int r = 0;
    if (dist2 < 525.0f * 525.0f) {
        r = PSVECDotProduct(&d, &car_frame->basis.z) > -0.1f;
        if (!r) {
            d.x = gate->b.x - car_frame->origin.x;
            d.y = gate->b.y - car_frame->origin.y;
            d.z = gate->b.z - car_frame->origin.z;
            r = PSVECDotProduct(&d, &car_frame->basis.z) > -0.1f;
        }
        if (r && distance_squared) {
            *distance_squared = dist2;
        }
    }
    return r;
}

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

u32 GetZoneLevelColor(u32 i) {
    u32 colors[6] = {0xFF00FF00, 0xFFFF4040, 0xFF00FFFF, 0xFFFFFF00, 0xFFFF00FF, 0xFFFF7F00};
    return colors[i % 6];
}


extern "C" DeityCar* GetDeityCarByIndex(int i);

// Ring-hit pitch per ring in the current chain.
const f32 gRingHitPitches[5] = {0.7932f, 0.8904f, 0.9433f, 0.9994f, 1.0f};

int GetCarLap(int i) { return GetDeityCarByIndex(i)->State()->lap; }


// Compare two floats: 0 when (nearly) equal, else the sign of a - b.
int CompareFloats(f32 a, f32 b) {
    f32 d = a - b;
    f32 m = (f32)__fabs(d);
    if (m <= __float_epsilon[0]) {
        return 0;
    }
    return d > 0.0f ? 1.0f : -1.0f;
}

int CompareGateTimes(Gate* gate, Gate* other_gate) { return CompareFloats(gate->t, other_gate->t); }

}  // extern "C"

class ZoneSubTask : public CSubTaskMgr {
public:
    virtual ~ZoneSubTask(void) {}
    virtual int GetDriveTarget(void) { return 0; }
    virtual int vf10(void) { return 0; }
    virtual int vf14(int car) { return GetCarLap(car) < 10; }
    virtual int vf1C(int x) { return x; }
};

extern "C" CSubTaskMgr* CreateZoneSubTask(void) { return new ("zstm") ZoneSubTask; }

extern Tune gZoneTuning;
extern "C" void LoadZoneTuneParams(Tune* tuning, ValueNode* node);

ZoneMaster::ZoneMaster(RaceSetup* race) : level_timer(0.8f), perfect_level_timer(0.8f), time_gain_timer(1.0f), time_penalty_timer(1.0f), expired_bonus_timer(2.0f) {
    ValueTable* conf;
    int i;
    int n;
    ValueNode* node;
    ValueTable* t;
    const char* file;

    char buf[0x100];
    mainLyt = LoadOverlayLayout("zlmain.val");
    layouts.a.a.Add(mainLyt);
    closureLyt = LoadOverlayLayout("zlclosure.val");
    layouts.a.a.Add(closureLyt);
    resultLyt = LoadOverlayLayout("zlresult.val");
    layouts.a.a.Add(resultLyt);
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
        triggers = (Deletable*)CreateTriggerMaster();
    }
    {
        file = GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("zonefile", "zones");
        SafeSprintf(buf, sizeof(buf), "*%s/%s.va0", GetTrackResourceFileName(), file);
    }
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
    {
        const char* name = "fcount.sfx";
        LoadSound(fcount, name);
    }
    {
        const char* name = "levelup.sfx";
        LoadSound(levelup, name);
    }
    {
        const char* name = "missflag.sfx";
        LoadSound(missflag, name);
    }
    {
        const char* name = "ringhit.sfx";
        LoadSound(ringhit, name);
    }
    level_color = -1;
    results_locked = 0;
    ringModel = mrModelLoad("unitring.mod", 0, 0);
    prerace = CreateSound2D("chal_prerace.sfx", 1);
    prerace_started = 0;
}

extern "C" {

int CountMatchingChildren(ValueTable* table, const char* name);
int CountZoneChildren(ValueNode* node, const char* name);
void ProjectGateOntoLine(Gate* gate, Gate* prev, Gate* next);
f32 V2Length(const V2* v);

}  // extern "C"

/* Helper name unproven */


/* Helper names unproven (BuildLevel, ReadScore): the level pointer is each helper's parameter, passed as
   &levels[lvl], so it is numbered as an inline object instead of a function local (retail r22 / r18). */
static inline void BuildLevel(ZoneLevel* level_data, ZoneLevel* prev, ValueNode* child) {
    if (prev) {
        s32 j;
        level_data->n = prev->n;
        level_data->gates = new ("zone[]") Gate[level_data->n];
        ValPoint pt = child->FindChild("Zone")->GetPoint("tan");
        f32 w = V2Length(&pt) * 2.0f * GetDifficultyFloat("zone_gate_scale");
        for (j = 0; j < level_data->n; j++) {
            level_data->gates[j] = prev->gates[j];
            level_data->gates[j].Scale(w);
        }
    } else {
        s32 j;
        int k;
        f32 w;
        ValueNode* node;
        level_data->n = CountZoneChildren(child, "Zone");
        level_data->gates = new ("Zone[]") Gate[level_data->n];
        w = GetDifficultyFloat("zone_gate_scale") * child->FindChild("config")->GetFloat("gate_scale", 1.0f);
        k = 0;
        for (j = 0; child->GetChildAt(j) != 0; j++) {
            node = child->GetChildAt(j);
            if (IsZoneNodeNamed("Zone", node)) {
                level_data->gates[k].Init(node, w);
                k++;
            }
        }
    }
    s32 j;
    for (j = 0; j < level_data->n; j++) {
        Gate* gate = &level_data->gates[j];
        if (gate->ring) {
            int gate_count = level_data->n;
            Gate* a = 0;
            int k;
            for (k = 1; k < gate_count; k++) {
                a = &level_data->gates[(gate_count + (j - k)) % gate_count];
                if (!a->ring) {
                    break;
                }
            }
            Gate* b = 0;
            for (k = 1; k < gate_count; k++) {
                b = &level_data->gates[(j + (gate_count + k)) % gate_count];
                if (!b->ring) {
                    break;
                }
            }
            ProjectGateOntoLine(gate, a, b);
        }
    }
    level_data->timeScale = GetDifficultyFloat("zone_time_scale");
    level_data->mult = 1;
    level_data->score = 10;
}
static inline void ReadScore(ZoneLevel* level_data, ValueNode* node, int lvl) {
    if (node) {
        level_data->mult = node->GetInt("m", lvl + 1);
        level_data->score = node->GetInt("flag", 10);
    } else {
        level_data->mult = lvl + 1;
        level_data->score = 10;
    }
    level_data->score = level_data->score * GetDifficultyFloat("score_scale");
}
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
            BuildLevel(&levels[lvl], lvl > 0 ? levels : 0, child);
            sprintf(buf, "scoring_level%d", lvl + 1);
            if (table->HasChild(buf)) {
                ReadScore(&levels[lvl], table->FindChild(buf), lvl);
            } else {
                ReadScore(&levels[lvl], 0, lvl);
            }
            lvl++;
        }
    }
}

extern "C" {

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

void ProjectGateOntoLine(Gate* gate, Gate* prev, Gate* next) {
    ZoneVec3* a = &prev->a;
    ZoneVec3* b = &next->a;
    ZoneVec3* p = &gate->a;
    u32 i;
    for (i = 0; i < 2; i++) {
        V2 pa;
        V2 pb;
        V2 d;
        V2 r;
        V2 e;
        f32 len;
        f32 inv;
        f32 t;
        pa.x = a->x;
        pa.y = a->z;
        pb.x = b->x;
        pb.y = b->z;
        d.x = pb.x - pa.x;
        d.y = pb.y - pa.y;
        len = sqrt(d.x * d.x + d.y * d.y);
        inv = 1.0f / len;
        d.x *= inv;
        d.y *= inv;
        r.x = p->x;
        r.y = p->z;
        e.x = r.x - pa.x;
        e.y = r.y - pa.y;
        t = d.x * e.x + d.y * e.y;
        r.x = pa.x + d.x * t;
        r.y = pa.y + d.y * t;
        p->x = r.x;
        p->y = 0.0f;
        p->z = r.y;
        p++;
        a++;
        b++;
    }
}

}  // extern "C"

void Gate::Init(ValueNode* node, f32 width) {
    ValPoint center = GetPt(node, "center");
    ValPoint tangent = GetPt(node, "tan");
    ValPoint q;
    Perpendicular(&tangent);
    q.x = center.x + tangent.x * width;
    q.y = center.y + tangent.y * width;
    b.y = 0.0f;
    a.y = 0.0f;
    b.x = q.x;
    b.z = q.y;
    q.x = center.x + tangent.x * -width;
    q.y = center.y + tangent.y * -width;
    a.x = q.x;
    a.z = q.y;
    ResetGroundHint(&h);
    ring = node->Has("ring_y");
    if (ring) {
        ringY = node->GetFloat("ring_y");
    }
}

void Gate::Scale(f32 factor) {
    f32 d;
    b.y = 0.0f;
    a.y = 0.0f;
    d = PSVECDistance(&a, &b);
    f32 s = factor / d;
    {
        f32 ay;
        f32 az;
        f32 ax;
        f32 bx;
        f32 by;
        f32 bz;
        bz = b.z;
        az = a.z;
        by = b.y;
        ay = a.y;
        bx = b.x;
        ax = a.x;
        f32 mz = az + (bz - az) * 0.5f;
        f32 my = ay + (by - ay) * 0.5f;
        f32 mx = ax + (bx - ax) * 0.5f;
        ZoneVec3 mid(mx, my, mz);
        a = ZoneVec3(mid.x + s * (ax - mid.x), mid.y + s * (ay - mid.y), mid.z + s * (az - mid.z));
        b = ZoneVec3(mid.x + s * (bx - mid.x), mid.y + s * (by - mid.y), mid.z + s * (bz - mid.z));
    }
}

Gate& Gate::operator=(const Gate& gate) {
    GateSeg::operator=(gate);
    t = gate.t;
    h = gate.h;
    ring = gate.ring;
    ringY = gate.ringY;
    return *this;
}

extern "C" f32 V2Length(const V2* v) { return sqrt(Len2(v->x, v->y)); }

Gate::Gate(void) {}

ZoneLevel::~ZoneLevel(void) {
    delete[] gates;
    gates = 0;
}

extern "C" {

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

}  // extern "C"

ZoneCar::ZoneCar(void)
    : bonus_timer(1.0f), miss_timer(1.25f), time_missed_timer(1.25f), tB0(1.25f), tB8(1.65f), tC0(1.0f), gate_time_scale_timer(0.5f), tD0(0.5f), score_star_timer(0.5f) {}

ZoneMaster::~ZoneMaster(void) {
    int i;
    if (prerace) {
        delete prerace;
    }
    mrModelUnload(ringModel);
    layouts.a.a.DeleteAll();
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

extern "C" void fn_8013EB0C(ZoneMaster* master, int car) {
    ZoneCar* zone_car = &master->cars[car];
    if (zone_car->human) {
        zone_car->rating = 1;
    }
}

extern "C" {
void DrawGateBarSegment(PlainVec3* a, PlainVec3* b, s32 tex, f32 t, int d, int e, int f, int g);
void SnapToGroundWithHint(s16* h, ZoneVec3* p);
void SpawnFireAt(ZoneVec3* pos);
}  // extern "C"
extern "C" {
void ScaleArtElemAroundCenter(ArtElem* art_elem, f32 scale);
void DrawArtElem(ArtElem* art, u32 color, s32 tex);
void DrawTextElemDefault(TextElem* item);
void DrawBlendedTextElement(TextElem* orig, TextElem* item, const char* fmt, f32 alpha, ...);
void DrawLerpedArtElem(ArtElem* from, ArtElem* to, int c0, int c1, s32 tex, f32 alpha);
void DrawFormattedString(u32 color, int size, const char* text, f32 scale, f32 x, f32 y, ...);
}

/* Helper name unproven: puts both posts on the ground, half a unit up. */
inline void GateSeg::Settle(s16* ground_hint) {
    for (u32 k = 0; k < 2; k++) {
        ZoneVec3* p = &a + k;
        SnapToGroundWithHint(ground_hint, p);
        p->y += 0.5f;
    }
}

/* Helper name unproven: the bar drawn above the next gate (endpoints copied as plain vectors). */
inline void ZoneMaster::DrawGateBar(const PlainVec3& from, const PlainVec3& to, f32 t) {
    PlainVec3 a = from;
    PlainVec3 b = to;
    f32 y = (a.y > b.y ? a.y : b.y) + 10.0f;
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


/* Helper name unproven: handles the gates hit this frame. */
inline void ZoneMaster::MarkHitGates(FixedArray<GateHit, 8>& hits) {
    Gate* hit_gate;
    ZoneVec3* endpoint;
    if (!((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0])) {
        int i;
        for (i = 0; i < hits.count; i++) {
            hit_gate = hits.data[i].gate;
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
    DrawHits(&hits);
}

void ZoneMaster::DrawEffects(void) {
    ZoneCar* zone_car;
    int i;
    f32 d2;
    PlainValMatrix* w;
    int nRing;
    GateHit* h;
    int nPlain;
    Gate* gate;

    FixedArray<GateHit, 8> hits;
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
                if (hits.count + 1 > hits.max) {
                    break;
                }
                gate->Settle();
                {
                    h = &hits.AppendSlot();
                    h->gate = gate;
                    h->dist = sqrt(d2);
                }
            }
            gate = NextGate(gate);
        }
    }
    if (hits.count > 0) {
        MarkHitGates(hits);
    }
}

// Stripped by the linker; keeps its constant in place.
extern "C" f32 fn_zone_StubM2(f32 x) { return x * -2.0f; }

extern "C" f32 ScreenToCenteredX(f32 x) { return x - 320.0f; }

extern "C" f32 ScreenToCenteredY(f32 y) { return 240.0f - y; }

int ZoneMaster::DrawClosure(int view) const {
    if ((f32)__fabs(results_delay) <= __float_epsilon[0]) {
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

int ZoneMaster::CanContinue(void) const { return hud.state == 2; }

void ZoneMaster::DrawOverlay(int view) const { DrawHud(view); }

extern "C" void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...);

// Stripped by the linker; keep their literals in place.
extern "C" void fn_zone_TextElem(int len, const char* fmt) {
    GamePanic(" oversized text elem (len %d, fmt \"%s\")", len, fmt);
}

extern "C" void fn_zone_WideOpen(ILayout* layout, int mode, int mult, f32* out) {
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

void ZoneMaster::DrawBonus(int p, ZoneCar* zone_car) const {
    if (zone_car->gate) {
        f32 k = zone_car->BonusScale();
        f32 a = LerpRange(0.0f, gZoneTuning.timeBonusLen, 1.0f, 0.0f, GetZonePhysicsTime() - zone_car->bonusT - gZoneTuning.timeBonusStartT);
        ArtElem* pie = mainLyt->FindArt("bonus_pie");
        f32 r = pie->w * k;
        f32 x = pie->pos.x;
        f32 y = pie->pos.y;
        int n = a * 360.0f;
        if (n > 0) {
            DrawOverlayArc(x, y, r, 0.0f, 0xFF00FF00, n, DegToRad(90.0f), DegToRad(1.0f), tex[4], 0.0f, 0.0f, 1.0f, 1.0f);
            DrawOverlayArc(x, y, r, 0.0f, 0xFF000000, 1, DegToRad(90.0f), DegToRad(4.0f), tex[4], 0.0f, 0.0f, 1.0f,
                        1.0f);
            DrawOverlayArc(x, y, r, 0.0f, 0xFF000000, 1, DegToRad(90.0f) + DegToRad(n), DegToRad(4.0f), tex[4], 0.0f, 0.0f, 1.0f, 1.0f);
        }
        mainLyt->FindArt("score_star_art");
        {
            ArtElem star;
            star = *mainLyt->FindArt("bonus_star_art");
            star.pos.x = pie->pos.x;
            star.pos.y = pie->pos.y;
            CenterArtElem(&star);
            ScaleArtElemAroundCenter(&star, k);
            DrawArtElem(&star, LerpPackedColor(0xFFFFFF, 0xFFFFFFFF, LerpRange(0.2f, 0.0f, 1.0f, 0.0f, a)),
                        tex[3]);
        }
    }
}

void ZoneMaster::DrawNothing(int p, ZoneCar* c) const {}

extern "C" int GetMissedTextAlpha(f32 t) { return LerpRange(0.2f, 0.8f, 200.0f, 0.0f, t); }

extern "C" void GetZoneGateEnds(f32 t, V2* from, V2* to) {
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

// Stripped by the linker; keeps its literals in place.
extern "C" void fn_zone_LevelTitle(ILayout* layout) {
    layout->Find("level_title");
    layout->Find("level_fade_in");
    layout->Find("level_number");
    layout->Find("level_fade_out");
}

void ZoneMaster::DrawLevel(int p, ZoneCar* zone_car) const {
    if (level > 0) {
        if (perfect_level_timer.Active()) {
            f32 a = LerpRange(0.6f, 1.0f, 0.0f, 1.0f, perfect_level_timer.Progress());
            TextElem* it = mainLyt->Find("middle_message");
            if (it) {
                TextElem m;
                m = *it;
                m.scale *= 0.3f;
                m.color = 0xFFFFFF;
                DrawBlendedTextElement(it, &m, "PERFECT LEVEL", a);
            }
            {
                ArtElem* star = mainLyt->FindArt("perfect_star_art");
                ArtElem* score = mainLyt->FindArt("score_star_art");
                if (star) {
                    ArtElem s;
                    int i;
                    s = *star;
                    s.pos.x -= s.w / 2 * zone_car->prev.perfect;
                    for (i = 0; i < zone_car->prev.perfect; i++) {
                        DrawLerpedArtElem(&s, score, -1, -1, tex[3], a);
                        s.pos.x += s.w;
                    }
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
                DrawBlendedTextElement(it, &m, "LEVEL %d", a, level + 1);
            }
        }
    }
}

extern const f32 kArcFullSegments;

void ZoneMaster::DrawMissed(int p, ZoneCar* zone_car) const {
    if (zone_car->time_missed_timer.Active()) {
        f32 t = zone_car->time_missed_timer.Progress();
        u32 col = (GetMissedTextAlpha(t) << 24) | 0xFF7F00;
        V2 a;
        V2 b;
        f32 s;
        GetZoneGateEnds(t, &a, &b);
        s = LerpRange(0.4f, 0.9f, 1.8f, 1.0f, t);
        DrawFormattedString(col, 12, "TIME MISSED", s, 0.0f, ScreenToCenteredY(a.y));
    }
    if (zone_car->timeLeft < gZoneTuning.lowTimeWarnT) {
        f32 f = 1.0f - zone_car->timeLeft / gZoneTuning.lowTimeWarnT;
        DrawOverlayArc(320.0f, 160.0f, 50.0f, 0.0f, ((int)(255.0f * f) << 24) | 0xFFFFFF, kArcFullSegments * (1.0f - f),
                    1.5707964f, 6.2831855f / 100.0f, tex[2], 0.0f, 0.0f, 1.0f, 1.0f);
    }
}

// Emit the time-warning arc constants after the function, in retail pool order.
const f32 kArcFullSegments = 100.0f;

void ZoneMaster::DrawGateStar(int p, ZoneCar* zone_car) const {
    if (zone_car->gate && !IsDone()) {
        f32 k = zone_car->BonusScale();
        ArtElem* art_elem = mainLyt->FindArt("gate_star_art");
        if (art_elem) {
            ArtElem star;
            star = *art_elem;
            CenterArtElem(&star);
            ScaleArtElemAroundCenter(&star, k);
            DrawArtElem(&star, -1, tex[3]);
        }
        DrawTextElemDefault(mainLyt->Find("next_gate"));
    }
}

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

extern "C" {
void DrawLayoutArtByName(ILayout* layout, const char* name, const char* set, int index);
void InterpolateTextElement(TextElem* out, TextElem* from, TextElem* to, f32 t);
void PrintTextElem(TextElem* item, const char* fmt, ...);
}  // extern "C"
extern "C" {
void DrawBlendedColoredTextElement(TextElem* orig, TextElem* item, const char* fmt, f32 alpha, ...);
void DrawModelMasked(int model, void* mtx, int a, int b);
void DrawLightWall(ZoneVec3* pts, int n, int c, s32 lite, s32 glow);
}



static inline void DrawClock(const ZoneMaster* master, f32 seconds) {
    char buf[0x14];
    FormatTime(buf, 0x14, 3, seconds);
    PrintLayoutText(master->mainLyt, "big_timer", "%s", buf);
    DrawLayoutArtByName(master->mainLyt, "stop_watch_art", "stop_watch_artset", 0);
}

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
        EventRing::Entry* e;
        DrawClock(this, zone_car->clock);
        if (time_gain_timer.Active()) {
            f32 t = Ease(time_gain_timer.Progress());
            TextElem* a = mainLyt->Find("timer_increase_0");
            TextElem item;
            InterpolateTextElement(&item, a, mainLyt->Find("timer_increase_1"), t);
            PrintTextElem(&item, "+%.0f", time_gain);
        }
        if (time_penalty_timer.Active()) {
            f32 t = Ease(time_penalty_timer.Progress());
            TextElem* a = mainLyt->Find("timer_decrease_0");
            TextElem item;
            InterpolateTextElement(&item, a, mainLyt->Find("timer_decrease_1"), t);
            PrintTextElem(&item, "-%.0f", time_penalty);
        }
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
            f32 u;
            for (k = 1; age > keys[k] && k < 2; k++) {
            }
            if (k == 2) {
                col = 0xFFFFFF;
            }
            DrawLerpedArtElem(arts[k - 1], arts[k], -1, col, tex[3], Ease(LerpRange(keys[k - 1], keys[k], 0.0f, 1.0f, age)));
        }
    }
}

void ZoneMaster::DrawScore(int view, ZoneCar* zone_car) const {
    int score = zone_car->score - zone_car->timeBonus;
    if (zone_car->bonus_timer.Active() && zone_car->bonus > 50) {
        f32 f = 1.0f - zone_car->bonus_timer.Progress();
        score = zone_car->score - (int)(zone_car->bonus * f);
    }
    DrawScoreOverlays(GetViewCar(view), score);
}

void ZoneMaster::DrawMissedFlag(int p, ZoneCar* zone_car) const {
    if (!zone_car->time_missed_timer.Active() && zone_car->miss_timer.Active()) {
        TextElem* text_elem = mainLyt->Find("missed_start");
        TextElem* missed_end = mainLyt->Find("missed_end");
        f32 t = zone_car->miss_timer.Progress();
        DrawBlendedColoredTextElement(text_elem, missed_end, text_elem->defText, t * t);
    }
}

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
                DrawLerpedArtElem(&s0, &s2, -1, 0xFFFFFF, tex[3],
                            LerpRange(0.0f, zone_car->score_star_timer.len / 2, 0.0f, 1.0f, GetZonePhysicsTime() - zone_car->score_star_timer.start));
                DrawLerpedArtElem(&s1, &s2, -1, 0xFFFFFF, tex[3],
                            LerpRange(zone_car->score_star_timer.len / 2, zone_car->score_star_timer.len, 0.0f, 1.0f, GetZonePhysicsTime() - zone_car->score_star_timer.start));
            } else {
                DrawLerpedArtElem(&s1, &s2, -1, 0xFFFFFF, tex[3], Clamp01(zone_car->score_star_timer.Progress() * 2.0f));
            }
        }
    }
}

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

void ZoneMaster::DrawRing(const Gate* gate, int c) const {
    PlainValMatrix m;
    f32 s;
    m.origin = gate->Center();
    m.basis.x.x = gate->a.x - gate->b.x;
    m.basis.x.y = gate->a.y - gate->b.y;
    m.basis.x.z = gate->a.z - gate->b.z;
    PSVECNormalize(&m.basis.x, &m.basis.x);
    m.basis.y.Set(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&m.basis.x, &m.basis.y, &m.basis.z);
    f32 size = 20.0f;
    s = PSVECDistance(&gate->a, &gate->b) / size;
    m.basis.x.x *= s;
    m.basis.x.y *= s;
    m.basis.x.z *= s;
    m.basis.y.x *= s;
    m.basis.y.y *= s;
    m.basis.y.z *= s;
    m.basis.z.x *= s;
    m.basis.z.y *= s;
    m.basis.z.z *= s;
    m.origin.y = gate->ringY;
    DrawModelMasked(ringModel, &m, -1, c);
}

void ZoneMaster::DrawHits(FixedArray<GateHit, 8>* __restrict hits) {
    DrawNextGate();
    FixedArray<ZoneVec3, 32> pts;
    int i = hits->count - 1;
    for (; i >= 0; i--) {
        GateHit* data = hits->data;
        Gate* g = data[i].gate;
        if (g->ring) {
            if (pts.count > 0) {
                glow.Draw(pts.data, pts.count, level_color);
                pts.count = 0;
            }
            DrawRing(data[i].gate, 2);
        } else {
            pts.Add(g->a);
            pts.Add(data[i].gate->b);
        }
    }
    if (pts.count > 0) {
        glow.Draw(pts.data, pts.count, level_color);
        pts.count = 0;
    }
    for (int j = 0; events.a.Get(j); j++) {
        DrawRing(events.a.Get(j)->gate, 4);
    }
}


class LocString;


int ZoneHud::Update(ZoneCar* zone_car) {
    int shown;
    int left;
    int final;
    int total;
    int time_bonus;
    if (!layout) {
        return 0;
    }
    time_bonus = zone_car->timeBonus;
    shown = 0;
    final = zone_car->finalScore;
    left = time_bonus;
    total = zone_car->total;
    int hits = 0;
    for (int k = 1; k < 4; k++) {
        hits += zone_car->hits[k];
    }
    SafeSprintf(score, 0x14, "%d", hits);
    if (time_bonus && start > 0.0f) {
        f32 now = gPhysicsTime;
        f32 u = Clamp01(InvLerp(0.0f, 1.0f, now - start));
        shown = Lerp(0.0f, time_bonus + 0.5f, u);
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
    SafeSprintf(finalText, 0x14, "%d", final);
    FormatIntegerBuffer(totalText, 0x14, total);
    FormatIntegerBuffer(noBonusText, 0x14, total - time_bonus);
    {
        int grade_index = FindGradeForScore(total);
        if (grade_index != -1) {
            SafeStrCopy(grade, GetGradeDisplayName(grade_index), 10);
        } else {
            SafeStrCopy(grade, "-", 10);
        }
    }
    if (show_time_left) {
        accept_skip = 0;
    }
    switch (state) {
    case 0:
        layout->Start(animId);
        if (strlen(failText)) {
            Show(complete2);
        } else {
            Show(complete1);
        }
        if (time_bonus > 0) {
            Play(timeBonusAnim);
        } else {
            Play(noTimeBonusAnim);
        }
        state = 1;
        break;
    case 1:
        if (show_time_bonus && start < 0.0f) {
            start = gPhysicsTime;
        }
        if (show_time_bonus == 2 && !ringShown) {
            ringShown = 1;
            Play(ringAnim);
        }
        if (show_grade) {
            layout->PauseAnim(animId);
            state = 2;
        }
        break;
    case 2:
        if (continue_pressed) {
            layout->Resume(animId);
            Play(outro);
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

extern "C" {
f32 GetTimeToGreenFlag(void);
}  // extern "C"
extern "C" {
void* GetModelInfo(int id);
void fn_801352B8(void* it);
int fn_80135D60(void* it, int index);
void fn_8013530C(void* it, int unk);
void UpdateDashHelper(void);
f32 GetTextElemWidth(const TextElem* item, const char* text);
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
extern s32 gPhysicsFrame;
}

extern "C" ILPos LocateOnRacingLine(LineFollower* follower, V2* position);

extern "C" void ZoneInit(void) {}

extern "C" void ZoneShutdown(void) {}

extern "C" GameMode* CreateZoneMaster(RaceSetup* race) { return new ("ZoneMaster") ZoneMaster(race); }

Glow::Glow(void) {
    lite = LoadTextureByName("zonelite.tex", 0);
    glow = LoadTextureByName("zoneglow.tex", 0);
}

Glow::~Glow(void) {
    gxForgetTexture(lite);
    gxForgetTexture(glow);
}

void Glow::Draw(ZoneVec3* pts, int n, int color) { DrawLightWall(pts, n, color, lite, glow); }


// Inline boundary supported by MWCC inline size budget: UpdateCars=513 (>512), expanded at pass 7.
// Helper-free bodies inline Timer Active x6/Start x6, Play x5/Playing/SetPitch, EventRing Get x4 plus
// Count/Expired/Pop/Push, ZoneCar AddTime/Miss/OnGate/ResetGates/SetWidth, ZoneHud SetComplete/SetTimedOut,
// ZoneMaster CurLevel x3/NextGate x5/FirstGate/GetCar/MaxBonus/NextLevel/Paused/ScoreGate/SetTotal/TimeBonusPoints,
// Stats assignment and Boosting/ClampI/Floor/Max x2/Min/NearZero x3: 60 retail call sites lost.
// Nine distinct bodies miss by 1683/1679/1683/1680/1684/1680/1681/1682/1679 rows.
// Original helper structure and name unconfirmed.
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
                        zone_car->finalScore++;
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
                    case 1:
                        zone_car->Miss();
                        zone_car->clock = Max(Min(zone_car->clock, 1.25f), zone_car->clock - gZoneTuning.gatePenalty);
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
                                zone_car->tD0.Start();
                            }
                            zone_car->streak = 0;
                        }
                        zone_car->OnGate();
                        ScoreGate(zone_car);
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
                zone_car->clock = Max(Boosting(GetRaceCarRec(i)) ? 0.5f : 0.0f, zone_car->clock - 0.016683351f);
                if (!zone_car->AddTime(-0.016683351f) && !missflag->Playing()) {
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
        fn_8013EB0C(this, i);
    }
}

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
        results_delay = Max(0.0f, results_delay - 0.016683351f);
        if ((f32)__fabs(results_delay) <= __float_epsilon[0]) {
            int car = GetPlayerCarIndex(0);
            hud.Update(&cars[car]);
        }
    }
}


inline void ZoneMaster::Reset(void) {
    IdealFollower* centerline;
    int level_index;
    ZoneLevel* level_data;
    int j;
    Gate* gate;
    gZoneSuddenDeath = 0;
    b294 = 0;
    nextGate = 0;
    for (level_index = 0; level_index < levels->n; level_index++) {
        level_data = &levels->levels[level_index];
        for (j = 0; j < level_data->n; j++) {
            gate = &level_data->gates[j];
            gate->Settle();
            {
                ZoneVec3 mid = gate->Center();
                centerline = GetUtilCenterline();
                V2C q(mid.x, mid.z);
                gate->t = LocateOnRacingLine(centerline, &q).Dist();
            }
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

inline void ZoneMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

inline void ZoneMaster::FillResults(ZoneResults* results) {
    int i;
    results->nCars = nCars;
    results->nHumans = nHumans;
    results->done = IsDone();
    results->bC = 0;
    for (i = 0; i < nCars; i++) {
        ZoneResults::Entry* entry = &results->entries[i];
        entry->b10 = 0;
        entry->place = GetDeityCarByIndex(i)->State()->place;
        entry->score = cars[i].score;
    }
}

inline void ZoneMaster::LockResults(void) { results_locked = 1; }

inline void ZoneMaster::UnlockResults(void) { results_locked = 0; }

inline int ZoneMaster::GetOverlayFlags(int p) { return 0x1008; }

inline void* ZoneMaster::CreateDeityTaskMgr(void) { return CreateZoneSubTask(); }

inline int ZoneMaster::GetStartPosition(Respawn* respawn, int idx, int c) {
    LineFollower it;
    CenterLine* path;
    it.SetLine((CenterLine*)GetRacingLines()->GetRacingLine(0));
    path = it.line;
    fn_801B8048(respawn, &it, 0.0f, path->len[0] - 25.0f - 35.0f);
    TScale(&respawn->vel, &respawn->place.basis.z, Mph(10.0f));
    respawn->mode = 1;
    return 1;
}

inline void ZoneMaster::RespawnCar(int car) {
    ZoneCar* zone_car = &cars[car];
    if (zone_car->human && IsCarActive(car)) {
        zone_car->gate = 0;
        zone_car->EndCombo();
        zone_car->EndStreak();
    }
    GameMode::RespawnCar(car);
}

inline void ZoneMaster::RespawnCarNearPlace(int car, int b) { RespawnCar(car); }

inline void ZoneMaster::SaveLayouts(void) {
    for (int i = 0; i < layouts.a.a.count; i++) {
        layouts.a.a.data[i]->Save();
    }
}

inline void ZoneMaster::ToggleLayoutEdit(void) {
    for (int i = 0; i < layouts.a.a.count; i++) {
        layouts.a.a.data[i]->ToggleEdit();
    }
}

inline int ZoneMaster::HandleKey(int p, int key) {
    if (key == 's') {
        SaveLayouts();
    } else if (key == 'e') {
        ToggleLayoutEdit();
    } else if (key == 9) {
        unk4 = (unk4 + 1) % 2;
    }
    if (CanContinue() && key == 'X') {
        b294 = 1;
    }
    if (key == 'r') {
        Truck* truck = GetRaceCarRec(0);
        V2 tan;
        f32 half;
        f32 len;
        DebugPrint(";;;ring loc @ %d", gPhysicsFrame);
        DebugPrint("table Zone");
        DebugPrint("\tring_y %.2f", truck->p60.y);
        DebugPrint("\tcenter %.2f,%.2f", truck->p60.x, truck->p60.z);
        tan.x = truck->dirX;
        tan.y = truck->dirZ;
        half = PSVECDistance(&levels->levels->gates->a, &levels->levels->gates->b) * 0.5f;
        len = sqrt(Len2(tan.x, tan.y));
        f32 mag = (f32)__fabs(len);
        if (!(mag <= __float_epsilon[0])) {
            tan.x *= half / len;
            tan.y *= half / len;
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
                StopSound(hud.timeBonusAnim);
                StopSound(hud.noTimeBonusAnim);
                StopSound(hud.complete1);
                StopSound(hud.complete2);
                hud.start = gPhysicsTime - 1.0f;
                hud.accept_skip = 0;
            }
        }
    }
    return 0;
}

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
                DrawBlendedTextElement(text_elem, intro_head, GetLocalizedString("PreRaceOverlay:STARS_NEEDED"), Ease(a));
                FormatIntegerBuffer(buf, 0x14, GetGradeScoreThreshold(GetPassingGrade()));
                it = *star_body_start;
                it.pos.x -= GetTextElemWidth(&it, buf) * 0.5f;
                DrawBlendedTextElement(&it, star_body_end, buf, Ease(a));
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
                DrawBlendedTextElement(text_elem, intro_head, GetLocalizedString("PreRaceOverlay:TIME_LIMIT"), Ease(a));
                f32 t = GetCar(GetViewCar(0))->clock;
                FormatRaceTime(buf, 0x14, t);
                it = *time_body;
                it.pos.x += GetTextElemWidth(&it, buf) * 0.5f;
                DrawBlendedTextElement(&it, big_timer, buf, Ease(a));
            }
        }
    }
    return 1;
}

inline f32 ZoneMaster::GetIntroTime(void) { return 7.75f; }

inline int ZoneMaster::HasClosure(void) { return 1; }

// Inline boundary supported by MWCC inline size budget: Open returns 513 against 512 and expands on pass 7.
// Without it, Init (483 in the plain paste) and Reset (126) inline on pass 0 in six distinct bodies
// (318/320/319/319/321/320 diff rows). Original helper structure and name unconfirmed.
inline void ZoneHud::Open(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Init();
    Reset();
}

inline void ZoneMaster::LoadOverlays(void) { hud.Open(); }

inline void ZoneHud::Reset(void) { ResetState(); }

struct HudBinding {
    s32 type;
    const char* name;
    void* ptr;
};
// A HUD value binding for ArtAnimManager::Add, built by value: the array is zero-filled and each entry copied in.
/* Helper name unproven: the by-value builder is what the target shows (EXACT 2026-11-08); its name is a guess. */
static inline HudBinding Bind(s32 type, const char* name, void* ptr) {
    HudBinding b;
    b.type = type;
    b.name = name;
    b.ptr = ptr;
    return b;
}
extern const HudBinding gBindingEnd;  // list terminator

inline void ZoneHud::Init(void) {
    HudBinding b[] = {
        Bind(3, "time_left", &show_time_left),
        Bind(3, "time_bonus", &show_time_bonus),
        Bind(3, "grade", &show_grade),
        Bind(3, "final_score", &show_final_score),
        Bind(1, "gate_count", score),
        Bind(1, "time_bonus", bonus),
        Bind(1, "time_bonus_title_caps", bonusTitle),
        Bind(1, "ring_bonus", finalText),
        Bind(1, "final_score", totalText),
        Bind(1, "grade", grade),
        Bind(1, "final_score_no_time_bonus", noBonusText),
        Bind(1, "time_left", timeLeft),
        Bind(1, "challenge_complete_1", textC6),
        Bind(1, "challenge_complete_2", textDA),
        Bind(1, "out_of_time_message", failText),
        Bind(2, "difficulty_level", &level),
        gBindingEnd,
    };
    SafeStrCopy(noBonusText, "100", 0x14);
    SafeStrCopy(bonus, "50", 0x14);
    SafeStrCopy(totalText, "150", 0x14);
    FormatTime(timeLeft, 0x14, 2, 15.0f);
    level = GetDifficultyLevel() + 1;
    animId = layout->Add("a_zone_finish.val", (int)(b));
    timeBonusAnim = CreateSound2D("pr_gatechal1.sfx", 1);
    noTimeBonusAnim = CreateSound2D("pr_gatechal1_nobonus.sfx", 1);
    ringAnim = CreateSound2D("pr_gatechal2.sfx", 1);
    outro = CreateSound2D("pr_transition.sfx", 1);
    complete1 = CreateSound2D("levelup.sfx", 1);
    complete2 = CreateSound2D("timeout.sfx", 1);
}

inline void ZoneMaster::UnloadOverlays(void) { hud.Clear(); }
