// Runs Crush in one-player Challenge. Knock out five computer trucks and reach the star target.
// The 7.75-second intro shows the target and time limit. You get 240.1 seconds from the green flag.
// Radar and arrows help you find the surviving trucks as they steer between points in the arena.
// With time left, a hit on an active opponent scores according to the trucks' relative speed plus
// 22% of your speed. The two cutoffs depend on the event and difficulty.
// A weak hit earns nothing. A crush knocks off all four wheels for 15 stars. A Super hit also
// flings the opponent away and earns 30 stars in total. Defeated trucks stay out for the run.
// After a crash on clear ground your truck stops there. Water or forbidden ground starts a search
// for a landing spot. The fifth crush earns one star per whole second left plus one more.
// If time runs out first, you keep your hit stars but get no bonus. The computer takes over when play ends.
// Results show hit stars, time bonus, total and grade. Passing requires a saved best grade of S,
// at least 135 stars on Normal or 195 on Super. Four Super hits alone earn 120 stars.
// Even five Super hits need 45 bonus stars on Super. Retry brings back all five opponents, clears scores
// and messages and restarts the clock. Radar needs no button. Unlimited turbo and seconds-only timing are off.
// The win banner lasts zero seconds. The results screen can still show completion.
// Talks to: amaster, deity, arenabnd, radar, gradesched, awards, ovlayout, stdoverlay, artanim, phystask.
#include "game/raceopts.h"
#include "game/cardmg.h"
#include "game/mem.h"
#include "game/bound.h"
#include "game/physics.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/radar.h"
#include "game/placecar.h"
#include "game/tvtx.h"
#include "game/artelem.h"
#include "game/ovlayout.h"
#include "game/layoutart.h"
#include "game/vecmul.h"
#include "game/replay.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/carinfo.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/loading.h"
#include "game/stdoverlay.h"
#include "game/heightfld.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/units.h"
#include "game/deity.h"
#include "game/sound.h"
#include "game/valuebinding.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/ilayout.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/locstring.h"
#include "game/raceprog.h"
#include "game/joy.h"
#include "game/respawn.h"
#include <revolution/MTX/vec.h>
#include "game/rigid.h"
#include "game/groundvis.h"
#include "game/carbody.h"
#include <stdarg.h>
#include <math.h>
#include "game/stopsound.h"
#include "game/dashhelper.h"
#include "game/v2ops.h"

// Art animation player (artanim.cpp).
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/resultscreen.h"

class GameSound;

// JoyStatus: game/joy.h.

struct BoundSet;






#include "game/configroot.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

// Respawn, CarPlace: game/respawn.h.
#include "game/raceresultentry.h"


// Interval timer on the race clock, shared with zone and stdoverlay.
#include "game/timer.h"
#include "game/clamp01.h"
#include "game/nearzero.h"
#include "game/round.h"
#include "game/textelem.h"
#include "game/vec3_inl.h"
#include "game/ease.h"
#include "game/aiflags.h"

// Scales the vector to the given length (unless it is nearly zero).
static inline void SetLen(ValVec3* v, f32 len) {
    f32 m = PSVECMag(v);
    if (!(FAbs(m) <= FLT_EPSILON)) {
        f32 k = len / m;
        ScaleVector(v, *v, k);
    }
}


// The event sets these rules separately for Normal and Super Crush.
struct CrushTuning {
    // The computer trucks first aim for 80 mph on Normal and 120 mph on Super.
    f32 speedA;           // offset 0x0
    // Two minutes after the simulation starts, new routes start at 60 mph on Normal and 80 mph on Super.
    f32 speedB;           // offset 0x4
    // The slowdown begins 60 seconds into the simulation on Normal and 30 seconds in on Super.
    f32 speedATime;       // offset 0x8
    // Time from the start of the simulation to the end of the slowdown, in seconds.
    f32 speedBTime;       // offset 0xC
    // Both events show radar for the active truck without waiting for A.
    u8 alwaysRadar;       // offset 0x10
    // Unused: unlimited turbo would keep your engine cold. Both events turn it off.
    u8 infTurbo;          // offset 0x11
    u8 pad12[2];
    // Stars per crush, 15 in both events. A Super hit pays twice that.
    s32 pointsPerKill;    // offset 0x14
    // Unused: Neither event asks for the clock that would show just the seconds left.
    u8 timeInSeconds;     // offset 0x18
    u8 pad19[3];
    // Minimum hit rating for a crush. Lighter hits leave the opponent in play.
    f32 killOk;           // offset 0x1C
    // Minimum hit rating for a Super hit.
    f32 awesome;          // offset 0x20
    // How much relative speed counts toward the hit rating. Both events use the full difference in velocity.
    f32 killFactorDist;   // offset 0x24
    // Both events also add 22% of your own speed to the rating.
    f32 killFactorSpeed;  // offset 0x28
};

namespace {
class CrushResults : public ChallengeResults {
public:
    // Initializes CrushMaster's embedded results state, clearing the layout
    // and sound pointers and filling the ten three-digit text buffers with "000".
    CrushResults(void) {
        InitChallengeResults(this);
    }
    // Releases any results layout and cues still held when the crush master destroys its results member.
    ~CrushResults(void) { Unload(); }
    void Update(int score, int killScore, int bonus);
    // Names the crush animation's kill_score text binding for points from kills before the time bonus.
    static const char* ScoreKey(void) { return "kill_score"; }
    // Selects a_crush_finish.val when the shared results code adds the crush finish animation to the layout.
    static const char* FinishFile(void) { return "a_crush_finish.val"; }
    void Load(void);
    void Init(void);
};
}

// Owns the mode's HUD layout.
struct LayoutRef {
    void Free(void);
    // The crushlyt.val layout: loaded by LoadOverlays, deleted and zeroed by UnloadOverlays (FreeRef).
    ILayout* p;  // offset 0x0
};

int IsPlayerCar(int id);


namespace {
class CrushMaster;
}

// Where an AI truck is headed.
struct CrushTarget {
    void PickTarget(int car, f32 base, f32 max_angle, f32 min_angle);
    void PickSide(int i);
    void Retarget(int i);
    void Step(int i, const V2& pos);

    u8 b0;        // offset 0x0: set to 0 by Reset, never read
    u8 pad1[0xF];
    s32 f10;      // offset 0x10: set to -1 by Reset, never read
    // Target point, world x: set by PickTarget or Retarget; GetDriveTarget gives it to the AI driver.
    f32 x;        // offset 0x14
    // Target point, world z.
    f32 y;        // offset 0x18
    // Speed asked of the AI driver on the way to the target, in m/s.
    f32 speed;    // offset 0x1C
    // gPhysicsTime after which Step picks a new target even if this one was not reached.
    f32 until;    // offset 0x20
};


