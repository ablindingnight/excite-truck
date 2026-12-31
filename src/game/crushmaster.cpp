// Crush Challenge ("crushmaster"): Challenge mode only, one player, tuned by the event's crush_easy table on the Normal
// level, crush_hard on Super. CrushMaster runs it, CrushSubTaskMgr steers the 5 computer trucks, CrushResults is its
// results panel (a ChallengeResults, like Freestyle's). A 7.75 s intro (STARS NEEDED, TIME LIMIT), then a 240.1 s clock
// from the green flag to "OUT OF TIME!"; no laps. Computer trucks drive to points up to 220 m ahead (a new one within
// 75 m, or after 10 s at most), slowing 80 to 60 mph (Super 120 to 80) by 120 s race time (from the intro's start).
// Each touch with your truck is rated: relative speed (m/s) plus 0.22 times your speed. Below cr_kill_ok (16-22, by
// event and level) is "Too soft!", no score; from it the truck is crushed (15 stars, "Crush"); from cr_awesome (49-59)
// "Super!", 30 stars, the truck thrown ahead. A crushed truck loses its wheels and stays out. Crushing all 5 ends the
// run (then the AI drives your truck) with a Time Bonus of the whole seconds left plus 1; a time out gives none. Score
// = stars + bonus; passing needs a saved best grade of S (135 on Normal, 195 on Super: all 5 must fall). Results show
// Crushes (stars), Time Bonus, score and grade, no places. Your truck crashes on a hard or upside-down world hit or in
// water, never on a truck hit; its respawn then stays put, but over water or in a crush_nogo.val zone it moves 15 m or
// more, clear if 99 tries find one. Help (A) is off: stuck on dry ground, you drive out (a truck on its roof, or on its
// side with no wheel down, rights itself). Never happens ("Unused: (see top)"): the "Nice Work!" message (0 s timer)
// and, by the crush tables, the A-button radar, infinite turbo and whole-second timer.
// Talks to: amaster, arenabnd, radar, cardmg, deity, gradesched, awards, ovlayout, stdoverlay, artanim, phystask.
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


