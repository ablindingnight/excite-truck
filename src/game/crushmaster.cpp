// Crush challenge master (0x80171D38-0x80176460): the "crushmaster" game mode. The player hunts AI trucks
// in an arena before the clock runs out; kills are graded by distance and speed ("cr_kill_ok"/"cr_awesome"),
// a radar points at the remaining trucks and crushed trucks respawn away from the forbidden zones
// ("crush_nogo.val"). Tuning comes from the config's "crush_table". It shares the results overlay with the
// ring challenge. Names are guesses apart from the strings.
// Talks to: amaster, arenabnd, gradesched, ovlayout, stdoverlay, artanim, phystask.
//
// CrushResults, CrushMaster and CrushSubTaskMgr live in an anonymous namespace and their methods from
// ~CrushMaster on are inline, so CodeWarrior emits them at the end of the unit after the two vtables, with
// their literals pooled behind them (the original .data layout; see betarace.cpp). LoadOverlays calls Reset/Load
// instead of inlining them, so it is compiled without inlining.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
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
#include "game/arrayref.h"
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

// Art animation player (artanim.cpp).
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/resultscreen.h"

class GameSound;
extern f32 gPhysicsTime;  // time

extern "C" {
s32 LoadOverlayLayout(const char* name);
}

// JoyStatus: game/joy.h.
extern "C" {
s32* GetJoyButtonMap(void);  // button mapping
}

struct BoundSet;

extern "C" {
BoundSet* LoadBoundSet(const char* name);
void DeleteBoundSet(BoundSet* s);
int IsPointInBoundSet(BoundSet* s, f32 x, f32 y);
}

extern const ValueBinding gBindingEnd;


void* operator new(size_t size, const char* tag);

#include "game/configroot.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

ConfigRoot* GetRaceEventInfo(void);


extern "C" GameSound* CreateSound2D(const char* name, int a);




// Respawn, CarPlace: game/respawn.h.
#include "game/zoneresults.h"

extern "C" RaceCarRec* GetRaceCarRec(int id);

// Camera: common.h's PlainValMatrix.
extern "C" {
void DetachWheelFromCar(RaceCarRec* car, int wheel_index);
}

// Interval timer on the race clock (0x8001DAE0..), shared with zone and stdoverlay.
#include "game/timer.h"
#include "game/clamp01.h"
#include "game/nearzero.h"
#include "game/round.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/hudtextelem.h"

// Arrow/marker vertex.
struct MarkVtx {
    ValVec3 pos;  // offset 0x0
    u32 color;    // offset 0xC
    f32 u;        // offset 0x10
    f32 v;        // offset 0x14
};


extern f32 __float_epsilon[];  // FLT_EPSILON

static inline void SetLen(ValVec3* v, f32 len) {
    f32 m = PSVECMag(v);
    if (!((f32)__fabs(m) <= __float_epsilon[0])) {
        f32 k = len / m;
        v->x *= k;
        v->y *= k;
        v->z *= k;
    }
}


// "crush_table" settings.
struct CrushTuning {
    f32 speedA;         // offset 0x0
    f32 speedB;         // offset 0x4
    f32 speedATime;     // offset 0x8
    f32 speedBTime;     // offset 0xC
    u8 alwaysRadar;     // offset 0x10
    u8 infTurbo;        // offset 0x11
    u8 pad12[2];
    s32 pointsPerKill;  // offset 0x14
    u8 timeInSeconds;   // offset 0x18
    u8 pad19[3];
    f32 killOk;         // offset 0x1C
    f32 awesome;        // offset 0x20
    f32 killDist;       // offset 0x24
    f32 killSpeed;      // offset 0x28
};

namespace {
class CrushResults : public ChallengeResults {
public:
    CrushResults(void) {
        layout = 0;
        sBonus = 0;
        sNoBonus = 0;
        result_sound = 0;
        transition_sound = 0;
        levelup_sound = 0;
        timeout_sound = 0;
        memset(countText, '0', 3);
        countText[3] = 0;
        memset(timeLeft, '0', 3);
        timeLeft[3] = 0;
        memset(bonusTitle, '0', 3);
        bonusTitle[3] = 0;
        memset(finalScore, '0', 3);
        finalScore[3] = 0;
        memset(grade, '0', 3);
        grade[3] = 0;
        memset(noBonusScore, '0', 3);
        noBonusScore[3] = 0;
        memset(timeBonus, '0', 3);
        timeBonus[3] = 0;
        memset(challenge_complete_1, '0', 3);
        challenge_complete_1[3] = 0;
        memset(challenge_complete_2, '0', 3);
        challenge_complete_2[3] = 0;
        memset(complete, '0', 3);
        complete[3] = 0;
    }
    ~CrushResults(void) { Unload(); }
    void Update(int score, int kills, int bonus);
    void Reset(void);
    void Load(void);
    void Init(void);
};
}

struct Box {
    Box(void) {}
    const char* name;  // offset 0x0
    V2 pos;            // offset 0x4
    s32 c;             // offset 0xC
    f32 w;             // offset 0x10
    f32 h;             // offset 0x14
    u32 color;         // offset 0x18
};

// Owns the mode's HUD layout.
struct LayoutRef {
    void Free(void);
    ILayout* p;  // offset 0x0
};

extern "C" int IsPlayerCar(int id);