// Per-car crush state.
struct CrushCar {
    s32 Score(void);
    // Clear the list of hits worth double stars. Starting another run clears the totals separately.
    void ClearHist(void) { memset(awesome_kill, 0, kRaceCarSlots); }
    // Starts the car over: active, no kills, no bonus, no deactivation time.
    void Restart(void) {
        active = 1;
        deactivation_time = -1.0f;
        awesome_kills = 0;
        kill_count = 0;
        bonus = 0;
        ClearHist();
    }
    // Cleared when the car is killed or at Finish, set again by Restart; an inactive car has dropped out.
    u8 active;    // offset 0x0
    // Set by LoadOverlays for a player's car (IsPlayerCar); 0 for an AI car.
    u8 human;     // offset 0x1
    u8 pad2[2];
    // Extra stars for knocking out the last opponent, one per whole second left plus one more.
    s32 bonus;    // offset 0x4
    // Number of trucks crushed so far. The next hit that scores fills the next row on screen.
    s32 kill_count;       // offset 0x8
    // Number of Super hits, each worth another 15 stars.
    s32 awesome_kills;       // offset 0xC
    // Record which crushes earned double stars, in hit order. Each Super hit adds a second star to its row.
    bool awesome_kill[kRaceCarSlots];  // offset 0x10
    f32 deactivation_time;      // offset 0x18: written, never read
};

namespace {
class CrushMaster : public GameMode {
public:
    CrushMaster(void);
    virtual ~CrushMaster(void);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);
    virtual int IsPlayerDriving(int car);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int IsCarActive(int car) const;
    virtual int IsDone(void) const;
    virtual int GetOverlayFlags(int p);
    virtual void RespawnCarNearPlace(int car, int place);
    virtual void FillResults(RaceStandings* r);
    virtual void DrawEffects(void);
    virtual int GetStartPosition(Respawn* out, int idx, int c);
    virtual void DrawOverlay(int p) const;
    virtual void DrawReplayOverlay(int view);
    virtual int DrawIntro(int view);
    virtual f32 GetIntroTime(void);
    virtual int HasClosure(void);
    virtual int DrawClosure(int view) const;
    virtual int CanContinue(void) const;
    virtual int HandleKey(int p, int key);
    virtual CSubTaskMgr* CreateDeityTaskMgr(void);
    void DrawKills(int car) const;
    // Counts active computer-controlled cars. IsPlayerDriving tests
    // whether any of those opponents remain.
    int AliveAI(void) const {
        int n = 0;
        int i;
        for (i = 0; i < nCars; i++) {
            if (!cars[i].human && cars[i].active) {
                n++;
            }
        }
        return n;
    }
    void Finish(f32 now);
    // Returns signed time left. The deadline moves until green. Active cars drop out when clamped time is near zero.
    f32 TimeLeft(f32 now) const { return endTime - now; }
    // Start points point0, point1, ... of the event's "spawns" node; GetStartPosition puts car idx on spawns[idx].
    FixedSimpleArray<V2, 16> spawns; // offset 0x4
    // Crush state per car, indexed by car id; LoadOverlays sets up the first nCars.
    CrushCar cars[kRaceCarSlots];          // offset 0x90
    // Your truck and the five opponents. The score column has one row per opponent.
    s32 nCars;                 // offset 0x170
    // The first check with no opponents left starts a win banner that expires immediately.
    // The next check ends the run.
    Timer win_message_timer;                // offset 0x174
    // Results wait for the crush message to end. It lasts up to two seconds unless another hit cuts it short.
    Timer kill_message_timer;                // offset 0x17C
    // A weak hit starts a 1.5-second warning unless one is already showing. A crush clears it early.
    Timer lame_kill_message_timer;                // offset 0x184
    // The extra message for a Super hit lasts up to 1.5 seconds.
    Timer awesome_kill_message_timer;                // offset 0x18C
    // Set when Update first finds no AI car alive; if it finds that again, it calls Finish.
    u8 complete;                   // offset 0x194
    u8 pad195[3];
    // "ovradar.tex": the radar's texture.
    s32 radarTex;              // offset 0x198
    // gPhysicsTime at which time runs out; Update keeps it at now + timeout until the green flag.
    f32 endTime;               // offset 0x19C
    // gPhysicsTime at which Finish ended the challenge; -1 until then (IsDone tests for > 0).
    f32 finishTime;            // offset 0x1A0
    // Both events allow 240.1 seconds from the green flag.
    f32 timeout;               // offset 0x1A4
    LayoutRef layout;          // offset 0x1A8
    CrushResults results;    // offset 0x1AC
    // Pre-race cue for solo play. Tutorials and replays skip the sound.
    GameSound* sPreRace;          // offset 0x2B4
    // Remember the first check with less than 6.75 seconds until green, even if the cue is silent.
    // Retry gives the sound another chance to play.
    u8 prerace_sound_started;                   // offset 0x2B8
};

class CrushSubTaskMgr : public CSubTaskMgr {
public:
    // Records the real car slot count and keeps the owning CrushMaster pointer for activity checks.
    CrushSubTaskMgr(CrushMaster* m) {
        nCars = GetRealCarSlotCount();
        master = m;
    }
    // implicit dtor
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual void Reset(void);
    virtual void Update(void);
    virtual int CanCountLaps(int car, s32 ai);
    virtual int vf1C(int x);
    virtual void OnCarContact(int a, int b, const RVec3* point, const RVec3* vector);
    CrushTarget targets[kRaceCarSlots];  // offset 0x4
    s32 nCars;               // offset 0x124
    CrushMaster* master;     // offset 0x128
};
}

static CrushTuning gCrushTuningValues;
BoundSet* gCrushNoGoBounds;
s32 gCrushWhiteTexture;

// FindClearCrushSpot and PickTarget rotate their offsets in place.
// The new y still depends on the original x.
static inline void Rotate(V2* v, f32 a) {
    f32 cs;
    f32 sn;
    f32 tx = v->x;
    cs = cos(a);
    sn = sin(a);
    v->x = v->x * cs - v->y * sn;
    v->y = tx * sn + v->y * cs;
}

// Unused: holding A would show the radar. A failed controller read would count as a release.
// Both events show radar automatically while the truck in view is active and has time left.
int IsAButtonHeld(int chan) {
    JoyStatus joy_status;
    int r = 0;
    if (ReadJoyStatus(&joy_status, chan) && joy_status.buttons[GetJoyButtonMap()[12]]) {
        r = 1;
    }
    return r;
}

// CrushSubTaskMgr::OnCarContact requests removal of all four wheels from the victim's car.
void DetachAllWheels(int id) {
    CarBody* car = GetRaceCarRec(id);
    int i;
    for (i = 0; i < 4; i++) {
        DetachWheelFromCar(car, i);
    }
}

// CrushMaster::RespawnCarNearPlace tests the point against the no-go bounds.
// No bounds means the point is outside.
int IsInCrushForbiddenZone(const V2* p) {
    int r = 0;
    if (gCrushNoGoBounds && IsPointInBoundSet(gCrushNoGoBounds, p->x, p->y)) {
        r = 1;
    }
    return r;
}

// Crush placement and path checks reject points over water or inside
// a no-go bound.
int IsCrushPositionClear(const V2& p) {
    if (IsOverWater(RVec3(p.x, 10.0f, p.y))) {
        return 0;
    }
    if (gCrushNoGoBounds && IsPointInBoundSet(gCrushNoGoBounds, p.x, p.y)) {
        return 0;
    }
    return 1;
}