// "crush_table" settings.
struct CrushTuning {
    // AI target speed up to speedATime, then ramping to speedB (ai_speed_a in mph, default 160; held in m/s).
    f32 speedA;           // offset 0x0
    // AI target speed from speedBTime on (ai_speed_b in mph, default 100; held in m/s).
    f32 speedB;           // offset 0x4
    // gPhysicsTime, in s, at which the AI target speed starts to move from speedA (ai_speed_a_time, default 60).
    f32 speedATime;       // offset 0x8
    // gPhysicsTime, in s, at which the AI target speed reaches speedB (ai_speed_b_time, default 120).
    f32 speedBTime;       // offset 0xC
    // From always_show_radar, yes in every table: DrawOverlay draws the radar without the A button (active car only).
    u8 alwaysRadar;       // offset 0x10
    // Unused: (see top) infinite_turbo, no in every table: Update would keep the human cars' engine heat at 0.
    u8 infTurbo;          // offset 0x11
    u8 pad12[2];
    // Points per kill, an awesome kill counting twice (points_per_kill: 15 in every table, default 10).
    s32 pointsPerKill;    // offset 0x14
    // Unused: (see top) show_time_in_seconds, in no table: DrawOverlay would show whole seconds, not a race time.
    u8 timeInSeconds;     // offset 0x18
    u8 pad19[3];
    // Lowest CalculateKillRating rating that counts as a kill (cr_kill_ok, default 10).
    f32 killOk;           // offset 0x1C
    // Lowest CalculateKillRating rating for an awesome kill (cr_awesome, default 30).
    f32 awesome;          // offset 0x20
    // Weight in the kill rating of the difference between the two cars' velocities, not of a distance.
    f32 killFactorDist;   // offset 0x24
    // Weight of the killer's speed in the kill rating (killfactor_speed, default 0.2).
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
    // Clears the per-kill awesome flags on restart. The two kill counters are reset separately.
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
    // Time bonus: the whole seconds left plus 1, for the killer whose kill leaves no AI car alive; added to Score.
    s32 bonus;    // offset 0x4
    // Kills this car has made; also the next index into awesome_kill.
    s32 kill_count;       // offset 0x8
    // How many of the kills were awesome (rating 2); Score counts these a second time.
    s32 awesome_kills;       // offset 0xC
    // One flag per kill, in order: whether it was awesome (DrawKills adds a second star).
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
    // Real car slots, the player's and the AI's (GetRealCarSlotCount); DrawKills draws nCars - 1 stars.
    s32 nCars;                 // offset 0x170
    // Times the win message, but is 0 s long: starting it only puts Finish off to the next update.
    Timer win_message_timer;                // offset 0x174
    // Times the kill message (2 s); Update holds the results back and DrawClosure keeps the overlay while it runs.
    Timer kill_message_timer;                // offset 0x17C
    // Times the lame kill message (1.5 s), shown for a contact rated 0.
    Timer lame_kill_message_timer;                // offset 0x184
    // Times the awesome kill message (1.5 s).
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
    // Time limit in s (crush_table timeout, default 180); counted from the green flag.
    f32 timeout;               // offset 0x1A4
    LayoutRef layout;          // offset 0x1A8
    CrushResults results;    // offset 0x1AC
    // chal_prerace.sfx: Update plays it 6.75 s before the green flag (one player, no tutorial or replay).
    GameSound* sPreRace;          // offset 0x2B4
    // Set once GetTimeToGreenFlag drops below 6.75, whether or not the sound was played.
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

// Unused: (see top) checks mapped button 12 for the radar in CrushMaster::DrawOverlay.
// A failed controller read counts as released.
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

// Whether the line from a to b is clear: IsCrushPositionClear holds at points 3 apart along it, short of both ends.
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

// Tries up to tries random points around center, the first start_radius away and each next radius_step farther;
// returns the first that IsCrushPositionClear passes, else the last one tried.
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

// Halves the low three bytes of 0xFFFFFF00 for the arrow center above other active cars after the start.
u32 DarkenColor(u32 color) { return ((color >> 1) & 0x7F7F7F) | (color & 0xFF000000); }

// Draws a downward pointing arrow whose tip is at the position: two triangles crossed at the tip, size high and 0.66
// * size wide, in the color (the tip darker), once with the white texture and once more with reduced alpha and no
// texture.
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

// Draws a yellow arrow marker above the car; its size goes from 14 to 28 as the watcher's distance goes from 200 to
// 700, and it is raised by 4 plus 40 times a repeating parabola (period 2, offset by the car's id).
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

// Grades killer's hit on victim (OnCarContact): killFactorDist times the distance between their velocities plus
// killFactorSpeed times killer's speed; returns 2 from awesome up, 1 from killOk up, else 0 (crush_table's cr_awesome,
// cr_kill_ok).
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

// Fills the result texts while layout is set: the kill points, and the bonus counted from timeLeft over to timeBonus in
// the 1 s after start (timeLeft and bonusTitle blank with noBonus); then calls UpdateScore.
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

// Loads crushlyt.val, sets up a record for each car slot up to the last real car, AI included (GetRealCarSlotCount; the
// human flag from IsPlayerCar), and reads the tuning values from the event's crush table (FindTable): timeout (240.1
// shipped, default 180), AI speeds and times, radar, turbo, points per kill (15, default 10) and the rest; then the
// spawn points point0, point1, ... of the event's "spawns" node (up to the room there is, 16) and inits the results.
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


// The player drives while any AI truck is alive; after the last kill the AI driver takes the truck. car is not used.
inline int CrushMaster::IsPlayerDriving(int car) { return AliveAI() != 0; }




// Adds the bonus to 15 points per kill in shipped events. Each awesome kill earns another 15.
inline s32 CrushCar::Score(void) { return bonus + gCrushTuningValues.pointsPerKill * (awesome_kills + kill_count); }

// Ends the challenge at now (Update calls it): deactivates the cars still active, pushes each human car's Score and
// grade and passes its bonus to RecordAwardRaceTime; setting finishTime makes IsDone true.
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

// Starts the pre-race sound 6.75 s before the green flag (one player, no tutorial or replay) and keeps the end time
// at now + timeout until the green flag. Keeps the human cars' engine heat at 0 with infinite turbo (never) and sets
// inactive AI cars' to 0.9. While not done: when no AI car is alive it starts the win message timer (0 s long, so the
// message never shows) and finishes on the next update with the challenge complete text; when the time is up with AI
// cars left it finishes with the timed out text. Once done and the kill message is over, it updates the results from
// player 0's score, the points of their kills (points per kill times kills, an awesome one counting twice) and bonus.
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

// Starts the challenge over: each car active with no kills or bonus, the end and finish times, message timers and
// results reset, and the pre-race sound stopped and re-armed.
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

// A free spot near position, dropped onto the ground.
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



// Respawns an active crush car near where it is (place is not used): RestoreDamage, then when it is over water or its
// spot is not clear, launches it toward the search result if over water and outside the forbidden zone, or else
// sets it at that spot 3 m up at 20 mph; otherwise it stays, at rest, set back on its wheels if tipped over.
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

// Fills the standings (FillArenaResults): each car's Score in car order with place set to its index, status set for
// AI cars, player_count 1, leader_done once IsDone.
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

// Once GetTimeToGreenFlag is below 0 and nothing is loading, draws an arrow over each active car but the drawn view's.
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

// Draws a column of stars, one per AI truck: the first kill_count are full and the rest dimmed; an awesome kill adds a
// second star offset from its own, and each kill's points are drawn on its star.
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

// Draws the view's overlay: the radar (always in shipped events; only for an active car), the kills (DrawKills),
// the time left (as a race time; seconds never: see top) with the stop watch art while AI cars are alive, the lame
// kill, kill, awesome kill and win messages with their easing (the win message timer is 0 s long, so it never shows),
// and the score (the points of the kills only).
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

// Reuses the view 0 overlay before replay results. Shipped Crush events show an active car's radar without holding A.
inline void CrushMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

// Supplies 7.75 seconds for the Crush intro. The unused test start would bypass this query.
inline f32 CrushMaster::GetIntroTime(void) { return 7.75f; }

// Always advertises a crush results overlay. Permission to continue depends separately on its animation state.
inline int CrushMaster::HasClosure(void) { return 1; }

// Draws the closure: the overlay while the kill message shows, else the results layout (over the overlay while
// accept_skip is set), and the continue overlay when CanContinue; returns 0 once the results reach state 4.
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


// Before the green flag, unless a tutorial task is active, draws the stars needed to pass (the number is the score
// threshold of the passing grade) while the time to the flag is under 6.75 s and the time limit while it is under 5.5
// s (both are drawn together after that), each easing in; returns 1.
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



// Picks a point 220 ahead of the car, turned by a random angle between min_angle and max_angle. When the path to it
// is not clear (IsCrushPathClear) it tries again (up to 20 tries in all) with a wider angle range, a shorter distance
// (down to 40), a shorter duration (down to 2) and a speed of 0.7 times the last, but at least 40 mph; those
// reductions happen only after a failed try, so a first-try success keeps the base speed. After the 20th failed try
// the last point is kept, with the speed and duration reduced once more than its test used. Stores the point, the
// speed and the end time (duration, 10 at first, after now).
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

// Supplies DeityCar with the Crush target position, speed and six AI restriction flags.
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

// Picks the left or right angle range for this car.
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

// ResetDeityRace picks a side for each Crush target and resets b0 to zero and f10 to -1.
inline void CrushSubTaskMgr::Reset(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        targets[i].PickSide(i);
        targets[i].b0 = 0;
        targets[i].f10 = -1;
    }
}

