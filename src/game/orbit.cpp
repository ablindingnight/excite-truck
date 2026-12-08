// Orbit (0x801659D0-0x80167834): the computer trucks' rubber band around the player. orbit.val (the
// "orbit_table" tuning subtable) lists "role"s, target distances to the player that cycle smoothly between
// min_lon and max_lon, and a "config" block. Each computer truck takes a free role and steers its speed
// factor (and its lane: ideal line or the crazy line) toward that distance; far ahead or behind it gets
// the park / suicide / infinite turbo / tree / low gravity flags. Near the finish the distances freeze,
// and when the player cannot finish in time the "turtle" mode turns it all off. Names are guesses apart
// from the strings.
#include "game/common.h"
#include "game/racesetup.h"
#include "game/carbody.h"
#include "game/pathset.h"
#include "game/idealline.h"
#include "game/arrayref.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/mathutil.h"
#include "game/ease.h"

extern "C" {
int strcmp(const char* a, const char* b);
char* strchr(const char* s, int c);
double atof(const char* s);
double fmod(double x, double y);
void* memset(void* dst, int c, u32 n);
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
f32 GetDifficultyFloat(const char* name);          // tuning value
const char* GetDifficultyTuningString(const char* name);  // tuning string
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
f32 GetCenterLineLength(void);                      // center line length
s32 GetEventLaps(const void* race);                // laps
}  // extern "C"
f32 Max(float, float);
extern "C" {
}  // extern "C"
f32 Remap(float, float, float, float, float);
extern "C" {
}  // extern "C"
f32 Clamp(float, float, float);
extern "C" {
int GetPlayerCarIndex(int view);
int IsCarRacing(int id);
void DeleteBoundSet(void* b);
int IsPointInBoundSet(void* b, f32 x, f32 z);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

#define CLAMP01(x) ((x) = MIN(1.0f, (x)), (x) = MAX((x), 0.0f))

extern f32 __float_epsilon[];  // FLT_EPSILON (MSL)
extern f32 gPhysicsTime;    // race time


struct CarProgress {
    u8 pad0[0x4];
    s32 lap;  // offset 0x4
    u8 pad8[0x10 - 0x8];
    s32 laps;  // offset 0x10
    u8 pad14[0x24 - 0x14];
    s32 done;  // offset 0x24
};

struct CarEngine {
    u8 pad0[0x20];
    f32 topSpeed;  // offset 0x20
    f32 throttle;  // offset 0x24
};

struct CarPhysics {
    u8 pad0[0x4];
    CarEngine* engine;  // offset 0x4
};

class OrbitCar {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual CarProgress* Progress(void);  // 0x10
    virtual void vf14(void);
    virtual IdealFollower* TrackPos(void);  // 0x18 (DeityCar::Ideal)
    virtual CarPhysics* Physics(void);    // 0x1C
};

struct RaceExtra {
    u8 pad0[0x4];
    s32 type;  // offset 0x4
};

extern "C" {
OrbitCar* GetDeityCarByIndex(int id);

CarBody* GetRaceCarRec(int id);
}

template <class T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    T storage[N];
};

template <class T>
struct DynArray {
    DynArray(int n) : a(new ("dsa_buf") T[n], n) { alloc = a.data; }
    ~DynArray(void) { delete[] alloc; }
    T* Add(void) { return &a.data[a.count++]; }
    T* At(int i) { return &a.data[i]; }
    int Count(void) const { return a.count; }
    ArrayRef<T> a;  // offset 0x0
    T* alloc;       // offset 0xC
};

// A value moving linearly from -> to over [t0, t1].
struct Ramp {
    f32 from;  // offset 0x0
    f32 to;    // offset 0x4
    f32 t0;    // offset 0x8
    f32 t1;    // offset 0xC
    Ramp(f32 r) {
        rate = r;
        from = to = 0.0f;
        t0 = t1 = 0.0f;
    }
    f32 rate;  // offset 0x10
};