// Whether the car is a player's ('PCAR') rather than the AI's.
int IsPlayerCar(int id) { return (u32)GetRaceCarRec(id)->type == 'PCAR'; }

// Returns the 2D point found by interpolating both coordinates from a to b with fraction t.
static inline V2 LerpV(const V2* a, const V2* b, f32 t) {
    return V2C(Lerp(a->x, b->x, t), Lerp(a->y, b->y, t));
}

// Samples the route every 3 m for water or forbidden ground. Skips both ends and the last 3 m.
int IsCrushPathClear(const V2* a, const V2* b) {
    f32 len = Distance2D(a, b);
    f32 step = 3.0f / len;
    f32 t;
    for (t = step; t < 1.0f - step; t += step) {
        if (!IsCrushPositionClear(LerpV(a, b, t))) {
            return 0;
        }
    }
    return 1;
}

// Look for dry ground outside the forbidden areas, trying a random direction at each increasing
// distance. Return the first clear point or, if every attempt fails, the last point tested.
V2 FindClearCrushSpot(const V2* center, int tries, f32 start_radius, f32 radius_step) {
    V2 p;
    f32 r = start_radius;
    while (tries-- > 0) {
        V2 o;
        o.x = r;
        o.y = 0.0f;
        Rotate(&o, GetRandomFloatInRange(3, 0.0f, 2.0f * M_PI));
        AddVector2D(&p, center, &o);
        if (IsCrushPositionClear(p)) {
            break;
        }
        r += radius_step;
    }
    return p;
}

// Darkens the arrow tip by halving the red, green and blue components.
u32 DarkenColor(u32 color) { return ((color >> 1) & 0x7F7F7F) | (color & 0xFF000000); }

// Draws the arrow pointing down at another truck. Two upright triangles cross at right angles
// and share a darker tip. Each is 66% as wide as it is tall. The game draws the pair twice,
// first with the white texture and then more faintly without it.
void DrawArrowMarker(const ValVec3* at, u32 color, f32 size) {
    ValVec3 up;
    ValVec3 fwd;
    ValVec3 side;
    TVtx vertices[5];
    f32 w = 0.66f * size;
    u32 dark;
    int i;
    up.x = 0.0f;
    up.y = -1.0f;
    up.z = 0.0f;
    side.x = 1.0f;
    side.y = 0.0f;
    side.z = 0.0f;
    fwd.x = 0.0f;
    fwd.y = 0.0f;
    fwd.z = 1.0f;
    SetLen(&up, -size);
    SetLen(&side, w / 2.0f);
    SetLen(&fwd, w / 2.0f);
    vertices[0].pos.x = 0.0f;
    vertices[0].pos.y = 0.0f;
    vertices[0].pos.z = 0.0f;
    AddScaledVec3(&vertices[1].pos, up, side, -1.0f);
    AddScaledVec3(&vertices[2].pos, up, side, 1.0f);
    AddScaledVec3(&vertices[3].pos, up, fwd, -1.0f);
    AddScaledVec3(&vertices[4].pos, up, fwd, 1.0f);
    dark = DarkenColor(color);
    for (i = 0; i < 5; i++) {
        vertices[i].color = color;
        vertices[i].u = 0.1f * i;
        vertices[i].v = 0.1f * i;
        AddVec(&vertices[i].pos, &vertices[i].pos, at);
    }
    vertices[0].color = dark;
    u16 idx[6] = {0, 1, 2, 0, 4, 3};
    BeginTexturedDrawWorld(gCrushWhiteTexture);
    mrDrawIndexedColorTriangles(vertices, 5, idx, 6);  // two triangles, six indices
    EndTexturedDraw();
    i = 5;
    TVtx* vertex = vertices;
    while (i--) {
        vertex->color &= 0x3FFFFFFF;
        vertex++;
    }
    BeginTexturedDrawWorld(-1);
    mrDrawIndexedColorTriangles(vertices, 5, idx, 6);
    EndTexturedDraw();
}


// For nonzero w, returns a parabola peaking at 1 at t = w and crossing zero at t = 0 and t = 2w.
static inline f32 Parab(f32 t, f32 w) {
    f32 x = t - w;
    return 1.0f - Sq(x) / Sq(w);
}

// After green, while loading is not holding up play, mark every other active truck with a yellow arrow.
// Each tip bounces from 4 to 44 m above its truck and back every two seconds, out of step with the others.
// The arrow grows from 14 to 28 m tall as the camera pulls back from 200 to 700 m away.
void DrawCarArrowMarker(int id) {
    CarBody* car = GetRaceCarRec(id);
    f32 size = LerpRange(200.0f, 700.0f, 14.0f, 28.0f, PSVECDistance(&car->mtx.pos, WatcherPos()));
    ValVec3 p;
    p.x = car->mtx.pos.x;
    p.y = car->mtx.pos.y;
    p.z = car->mtx.pos.z;
    f32 lo = 4.0f;
    f32 h = 40.0f;
    f32 now = gPhysicsTime;
    p.y += lo + h * Parab(fmod(3.742f * (2.0f * id) + now, 2.0), 1.0f);
    DrawArrowMarker(&p, 0xFFFFFF00, size);
}

// Interpolates between the two tuned speeds using t and their configured times, clamping the blend to 0 through 1.
f32 CalculateSpeedInterpolation(f32 t) {
    return LerpRange(gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime, gCrushTuningValues.speedA,
                     gCrushTuningValues.speedB, t);
}

// Rate the hit in metres per second. Subtract the opponent's velocity from yours, measure the length
// of that difference and add 22% of your speed. Reaching the higher cutoff earns 30 stars and launches
// the opponent. Reaching just the lower one earns 15. Below both, the other truck keeps driving.
int CalculateKillRating(int killer, int victim) {
    CarBody* race_car = GetRaceCarRec(killer);
    CarBody* victim_car = GetRaceCarRec(victim);
    f32 relative_speed = PSVECDistance(&race_car->vel, &victim_car->vel);
    f32 killer_speed = race_car->speed;
    f32 rating = gCrushTuningValues.killFactorDist * relative_speed + gCrushTuningValues.killFactorSpeed * killer_speed;
    int r = 0;
    if (rating >= gCrushTuningValues.awesome) {
        r = 2;
    } else if (rating >= gCrushTuningValues.killOk) {
        r = 1;
    }
    return r;
}

// Creates a CrushSubTaskMgr tied to this CrushMaster and returns it through the base interface.
CSubTaskMgr* CrushMaster::CreateDeityTaskMgr(void) {
    return new ("subtaskmgr") CrushSubTaskMgr(this);
}