// New target for car i (Step calls it): where it stands clear, PickTarget with the -20 to 20 degree range at
// CalculateSpeedInterpolation(now); else a spot nearby from FindClearCrushSpot at 40 mph until 5 after now.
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

// Picks a new target once car i, now at pos, is within 75 metres of this one or its time is up.
inline void CrushTarget::Step(int i, const V2& pos) {
    V2C d(pos.x - x, pos.y - y);
    f32 radius = 75.0f;
    if (Len2(d.x, d.y) < Sq(radius) || gPhysicsTime > until) {
        Retarget(i);
    }
}

// After each unpaused physics step (ProcessLapCrossings), lets each active car's target Step: a new one once the car
// is near it or its time is up.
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

// Disables lap counting for every crush car regardless of its index or AI flag.
inline int CrushSubTaskMgr::CanCountLaps(int car, s32 ai) { return 0; }

// Unused crush task slot. Ignores its argument and returns zero just like the base implementation.
inline int CrushSubTaskMgr::vf1C(int x) { return 0; }

// An awesome kill throws the victim ahead of the killer.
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

// When two active cars touch and one is a player car, grades its hit (CalculateKillRating): 1 or 2 kills the victim
// (2 also Punts it) and once no AI is alive sets the killer's bonus. Every graded contact first clears the kill and
// awesome kill messages; 0 starts the lame kill message only if it is not already showing.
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

