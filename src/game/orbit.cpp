// Computer trucks adjust speed to keep a changing gap from player 1. Crush Challenge turns this off.
// 1. Difficulty selects a table in orbit.val, which lists roles: target gaps that swing between two distances.
//    While player 1 is racing, each racing computer truck without a role takes a free one. Versus players
//    and the Tutorial truck never get one, even when the AI drives.
// 2. Measure a truck's gap along the track, using place at the lap boundary, and add the difficulty offset.
//    Ease its speed toward a value based on the error. A truck near top catch-up speed and far behind
//    player 1 can get an extra boost.
// 3. Too far ahead of target, a truck can change how it avoids obstacles and eventually weave. Far behind
//    target, its body stops hitting other trucks and objects. Even near target, trucks with roles normally
//    clear engine heat when turbo is allowed and skip extra gravity in the air.
// 4. While updates run, targets lock to current gaps when player 1 has less than 640 metres left. Gaps are
//    measured until player 1 stops racing and roles are released. With a player unfinished and under 45 seconds
//    on the running clock, if player 1 cannot finish at 200 mph, updates, speed changes and step 3's effects stop
//    until reset. A truck last measured far behind still gets a push over 100 mph if off pace and nearly straight.
// Unused: parking and forced line changes both require a lead over target above 99999.
// Talks to: aidriver, aicar, phystask, betarace, difficulty, ilresmgr.
#include "game/orbit.h"
#include "game/amaster.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/bound.h"
#include "game/physics.h"
#include <stdlib.h>
#include <string.h>
#include "game/common.h"
#include "game/deity.h"
#include "game/difficulty.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/racesetup.h"
#include "game/carbody.h"
#include "game/pathset.h"
#include "game/idealline.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/mathutil.h"
#include "game/ease.h"
#include <math.h>
#include "game/eventtype.h"
#include "game/cartypes.h"







// A value moving linearly from -> to over [t0, t1].
struct Ramp {
    f32 from;  // offset 0x0
    f32 to;    // offset 0x4
    f32 t0;    // offset 0x8
    f32 t1;    // offset 0xC
    // Stores the change rate and zeros both endpoint values and times so the ramp starts at zero.
    Ramp(f32 change_rate) {
        rate = change_rate;
        from = to = 0.0f;
        t0 = t1 = 0.0f;
    }
    f32 Value() const;
    // Change per second of gOrbitTime; sets how long a ramp takes.
    f32 rate;  // offset 0x10
};

extern f32 gOrbitTime;  // time, defined below

// A value cycling smoothly between min and max (a full cycle is 2 * half, the cycle given to Set).
struct Osc {
    f32 min;    // offset 0x0
    f32 max;    // offset 0x4
    f32 half;   // offset 0x8
    // gOrbitTime at which a cycle began.
    f32 start;  // offset 0xC
    // Doubles the half-cycle for wrapping both the role distance and the lane wander oscillations.
    f32 Period(void) const { return 2.0f * half; }
    // Stores the two limits and half the cycle length. Leaves the start time unchanged.
    void Set(f32 low, f32 high, f32 cycle) {
        min = low;
        max = high;
        half = cycle / 2.0f;
    }
    // Starts somewhere in the cycle, so that the trucks don't all move in step.
    void RandomizeStart(void) { start = gOrbitTime - GetRandomFloatInRange(3, 0.0f, 2.0f * half); }
};

struct Role : Osc {
    // The car id holding this role, -1 when free.
    s32 owner;  // offset 0x10
};