// Show hit stars separately while the results count the time bonus into stars over one second.
// Skipping during that second hides the time left and bonus heading. The total still includes the bonus.
void CrushResults::Update(int score, int killScore, int bonus) {
    if (layout) {
        int shown;
        int n;
        FormatIntegerBuffer(countText, 0x14, killScore);
        shown = bonus;
        n = 0;
        if (bonus && start > 0.0f) {
            f32 now = gPhysicsTime;
            f32 t = Ramp(now - start, 0.0f, 1.0f);
            n = Lerp(0.0f, 0.5f + bonus, t);
            shown = bonus - n;
        }
        SafeSprintf(timeBonus, 0x14, "%d", n);
        if (noBonus) {
            SafeStrCopy(timeLeft, "", 0x14);
            SafeStrCopy(bonusTitle, "", 0x14);
        } else {
            static LocString s("ResultsOverlay:TIME_BONUS_CAPS");
            FormatTime(timeLeft, 0x14, 2, shown);
            SafeStrCopy(bonusTitle, s.Get(), 0x14);
        }
        UpdateScore(score, bonus);
    }
}

// CreateCrushMaster constructs the crush mode handler, loading
// crush_nogo.val, white_zr.tex, ovradar.tex and chal_prerace.sfx.
inline CrushMaster::CrushMaster(void)
    : win_message_timer(0.0f), kill_message_timer(2.0f), lame_kill_message_timer(1.5f),
      awesome_kill_message_timer(1.5f) {
    const char* nogo = "crush_nogo.val";
    gCrushNoGoBounds = LoadBoundSet(nogo);
    gCrushWhiteTexture = LoadTextureByName("white_zr.tex", 0);
    radarTex = LoadTextureByName("ovradar.tex", 0);
    if (gCrushNoGoBounds) {
        DebugPrint("crush: Loaded forbidden zones from %s", nogo);
    }
    sPreRace = CreateSound2D("chal_prerace.sfx", kSndClassCountdown);
    prerace_sound_started = 0;
}

// Creates the arena master for a crush event. The factory ignores its setup argument.
GameMode* CreateCrushMaster(const RaceSetup*) { return new ("crushmaster") CrushMaster; }

// Deletes sPreRace and the crush_nogo.val zones (gCrushNoGoBounds, then 0) and forgets the white and radar textures.
inline CrushMaster::~CrushMaster(void) {
    if (sPreRace) {
        delete sPreRace;
    }
    if (gCrushNoGoBounds) {
        DeleteBoundSet(gCrushNoGoBounds);
        gCrushNoGoBounds = 0;
    }
    gxForgetTexture(gCrushWhiteTexture);
    gxForgetTexture(radarTex);
}

// The race event's child named by the current difficulty's value for name (crush_table: crush_easy or crush_hard).
static inline ValueNode* FindTable(const char* name) {
    const char* key = GetDifficultyTuningString(name);
    return GetRaceEventInfo()->node->FindChild(key);
}

// Makes the results layout manager, then loads and resets the results.
inline void CrushResults::Init(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Load();
    Reset();
}

// Sets up the Crush display and starts all six trucks with a clean scorecard. Reads the time limit,
// opponent speeds, hit ratings and scoring rules for the chosen event and difficulty. Both events
// supply six starting points in order. The game then prepares the results animation and sounds.
inline void CrushMaster::LoadOverlays(void) {
    int i;
    ValueNode* node;
    layout.p = LoadOverlayLayout("crushlyt.val");
    nCars = GetRealCarSlotCount();
    for (i = 0; i < nCars; i++) {
        cars[i].human = IsPlayerCar(i);
        cars[i].Restart();
    }
    node = FindTable("crush_table");
    timeout = node->GetFloat("timeout", 180.0f);
    gCrushTuningValues.speedA = Mph(node->GetFloat("ai_speed_a", 160.0f));
    gCrushTuningValues.speedB = Mph(node->GetFloat("ai_speed_b", 100.0f));
    gCrushTuningValues.speedATime = node->GetFloat("ai_speed_a_time", 60.0f);
    gCrushTuningValues.speedBTime = node->GetFloat("ai_speed_b_time", 120.0f);
    gCrushTuningValues.alwaysRadar = node->GetBool("always_show_radar", 0);
    gCrushTuningValues.infTurbo = node->GetBool("infinite_turbo", 0);
    gCrushTuningValues.pointsPerKill = node->GetInt("points_per_kill", 10);
    gCrushTuningValues.timeInSeconds = node->GetBool("show_time_in_seconds", 0);
    gCrushTuningValues.killOk = node->GetFloat("cr_kill_ok", 10.0f);
    gCrushTuningValues.awesome = node->GetFloat("cr_awesome", 30.0f);
    gCrushTuningValues.killFactorDist = node->GetFloat("killfactor_dist", 1.0f);
    gCrushTuningValues.killFactorSpeed = node->GetFloat("killfactor_speed", 0.2f);
    spawns.count = 0;
    ValueNode* spawn_node = GetRaceEventInfo()->node->FindChild("spawns");
    if (spawn_node) {
        int k;
        for (k = 0;; k++) {
            char name[0x20];
            SafeSprintf(name, 0x20, "point%d", k);
            if (!spawn_node->Has(name) || spawns.count + 1 > spawns.cap) {
                break;
            }
            ValPoint pt = spawn_node->GetPoint(name);
            V2* spawn_pos = &spawns.data[spawns.count++];
            *spawn_pos = pt;
        }
    }
    results.Init();
    DebugPrint("crush: timeout %.0f (%.0f->%.0f at (%.0f->%.0f)", timeout, gCrushTuningValues.speedA / Mph(1.0f),
                gCrushTuningValues.speedB / Mph(1.0f), gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime);
}


// Adds a_crush_finish.val to layout as finish_animation, bound to the result texts, events and difficulty_level
// (sample texts set first), and creates its six sounds.
inline void CrushResults::Load(void) {
    BindChallengeResults(this);
    sBonus = CreateSound2D("pr_crushchal1.sfx", kSndClassCountdown);
    sNoBonus = CreateSound2D("pr_crushchal1_nobonus.sfx", kSndClassCountdown);
    result_sound = CreateSound2D("pr_crushchal2.sfx", kSndClassCountdown);
    transition_sound = CreateSound2D("pr_transition.sfx", kSndClassCountdown);
    levelup_sound = CreateSound2D("levelup.sfx", kSndClassCountdown);
    timeout_sound = CreateSound2D("timeout.sfx", kSndClassCountdown);
}

// Deletes r.p and sets it to zero when non-null.
template <class T> void FreeRef(T& r) {
    if (r.p) {
        delete r.p;
        r.p = 0;
    }
}

// Unloads the results resources before releasing the mode's own layout and clearing its pointer.
inline void CrushMaster::UnloadOverlays(void) {
    results.Unload();
    FreeRef(layout);
}


// Crush allows player control while any computer opponent is active, whichever truck is being checked.
// The computer takes over after the last crush or when time runs out. It also takes control for the
// first 0.4 seconds after the game returns a lost truck to the track. Ordinary crash recovery in Crush
// does not start that timer.
inline int CrushMaster::IsPlayerDriving(int car) { return AliveAI() != 0; }




// Adds the time bonus to the crush score. A Super hit earns 30 stars and any other crush earns 15.
inline s32 CrushCar::Score(void) { return bonus + gCrushTuningValues.pointsPerKill * (awesome_kills + kill_count); }