// A value cycling smoothly between min and max (a full cycle is 4 * half).
struct Osc {
    f32 min;    // offset 0x0
    f32 max;    // offset 0x4
    f32 half;   // offset 0x8
    f32 start;  // offset 0xC
    f32 Period(void) const { return 2.0f * half; }
};

struct Role : Osc {
    s32 owner;  // offset 0x10
};

struct OrbitConfig {
    f32 minLon;         // offset 0x0
    f32 maxLon;         // offset 0x4
    f32 minSf;          // offset 0x8
    f32 maxSf;          // offset 0xC
    f32 setFreq;        // offset 0x10
    f32 setSpeed;       // offset 0x14
    f32 minCloseLon;    // offset 0x18
    f32 maxCloseLon;    // offset 0x1C
    f32 minCloseSf;     // offset 0x20
    f32 maxCloseSf;     // offset 0x24
    f32 switchLon;      // offset 0x28
    f32 crazyLon;       // offset 0x2C
    f32 suicideLon;     // offset 0x30
    f32 parkLon;        // offset 0x34
    f32 infTurboLon;    // offset 0x38
    f32 crazyWid;       // offset 0x3C
    f32 treeLon;        // offset 0x40
    f32 lowGravLon;     // offset 0x44
    f32 freezeLon;      // offset 0x48
    u8 holdCycle;       // offset 0x4C
    u8 trackSpeed;      // offset 0x4D
    u8 turboTap;        // offset 0x4E
    f32 throttle;       // offset 0x50
    f32 speedAdjust;    // offset 0x54
    f32 distAdjust;     // offset 0x58
    f32 turtleTime;     // offset 0x5C
    f32 turtleSpeed;    // offset 0x60
    f32 boostLon;       // offset 0x64
    f32 rjLon;          // offset 0x68
};

struct OrbitCarState;

ModuleTag lbl_8055E310;
f32 gOrbitTime;  // time
f32 gOrbitSpeedFactor;  // player speed factor
f32 gOrbitPlayerTotalLon;  // player total lon
f32 lbl_8055E324;  // race length
u8 lbl_8055E328;   // debug prints
bool lbl_8055E329;
u8 lbl_8055E32A;   // enabled
u8 lbl_8055E32B;   // turtle
DynArray<OrbitCarState>* gOrbitCarStates;

OrbitConfig gOrbitConfigParams;
FixedArr<Role, 8> lbl_8042FEB0;

struct OrbitCarState {
    OrbitCarState(void);
    void Reset(void) {
        sf.from = sf.to = 1.0f;
        sf.t0 = sf.t1 = 0.0f;
        setTime = gOrbitTime + GetRandomFloatInRange(3, 5.0f, 10.0f);
        laneTime = 0.0f;
        factor = 1.0f;
        dist = 0.0f;
        lane.from = lane.to = 0.0f;
        lane.t0 = lane.t1 = 0.0f;
        wander.start = gOrbitTime - GetRandomFloatInRange(3, 0.0f, 2.0f * wander.half);
        role = 0;
        suicide = 0;
        infTurbo = 0;
        park = 0;
        close = 0;
        tree = 0;
        lowGrav = 0;
        frozen = 0;
        frozenDist = 0.0f;
        memset(x64, 0, 0x24);
    }
    void Set(int i, bool h) {
        id = i;
        human = h;
    }
    s32 id;          // offset 0x0
    bool human;      // offset 0x4
    u8 close;        // offset 0x5
    Ramp sf;         // offset 0x8
    f32 setTime;     // offset 0x1C
    f32 laneTime;    // offset 0x20
    f32 factor;      // offset 0x24
    f32 dist;        // offset 0x28
    u8 frozen;       // offset 0x2C
    f32 frozenDist;  // offset 0x30
    Ramp lane;       // offset 0x34
    Osc wander;      // offset 0x48
    Role* role;      // offset 0x58
    u8 suicide;      // offset 0x5C
    u8 park;         // offset 0x5D
    u8 infTurbo;     // offset 0x5E
    u8 tree;         // offset 0x5F
    u8 lowGrav;      // offset 0x60
    f32 x64[4];      // offset 0x64
    f32 boost;       // offset 0x74
    f32 x78[4];      // offset 0x78
};