// The race's per-mode hooks (0x2C vtable, all pure).
class ISubTaskMgr {
public:
    virtual ~ISubTaskMgr(void) = 0;
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, int d, u32* flags) = 0;
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags) = 0;
    virtual int vf14(void) = 0;
    virtual void vf18(int a, int b) = 0;
    virtual int vf1C(void) = 0;
    virtual void Update(void) = 0;
    virtual void Reset(void) = 0;
    virtual int GetRespawn(void) = 0;
};

inline ISubTaskMgr::~ISubTaskMgr(void) {}

class CSubTaskMgr : public ISubTaskMgr {
public:
    virtual ~CSubTaskMgr(void) {}
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf14(void);
    virtual void vf18(int a, int b);
    virtual int vf1C(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(void);
};

namespace {
class CrushMaster;
}

// Where an AI truck is headed.
struct CrushTarget {
    u8 b0;        // offset 0x0
    u8 pad1[0xF];
    s32 f10;      // offset 0x10
    f32 x;        // offset 0x14
    f32 y;        // offset 0x18
    f32 speed;    // offset 0x1C
    f32 until;    // offset 0x20
};


// Per-car crush state.
struct CrushCar {
    s32 Score(void);
    void ClearHist(void) { memset(awesome_kill, 0, 8); }
    u8 active;    // offset 0x0
    u8 human;     // offset 0x1
    u8 pad2[2];
    s32 bonus;    // offset 0x4
    s32 kill_count;       // offset 0x8
    s32 awesome_kills;       // offset 0xC
    bool awesome_kill[8];  // offset 0x10
    f32 deactivation_time;      // offset 0x18
};

struct SpawnList : ArrayRef<V2> {
    SpawnList(void) : ArrayRef<V2>(storage, 16) {}
    V2 storage[16];  // offset 0xC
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
    virtual void RespawnCarNearPlace(int car, int b);
    virtual void FillResults(ZoneResults* r);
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
    virtual void* CreateDeityTaskMgr(void);
    void DrawKills(int car) const;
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
    f32 TimeLeft(f32 now) const { return endTime - now; }
    SpawnList spawns;          // offset 0x4
    CrushCar cars[8];          // offset 0x90
    s32 nCars;                 // offset 0x170
    Timer win_message_timer;                // offset 0x174
    Timer kill_message_timer;                // offset 0x17C
    Timer lame_kill_message_timer;                // offset 0x184
    Timer awesome_kill_message_timer;                // offset 0x18C
    u8 complete;                   // offset 0x194
    u8 pad195[3];
    s32 radarTex;              // offset 0x198
    f32 endTime;               // offset 0x19C
    f32 finishTime;            // offset 0x1A0
    f32 timeout;               // offset 0x1A4
    LayoutRef layout;          // offset 0x1A8
    CrushResults results;    // offset 0x1AC
    GameSound* sPreRace;          // offset 0x2B4
    u8 prerace_sound_started;                   // offset 0x2B8
};

class CrushSubTaskMgr : public CSubTaskMgr {
public:
    CrushSubTaskMgr(CrushMaster* m) {
        nCars = GetHumanPlayerCount();
        master = m;
    }
    // implicit dtor
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual int vf10(V2* pos, f32* speed, int car, int d, u32* flags);
    virtual void Reset(void);
    virtual void Update(void);
    virtual int vf14(void);
    virtual int vf1C(void);
    virtual void vf18(int a, int b);
    CrushTarget targets[8];  // offset 0x4
    s32 nCars;               // offset 0x124
    CrushMaster* master;     // offset 0x128
};
}

static CrushTuning gCrushTuningValues;
BoundSet* gCrushNoGoBounds;
s32 gCrushWhiteTexture;