// End the run and take the remaining trucks out of play. Send the total score and grade to awards,
// using the number of bonus stars as the race time.
inline void CrushMaster::Finish(f32 now) {
    int i;
    for (i = 0; i < nCars; i++) {
        CrushCar* crush_car = &cars[i];
        if (crush_car->active) {
            crush_car->active = 0;
            crush_car->deactivation_time = now;
        }
        if (crush_car->human) {
            s32 grade_index = FindGradeForScore(crush_car->Score());
            PushRaceScoreAndGrade(i, crush_car->Score(), grade_index);
            RecordAwardRaceTime(i, 1, crush_car->bonus);
        }
    }
    finishTime = now;
}

// Runs the countdown and decides how the challenge ends. The first check under 6.75 seconds to green
// plays the solo intro cue unless a tutorial or replay is running. Until green the deadline moves
// forward so you still have the full time limit. The game keeps the engines of defeated trucks hot.
// The first check after the last crush prepares the completion message. The next ends the run. If time
// runs out with opponents left, the run ends immediately with the timeout message. Either way, results
// wait for the crush message to end before counting up your stars and time bonus.
inline void CrushMaster::Update(void) {
    f32 now = gPhysicsTime;
    int i;
    if (!prerace_sound_started && GetTimeToGreenFlag() < 6.75f) {
        prerace_sound_started = 1;
        if (sPreRace && !IsTutorialTaskActive() && GetPhysPlayerCount() == 1 && !IsReplayScreenActive()) {
            sPreRace->Play();
        }
    }
    if (GetTimeToGreenFlag() >= 0.0f) {
        endTime = now + timeout;
    }
    for (i = 0; i < nCars; i++) {
        if (cars[i].human && gCrushTuningValues.infTurbo) {
            GetRaceCarRec(i)->engineHeat = 0.0f;
        }
        if (!cars[i].human && !cars[i].active) {
            GetRaceCarRec(i)->engineHeat = 0.9f;
        }
    }
    if (!IsDone()) {
        if (AliveAI() == 0 && !win_message_timer.Active()) {
            if (complete) {
                Finish(now);
            } else {
                win_message_timer.Start();
            }
            complete = 1;
            SafeStrCopy(results.challenge_complete_1, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"), 0x14);
            SafeStrCopy(results.challenge_complete_2, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"), 0x14);
            SafeStrCopy(results.outOfTimeText, "", 0x14);
        }
        f32 left = endTime - now;
        left = MaxF(0.0f, left);
        f32 mag = __fabs(left);
        if (mag <= FLT_EPSILON && AliveAI() > 0) {
            SafeStrCopy(results.outOfTimeText, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
            SafeStrCopy(results.challenge_complete_1, "", 0x14);
            SafeStrCopy(results.challenge_complete_2, "", 0x14);
            Finish(now);
        }
    } else if (!kill_message_timer.Active()) {
        CrushCar* player_car = &cars[GetPlayerCarIndex(0)];
        int scoredKills = player_car->kill_count + player_car->awesome_kills;
        results.Update(player_car->Score(), gCrushTuningValues.pointsPerKill * scoredKills, player_car->bonus);
    }
}

// Starts the run over with every truck back in play. Clears all scores, bonuses, messages and results,
// resets the clock and stops the intro sound so it can play again.
inline void CrushMaster::Reset(void) {
    int i;
    complete = 0;
    endTime = timeout;
    finishTime = -1.0f;
    for (i = 0; i < nCars; i++) {
        cars[i].Restart();
    }
    kill_message_timer.Clear();
    lame_kill_message_timer.Clear();
    awesome_kill_message_timer.Clear();
    win_message_timer.Clear();
    results.Reset();
    StopSound(sPreRace);
    prerace_sound_started = 0;
}

// DrawEffects and DrawOverlay require both the car's active flag and time
// remaining above the near-zero threshold.
inline int CrushMaster::IsCarActive(int car) const {
    const CrushCar* c = &cars[car];
    int r = c->active;
    if (r) {
        r = !NearZero(MaxF(0.0f, TimeLeft(gPhysicsTime)));
    }
    return r;
}

// Reports a finish only for a strictly positive finish time. Reset puts it back at -1.
inline int CrushMaster::IsDone(void) const { return finishTime > 0.0f; }

// Flag 8 only. RacingOverlay::Draw skips it for an active camera racer slot or the viewed car's dashboard.
// Otherwise speed updates outside the escape menu. Crush sets event bit 0x80000, so both heat draw calls run.
inline int CrushMaster::GetOverlayFlags(int p) { return 8; }

// Looks for a landing point on the ground, starting 15 m away and adding 5 m per try.
// After 99 misses the game uses the last point even if it is still over water or out of bounds.
static inline void SpotDst(ValVec3* dst, const ValVec3* position) {
    V2C c;
    c.SetXZ(*position);
    V2C clear_pos = FindClearCrushSpot(&c, 99, 15.0f, 5.0f);
    dst->x = clear_pos.x;
    dst->y = 0.0f;
    dst->z = clear_pos.y;
    dst->y = GetHeightfieldHeight(0, clear_pos.x, clear_pos.y);
}

// Divides the direction by its length with a minimum divisor of 0.01.
static inline void NormV2(V2* d) {
    f32 len = sqrt(Len2(d->x, d->y));
    len = MaxF(0.01f, len);
    ScaleVector2f(d, d, 1.0f / len);
}



// Repair a truck still in play after a crash. A hit from another truck does not trigger your crash.
// Over water outside the forbidden areas, launch from the crash site towards the landing point.
// At other blocked spots, put the truck 3 m above the chosen ground at 20 mph. On clear ground,
// stop the truck where it was and set it upright if tipped far enough. Race position makes no difference.
// In Crush, pressing A for help when stuck cannot move you to a new spot.
inline void CrushMaster::RespawnCarNearPlace(int car, int place) {
    f32 t;
    int jump;
    CarBody* rec;
    ValVec3* pos;
    if (cars[car].active) {
        CarPlace placement;
        ValVec3 dst;
        ValVec3 v;
        V2C at;
        V2 to;
        V2 d;
        V2C fwd;
        rec = GetRaceCarRec(car);
        rec->RestoreDamage();
        placement.surface_flags = -1;
        ResetGroundHint(&placement.surface_flags);
        placement.line_start_point = 0;
        pos = &rec->mtx.pos;
        placement.place = rec->mtx;
        placement.vel.x = 0.0f;
        placement.vel.y = 0.0f;
        placement.vel.z = 0.0f;
        at.SetXZ(rec->mtx.pos);

        if (IsOverWater(*pos) || !IsCrushPositionClear(at)) {
            SpotDst(&dst, pos);
            jump = 0;
            if (IsOverWater(*pos) && !IsInCrushForbiddenZone(&at)) {
                jump = 1;
            }
            if (jump) {
                // Launch from the current position and face along the horizontal part of the launch velocity.
                t = 4.0f;
                SubtractVec3(&v, dst, *pos);
                ScaleVector(&v, v, 1.0f / t);
                v.y += kGravity * t;
                placement.place.pos.x = rec->mtx.pos.x;
                placement.place.pos.y = rec->mtx.pos.y;
                placement.place.pos.z = rec->mtx.pos.z;
                placement.place.rot.y.x = 0.0f;
                placement.place.rot.y.y = 1.0f;
                placement.place.rot.y.z = 0.0f;
                placement.place.rot.z.x = v.x;
                placement.place.rot.z.y = 0.0f;
                placement.place.rot.z.z = v.z;
                PSVECNormalize(&placement.place.rot.z, &placement.place.rot.z);
                placement.place.rot.x.Set(placement.place.rot.z.z, 0.0f, -placement.place.rot.z.x);
                placement.vel = v;
            } else {
                to.x = dst.x;
                to.y = dst.z;
                d.x = dst.x - at.x;
                d.y = dst.z - at.y;
                NormV2(&d);
                PlaceCarOnGround(&placement, &to, &d);
                placement.place.pos.y += 3.0f;
                ScaleVector(&placement.vel, placement.place.rot.z, Mph(20.0f));
            }
        } else if (rec->mtx.rot.y.y < 0.2f) {
            fwd.SetXZ(rec->mtx.rot.z);
            NormV2(&fwd);
            PlaceCarOnGround(&placement, &at, &fwd);
        }
        rec->SetState(&placement);  // slot 0x54
    }
}

// Lists all six trucks and their scores in truck order. The position numbers follow that same order.
// They do not rank the scores. The standings track one player and whether the run has ended.
inline void CrushMaster::FillResults(RaceStandings* r) {
    RaceResultEntry* entry;
    int i;
    r->count = nCars;
    r->player_count = 1;
    r->leader_done = IsDone();
    r->isRingChallenge = 0;
    for (i = 0, entry = r->entries; i < r->count; entry++, i++) {
        entry->status = IsPlayerCar(i) == 0;
        entry->place = i;
        entry->score = cars[i].Score();
    }
}

// After the green-flag message time, draw an arrow above each active truck except the camera's target.
// Stop when race time runs out. Hide the arrows while waiting on the loading screen. Skipping it ends that wait.
inline void CrushMaster::DrawEffects(void) {
    if (GetTimeToGreenFlag() < 0.0f && !IsLoadingWaiting()) {
        int n = GetRealCarSlotCount();
        int i;
        for (i = 0; i < n; i++) {
            if (i != GetViewCar(-1) && IsCarActive(i)) {
                DrawCarArrowMarker(i);
            }
        }
    }
}

// Start pose for car idx (HandleCarRespawn asks it): on the ground at spawns[idx] facing the point (0, 0), mode 2,
// no ai_settings; returns 0 past the last spawn point. c is not used.
inline int CrushMaster::GetStartPosition(Respawn* out, int idx, int c) {
    if (idx < spawns.count) {
        V2* p = &spawns[idx];
        V2 d;
        f32 k = -1.0f;
        d.x = p->x * k;
        d.y = p->y * k;
        NormV2(&d);
        PlaceCarOnGround(out, p, &d);
        out->mode = 2;
        out->unk48 = 0;
        out->ai_settings = 0;
        return 1;
    }
    return 0;
}

static inline void DrawBlendedTextElem(ILayout* layout, const char* from, const char* to, f32 t, const char* fmt,
                                       ...);

// Draws five stars down the screen. Each crush lights the next star and puts the points on it.
// A Super hit adds a second star slightly offset from the first. The rows follow hit order.
inline void CrushMaster::DrawKills(int car) const {
    const CrushCar* cc = &cars[car];
    int n = nCars - 1;
    GartElem* icon = layout.p->FindGart("ring_set_icon");
    GartElem* hit = layout.p->FindGart("ring_set_hit");
    if (!hit) {
        hit = icon;
    }
    TextElem* col = layout.p->Find("score_column");
    for (int i = 0; i < n; i++) {
        GartElem b = *icon;
        b.pos.y += i * hit->h;
        bool killed = i < cc->kill_count;
        if (!killed) {
            b.color = 0x66FFFFFF;
        }
        DrawLayoutArtPart(layout.p, &b, "star_art", 0);
        if (cc->awesome_kill[i]) {
            V2 save = b.pos;
            b.pos.x += 5.0f;
            b.pos.y += 4.0f;
            DrawLayoutArtPart(layout.p, &b, "star_art", 0);
            b.pos = save;
        }
        int pts = killed ? gCrushTuningValues.pointsPerKill * (cc->awesome_kill[i] + 1) : 0;
        if (pts) {
            TextElem t = *col;
            f32 xv = b.pos.x;
            f32 yv = b.pos.y;
            t.pos.x = xv + b.w / 2.0f;
            t.pos.y = yv + b.h / 2.0f;
            DrawTextElementf(&t, "%d", pts);
        }
    }
}

// Shows the hit score without the time bonus, the five scoring rows and any current hit messages.
// Radar stays on while the truck you are watching is active and has time left. The stopwatch and
// race clock stay up while computer trucks remain in play. The win message never appears because its timer
// expires as soon as it starts.
inline void CrushMaster::DrawOverlay(int view) const {
    int car = GetViewCar(view);
    int radar = 1;
    if (!gCrushTuningValues.alwaysRadar && !IsAButtonHeld(view)) {
        radar = 0;
    }
    if (layout.p) {
        char buf[0x20];
        if (radar && IsCarActive(car)) {
            f32 range = 140.0f;
            DrawRadar(layout.p, radarTex, car, range);
        }
        DrawKills(car);
        if (gCrushTuningValues.timeInSeconds) {
            f32 left = endTime - GetWorldTime();
            left = MaxF(0.0f, left);
            SafeSprintf(buf, 0x20, "%.0f", left);
        } else {
            f32 left = endTime - GetWorldTime();
            left = MaxF(0.0f, left);
            FormatRaceTime(buf, 0x20, left);
        }
        if (AliveAI() > 0) {
            PrintLayoutText(layout.p, "timer", "%s", buf);
            DrawLayoutArtByName(layout.p, "stop_watch_art", "stop_watch_artset", 0);
        }
        if (lame_kill_message_timer.Active()) {
            DrawBlendedTextElem(layout.p, "lame_kill_msg_0", "lame_kill_msg",
                                Ease(lame_kill_message_timer.Progress()), 0);
        }
        if (kill_message_timer.Active()) {
            DrawBlendedTextElem(layout.p, "kill_msg_0", "kill_msg", Ease(kill_message_timer.Progress()), 0);
        }
        if (awesome_kill_message_timer.Active()) {
            DrawBlendedTextElem(layout.p, "awesome_kill_msg_0", "awesome_kill_msg",
                                Ease(awesome_kill_message_timer.Progress()), 0);
        }
        if (win_message_timer.Active()) {
            DrawBlendedTextElem(layout.p, "player_wins_msg_0", "player_wins_msg",
                                Ease(win_message_timer.Progress()), 0);
        }
    }
    DrawScoreOverlays(GetViewCar(view),
                      gCrushTuningValues.pointsPerKill * (cars[car].awesome_kills + cars[car].kill_count));
}

// DrawBlendedTextElem blends two layout entries or copies the destination if the source is absent.
// A format string overrides the default text. CrushMaster::DrawOverlay uses the default.
static inline void DrawBlendedTextElem(ILayout* layout, const char* from, const char* to, f32 t, const char* fmt,
                                       ...) {
    TextElem* text_elem = layout->Find(from);
    TextElem* to_elem = layout->Find(to);
    TextElem draw_elem;
    if (text_elem) {
        draw_elem.InterpolateElement(text_elem, to_elem, t);
    } else {
        draw_elem = *to_elem;
    }
    // Every caller in this file passes fmt 0, so only the plain draw below runs.
    if (fmt) {
        va_list args;
        char buf[0x80];
        va_start(args, fmt);
        vsprintf(buf, fmt, args);
        va_end(args);
        if (strlen(buf) >= 0x80) {
            GamePanic(" oversized text elem (len %d, fmt \"%s\")", strlen(buf), fmt);
        }
        DrawTextElementf(&draw_elem, "%s", buf);
    } else {
        DrawTextElemDefault(&draw_elem);
    }
}

// Replays use the same display for the truck in view. Radar shows while that truck is still
// in play and has time left.
inline void CrushMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

// Supplies 7.75 seconds for the Crush intro. The unused test start would bypass this query.
inline f32 CrushMaster::GetIntroTime(void) { return 7.75f; }

// Always advertises a crush results overlay. Permission to continue depends separately on its animation state.
inline int CrushMaster::HasClosure(void) { return 1; }

// Keep the driving display up through the last crush message, then draw results. The driving
// display stays behind the results until the animation hides it or you skip the count. Continue
// appears at the grade. Finish the results display when the final score animation reaches its cue.
inline int CrushMaster::DrawClosure(int view) const {
    GetViewCar(view);
    if (kill_message_timer.Active()) {
        DrawOverlay(view);
    } else {
        if (results.accept_skip) {
            DrawOverlay(view);
        }
        if (results.layout) {
            results.layout->Draw(0);
        }
    }
    if (CanContinue()) {
        DrawContinueOverlay();
    }
    return results.state != 4;
}

// Allows Continue only in results state 2, while the finish animation is paused at the grade event.
inline int CrushMaster::CanContinue(void) const { return results.CanContinue(); }

// Once the results have started, takes every key (returns 1): 'X' while they wait to continue (CanContinue) sets
// continue_pressed, anything else calls SkipTimeBonus; returns 0 before that. p is not used.
inline int CrushMaster::HandleKey(int p, int key) {
    int r = 0;
    if (CanContinue() && key == 'X') {
        if (results.CanContinue()) {
            results.continue_pressed = 1;
        }
        r = 1;
    } else if (results.Active()) {
        results.SkipTimeBonus();
        r = 1;
    }
    return r;
}


// Show the goal before the start. With less than 6.75 seconds until green, the stars needed for
// an S appear. Below 5.5 seconds the time limit joins them. A tutorial would hide both.
// The game starts checking the countdown below 4.4 seconds to green and first shows 3 at three seconds.
inline int CrushMaster::DrawIntro(int view) {
    f32 t = GetRaceProgress()->time;
    f32 end0 = 6.75f;
    f32 in0 = end0 - 0.8f;
    f32 full0 = in0 - 0.3f;
    f32 end1 = full0 - 0.15f;
    f32 in1 = end1 - 0.8f;
    f32 full1 = in1 - 0.3f;
    TextElem* head_from = layout.p->Find("intro_head_0");
    TextElem* head_to = layout.p->Find("intro_head_1");
    if (t < full1) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
        if (t < end0) {
            f32 k = LerpRange(in0, full0, 0.0f, 1.0f, t);
            TextElem* body = layout.p->Find("star_body_0");
            TextElem* body_to = layout.p->Find("star_body_1");
            DrawScoreOverlays(GetViewCar(view), 0);
            if (head_from && head_to && body && body_to) {
                char buf[0x14];
                head_from->DrawBlendedElement(head_to, Ease(k), GetLocalizedString("PreRaceOverlay:STARS_NEEDED"));
                FormatIntegerBuffer(buf, sizeof(buf), GetGradeScoreThreshold(GetPassingGrade()));
                TextElem e = *body;
                e.pos.x -= 0.5f * GetTextElemWidth(&e, buf);
                e.DrawBlendedElement(body_to, Ease(k), buf);
            }
        }
        if (t < end1) {
            f32 k;
            TextElem* body;
            TextElem* timer;
            DrawLayoutArtByName(layout.p, "stop_watch_art", "stop_watch_artset", 0);
            k = LerpRange(in1, full1, 0.0f, 1.0f, t);
            body = layout.p->Find("time_body_0");
            timer = layout.p->Find("timer");
            if (head_from && head_to && body && timer) {
                char buf[0x14];
                head_from->DrawBlendedElement(head_to, Ease(k), GetLocalizedString("PreRaceOverlay:TIME_LIMIT"));
                f32 left = endTime - GetWorldTime();
                left = MaxF(0.0f, left);
                FormatRaceTime(buf, sizeof(buf), left);
                TextElem e = *body;
                e.pos.x += 0.5f * GetTextElemWidth(&e, buf);
                e.DrawBlendedElement(timer, Ease(k), buf);
            }
        }
    }
    return 1;
}

struct RVec3;



// Chooses where to steer next. Starts with a random turn from the truck's heading, aiming 220 m away
// at the current target speed for up to 10 seconds. If a sample along the route falls over water or in
// a forbidden area, the next try allows 10 degrees more to either side and cuts the distance by 10%.
// Each miss also cuts speed and time by 30%. The minimums are 40 m, 40 mph and two seconds.
// After 20 misses the truck still aims for the last point with the reduced speed and time.
inline void CrushTarget::PickTarget(int car, f32 base, f32 max_angle, f32 min_angle) {
    f32 dur = 10.0f;
    f32 speed = base;
    f32 dist = 220.0f;
    V2C tgt;
    int tries = 19;
    do {
        CarBody* rec = GetRaceCarRec(car);
        V2 pos;
        V2C dir;
        pos.x = rec->mtx.pos.x;
        pos.y = rec->mtx.pos.z;
        dir.SetXZ(rec->mtx.rot.z);

        f32 len = sqrt(Len2(dir.x, dir.y));
        if (!(FAbs(len) <= FLT_EPSILON)) {
            f32 k = dist / len;
            ScaleVector2f(&dir, &dir, k);
        }
        Rotate(&dir, GetRandomFloatInRange(3, DegToRad(min_angle), DegToRad(max_angle)));
        tgt.SetXZ(rec->mtx.pos);
        tgt.x += dir.x;
        tgt.y += dir.y;
        if (IsCrushPathClear(&pos, &tgt)) {
            break;
        }
        min_angle -= 10.0f;
        max_angle += 10.0f;
        dur = 0.7f * dur;
        dur = MaxF(dur, 2.0f);
        speed = 0.7f * speed;
        speed = MaxF(speed, Mph(40.0f));
        dist = 0.9f * dist;
        dist = MaxF(dist, 40.0f);
    } while (tries-- > 0);
    x = tgt.x;
    y = tgt.y;
    this->speed = speed;
    until = dur + gPhysicsTime;
}

// Give the computer driver its destination and speed. Tell it to skip passing, following and
// dodging nearby trucks, the check for getting lost and the off-road report. Also rule out
// sending a disabled truck to the pits.
inline int CrushSubTaskMgr::GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) {
    CrushTarget* t = &targets[car];
    *flags = kAiNoPit | kAiNoLostTime | kAiNoOffroadLog | kAiNoPass | kAiNoFollow | kAiNoDodge;
    pos->x = t->x;
    pos->y = t->y;
    *speed = t->speed;
    return 1;
}

// Replaces the AI's grid target (ComputeAiGridTarget, via DeityCar::GetGridTarget) with a point 50 ahead along the
// car's heading at 22 mph and GetDriveTarget's flags; returns 1. ai is not used.
inline int CrushSubTaskMgr::GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) {
    CarBody* rec = GetRaceCarRec(car);
    ValVec3 p;
    AddScaledVec3(&p, rec->mtx.pos, rec->mtx.rot.z, 50.0f);
    pos->x = p.x;
    pos->y = p.z;
    *flags = kAiNoPit | kAiNoLostTime | kAiNoOffroadLog | kAiNoPass | kAiNoFollow | kAiNoDodge;
    *speed = Mph(22.0f);
    return 1;
}