#define NearEq(a, b) ((f32)__fabs((a) - (b)) <= __float_epsilon[0])

static inline f32 InvLerpClamped(f32 a, f32 b, f32 x) {
    f32 t = (x - a) / (b - a);
    CLAMP01(t);
    return t;
}

static inline f32 RampValue(const Ramp* r) {
    f32 t1 = r->t1;
    f32 t0 = r->t0;
    if (NearEq(t0, t1)) {
        return r->from;
    } else {
        f32 u = (gOrbitTime - t0) / (t1 - t0);
        f32 to = r->to;
        f32 from = r->from;
        CLAMP01(u);
        return from + u * (to - from);
    }
}


static inline f32 OscValue(const Osc* o) {
    const f32 period = o->Period();
    const f32 elapsed = gOrbitTime - o->start;
    f32 t = fmod(elapsed, period);
    if (t > o->half) {
        t = 2.0f * o->half - t;
    }
    t /= o->half;
    f32 factor = Ease(t);
    return Lerp(o->min, o->max, factor);
}

extern "C" {

f32 GetOrbitRaceLength(const void* race) {
    f32 len = GetCenterLineLength();
    return len * GetEventLaps(race);
}

/* Helper name unproven: reads the role entries of the orbit table. */
static inline void ReadRoles(ValueNode* table) {
    int i;
    ValueNode* n;
    for (i = 0; (n = table->GetChildAt(i)) != 0; i++) {
        if (strcmp(n->GetName(), "role") == 0) {
            Role* r = &lbl_8042FEB0.data[lbl_8042FEB0.count++];
            f32 cycle = n->GetFloat("cycle_t");
            f32 max = n->GetFloat("max_lon");
            r->min = n->GetFloat("min_lon");
            r->max = max;
            r->half = cycle / 2.0f;
            r->owner = -1;
            r->start = gOrbitTime - GetRandomFloatInRange(3, 0.0f, 2.0f * r->half);
        }
    }
}

void LoadOrbitRoles(ValueNode* table) {
    lbl_8042FEB0.count = 0;
    ReadRoles(table);
}

void LoadOrbitConfigParams(ValueNode* table) {
    const char* s;
    f32 v;
    ValueNode* sf;
    ValueNode* c = table->FindChild("config");
    gOrbitConfigParams.switchLon = c->GetFloat("switchline_lon");
    gOrbitConfigParams.crazyLon = c->GetFloat("crazyline_lon");
    gOrbitConfigParams.crazyWid = c->GetFloat("crazyline_wid", 20.0f);
    gOrbitConfigParams.parkLon = c->GetFloat("park_lon");
    gOrbitConfigParams.infTurboLon = c->GetFloat("infinite_turbo_lon", -100.0f);
    gOrbitConfigParams.suicideLon = c->GetFloat("suicide_lon", gOrbitConfigParams.crazyLon);
    gOrbitConfigParams.lowGravLon = c->GetFloat("low_gravity_lon", -1000.0f);
    gOrbitConfigParams.treeLon = c->GetFloat("tree_destroy_lon", -1000.0f);
    gOrbitConfigParams.freezeLon = c->GetFloat("freeze_orbit_lon");
    gOrbitConfigParams.boostLon = c->GetFloat("speedboost_plon", -250.0f);
    gOrbitConfigParams.rjLon = c->GetFloat("rj_plon", -250.0f);
    gOrbitConfigParams.throttle = c->GetFloat("turbo_enabled_throttle", 0.99f);
    s = c->GetValue("freeze_orbit_lon");
    if (strchr(s, 'L')) {
        f32 len = GetCenterLineLength();
        f32 a = atof(s);
        v = a * len;
    } else {
        v = atof(s);
    }
    gOrbitConfigParams.freezeLon = lbl_8055E324 - v;
    gOrbitConfigParams.holdCycle = c->GetBool("hold_cycle_when_deviant", 1);
    gOrbitConfigParams.trackSpeed = c->GetBool("track_player_speed", 1);
    gOrbitConfigParams.turboTap = c->GetBool("turbo_tap_enabled", 0);
    sf = c->FindChild("speedfactor");
    gOrbitConfigParams.minLon = sf->GetFloat("min_lon");
    gOrbitConfigParams.minSf = sf->GetFloat("min_sf");
    gOrbitConfigParams.maxLon = sf->GetFloat("max_lon");
    gOrbitConfigParams.maxSf = sf->GetFloat("max_sf");
    gOrbitConfigParams.setFreq = sf->GetFloat("set_freq");
    gOrbitConfigParams.setSpeed = sf->GetFloat("set_speed");
    gOrbitConfigParams.minCloseLon = sf->GetFloat("min_close_lon", -100.0f);
    gOrbitConfigParams.maxCloseLon = sf->GetFloat("max_close_lon", 300.0f);
    gOrbitConfigParams.minCloseSf = sf->GetFloat("min_close_sf", 0.85f);
    gOrbitConfigParams.maxCloseSf = sf->GetFloat("max_close_sf", 1.25f);
    gOrbitConfigParams.speedAdjust = GetDifficultyFloat("orbit_speed_adjust");
    gOrbitConfigParams.distAdjust = GetDifficultyFloat("orbit_player_dist_adjust");
    gOrbitConfigParams.turtleTime = c->GetFloat("turtle_enable_time", 45.0f);
    gOrbitConfigParams.turtleSpeed = c->GetFloat("turtle_player_speed_mph", 200.0f);
    gOrbitConfigParams.turtleSpeed *= 0.44444445f;
}

void LoadOrbitTable(void) {
    ValueTable* t = LoadValueTable("orbit.val");
    const char* name = GetDifficultyTuningString("orbit_table");
    DebugPrint("orbit: loading from subtable \"%s\"", name);
    ValueNode* n = t->FindChild(name);
    LoadOrbitRoles(n);
    LoadOrbitConfigParams(n);
    FreeValueTable(t);
}

Role* AcquireOrbitRole(s32 id) {
    Role* r = 0;
    for (int i = 0; i < lbl_8042FEB0.count; i++) {
        if (lbl_8042FEB0.data[i].owner == -1) {
            r = &lbl_8042FEB0.data[i];
            r->owner = id;
            break;
        }
    }
    return r;
}

OrbitCar* fn_80166098(void) { return GetDeityCarByIndex(GetPlayerCarIndex(-1)); }

f32 CalculateLapDistance(void) {
    OrbitCar* p = fn_80166098();
    int lap = p->Progress()->laps - 1;
    f32 len = GetCenterLineLength();
    f32 v = lap * len + p->TrackPos()->travel;
    return MAX(0.0f, v);
}

int AreOrbitDistancesFrozen(void) { return gOrbitPlayerTotalLon > gOrbitConfigParams.freezeLon; }

f32 GetOrbitDistanceToPlayer(OrbitCar* car) {
    OrbitCar* p = fn_80166098();
    f32 plon = p->TrackPos()->travel;
    f32 clon = car->TrackPos()->travel;
    f32 d;
    if (p->Progress()->lap < car->Progress()->lap) {
        if (plon < clon) {
            plon += GetCenterLineLength();
        }
        d = clon - plon;
    } else {
        if (clon < plon) {
            clon += GetCenterLineLength();
        }
        d = clon - plon;
    }
    return d + gOrbitConfigParams.distAdjust;
}

f32 fn_80166274(void) {
    CarPhysics* ph = GetDeityCarByIndex(GetPlayerCarIndex(-1))->Physics();
    CarBody* rec = GetRaceCarRec(GetPlayerCarIndex(-1));
    f32 top = ph->engine->topSpeed;
    f32 speed = rec->f25CC;
    f32 m = 1.0f;
    m = MAX(m, top);
    f32 r = speed / m;
    return MAX(0.7f, r);
}

void LogSpeedFactorDebugInfo(void) {
    static s32 frame;
    if ((lbl_8055E329 = (u8)frame++ == 0xFF) && lbl_8055E328) {
        if (!NearEq(gOrbitSpeedFactor, 1.0f)) {
            DebugPrint("G: g_speed_factor: %.2f, p_total_lon: %.2f (hold at %.2f) (player %.3f)", gOrbitSpeedFactor,
                        gOrbitPlayerTotalLon, gOrbitConfigParams.freezeLon, fn_80166274());
        } else {
            DebugPrint("G: plon %.2f hold @%.2f, pspeed_f: %.3f", gOrbitPlayerTotalLon, gOrbitConfigParams.freezeLon,
                        fn_80166274());
        }
    }
}

void* lbl_8055E330;  // boost bounds

void InitializeOrbitParameters(int n, const CarDef* cars, const RaceExtra* race) {
    lbl_8055E324 = GetOrbitRaceLength(race);
    LoadOrbitTable();
    gOrbitConfigParams.maxSf = GetEvent(fn_801769CC()->event)->node->GetFloat("orbit_max_sf", gOrbitConfigParams.maxSf);
    DebugPrint("orbit: %.2f->%.2f on %.2f->%.2f", gOrbitConfigParams.minSf, gOrbitConfigParams.maxSf, gOrbitConfigParams.maxLon,
                gOrbitConfigParams.minLon);
    gOrbitCarStates = new ("orbit-ci") DynArray<OrbitCarState>(n);
    gOrbitCarStates->a.count = 0;
    for (int i = 0; i < n; i++) {
        gOrbitCarStates->Add()->Set(i, cars[i].type == 'P');
    }
    lbl_8055E32A = race->type != 0x180304;
    lbl_8055E32B = 0;
    lbl_8055E330 = 0;
}

}  // extern "C"