struct OrbitConfig {
    // orbit.val "speedfactor": sf goes max_sf to min_sf as distance - role target goes min_lon to max_lon.
    f32 minLon;         // offset 0x0
    f32 maxLon;         // offset 0x4
    f32 minSf;          // offset 0x8
    // The event's "orbit_max_sf", when present, replaces it.
    f32 maxSf;          // offset 0xC
    // "set_freq": seconds between speed factor updates, give or take 0.5.
    f32 setFreq;        // offset 0x10
    // "set_speed": the speed factor ramp's change per second.
    f32 setSpeed;       // offset 0x14
    // "min_close_lon" to "max_close_lon" from the player: sf is clamped to min_close_sf..max_close_sf.
    f32 minCloseLon;    // offset 0x18
    f32 maxCloseLon;    // offset 0x1C
    f32 minCloseSf;     // offset 0x20
    f32 maxCloseSf;     // offset 0x24
    // "switchline_lon": past this far ahead of target, switch lines every 7-15 s. Ships as 99999: never.
    f32 switchLon;      // offset 0x28
    // "crazyline_lon": past this far ahead of target, weave ("crazy line").
    f32 crazyLon;       // offset 0x2C
    // "suicide_lon" (default crazyline_lon): sets the suicide flag past it.
    f32 suicideLon;     // offset 0x30
    // "park_lon": sets the park flag past it. Ships as 99999, so never.
    f32 parkLon;        // offset 0x34
    // "infinite_turbo_lon": infTurbo is set below it.
    f32 infTurboLon;    // offset 0x38
    // "crazyline_wid": the weave goes this far to either side.
    f32 crazyWid;       // offset 0x3C
    // "tree_destroy_lon": the tree flag is set below it.
    f32 treeLon;        // offset 0x40
    // "low_gravity_lon": the lowGrav flag is set below it.
    f32 lowGravLon;     // offset 0x44
    // Targets freeze past this player distance: race length - "freeze_orbit_lon" ('L': lap lengths).
    f32 freezeLon;      // offset 0x48
    // "hold_cycle_when_deviant" would pause a role's cycle outside min_lon..max_lon. Every shipped table is off.
    u8 holdCycle;       // offset 0x4C
    // "track_player_speed" would scale speed by player 1's wheel speed. Every shipped table is off.
    u8 trackSpeed;      // offset 0x4D
    // "turbo_tap_enabled": AI boost also needs airborne_start over a frame old.
    u8 turboTap;        // offset 0x4E
    // "turbo_enabled_throttle": the AI boosts only with more throttle than this.
    f32 throttle;       // offset 0x50
    // Difficulty "orbit_speed_adjust", added to sf.
    f32 speedAdjust;    // offset 0x54
    // Difficulty "orbit_player_dist_adjust", added to every distance to the player.
    f32 distAdjust;     // offset 0x58
    // "turtle_enable_time": with less time left, turtle mode may start.
    f32 turtleTime;     // offset 0x5C
    // "turtle_player_speed_mph" times 4/9: the player speed assumed to reach the finish.
    f32 turtleSpeed;    // offset 0x60
    // "speedboost_plon": extra sf when at max_sf and farther behind than this.
    f32 boostLon;       // offset 0x64
    // "rj_plon": farther behind than this, a fast AI truck gets an extra push.
    f32 rjLon;          // offset 0x68
};

struct OrbitCarState;

f32 gOrbitTime;  // time
f32 gOrbitSpeedFactor;  // player speed factor
f32 gOrbitPlayerTotalLon;  // player total lon
f32 gOrbitRaceLength;  // race length
u8 gOrbitDebugPrints;   // debug prints; nothing sets it, so they never show
bool gOrbitDebugPrintDue;  // true on every 256th LogSpeedFactorDebugInfo call; nothing reads it
u8 gOrbitEnabled;   // enabled
u8 gOrbitTurtle;   // turtle
DynamicSimpleArray<OrbitCarState>* gOrbitCarStates;

OrbitConfig gOrbitConfigParams;
FixedSimpleArray<Role, 8> gOrbitRoles;