extern "C" {

static inline void Rotate(V2* v, f32 a) {
    f32 cs;
    f32 sn;
    f32 tx = v->x;
    cs = cos(a);
    sn = sin(a);
    v->x = v->x * cs - v->y * sn;
    v->y = tx * sn + v->y * cs;
}

int IsTurboButtonPressed(int chan) {
    JoyStatus joy_status;
    int r = 0;
    if (ReadJoyStatus(&joy_status, chan) && joy_status.buttons[GetJoyButtonMap()[12]]) {
        r = 1;
    }
    return r;
}

void DetachAllWheels(int id) {
    RaceCarRec* car = GetRaceCarRec(id);
    int i;
    for (i = 0; i < 4; i++) {
        DetachWheelFromCar(car, i);
    }
}

int IsInCrushForbiddenZone(const V2* p) {
    int r = 0;
    if (gCrushNoGoBounds && IsPointInBoundSet(gCrushNoGoBounds, p->x, p->y)) {
        r = 1;
    }
    return r;
}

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

static inline V2 LerpV(const V2* a, const V2* b, f32 t) {
    return V2C(Lerp(a->x, b->x, t), Lerp(a->y, b->y, t));
}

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

V2 FindClearCrushSpot(const V2* center, int tries, f32 start_radius, f32 radius_step) {
    V2 p;
    f32 r = start_radius;
    while (tries-- > 0) {
        V2 o;
        o.x = r;
        o.y = 0.0f;
        Rotate(&o, GetRandomFloatInRange(3, 0.0f, 6.2831855f));
        p.x = center->x + o.x;
        p.y = center->y + o.y;
        if (IsCrushPositionClear(p)) {
            break;
        }
        r += radius_step;
    }
    return p;
}

u32 DarkenColor(u32 color) { return ((color >> 1) & 0x7F7F7F) | (color & 0xFF000000); }

void DrawArrowMarker(const ValVec3* at, u32 color, f32 size) {
    ValVec3 up;
    ValVec3 fwd;
    ValVec3 side;
    MarkVtx vertices[5];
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
    TAddS(&vertices[1].pos, &up, &side, -1.0f);
    TAddS(&vertices[2].pos, &up, &side, 1.0f);
    TAddS(&vertices[3].pos, &up, &fwd, -1.0f);
    TAddS(&vertices[4].pos, &up, &fwd, 1.0f);
    dark = DarkenColor(color);
    for (i = 0; i < 5; i++) {
        vertices[i].color = color;
        vertices[i].u = 0.1f * i;
        vertices[i].v = 0.1f * i;
        AddVec(&vertices[i].pos, &vertices[i].pos, at);
    }
    vertices[0].color = dark;
    {
        u16 idx[6] = {0, 1, 2, 0, 4, 3};
        BeginTexturedDrawWorld(gCrushWhiteTexture);
        mrDrawIndexedColorTriangles(vertices, 5, idx, 6);
        EndTexturedDraw();
        i = 5;
        MarkVtx* vertex = vertices;
        while (i--) {
            vertex->color &= 0x3FFFFFFF;
            vertex++;
        }
        BeginTexturedDrawWorld(-1);
        mrDrawIndexedColorTriangles(vertices, 5, idx, 6);
        EndTexturedDraw();
    }
}


static inline f32 Parab(f32 t, f32 w) {
    f32 x = t - w;
    return 1.0f - x * x / (w * w);
}

void DrawCarArrowMarker(int id) {
    RaceCarRec* car = GetRaceCarRec(id);
    f32 size = LerpRange(200.0f, 700.0f, 14.0f, 28.0f, PSVECDistance(&car->mtx.pos, WatcherPos()));
    ValVec3 p;
    p.x = car->mtx.pos.x;
    p.y = car->mtx.pos.y;
    p.z = car->mtx.pos.z;
    {
        f32 lo = 4.0f;
        f32 h = 40.0f;
        f32 now = gPhysicsTime;
        p.y += lo + h * Parab(fmod(3.742f * (2.0f * id) + now, 2.0), 1.0f);
    }
    DrawArrowMarker(&p, 0xFFFFFF00, size);
}

f32 CalculateSpeedInterpolation(f32 t) {
    return LerpRange(gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime, gCrushTuningValues.speedA, gCrushTuningValues.speedB, t);
}

int CalculateKillRating(int killer, int victim) {
    RaceCarRec* race_car = GetRaceCarRec(killer);
    RaceCarRec* victim_car = GetRaceCarRec(victim);
    f32 relative_speed = PSVECDistance(&race_car->vel, &victim_car->vel);
    f32 killer_speed = race_car->speed;
    f32 rating = gCrushTuningValues.killDist * relative_speed + gCrushTuningValues.killSpeed * killer_speed;
    int r = 0;
    if (rating >= gCrushTuningValues.awesome) {
        r = 2;
    } else if (rating >= gCrushTuningValues.killOk) {
        r = 1;
    }
    return r;
}

}  // extern "C"

void* CrushMaster::CreateDeityTaskMgr(void) {
    return new ("subtaskmgr") CrushSubTaskMgr(this);
}

void CrushResults::Update(int score, int kills, int bonus) {
    if (layout) {
        int shown;
        int n;
        FormatIntegerBuffer(countText, 0x14, kills);
        shown = bonus;
        n = 0;
        if (bonus && start > 0.0f) {
            f32 now = gPhysicsTime;
            f32 t = Ramp(now - start, 0.0f, 1.0f);
            n = Lerp(0.0f, 0.5f + bonus, t);
            shown = bonus - n;
        }
        SafeSprintf(timeLeft, 0x14, "%d", n);
        if (noBonus) {
            SafeStrCopy(timeBonus, "", 0x14);
            SafeStrCopy(bonusTitle, "", 0x14);
        } else {
            static LocString s("ResultsOverlay:TIME_BONUS_CAPS");
            FormatTime(timeBonus, 0x14, 2, shown);
            SafeStrCopy(bonusTitle, s.Get(), 0x14);
        }
        UpdateScore(score, bonus);
    }
}

// Loads the crush assets: forbidden zones, zone and radar textures, the pre-race sound.
static inline void CrushSetup(CrushMaster* m) {
    const char* nogo = "crush_nogo.val";
    gCrushNoGoBounds = LoadBoundSet(nogo);
    gCrushWhiteTexture = LoadTextureByName("white_zr.tex", 0);
    m->radarTex = LoadTextureByName("ovradar.tex", 0);
    if (gCrushNoGoBounds) {
        DebugPrint("crush: Loaded forbidden zones from %s", nogo);
    }
    m->sPreRace = CreateSound2D("chal_prerace.sfx", 1);
    m->prerace_sound_started = 0;
}

inline CrushMaster::CrushMaster(void) : win_message_timer(0.0f), kill_message_timer(2.0f), lame_kill_message_timer(1.5f), awesome_kill_message_timer(1.5f) { CrushSetup(this); }

extern "C" CrushMaster* CreateCrushMaster(void*) { return new ("crushmaster") CrushMaster; }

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

// Helper name unproven: a table of the config file by (hashed) name.
static inline ValueNode* FindTable(const char* name) {
    const char* key = (const char*)GetDifficultyTuningString(name);
    return GetRaceEventInfo()->vals->FindChild(key);
}