// Alternates the side of the first turn by starting position. The first try turns up to 20 degrees.
inline void CrushTarget::PickSide(int i) {
    f32 a0;
    f32 a1;
    if (GetCarStartSlot(i) & 1) {
        a0 = -20.0f;
        a1 = 0.0f;
    } else {
        a0 = 0.0f;
        a1 = 20.0f;
    }
    PickTarget(i, CalculateSpeedInterpolation(gPhysicsTime), a1, a0);
}

// Picks fresh destinations for all trucks at the start and on restart.
inline void CrushSubTaskMgr::Reset(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        targets[i].PickSide(i);
        targets[i].b0 = 0;
        targets[i].f10 = -1;
    }
}

// On clear ground, tries a new route within 20 degrees of straight ahead before widening the search.
// Over water or in a forbidden area, tries up to ten nearby spots and aims for the chosen one at 40 mph
// for up to five seconds. Even if none is clear, the last one becomes the target.
inline void CrushTarget::Retarget(int i) {
    V2C here;
    CarBody* rec = GetRaceCarRec(i);
    here.SetXZ(rec->mtx.pos);
    if (IsCrushPositionClear(here)) {
        f32 now = gPhysicsTime;
        PickTarget(i, CalculateSpeedInterpolation(now), 20.0f, -20.0f);
    } else {
        V2 p = FindClearCrushSpot(&here, 10, 5.0f, 5.0f);
        x = p.x;
        y = p.y;
        speed = Mph(40.0f);
        until = 5.0f + gPhysicsTime;
    }
}