struct OrbitCarState {
    OrbitCarState(void);
    // ResetOrbit clears each car's lane and role settings, randomizes its wander
    // start and sets the timer for its next speed adjustment.
    void Reset(void) {
        sf.from = sf.to = 1.0f;
        sf.t0 = sf.t1 = 0.0f;
        setTime = gOrbitTime + GetRandomFloatInRange(3, 5.0f, 10.0f);
        laneTime = 0.0f;
        factor = 1.0f;
        dist = 0.0f;
        lane.from = lane.to = 0.0f;
        lane.t0 = lane.t1 = 0.0f;
        wander.RandomizeStart();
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
    // Stores the car index and whether the car belongs to a human player.
    void Set(int i, bool h) {
        id = i;
        human = h;
    }
    s32 id;          // offset 0x0
    bool human;      // offset 0x4
    // Inside the close range at the last speed factor update; never read.
    u8 close;        // offset 0x5
    // The speed factor ramp.
    Ramp sf;         // offset 0x8
    // gOrbitTime of the next speed factor update.
    f32 setTime;     // offset 0x1C
    // No racing line switch before this gOrbitTime.
    f32 laneTime;    // offset 0x20
    f32 factor;      // offset 0x24
    // Along the track from the player (negative behind), plus distAdjust.
    f32 dist;        // offset 0x28
    // Near the finish the role target is replaced by frozenDist.
    u8 frozen;       // offset 0x2C
    f32 frozenDist;  // offset 0x30
    // 0 to 1 blend into the crazy line.
    Ramp lane;       // offset 0x34
    // Side to side offset of the crazy line.
    Osc wander;      // offset 0x48
    // 0 when none; human cars never take one.
    Role* role;      // offset 0x58
    // Farther than suicide_lon ahead of target; changes obstacle steering.
    u8 suicide;      // offset 0x5C
    // Farther than park_lon ahead of target; park_lon ships as 99999, so in effect never.
    u8 park;         // offset 0x5D
    // infTurbo, tree and lowGrav: set while diff is below the matching _lon limit, 0 without a role.
    u8 infTurbo;     // offset 0x5E
    u8 tree;         // offset 0x5F
    u8 lowGrav;      // offset 0x60
    // x64, boost and x78 are cleared together; none of them is ever read.
    f32 x64[4];      // offset 0x64
    f32 boost;       // offset 0x74
    f32 x78[4];      // offset 0x78
};


// Whether a and b differ by no more than FLT_EPSILON.
static inline int NearEq(f32 a, f32 b) {
    if (FAbs(a - b) <= FLT_EPSILON) {
        return 1;
    }
    return 0;
}

// The value now: from when t0 and t1 are nearly equal, else between from and to by the orbit time (clamped).
inline f32 Ramp::Value() const {
    if (NearEq(t0, t1)) {
        return from;
    } else {
        return LerpRange(t0, t1, from, to, gOrbitTime);
    }
}

// The current value of the oscillator: its cycle position (the time since start) runs up for half a cycle and back
// down for the other half, eased, between min and max.
static inline f32 OscValue(const Osc* oscillator) {
    const f32 period = oscillator->Period();
    const f32 elapsed = gOrbitTime - oscillator->start;
    f32 t = fmod(elapsed, period);
    if (t > oscillator->half) {
        t = 2.0f * oscillator->half - t;
    }
    t /= oscillator->half;
    f32 factor = Ease(t);
    return Lerp(oscillator->min, oscillator->max, factor);
}

// The center line length times the event's lap count.
f32 GetOrbitRaceLength(const RaceOpts* race) {
    f32 len = GetCenterLineLength();
    return len * GetEventLaps(race);
}

// Makes a role of each "role" child: min_lon, max_lon and cycle_t, no owner, a random start in its cycle.
void LoadOrbitRoles(ValueNode* table) {
    gOrbitRoles.count = 0;
    Role* r;
    ValueNode* node;
    for (int i = 0; (node = table->GetChildAt(i)) != 0; i++) {
        if (strcmp(node->GetName(), "role") == 0) {
            r = &gOrbitRoles.data[gOrbitRoles.count++];
            r->Set(node->GetFloat("min_lon"), node->GetFloat("max_lon"), node->GetFloat("cycle_t"));
            r->owner = -1;
            r->RandomizeStart();
        }
    }
}

// Fills gOrbitConfigParams from the table's "config" block (line, park, suicide, turbo, gravity, tree, boost and rj
// distances, crazy line width, turbo throttle, freezeLon as the race length minus freeze_orbit_lon, three flags), its
// "speedfactor" limits, the difficulty's two orbit adjusts, and the turtle time and speed.
void LoadOrbitConfigParams(ValueNode* table) {
    const char* s;
    f32 v;
    ValueNode* node;
    // Read the config distances and flags; freezeLon is the race length minus freeze_orbit_lon (times the center-line
    // length when the value contains 'L').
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
    gOrbitConfigParams.freezeLon = gOrbitRaceLength - v;
    gOrbitConfigParams.holdCycle = c->GetBool("hold_cycle_when_deviant", 1);
    gOrbitConfigParams.trackSpeed = c->GetBool("track_player_speed", 1);
    gOrbitConfigParams.turboTap = c->GetBool("turbo_tap_enabled", 0);
    // Read the speedfactor limits (min/max lon and sf, set_freq, set_speed, close limits), the difficulty adjusts and
    // the turtle time and speed (mph times 4/9).
    node = c->FindChild("speedfactor");
    gOrbitConfigParams.minLon = node->GetFloat("min_lon");
    gOrbitConfigParams.minSf = node->GetFloat("min_sf");
    gOrbitConfigParams.maxLon = node->GetFloat("max_lon");
    gOrbitConfigParams.maxSf = node->GetFloat("max_sf");
    gOrbitConfigParams.setFreq = node->GetFloat("set_freq");
    gOrbitConfigParams.setSpeed = node->GetFloat("set_speed");
    gOrbitConfigParams.minCloseLon = node->GetFloat("min_close_lon", -100.0f);
    gOrbitConfigParams.maxCloseLon = node->GetFloat("max_close_lon", 300.0f);
    gOrbitConfigParams.minCloseSf = node->GetFloat("min_close_sf", 0.85f);
    gOrbitConfigParams.maxCloseSf = node->GetFloat("max_close_sf", 1.25f);
    gOrbitConfigParams.speedAdjust = GetDifficultyFloat("orbit_speed_adjust");
    gOrbitConfigParams.distAdjust = GetDifficultyFloat("orbit_player_dist_adjust");
    gOrbitConfigParams.turtleTime = c->GetFloat("turtle_enable_time", 45.0f);
    gOrbitConfigParams.turtleSpeed = c->GetFloat("turtle_player_speed_mph", 200.0f);
    gOrbitConfigParams.turtleSpeed *= 4.0f / 9.0f;
}

// Loads orbit.val and reads the subtable named by the difficulty's orbit_table: its roles, then its config.
void LoadOrbitTable(void) {
    ValueTable* table = LoadValueTable("orbit.val");
    const char* name = GetDifficultyTuningString("orbit_table");
    DebugPrint("orbit: loading from subtable \"%s\"", name);
    ValueNode* node = table->FindChild(name);
    LoadOrbitRoles(node);
    LoadOrbitConfigParams(node);
    FreeValueTable(table);
}

// Gives the first role that has no owner to car id; NULL if none is free.
Role* AcquireOrbitRole(s32 id) {
    Role* r = 0;
    for (int i = 0; i < gOrbitRoles.count; i++) {
        if (gOrbitRoles.At(i)->owner == -1) {
            r = gOrbitRoles.At(i);
            r->owner = id;
            break;
        }
    }
    return r;
}

// Player 1's deity car (GetPlayerCarIndex treats -1 as slot 0).
DeityCar* GetOrbitPlayerCar(void) { return GetDeityCarByIndex(GetPlayerCarIndex(-1)); }

// The player's distance along the whole race: whole laps done times the center line length plus the travel on this
// lap, at least 0.
f32 GetOrbitPlayerTotalLon(void) {
    DeityCar* p = GetOrbitPlayerCar();
    int lap = p->State()->lap - 1;
    f32 len = GetCenterLineLength();
    f32 v = lap * len + p->Ideal()->travel;
    return MaxF(0.0f, v);
}

// Whether the player is past the freeze distance.
int AreOrbitDistancesFrozen(void) { return gOrbitPlayerTotalLon > gOrbitConfigParams.freezeLon; }

// The car's distance along the track from the player, wrapped by the center line length: between -length and 0 for a
// car placed behind the player, between 0 and length for any other car. The difficulty's distAdjust is added.
f32 GetOrbitDistanceToPlayer(DeityCar* car) {
    DeityCar* p = GetOrbitPlayerCar();
    f32 plon = p->Ideal()->travel;
    f32 clon = car->Ideal()->travel;
    f32 d;
    if (p->State()->place < car->State()->place) {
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

// The player's driven wheel speed over the top speed of its line segment (at least 1), but not below 0.7.
f32 GetPlayerSpeedRatio(void) {
    CenterLine* line = GetDeityCarByIndex(GetPlayerCarIndex(-1))->Line();
    CarBody* rec = GetRaceCarRec(GetPlayerCarIndex(-1));
    f32 top = line->il.seg->speed;
    f32 speed = rec->driven_wheel_speed;
    f32 m = 1.0f;
    m = MaxF(m, top);
    f32 r = speed / m;
    return MaxF(0.7f, r);
}

// Sets the due flag every 256th call and clears it otherwise. The debug switch stays off, so the distance
// and speed values never reach the silent DebugPrint calls.
void LogSpeedFactorDebugInfo(void) {
    static s32 frame;
    if ((gOrbitDebugPrintDue = (u8)frame++ == 0xFF) && gOrbitDebugPrints) {
        if (!NearEq(gOrbitSpeedFactor, 1.0f)) {
            DebugPrint("G: g_speed_factor: %.2f, p_total_lon: %.2f (hold at %.2f) (player %.3f)", gOrbitSpeedFactor,
                        gOrbitPlayerTotalLon, gOrbitConfigParams.freezeLon, GetPlayerSpeedRatio());
        } else {
            DebugPrint("G: plon %.2f hold @%.2f, pspeed_f: %.3f", gOrbitPlayerTotalLon, gOrbitConfigParams.freezeLon,
                        GetPlayerSpeedRatio());
        }
    }
}

BoundSet* gOrbitBoostBounds;  // boost bounds; nothing sets it, so it stays 0

// Takes the race length and the table, lets the event override orbit_max_sf, and makes a state for each of the n cars
// (the human flag set for player cars). Orbit is enabled unless the event is a crush event, with turtle mode off.
void InitializeOrbitParameters(int n, const CarDef* cars, const RaceOpts* race) {
    gOrbitRaceLength = GetOrbitRaceLength(race);
    LoadOrbitTable();
    gOrbitConfigParams.maxSf =
        GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("orbit_max_sf", gOrbitConfigParams.maxSf);
    DebugPrint("orbit: %.2f->%.2f on %.2f->%.2f", gOrbitConfigParams.minSf, gOrbitConfigParams.maxSf,
               gOrbitConfigParams.maxLon, gOrbitConfigParams.minLon);
    gOrbitCarStates = new ("orbit-ci") DynamicSimpleArray<OrbitCarState>(n);
    gOrbitCarStates->count = 0;
    for (int i = 0; i < n; i++) {
        gOrbitCarStates->Add()->Set(i, cars[i].type == kCarPlayer);
    }
    gOrbitEnabled = race->type != kEventCrush;
    gOrbitTurtle = 0;
    gOrbitBoostBounds = 0;
}

// Initializes the orbit ramps and sets wander between minus and plus crazyWid with a random cycle of 8 to 15.
OrbitCarState::OrbitCarState(void) : sf(gOrbitConfigParams.setSpeed), lane(0.4f) {
    wander.Set(-gOrbitConfigParams.crazyWid, gOrbitConfigParams.crazyWid, GetRandomFloatInRange(3, 8.0f, 15.0f));
}

// Whether orbit is enabled and the turtle mode is not on.
int IsOrbitActive(void) { return gOrbitEnabled && !gOrbitTurtle; }

// FreeAIRaceData releases the orbit boost bounds and car states here.
void FreeOrbit(void) {
    if (gOrbitBoostBounds) {
        DeleteBoundSet(gOrbitBoostBounds);
        gOrbitBoostBounds = 0;
    }
    delete gOrbitCarStates;
    gOrbitCarStates = 0;
}

// Turtle off, time, player distance and speed factor to 0, every car state reset, and every role free with a new
// random start.
void ResetOrbit(void) {
    gOrbitTurtle = 0;
    gOrbitTime = 0.0f;
    gOrbitPlayerTotalLon = 0.0f;
    gOrbitSpeedFactor = 0.0f;
    for (int j = 0; j < gOrbitCarStates->Count(); j++) {
        gOrbitCarStates->At(j)->Reset();
    }
    for (int k = 0; k < gOrbitRoles.count; k++) {
        Role* r = gOrbitRoles.At(k);
        r->owner = -1;
        r->RandomizeStart();
    }
}

// Reads the current speed factor or lane blend from its ramp, returning the starting value for nearly equal times.
inline f32 GetOrbitRampValue(const Ramp* ramp) { return ramp->Value(); }

// Unused with shipped Orbit settings. Would delay the role by one frame when distance error leaves the set range.
inline void DelayRoleStart(Role* role) { role->start += kFrameTime; }

// When the target changed, restarts the ramp from its current value toward the target, taking |change| / rate in
// time.
inline void UpdateRampTarget(Ramp* ramp, f32 target) {
    if (!NearEq(target, ramp->to)) {
        f32 cur = ramp->Value();
        ramp->to = target;
        ramp->from = cur;
        ramp->t0 = gOrbitTime;
        ramp->t1 = gOrbitTime + FAbs(ramp->from - ramp->to) / ramp->rate;
    }
}

// Sets an Orbit deadline by adding a random interval from stream 3 to the current Orbit time.
inline void SetOrbitTimer(f32* t, f32 lo, f32 hi) { *t = gOrbitTime + GetRandomFloatInRange(3, lo, hi); }

// Tests for time strictly past a deadline. The lane check requires a distance error above 99999 in shipped races.
inline int IsOrbitTimePast(f32* t) { return gOrbitTime > *t; }

// Samples the role's oscillating target distance before the frozen-distance override.
inline f32 get_role_target_distance(const Role* role) { return OscValue(role); }

// Gives up the old role (it becomes free) and takes the new one (which may be none); setTime is 2 to 5 and laneTime 8
// to 15 orbit-time units from now (laneTime gates the lane switch check).
static inline void SetRole(OrbitCarState* car_state, Role* new_role) {
    if (car_state->role) {
        car_state->role->owner = -1;
    }
    car_state->role = new_role;
    car_state->setTime = gOrbitTime + GetRandomFloatInRange(3, 2.0f, 5.0f);
    car_state->laneTime = gOrbitTime + GetRandomFloatInRange(3, 8.0f, 15.0f);
}

// For computer cars only: no role while the player is not racing; a free role when it has none and its mode is 0.
inline void UpdateOrbitRole(OrbitCarState* car_state, DeityCar* car) {
    if (!car_state->human) {
        if (!IsCarRacing(GetPlayerCarIndex(-1))) {
            SetRole(car_state, 0);
        } else if (!car_state->role && !car->State()->mode) {
            SetRole(car_state, AcquireOrbitRole(car_state->id));
        }
    }
}

// Adjust speed from the error relative to the role's target. Close to the player, limit
// the multiplier before applying the difficulty adjustment. Without a role, clear the aid flags
// and return the multiplier to one. The stored gap and the side-to-side motion are left alone.
static inline void UpdateCar(OrbitCarState* car_state, DeityCar* car) {
    // Update the role; with a role, diff (distance minus the role's target) drives the speed factor ramp, the lane
    // switches and the flags; without one the flags clear and factor is 1.
    UpdateOrbitRole(car_state, car);
    if (car_state->role) {
        f32 d = car_state->dist = GetOrbitDistanceToPlayer(car);
        f32 target = get_role_target_distance(car_state->role);
        f32 diff;
        int hold;
        bool crazy;
        if (car_state->frozen) {
            target = car_state->frozenDist;
        }
        diff = d - target;
        if (IsOrbitTimePast(&car_state->setTime)) {
            f32 f;
            SetOrbitTimer(&car_state->setTime, MaxF(0.0f, gOrbitConfigParams.setFreq - 0.5f),
                        gOrbitConfigParams.setFreq + 0.5f);
            f = LerpRange(gOrbitConfigParams.minLon, gOrbitConfigParams.maxLon, gOrbitConfigParams.maxSf,
                          gOrbitConfigParams.minSf, diff);
            if (car_state->close = d > gOrbitConfigParams.minCloseLon && d < gOrbitConfigParams.maxCloseLon) {
                f = Clamp(f, gOrbitConfigParams.minCloseSf, gOrbitConfigParams.maxCloseSf);
            }
            UpdateRampTarget(&car_state->sf, gOrbitConfigParams.speedAdjust + f * gOrbitSpeedFactor);
        }
        hold = gOrbitConfigParams.holdCycle && (diff < gOrbitConfigParams.minLon || diff > gOrbitConfigParams.maxLon);
        if (hold) {
            DelayRoleStart(car_state->role);
        }
        crazy = diff > gOrbitConfigParams.crazyLon;
        if (diff > gOrbitConfigParams.switchLon && IsOrbitTimePast(&car_state->laneTime)) {
            // Unused: the shipped switch distance is 99999. Past it and the deadline, this would ask for a line change
            // and wait 7 to 15 seconds before asking again. Weaving makes no difference to the request. With one racing
            // line nothing changes; with several, one is picked at random, or the next in order if the pick is the
            // current line, and the next automatic change is scheduled.
            if (crazy) {
                GetRacingLines()->Switch(car_state->id, 1);
            } else {
                GetRacingLines()->Switch(car_state->id, 0);
            }
            SetOrbitTimer(&car_state->laneTime, 7.0f, 15.0f);
        }
        if (crazy) {
            UpdateRampTarget(&car_state->lane, 1.0f);
        } else {
            UpdateRampTarget(&car_state->lane, 0.0f);
        }
        // Read current speed factor and set threshold flags (park, suicide, infTurbo, tree, lowGrav).
        car_state->factor = GetOrbitRampValue(&car_state->sf);
        car_state->park = diff > gOrbitConfigParams.parkLon;
        car_state->suicide = diff > gOrbitConfigParams.suicideLon;
        // orbit.val gives infinite_turbo_lon and low_gravity_lon 2400 in every table, so both flags are set
        // unless the truck is 2400 or more ahead of its target.
        car_state->infTurbo = diff < gOrbitConfigParams.infTurboLon;
        car_state->tree = diff < gOrbitConfigParams.treeLon;
        car_state->lowGrav = diff < gOrbitConfigParams.lowGravLon;
    } else {
        car_state->suicide = 0;
        car_state->infTurbo = 0;
        car_state->park = 0;
        car_state->tree = 0;
        car_state->lowGrav = 0;
        car_state->factor = 1.0f;
        memset(car_state->x64, 0, 0x24);
    }
}

// Updates every truck while Orbit is on. Each crossing past the freeze point saves the current adjusted gaps
// as targets, and backing up across it does not unfreeze them. Gaps are still measured and speeds adjusted.
// The shipped tables leave the global multiplier at one.
void UpdateOrbitPositions(void) {
    if (IsOrbitActive()) {
        int frozen = AreOrbitDistancesFrozen();
        gOrbitTime = gPhysicsTime;
        gOrbitSpeedFactor = 1.0f;
        if (gOrbitConfigParams.trackSpeed) {
            gOrbitSpeedFactor *= GetPlayerSpeedRatio();
        }
        gOrbitPlayerTotalLon = GetOrbitPlayerTotalLon();
        if (AreOrbitDistancesFrozen() && !frozen) {
            if (gOrbitDebugPrints) {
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

// Returns the indexed car's suicide flag while orbit is active and zero otherwise.
int GetOrbitSuicide(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->data[i].suicide;
    }
    return 0;
}


// Car i's orbit speed factor (1 while orbit is not active). When the factor is above maxSf - 0.01 and the car's dist
// is below boostLon, adds a boost (kept in boost): 0.6 falling to 0 as the line segment's curvature rises to 0.002.
// The 0.5 inside gOrbitBoostBounds never applies, since nothing sets gOrbitBoostBounds.
f32 GetOrbitSpeedFactor(int i) {
    if (IsOrbitActive()) {
        OrbitCarState* s = gOrbitCarStates->At(i);
        f32 f = s->factor;
        f32 top = f > gOrbitConfigParams.maxSf - 0.01f;
        f32 behind = s->dist < gOrbitConfigParams.boostLon;
        f32 boost = 0.0f;
        if (top && behind) {
            if (gOrbitBoostBounds) {
                CarBody* rec = GetRaceCarRec(i);
                if (gOrbitBoostBounds && IsPointInBoundSet(gOrbitBoostBounds, rec->mtx.pos.x, rec->mtx.pos.z)) {
                    boost = 0.5f;
                }
            } else {
                boost = LerpRange(0.0f, 0.002f, 0.6f, 0.0f, GetDeityCarByIndex(i)->Line()->il.seg->curvature);
            }
            gOrbitCarStates->data[i].boost = boost;
            f += boost;
        } else {
            s->boost = 0.0f;
        }
        return f;
    }
    return 1.0f;
}

// Car i's crazy-line blend (0..1, the lane ramp); the wander offset comes back in *wander. Both 0 while orbit
// is not active.
f32 GetOrbitWanderBlend(int i, f32* wander) {
    if (IsOrbitActive()) {
        OrbitCarState* s = gOrbitCarStates->At(i);
        *wander = OscValue(&s->wander);
        return GetOrbitRampValue(&s->lane);
    }
    *wander = 0.0f;
    return 0.0f;
}

// Returns the indexed car's park flag while orbit is active and zero otherwise.
int GetOrbitPark(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->data[i].park;
    }
    return 0;
}

// Returns the indexed car's infTurbo flag while orbit is active and zero otherwise.
int HasOrbitInfTurbo(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->data[i].infTurbo;
    }
    return 0;
}

// Returns the indexed car's tree flag while orbit is active and zero otherwise.
int HasOrbitTree(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->data[i].tree;
    }
    return 0;
}

// Returns the indexed car's lowGrav flag while orbit is active and zero otherwise.
int GetOrbitLowGravity(int i) {
    if (IsOrbitActive()) {
        return gOrbitCarStates->data[i].lowGrav;
    }
    return 0;
}

// With less than 45 seconds left, estimate the time needed to finish at 200 mph.
// If the estimate exceeds the time left, disable the usual speed and steering adjustments until reset.
// The AI can still test the last stored gap for a high-speed push and use the turbo settings.
void CheckTurtleEnabled(f32 left) {
    if (!gOrbitTurtle && left < gOrbitConfigParams.turtleTime) {
        f32 need = (gOrbitRaceLength - GetOrbitPlayerTotalLon()) / gOrbitConfigParams.turtleSpeed;
        if (need > left) {
            DebugPrint("orbit: TURTLE ENABLED: Player cannot possibly finish");
            DebugPrint("orbit: %.2f remains, Player won't finish before %.2f", left, need);
            gOrbitTurtle = 1;
        }
    }
}

// Tests the stored distance against rjLon with a strict less-than for the AI's high-speed forward force.
int IsBehindOrbitRjDistance(int i) { return gOrbitCarStates->data[i].dist < gOrbitConfigParams.rjLon; }

// Returns the turbo tap setting. When set, the AI's turbo test requires more than one frame since airborne_start.
int GetOrbitTurboTap(void) { return gOrbitConfigParams.turboTap; }

// Tests for throttle strictly above the Orbit threshold before the AI decides whether to hold turbo.
int IsAboveOrbitThrottle(f32 throttle) { return throttle > gOrbitConfigParams.throttle; }