OrbitCarState::OrbitCarState(void) : sf(gOrbitConfigParams.setSpeed), lane(0.4f) {
    f32 cycle = GetRandomFloatInRange(3, 8.0f, 15.0f);
    f32 w = gOrbitConfigParams.crazyWid;
    wander.max = w;
    wander.min = -w;
    wander.half = cycle / 2.0f;
}

extern "C" {

int IsOrbitActive(void) { return lbl_8055E32A && !lbl_8055E32B; }

void FreeOrbit(void) {
    if (lbl_8055E330) {
        DeleteBoundSet(lbl_8055E330);
        lbl_8055E330 = 0;
    }
    delete gOrbitCarStates;
    gOrbitCarStates = 0;
}

/* Helper name unproven: the i-th role. */
static inline Role* RoleAt(int i) {
    return &lbl_8042FEB0.data[i];
}

void ResetOrbit(void) {
    lbl_8055E32B = 0;
    gOrbitTime = 0.0f;
    gOrbitPlayerTotalLon = 0.0f;
    gOrbitSpeedFactor = 0.0f;
    for (int j = 0; j < gOrbitCarStates->Count(); j++) {
        gOrbitCarStates->At(j)->Reset();
    }
    for (int k = 0; k < lbl_8042FEB0.count; k++) {
        Role* r = RoleAt(k);
        r->owner = -1;
        r->start = gOrbitTime - GetRandomFloatInRange(3, 0.0f, 2.0f * r->half);
    }
}

f32 fn_80166DD4(Ramp* r);
void DelayRoleStart(Role* r);
void UpdateRampTarget(Ramp* r, f32 v);
void SetOrbitTimer(f32* t, f32 lo, f32 hi);
int IsOrbitTimePast(f32* t);
f32 fn_80166F90(const Role* r);
void UpdateOrbitRole(OrbitCarState* s, OrbitCar* car);

static inline void UpdateCar(OrbitCarState* s, OrbitCar* car) {
    UpdateOrbitRole(s, car);
    if (s->role) {
        f32 d = s->dist = GetOrbitDistanceToPlayer(car);
        f32 target = fn_80166F90(s->role);
        f32 diff;
        int hold;
        bool crazy;
        if (s->frozen) {
            target = s->frozenDist;
        }
        diff = d - target;
        if (IsOrbitTimePast(&s->setTime)) {
            f32 f;
            SetOrbitTimer(&s->setTime, Max(0.0f, gOrbitConfigParams.setFreq - 0.5f),
                        gOrbitConfigParams.setFreq + 0.5f);
            f = Remap(gOrbitConfigParams.minLon, gOrbitConfigParams.maxLon, gOrbitConfigParams.maxSf, gOrbitConfigParams.minSf,
                            diff);
            if (s->close = d > gOrbitConfigParams.minCloseLon && d < gOrbitConfigParams.maxCloseLon) {
                f = Clamp(f, gOrbitConfigParams.minCloseSf, gOrbitConfigParams.maxCloseSf);
            }
            UpdateRampTarget(&s->sf, gOrbitConfigParams.speedAdjust + f * gOrbitSpeedFactor);
        }
        hold = 0;
        if (gOrbitConfigParams.holdCycle && (diff < gOrbitConfigParams.minLon || diff > gOrbitConfigParams.maxLon)) {
            hold = 1;
        }
        if (hold) {
            DelayRoleStart(s->role);
        }
        crazy = diff > gOrbitConfigParams.crazyLon;
        if (diff > gOrbitConfigParams.switchLon && IsOrbitTimePast(&s->laneTime)) {
            if (crazy) {
                GetRacingLines()->Switch(s->id, 1);
            } else {
                GetRacingLines()->Switch(s->id, 0);
            }
            SetOrbitTimer(&s->laneTime, 7.0f, 15.0f);
        }
        if (crazy) {
            UpdateRampTarget(&s->lane, 1.0f);
        } else {
            UpdateRampTarget(&s->lane, 0.0f);
        }
        s->factor = fn_80166DD4(&s->sf);
        s->park = diff > gOrbitConfigParams.parkLon;
        s->suicide = diff > gOrbitConfigParams.suicideLon;
        s->infTurbo = diff < gOrbitConfigParams.infTurboLon;
        s->tree = diff < gOrbitConfigParams.treeLon;
        s->lowGrav = diff < gOrbitConfigParams.lowGravLon;
    } else {
        s->suicide = 0;
        s->infTurbo = 0;
        s->park = 0;
        s->tree = 0;
        s->lowGrav = 0;
        s->factor = 1.0f;
        memset(s->x64, 0, 0x24);
    }
}

void UpdateOrbitPositions(void) {
    if (IsOrbitActive()) {
        int frozen = AreOrbitDistancesFrozen();
        gOrbitTime = gPhysicsTime;
        gOrbitSpeedFactor = 1.0f;
        if (gOrbitConfigParams.trackSpeed) {
            gOrbitSpeedFactor *= fn_80166274();
        }
        gOrbitPlayerTotalLon = CalculateLapDistance();
        if (AreOrbitDistancesFrozen() && !frozen) {
            if (lbl_8055E328) {
                DebugPrint("orbit: positions are frozen.");
            }
            for (int i = 0; i < gOrbitCarStates->Count(); i++) {
                OrbitCarState* s = gOrbitCarStates->At(i);
                f32 d = GetOrbitDistanceToPlayer(GetDeityCarByIndex(s->id));
                s->frozen = 1;
                s->frozenDist = d;
            }
        }
        LogSpeedFactorDebugInfo();
        for (int i = 0; i < gOrbitCarStates->Count(); i++) {
            OrbitCarState* s = gOrbitCarStates->At(i);
            UpdateCar(s, GetDeityCarByIndex(s->id));
        }
    }
}

f32 fn_80166DD4(Ramp* r) { return RampValue(r); }

void DelayRoleStart(Role* r) { r->start += 0.016683351f; }

void UpdateRampTarget(Ramp* r, f32 v) {
    if (!NearEq(v, r->to)) {
        f32 cur = RampValue(r);
        r->to = v;
        r->from = cur;
        r->t0 = gOrbitTime;
        r->t1 = gOrbitTime + FAbs(r->from - r->to) / r->rate;
    }
}

void SetOrbitTimer(f32* t, f32 lo, f32 hi) { *t = gOrbitTime + GetRandomFloatInRange(3, lo, hi); }

int IsOrbitTimePast(f32* t) { return gOrbitTime > *t; }

f32 fn_80166F90(const Role* r) { return OscValue(r); }

static inline void SetRole(OrbitCarState* s, Role* r) {
    if (s->role) {
        s->role->owner = -1;
    }
    s->role = r;
    s->setTime = gOrbitTime + GetRandomFloatInRange(3, 2.0f, 5.0f);
    s->laneTime = gOrbitTime + GetRandomFloatInRange(3, 8.0f, 15.0f);
}

void UpdateOrbitRole(OrbitCarState* s, OrbitCar* car) {
    if (!s->human) {
        if (!IsCarRacing(GetPlayerCarIndex(-1))) {
            SetRole(s, 0);
        } else if (!s->role && !car->Progress()->done) {
            SetRole(s, AcquireOrbitRole(s->id));
        }
    }
}

int GetOrbitSuicide(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->a.data[i].suicide;
    }
    return 0;
}