// Pick a new destination when the truck is less than 75 m from its target or has run out of
// time to reach it. At the exact deadline the distance test still decides.
inline void CrushTarget::Step(int i, const V2& pos) {
    V2C d(pos.x - x, pos.y - y);
    f32 radius = 75.0f;
    if (Len2(d.x, d.y) < Sq(radius) || gPhysicsTime > until) {
        Retarget(i);
    }
}

// Checks whether each truck still in play needs a new destination.
inline void CrushSubTaskMgr::Update(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        CrushTarget* t = &targets[i];
        if (master->IsCarActive(i)) {
            CarBody* rec = GetRaceCarRec(i);
            V2C pos;
            pos.SetXZ(rec->mtx.pos);
            t->Step(i, pos);
        }
    }
}

// Crush never counts laps.
inline int CrushSubTaskMgr::CanCountLaps(int car, s32 ai) { return 0; }

// Unused crush task slot. Ignores its argument and returns zero just like the base implementation.
inline int CrushSubTaskMgr::vf1C(int x) { return 0; }

// A Super hit pushes the opponent upward and toward a point 50 m ahead of your truck.
static inline void Punt(int attacker, int victim) {
    ValVec3 tgt;
    RVec3 imp;
    CarBody* race_car;
    CarBody* victim_car;
    f32 len;
    race_car = GetRaceCarRec(attacker);
    f32 xv = race_car->mtx.rot.z.x;
    f32 ahead = 50.0f;
    tgt.x = race_car->mtx.pos.x + xv * ahead;
    tgt.y = race_car->mtx.pos.y + race_car->mtx.rot.z.y * ahead;
    tgt.z = race_car->mtx.pos.z + race_car->mtx.rot.z.z * ahead;
    victim_car = GetRaceCarRec(victim);
    SubtractVec3(&imp, tgt, victim_car->mtx.pos);
    len = PSVECMag(&imp);
    len = MaxF(0.01f, len);
    f32 inv = 1.0f / len;
    ScaleVector(&imp, imp, inv);
    f32 mass = victim_car->mass;
    f32 kk = 40.0f * mass / kFrameTime;
    ScaleVector(&imp, imp, kk);
    f32 fD4v = victim_car->mass;
    imp.y = Mph(40.0f) * fD4v / kFrameTime;
    RVec3 at = victim_car->mtx.pos;
    at.y += 0.5f;
    victim_car->AddForceAt(imp, at);
    BreakOffDetachedParts(victim_car);
}