// Inline boundary supported by MWCC inline size budget: Init returns 513 against 512 and expands on pass 7.
// Without it, Load (461 in the plain paste) and Reset (124) inline on pass 0 in five distinct bodies
// (550/500/499/551/581 diff rows). Original helper structure and name unconfirmed.
inline void CrushResults::Init(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Load();
    Reset();
}

inline void CrushMaster::LoadOverlays(void) {
    int i;
    ValueNode* node;
    layout.p = (ILayout*)LoadOverlayLayout("crushlyt.val");
    nCars = GetHumanPlayerCount();
    for (i = 0; i < nCars; i++) {
        cars[i].human = IsPlayerCar(i);
        cars[i].active = 1;
        cars[i].deactivation_time = -1.0f;
        cars[i].awesome_kills = 0;
        cars[i].kill_count = 0;
        cars[i].bonus = 0;
        cars[i].ClearHist();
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
    gCrushTuningValues.killDist = node->GetFloat("killfactor_dist", 1.0f);
    gCrushTuningValues.killSpeed = node->GetFloat("killfactor_speed", 0.2f);
    spawns.count = 0;
    {
        ValueNode* spawn_node = GetRaceEventInfo()->vals->FindChild("spawns");
        if (spawn_node) {
            int k;
            for (k = 0;; k++) {
                char name[0x20];
                SafeSprintf(name, 0x20, "point%d", k);
                if (!spawn_node->Has(name) || spawns.count + 1 > spawns.cap) {
                    break;
                }
                {
                    ValPoint pt = spawn_node->GetPoint(name);
                    V2* spawn_pos = &spawns.data[spawns.count++];
                    spawn_pos->x = pt.x;
                    spawn_pos->y = pt.y;
                }
            }
        }
    }
    results.Init();
    DebugPrint("crush: timeout %.0f (%.0f->%.0f at (%.0f->%.0f)", timeout, gCrushTuningValues.speedA / 0.44444445f,
                gCrushTuningValues.speedB / 0.44444445f, gCrushTuningValues.speedATime, gCrushTuningValues.speedBTime);
}

inline void CrushResults::Reset(void) {
    state = 0;
    start = -1.0f;
    accept_skip = 1;
    continue_pressed = 0;
    noBonus = 0;
    time_left_event = 0;
    time_bonus_event = 0;
    grade_event = 0;
    final_score_event = 0;
    if (layout) {
        layout->StopAll();
    }
    StopSound(sBonus);
    StopSound(sNoBonus);
    StopSound(result_sound);
    result_sound_played = 0;
    StopSound(transition_sound);
    StopSound(levelup_sound);
    StopSound(timeout_sound);
}

inline void CrushResults::Load(void) {
    ValueBinding bindings[16] = {
        Bind(3, "time_left", &time_left_event),
        Bind(3, "time_bonus", &time_bonus_event),
        Bind(3, "grade", &grade_event),
        Bind(3, "final_score", &final_score_event),
        Bind(1, "kill_score", countText),
        Bind(1, "time_bonus", timeLeft),
        Bind(1, "time_bonus_title_caps", bonusTitle),
        Bind(1, "final_score", finalScore),
        Bind(1, "grade", grade),
        Bind(1, "final_score_no_time_bonus", noBonusScore),
        Bind(1, "time_left", timeBonus),
        Bind(1, "challenge_complete_1", challenge_complete_1),
        Bind(1, "challenge_complete_2", challenge_complete_2),
        Bind(1, "out_of_time_message", complete),
        Bind(2, "difficulty_level", &difficulty_level),
        gBindingEnd,
    };
    SafeStrCopy(noBonusScore, "100", 0x14);
    SafeStrCopy(timeLeft, "50", 0x14);
    SafeStrCopy(finalScore, "150", 0x14);
    FormatTime(timeBonus, 0x14, 2, 75.0f);
    difficulty_level = GetDifficultyLevel() + 1;
    finish_animation = layout->Add("a_crush_finish.val", (int)(bindings));
    sBonus = CreateSound2D("pr_crushchal1.sfx", 1);
    sNoBonus = CreateSound2D("pr_crushchal1_nobonus.sfx", 1);
    result_sound = CreateSound2D("pr_crushchal2.sfx", 1);
    transition_sound = CreateSound2D("pr_transition.sfx", 1);
    levelup_sound = CreateSound2D("levelup.sfx", 1);
    timeout_sound = CreateSound2D("timeout.sfx", 1);
}

template <class T> void FreeRef(T& r) {
    if (r.p) {
        delete r.p;
        r.p = 0;
    }
}

inline void CrushMaster::UnloadOverlays(void) {
    results.Unload();
    FreeRef(layout);
}


inline int CrushMaster::IsPlayerDriving(int car) { return AliveAI() != 0; }


extern "C" {
void UpdateDashHelper(void);
void DrawBlendedTextElement(const TextElem* orig, const TextElem* item, const char* fmt, f32 t, ...);
f32 GetTextElemWidth(const TextElem* item, const char* text);
}  // extern "C"
extern "C" {
void DrawRadar(ILayout* layout, s32 tex, int car, f32 size);  // radar
void DrawLayoutArtPart(ILayout* layout, Box* b, const char* art, int part);
void DrawTextElementf(TextElem* item, const char* fmt, ...);
void DrawTextElemDefault(TextElem* item);
void InterpolateTextElement(TextElem* out, const TextElem* from, const TextElem* to, f32 t);
void PrintLayoutText(ILayout* layout, const char* name, const char* fmt, ...);
void DrawLayoutArtByName(ILayout* layout, const char* box, const char* set, int part);
}  // extern "C"

extern "C" {
void RestoreCarDamage(RaceCarRec* car);
void PlaceCarOnGround(CarPlace* r, const V2* pos, const V2* dir);
f32 GetTimeToGreenFlag(void);  // race time
}  // extern "C"

inline s32 CrushCar::Score(void) { return bonus + gCrushTuningValues.pointsPerKill * (awesome_kills + kill_count); }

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
        if (AliveAI() == 0 && !win_message_timer.Running()) {
            if (complete) {
                Finish(now);
            } else {
                win_message_timer.Start();
            }
            complete = 1;
            SafeStrCopy(results.challenge_complete_1, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"), 0x14);
            SafeStrCopy(results.challenge_complete_2, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"), 0x14);
            SafeStrCopy(results.complete, "", 0x14);
        }
        {
            f32 left = endTime - now;
            left = 0.0f > left ? 0.0f : left;
            f32 mag = __fabs(left);
            if (mag <= __float_epsilon[0] && AliveAI() > 0) {
                SafeStrCopy(results.complete, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
                SafeStrCopy(results.challenge_complete_1, "", 0x14);
                SafeStrCopy(results.challenge_complete_2, "", 0x14);
                Finish(now);
            }
        }
    } else if (!kill_message_timer.Running()) {
        CrushCar* player_car = &cars[GetPlayerCarIndex(0)];
        int kills = player_car->kill_count + player_car->awesome_kills;
        results.Update(player_car->Score(), gCrushTuningValues.pointsPerKill * kills, player_car->bonus);
    }
}

inline void CrushMaster::Reset(void) {
    int i;
    complete = 0;
    endTime = timeout;
    finishTime = -1.0f;
    for (i = 0; i < nCars; i++) {
        cars[i].active = 1;
        cars[i].deactivation_time = -1.0f;
        cars[i].awesome_kills = 0;
        cars[i].kill_count = 0;
        cars[i].bonus = 0;
        cars[i].ClearHist();
    }
    kill_message_timer.Clear();
    lame_kill_message_timer.Clear();
    awesome_kill_message_timer.Clear();
    win_message_timer.Clear();
    results.Reset();
    StopSound(sPreRace);
    prerace_sound_started = 0;
}

inline int CrushMaster::IsCarActive(int car) const {
    const CrushCar* c = &cars[car];
    int r = c->active;
    if (r) {
        r = !NearZero(MaxF(0.0f, TimeLeft(gPhysicsTime)));
    }
    return r;
}

inline int CrushMaster::IsDone(void) const { return finishTime > 0.0f; }

inline int CrushMaster::GetOverlayFlags(int p) { return 8; }

// Helper name unproven: a free spot near p, dropped onto the ground. The spot is copied out of the call's
// temporary (the target keeps the returned pair above both locals and block-copies it).
static inline void SpotDst(ValVec3* dst, const ValVec3* position) {
    V2 c;
    c.x = position->x;
    c.y = position->z;
    V2 clear_pos = (const V2&)FindClearCrushSpot(&c, 99, 15.0f, 5.0f);
    dst->x = clear_pos.x;
    dst->y = 0.0f;
    dst->z = clear_pos.y;
    dst->y = GetHeightfieldHeight(0, clear_pos.x, clear_pos.y);
}

static inline void NormV2(V2* d) {
    f32 len = sqrt(d->x * d->x + d->y * d->y);
    len = 0.01f > len ? 0.01f : len;
    d->x *= 1.0f / len;
    d->y *= 1.0f / len;
}



inline void CrushMaster::RespawnCarNearPlace(int car, int b) {
    f32 t;
    int jump;
    RaceCarRec* rec;
    ValVec3* pos;
    if (cars[car].active) {
        CarPlace placement;
        ValVec3 dst;
        ValVec3 v;
        V2 at;
        V2 to;
        V2 d;
        V2 fwd;
        rec = GetRaceCarRec(car);
        RestoreCarDamage(rec);
        placement.hint = -1;
        ResetGroundHint(&placement.hint);
        placement.unk3C = 0;
        pos = &rec->mtx.pos;
        placement.place = *(ValMatrix*)&rec->mtx;
        placement.vel.x = 0.0f;
        placement.vel.y = 0.0f;
        placement.vel.z = 0.0f;
        at.x = rec->mtx.pos.x;
        at.y = rec->mtx.pos.z;
        if (IsOverWater(*pos) || !IsCrushPositionClear(at)) {
            {
                SpotDst(&dst, pos);
            }
            jump = 0;
            if (IsOverWater(*pos) && !IsInCrushForbiddenZone(&at)) {
                jump = 1;
            }
            if (jump) {
                t = 4.0f;
                v.x = dst.x - pos->x;
                v.y = dst.y - pos->y;
                v.z = dst.z - pos->z;
                TScale(&v, &v, 1.0f / t);
                v.y += 9.81f * t;
                placement.place.origin.x = rec->mtx.pos.x;
                placement.place.origin.y = rec->mtx.pos.y;
                placement.place.origin.z = rec->mtx.pos.z;
                placement.place.basis.y.x = 0.0f;
                placement.place.basis.y.y = 1.0f;
                placement.place.basis.y.z = 0.0f;
                placement.place.basis.z.x = v.x;
                placement.place.basis.z.y = 0.0f;
                placement.place.basis.z.z = v.z;
                PSVECNormalize(&placement.place.basis.z, &placement.place.basis.z);
                placement.place.basis.x.Set(placement.place.basis.z.z, 0.0f, -placement.place.basis.z.x);
                placement.vel = v;
            } else {
                to.x = dst.x;
                to.y = dst.z;
                d.x = dst.x - at.x;
                d.y = dst.z - at.y;
                NormV2(&d);
                PlaceCarOnGround(&placement, &to, &d);
                placement.place.origin.y += 3.0f;
                TScale(&placement.vel, &placement.place.basis.z, Mph(20.0f));
            }
        } else if (rec->mtx.rot.y.y < 0.2f) {
            fwd.x = rec->mtx.rot.z.x;
            fwd.y = rec->mtx.rot.z.z;
            NormV2(&fwd);
            PlaceCarOnGround(&placement, &at, &fwd);
        }
        rec->SetState((const BodyState*)&placement);  // slot 0x54
    }
}

inline void CrushMaster::FillResults(ZoneResults* r) {
    ZoneResults::Entry* entry;
    int i;
    r->nCars = nCars;
    r->nHumans = 1;
    r->done = IsDone();
    r->bC = 0;
    for (i = 0, entry = r->entries; i < r->nCars; entry++, i++) {
        entry->b10 = IsPlayerCar(i) == 0;
        entry->place = i;
        entry->score = cars[i].Score();
    }
}

inline void CrushMaster::DrawEffects(void) {
    if (GetTimeToGreenFlag() < 0.0f && !IsLoadingActive()) {
        int n = GetHumanPlayerCount();
        int i;
        for (i = 0; i < n; i++) {
            if (i != GetViewCar(-1) && IsCarActive(i)) {
                DrawCarArrowMarker(i);
            }
        }
    }
}

inline int CrushMaster::GetStartPosition(Respawn* out, int idx, int c) {
    if (idx < spawns.count) {
        V2* p = &spawns.data[idx];
        V2 d;
        f32 k = -1.0f;
        d.x = p->x * k;
        d.y = p->y * k;
        NormV2(&d);
        PlaceCarOnGround(out, p, &d);
        out->mode = 2;
        out->unk48 = 0;
        out->unk4C = 0;
        return 1;
    }
    return 0;
}

#include "game/ease.h"

extern "C" {
static inline void UpdateTextElementFormat(ILayout* layout, const char* from, const char* to, f32 t, const char* fmt, ...);
}

// Helper name unproven: the kill icon column (its locals colour as an inlined body).
inline void CrushMaster::DrawKills(int car) const {
    const CrushCar* cc;
    int n;
    Box* icon;
    Box* hit;
    TextElem* col;
    int i;
    cc = &cars[car];
    n = nCars - 1;
    icon = (Box*)layout.p->FindBox("ring_set_icon");
    hit = (Box*)layout.p->FindBox("ring_set_hit");
    if (!hit) {
        hit = icon;
    }
    col = layout.p->Find("score_column");
    for (i = 0; i < n; i++) {
        int pts;
        Box b = *icon;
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
        pts = killed ? gCrushTuningValues.pointsPerKill * (cc->awesome_kill[i] + 1) : 0;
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

inline void CrushMaster::DrawOverlay(int view) const {
    int car = GetViewCar(view);
    int radar = 1;
    if (!gCrushTuningValues.alwaysRadar && !IsTurboButtonPressed(view)) {
        radar = 0;
    }
    if (layout.p) {
        char buf[0x20];
        if (radar && IsCarActive(car)) {
            f32 range = 140.0f;
            DrawRadar(layout.p, radarTex, car, range);
        }
        DrawKills(car);
        {
            if (gCrushTuningValues.timeInSeconds) {
                f32 left = endTime - GetWorldTime();
                left = 0.0f > left ? 0.0f : left;
                SafeSprintf(buf, 0x20, "%.0f", left);
            } else {
                f32 left = endTime - GetWorldTime();
                left = 0.0f > left ? 0.0f : left;
                FormatRaceTime(buf, 0x20, left);
            }
            if (AliveAI() > 0) {
                PrintLayoutText(layout.p, "timer", "%s", buf);
                DrawLayoutArtByName(layout.p, "stop_watch_art", "stop_watch_artset", 0);
            }
        }
        if (lame_kill_message_timer.Running()) {
            UpdateTextElementFormat(layout.p, "lame_kill_msg_0", "lame_kill_msg", Ease(lame_kill_message_timer.Progress()), 0);
        }
        if (kill_message_timer.Running()) {
            UpdateTextElementFormat(layout.p, "kill_msg_0", "kill_msg", Ease(kill_message_timer.Progress()), 0);
        }
        if (awesome_kill_message_timer.Running()) {
            UpdateTextElementFormat(layout.p, "awesome_kill_msg_0", "awesome_kill_msg", Ease(awesome_kill_message_timer.Progress()), 0);
        }
        if (win_message_timer.Running()) {
            UpdateTextElementFormat(layout.p, "player_wins_msg_0", "player_wins_msg", Ease(win_message_timer.Progress()), 0);
        }
    }
    DrawScoreOverlays(GetViewCar(view), gCrushTuningValues.pointsPerKill * (cars[car].awesome_kills + cars[car].kill_count));
}

static inline void UpdateTextElementFormat(ILayout* layout, const char* from, const char* to, f32 t, const char* fmt, ...) {
    TextElem* text_elem = layout->Find(from);
    TextElem* to_elem = layout->Find(to);
    TextElem draw_elem;
    if (text_elem) {
        InterpolateTextElement(&draw_elem, text_elem, to_elem, t);
    } else {
        draw_elem = *to_elem;
    }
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

inline void CrushMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

inline f32 CrushMaster::GetIntroTime(void) { return 7.75f; }

inline int CrushMaster::HasClosure(void) { return 1; }

inline int CrushMaster::DrawClosure(int view) const {
    GetViewCar(view);
    if (kill_message_timer.Running()) {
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

inline int CrushMaster::CanContinue(void) const { return results.state == 2; }

inline int CrushMaster::HandleKey(int p, int key) {
    int r = 0;
    if (CanContinue() && key == 'X') {
        if (results.state == 2) {
            results.continue_pressed = 1;
        }
        r = 1;
    } else if (results.Active()) {
        results.SkipTimeBonus();
        r = 1;
    }
    return r;
}


inline int CrushMaster::DrawIntro(int view) {
    f32 t = GetRaceProgress()->time;
    f32 end0 = 6.75f;
    f32 in0 = end0 - 0.8f;
    f32 full0 = in0 - 0.3f;
    f32 end1 = full0 - 0.15f;
    f32 in1 = end1 - 0.8f;
    f32 full1 = in1 - 0.3f;
    TextElem* text_elem = layout.p->Find("intro_head_0");
    TextElem* heading = layout.p->Find("intro_head_1");
    if (t < full1) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
        if (t < end0) {
            f32 k = LerpRange(in0, full0, 0.0f, 1.0f, t);
            TextElem* body = layout.p->Find("star_body_0");
            TextElem* denom = layout.p->Find("star_body_1");
            DrawScoreOverlays(GetViewCar(view), 0);
            if (text_elem && heading && body && denom) {
                char buf[0x14];
                DrawBlendedTextElement(text_elem, heading, GetLocalizedString("PreRaceOverlay:STARS_NEEDED"), Ease(k));
                FormatIntegerBuffer(buf, sizeof(buf), GetGradeScoreThreshold(GetPassingGrade()));
                {
                    TextElem e = *body;
                    e.pos.x -= 0.5f * GetTextElemWidth(&e, buf);
                    DrawBlendedTextElement(&e, denom, buf, Ease(k));
                }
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
            if (text_elem && heading && body && timer) {
                char buf[0x14];
                DrawBlendedTextElement(text_elem, heading, GetLocalizedString("PreRaceOverlay:TIME_LIMIT"), Ease(k));
                {
                    f32 left = endTime - GetWorldTime();
                    left = 0.0f > left ? 0.0f : left;
                    FormatRaceTime(buf, sizeof(buf), left);
                }
                {
                    TextElem e = *body;
                    e.pos.x += 0.5f * GetTextElemWidth(&e, buf);
                    DrawBlendedTextElement(&e, timer, buf, Ease(k));
                }
            }
        }
    }
    return 1;
}

struct RVec3;
extern "C" {
DeityBlob* GetDeityCarByIndex(int car);
s32 GetCarStartSlot(int car);
void BreakOffDetachedParts(RaceCarRec* car);
}




static inline void PickTarget(CrushTarget* t, int car, f32 base, f32 max_angle, f32 min_angle) {
    f32 dur = 10.0f;
    f32 speed = base;
    f32 dist = 220.0f;
    V2 tgt;
    int tries = 19;
    do {
        RaceCarRec* rec = GetRaceCarRec(car);
        V2 pos;
        V2 dir;
        pos.x = rec->mtx.pos.x;
        pos.y = rec->mtx.pos.z;
        dir.x = rec->mtx.rot.z.x;
        dir.y = rec->mtx.rot.z.z;
        {
            f32 len = sqrt(dir.x * dir.x + dir.y * dir.y);
            if (!(FAbs(len) <= __float_epsilon[0])) {
                f32 k = dist / len;
                dir.x *= k;
                dir.y *= k;
            }
        }
        Rotate(&dir, GetRandomFloatInRange(3, DegToRad(min_angle), DegToRad(max_angle)));
        tgt.x = rec->mtx.pos.x;
        tgt.y = rec->mtx.pos.z;
        tgt.x += dir.x;
        tgt.y += dir.y;
        if (IsCrushPathClear(&pos, &tgt)) {
            break;
        }
        min_angle -= 10.0f;
        max_angle += 10.0f;
        dur = 0.7f * dur;
        dur = MAX(dur, 2.0f);
        speed = 0.7f * speed;
        speed = MAX(speed, Mph(40.0f));
        dist = 0.9f * dist;
        dist = MAX(dist, 40.0f);
    } while (tries-- > 0);
    t->x = tgt.x;
    t->y = tgt.y;
    t->speed = speed;
    t->until = dur + gPhysicsTime;
}

inline int CrushSubTaskMgr::GetDriveTarget(V2* pos, f32* speed, int car, int d, u32* flags) {
    CrushTarget* t = &targets[car];
    *flags = 0x21F;
    pos->x = t->x;
    pos->y = t->y;
    *speed = t->speed;
    return 1;
}

inline int CrushSubTaskMgr::vf10(V2* pos, f32* speed, int car, int d, u32* flags) {
    RaceCarRec* rec = GetRaceCarRec(car);
    ValVec3 p;
    TAddS(&p, &rec->mtx.pos, &rec->mtx.rot.z, 50.0f);
    pos->x = p.x;
    pos->y = p.z;
    *flags = 0x21F;
    *speed = Mph(22.0f);
    return 1;
}

// Helper name unproven: picks the left or right angle range for this car.
static inline void PickSide(CrushTarget* t, int i) {
    f32 a0;
    f32 a1;
    if (GetCarStartSlot(i) & 1) {
        a0 = -20.0f;
        a1 = 0.0f;
    } else {
        a0 = 0.0f;
        a1 = 20.0f;
    }
    PickTarget(t, i, CalculateSpeedInterpolation(gPhysicsTime), a1, a0);
}

inline void CrushSubTaskMgr::Reset(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        PickSide(&targets[i], i);
        targets[i].b0 = 0;
        targets[i].f10 = -1;
    }
}

// Helper name unproven: arrival radius squared.
static inline f32 RadSq(void) {
    f32 r = 75.0f;
    return r * r;
}

static inline void Retarget(CrushTarget* t, int i) {
    V2 here;
    RaceCarRec* rec = GetRaceCarRec(i);
    here.x = rec->mtx.pos.x;
    here.y = rec->mtx.pos.z;
    if (IsCrushPositionClear(here)) {
        f32 now = gPhysicsTime;
        PickTarget(t, i, CalculateSpeedInterpolation(now), 20.0f, -20.0f);
    } else {
        V2 p = FindClearCrushSpot(&here, 10, 5.0f, 5.0f);
        t->x = p.x;
        t->y = p.y;
        t->speed = Mph(40.0f);
        t->until = 5.0f + gPhysicsTime;
    }
}

inline void CrushSubTaskMgr::Update(void) {
    int i;
    for (i = 0; i < nCars; i++) {
        CrushTarget* t = &targets[i];
        if (master->IsCarActive(i)) {
            RaceCarRec* rec = GetRaceCarRec(i);
            V2 pos;
            pos.x = rec->mtx.pos.x;
            pos.y = rec->mtx.pos.z;
            V2C d(pos.x - t->x, pos.y - t->y);
            if (d.x * d.x + d.y * d.y < RadSq() || gPhysicsTime > t->until) {
                Retarget(t, i);
            }
        }
    }
}

inline int CrushSubTaskMgr::vf14(void) { return 0; }

inline int CrushSubTaskMgr::vf1C(void) { return 0; }

// An awesome kill throws the victim ahead of the killer.
// Inline boundary supported by MWCC stack allocation: tgt/imp/at use 8/20/32;
// a plain paste uses 32/20/8 (12 words), as in the independent three-vector control.
// Original helper structure and name unconfirmed.
static inline void Punt(int attacker, int victim) {
    ValVec3 tgt;
    RVec3 imp;
    RaceCarRec* race_car;
    RaceCarRec* victim_car;
    f32 len;
    race_car = GetRaceCarRec(attacker);
    f32 xv = race_car->mtx.rot.z.x;
    f32 ahead = 50.0f;
    tgt.x = race_car->mtx.pos.x + xv * ahead;
    tgt.y = race_car->mtx.pos.y + race_car->mtx.rot.z.y * ahead;
    tgt.z = race_car->mtx.pos.z + race_car->mtx.rot.z.z * ahead;
    victim_car = GetRaceCarRec(victim);
    imp.x = tgt.x - victim_car->mtx.pos.x;
    imp.y = tgt.y - victim_car->mtx.pos.y;
    imp.z = tgt.z - victim_car->mtx.pos.z;
    len = PSVECMag(&imp);
    len = 0.01f > len ? 0.01f : len;
    {
        f32 inv = 1.0f / len;
        imp.x *= inv;
        imp.y *= inv;
        imp.z *= inv;
    }
    {
        f32 curFD4 = victim_car->mass;
        f32 kk = 40.0f * curFD4 / 0.0166833512f;
        imp.x *= kk;
        imp.y *= kk;
        imp.z *= kk;
    }
    f32 fD4v = victim_car->mass;
    imp.y = Mph(40.0f) * fD4v / 0.0166833512f;
    RVec3 at = victim_car->mtx.pos;
    at.y += 0.5f;
    ((RigidBody*)victim_car)->AddForceAt(imp, at);
    BreakOffDetachedParts(victim_car);
}

inline void CrushSubTaskMgr::vf18(int a, int b) {
    if (master->IsCarActive(a) && master->IsCarActive(b)) {
        CrushMaster* m;
        int victim = -1;
        if (IsPlayerCar(a)) {
            victim = b;
        } else if (IsPlayerCar(b)) {
            victim = a;
        }
        if (victim != -1) {
            int grade;
            if (a == victim) {
                a = b;
            }
            grade = CalculateKillRating(a, victim);
            m = master;
            m->kill_message_timer.Clear();
            m->awesome_kill_message_timer.Clear();
            if (grade >= 1) {
                f32 now;
                m->lame_kill_message_timer.Clear();
                GetDeityCarByIndex(victim)->Impair(a);
                DetachAllWheels(victim);
                now = gPhysicsTime;
                m->cars[victim].active = 0;
                m->cars[victim].deactivation_time = now;
                m->kill_message_timer.Start();
                m->cars[a].awesome_kill[m->cars[a].kill_count++] = grade == 2;
                if (grade == 2) {
                    m->cars[a].awesome_kills++;
                }
                if (m->AliveAI() == 0) {
                    f32 left = m->endTime - now;
                    left = 0.0f > left ? 0.0f : left;
                    f32 v = 0.5f + left;
                    m->cars[a].bonus = Round(v);
                }
                if (grade == 2) {
                    m->awesome_kill_message_timer.Start();
                    Punt(a, victim);
                }
            } else if (!m->lame_kill_message_timer.Running()) {
                m->lame_kill_message_timer.Start();
            }
        }
    }
}