f32 GetOrbitSpeedFactor(int i) {
    if (IsOrbitActive()) {
        OrbitCarState* s = gOrbitCarStates->At(i);
        f32 f = s->factor;
        f32 top = f > gOrbitConfigParams.maxSf - 0.01f;
        f32 behind = s->dist < gOrbitConfigParams.boostLon;
        f32 boost = 0.0f;
        if (top && behind) {
            if (lbl_8055E330) {
                CarBody* rec = GetRaceCarRec(i);
                if (lbl_8055E330 && IsPointInBoundSet(lbl_8055E330, rec->mtx.pos.x, rec->mtx.pos.z)) {
                    boost = 0.5f;
                }
            } else {
                f32 t = InvLerpClamped(0.0f, 0.002f, GetDeityCarByIndex(i)->Physics()->engine->throttle);
                boost = Lerp(0.6f, 0.0f, t);
            }
            gOrbitCarStates->a.data[i].boost = boost;
            f += boost;
        } else {
            s->boost = 0.0f;
        }
        return f;
    }
    return 1.0f;
}

f32 GetOrbitSideOffset(int i, f32* wander) {
    if (IsOrbitActive()) {
        OrbitCarState* s = gOrbitCarStates->At(i);
        *wander = OscValue(&s->wander);
        return RampValue(&s->lane);
    }
    *wander = 0.0f;
    return 0.0f;
}

int GetOrbitPark(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->a.data[i].park;
    }
    return 0;
}

int HasOrbitInfTurbo(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->a.data[i].infTurbo;
    }
    return 0;
}

int HasOrbitTree(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->a.data[i].tree;
    }
    return 0;
}

int GetOrbitLowGravity(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->a.data[i].lowGrav;
    }
    return 0;
}

void CheckTurtleEnabled(f32 left) {
    if (!lbl_8055E32B && left < gOrbitConfigParams.turtleTime) {
        f32 need = (lbl_8055E324 - CalculateLapDistance()) / gOrbitConfigParams.turtleSpeed;
        if (need > left) {
            DebugPrint("orbit: TURTLE ENABLED: Player cannot possibly finish");
            DebugPrint("orbit: %.2f remains, Player won't finish before %.2f", left, need);
            lbl_8055E32B = 1;
        }
    }
}

int fn_80167728(int i) { return gOrbitCarStates->a.data[i].dist < gOrbitConfigParams.rjLon; }

int GetOrbitTurboTap(void) { return gOrbitConfigParams.turboTap; }

int IsAboveOrbitThrottle(f32 throttle) { return throttle > gOrbitConfigParams.throttle; }

}  // extern "C"