// Scores contact with your truck while both trucks are in play and time remains. Each hit clears
// the previous crush and Super messages. A weak hit starts the warning unless it is already showing.
// A crush clears that warning, knocks off the opponent's wheels and takes the truck out of play.
// A Super hit also launches the truck and doubles the stars. The fifth crush earns the time bonus.
inline void CrushSubTaskMgr::OnCarContact(int a, int b, const RVec3* point, const RVec3* vector) {
    if (master->IsCarActive(a) && master->IsCarActive(b)) {
        CrushMaster* m;
        int victim = -1;
        if (IsPlayerCar(a)) {
            victim = b;
        } else if (IsPlayerCar(b)) {
            victim = a;
        }
        if (victim != -1) {
            int rating;
            if (a == victim) {
                a = b;
            }
            rating = CalculateKillRating(a, victim);
            m = master;
            m->kill_message_timer.Clear();
            m->awesome_kill_message_timer.Clear();
            if (rating >= 1) {
                f32 now;
                m->lame_kill_message_timer.Clear();
                DeityBlob* victimController = GetDeityCarByIndex(victim);
                victimController->Impair(a);
                DetachAllWheels(victim);
                now = gPhysicsTime;
                m->cars[victim].active = 0;
                m->cars[victim].deactivation_time = now;
                m->kill_message_timer.Start();
                m->cars[a].awesome_kill[m->cars[a].kill_count++] = rating == 2;
                if (rating == 2) {
                    m->cars[a].awesome_kills++;
                }
                if (m->AliveAI() == 0) {
                    f32 left = m->endTime - now;
                    left = MaxF(0.0f, left);
                    f32 v = 0.5f + left;
                    m->cars[a].bonus = Round(v);
                }
                if (rating == 2) {
                    m->awesome_kill_message_timer.Start();
                    Punt(a, victim);
                }
            } else if (!m->lame_kill_message_timer.Active()) {
                m->lame_kill_message_timer.Start();
            }
        }
    }
}

