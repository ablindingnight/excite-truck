// Wheels throw up dust or grass according to the ground under them. Collisions can kick up
// dust through a separate surface message.
// 1. Look up the trail for each of eight terrain types in the track effects tables. Types
//    with the same trail share the first one's settings and particles.
// 2. When world time advances, check wheels touching the ground strictly above water level.
//    This height test applies on every course. Skip a truck if a view following it hides
//    its body. Use the nearest camera distance after scaling for each view.
// 3. Wheel trails need slip for grass and spin for dust. Both can make particles near the
//    camera. Faster rear wheels can also leave larger dust clouds out to 220 scaled units.
//    The clouds drift for 3.5 seconds, thickening at first and then fading. Skid marks are separate.
// 4. Collision dust skips the first physics step after reset, then checks each truck's first terrain hit per step.
//    On dusty ground a burst needs a hit force over 200 and a gap of more than 0.01 seconds since that truck's
//    last burst request. Lighter hits can give a puff. Reset clears clouds and restarts wheel and impact timers.
// Unused: the track tables select no asphalt, sand, water or mud trails. A separate yellow
// paint splash needs a debug switch that stays off.
// Talks to: trkefx, efxman, collisionsound, carbody, event, partman, mrender, texture.
#include "game/raceopts.h"
#include "game/partman.h"
#include "game/event.h"
#include "game/dot.h"
#include "game/mem.h"
#include "game/partsys.h"
#include <string.h>
#include "game/common.h"
#include "game/trailevent.h"
#include "game/efxcar.h"
#include "game/billboard.h"

struct PartSys;
#include "game/efxman.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/water.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/dbgflag.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>

#include "game/mtx33.h"
#include "game/vec3_inl.h"
#include "game/mat3_inl.h"
#include "game/trail.h"
#include "game/physmsg.h"

// Ground-mark particle system description.
struct PaintDesc {
    // Mark capacity: 0x834 (2100) for the dust trail.
    s32 max;        // offset 0x0
    // Seconds a mark lives: 3.5.
    f32 life;       // offset 0x4
    // Spawn phase step per update: 0.8.
    f32 rate;       // offset 0x8
    // Share of the car's velocity a mark starts with: 0.3 each way.
    RVec3 velScale;  // offset 0xC
    // Random +- start speed added per axis: 1, 0.25, 1.
    RVec3 jitter;    // offset 0x18
    // Upward start speed added: 2.
    f32 lift;       // offset 0x24
    // Speed lost per second, as a share: 1.1.
    f32 drag;       // offset 0x28
    // In g (times kGravity): 0, so marks do not fall.
    f32 gravity;    // offset 0x2C
    // Size at birth: 0.5.
    f32 size0;      // offset 0x30
    // Size at sizeMid of the life: 3.
    f32 size1;      // offset 0x34
    // Size at the end of the life: 4.
    f32 size2;      // offset 0x38
    // Share of the life where the size slope changes: 0.15.
    f32 sizeMid;    // offset 0x3C
    // Alpha at birth, times the mark's own alpha: 0.25.
    f32 alpha0;     // offset 0x40
    // Alpha at alphaMid: 1.5; times the mark's alpha and clamped in Draw, so full when that alpha is over 2/3.
    f32 alpha1;     // offset 0x44
    // Alpha at the end of the life: 0.
    f32 alpha2;     // offset 0x48
    // Share of the life where the alpha slope changes: 0.3.
    f32 alphaMid;   // offset 0x4C
};

// Two slopes meeting at mid: a over [0, mid], b past it, from v0.
struct PaintCurve {
    // Evaluates the curve from v0 with slope a through mid and slope b beyond it.
    f32 At(f32 age) const {
        f32 hi = age - mid;
        f32 lo;
        hi = MaxF(0.0f, hi);
        lo = MinF(mid, age);
        return v0 + a * lo + b * hi;
    }
    f32 v0;   // offset 0x0
    f32 a;    // offset 0x4
    f32 b;    // offset 0x8
    f32 mid;  // offset 0xC
};

struct Mark {
    // Leaves the mark unset; Paint's constructor allocates the desc's max of them and Add fills each one.
    Mark(void) {}
    RVec3 pos;  // offset 0x0
    // Start: the car's velocity scaled and jittered plus lift; loses drag each update.
    RVec3 vel;  // offset 0xC
    // GetWorldTime when added; the mark is dropped once life has passed.
    f32 born;  // offset 0x18
    // From the caller: 0.25 to 1 by the rear wheels' compression; multiplies the alpha curve.
    f32 alpha; // offset 0x1C
};

struct Paint {
    Paint(const PaintDesc* desc, const char* name);
    ~Paint(void);
    void Reset(void);
    void Add(const RVec3* pos, const ValVec3* vel, f32 alpha);
    void Update(void);
    void Draw(void);

    // cap marks; Update packs the live ones to the front.
    Mark* marks;     // offset 0x0
    s32 n;           // offset 0x4
    s32 cap;         // offset 0x8
    // Seconds a mark lives, from the desc (3.5); Update drops older marks.
    f32 life;        // offset 0xC
    f32 invLife;     // offset 0x10
    // Spawn phase step per Update, from the desc (0.8).
    f32 rate;        // offset 0x14
    // Spawn phase: while it is at 1, every Add adds a mark; Update takes 1 off then adds rate.
    f32 accum;       // offset 0x18
    // Share of the car's velocity a new mark starts with, from the desc (0.3 each way).
    RVec3 velScale;   // offset 0x1C
    // Random velocity added to a new mark, up to +-this per axis (1, 0.25, 1 for the dust trail).
    RVec3 jitter;     // offset 0x28
    // Upward speed added to a new mark (2 for the dust trail).
    f32 lift;        // offset 0x34
    // kGravity * the description's value: 0 for the dust trail.
    f32 gravity;     // offset 0x38
    // Each Update scales a mark's velocity by 1 - drag * frame time (1.1 for the dust trail).
    f32 drag;        // offset 0x3C
    // Size by age (a share of life), from size0, size1 and size2.
    PaintCurve sizeCurve;   // offset 0x40
    // Alpha by age, from alpha0, alpha1 and alpha2; times the mark's alpha, clamped to a byte.
    PaintCurve alphaCurve;  // offset 0x50
    s32 tex;         // offset 0x60
    // Texture LOD bias while drawing: log2(2 / the size at half the life).
    f32 pointSize;   // offset 0x64
};

#define NearZero(x) ((f32)__fabs(x) <= FLT_EPSILON)

// True once v has reached 1 (within FLT_EPSILON): the spawn phase tests of the dust, mud and paint code.
static inline int Full(f32 v) { return v > 1.0f - FLT_EPSILON; }

// Subtracts 1 from v when it has reached 1, then adds step.
static inline void Wrap(f32& v, f32 step) {
    if (v > 1.0f - FLT_EPSILON) {
        v = v - 1.0f;
    }
    v = v + step;
}

typedef Mat3 TBasis;

class TrailSys {
public:
    virtual ~TrailSys(void);
    virtual u32 GetType(void) = 0;
    // Does nothing; the Reset that ResetTerrainTrails gets for grass trails (no asphalt, sand or water one ships).
    virtual void Reset(void) {}  // 0x10
    // Does nothing; the Update that UpdateTerrainTrails gets for every trail type but dust.
    virtual void Update(void) {}  // 0x14
    // Does nothing; the Draw that DrawTerrainTrails gets for every trail type but dust.
    virtual void Draw(void) {}  // 0x18
    virtual void Emit(const EfxEntry* r, int wheel) = 0;         // 0x1C
    // Does nothing; HandleTrailSurfaceInteraction's impact (force over 200) for every trail type but dust.
    virtual void Impact(const TrailEvent* e) {}  // 0x20
    // Does nothing; HandleTrailSurfaceInteraction's touch (force 200 or less) for grass; no asphalt/sand/water ships.
    virtual void Touch(const TrailEvent* e) {}  // 0x24
};

class VirtualTrail : public TrailSys {
public:
    // Shares an earlier terrain's system of the same type; CreateTrailSystem makes one per later terrain of that type.
    VirtualTrail(TrailSys* trail_sys) { real = trail_sys; }
    // Does nothing, leaving the shared system to FreeTerrainTrails, which deletes it from its own slot.
    virtual ~VirtualTrail(void) {}
    // Returns 0, which is no trail type, so CreateTrailSystem's type search passes over virtual slots.
    virtual u32 GetType(void) { return 0; }
    // Forwards ResetTerrainTrails' call, so the shared system resets once more for each terrain sharing it.
    virtual void Reset(void) { real->Reset(); }
    // Forwards UpdateTerrainTrails' call, so the shared system updates once more for each terrain sharing it.
    virtual void Update(void) { real->Update(); }
    // Forwards DrawTerrainTrails' call, so the shared system draws once more for each terrain sharing it.
    virtual void Draw(void) { real->Draw(); }
    // Forwards EmitWheelTrails' call for a wheel on this terrain to the shared system.
    virtual void Emit(const EfxEntry* racer, int wheel) { real->Emit(racer, wheel); }
    // Forwards an impact on this terrain from HandleTrailSurfaceInteraction to the shared system.
    virtual void Impact(const TrailEvent* trail_event) { real->Impact(trail_event); }
    // Forwards a touch on this terrain from HandleTrailSurfaceInteraction to the shared system.
    virtual void Touch(const TrailEvent* trail_event) { real->Touch(trail_event); }

    // The first terrain's system of this type, which this one forwards every call to.
    TrailSys* real;  // offset 0x4
};

struct DustState {
    f32 phase[2];  // offset 0x0 (left, right)
    // World time of the car's last impact dust; another needs 0.01 s more.
    f32 lastHit; // offset 0x8
    // Touch phase: dust when it reaches 1, then it steps by 0.1 (one touch in ten).
    f32 touch;   // offset 0xC
};

class DustTrail : public TrailSys {
public:
    DustTrail(ValueNode* cfg);
    virtual ~DustTrail(void);
    // Type 1 (dust), which CreateTrailSystem matches when a later terrain also asks for dust.
    virtual u32 GetType(void) { return 1; }
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Emit(const EfxEntry* racer, int wheel);
    virtual void Impact(const TrailEvent* trail_event);
    virtual void Touch(const TrailEvent* trail_event);
    void InitSmall(const char* tex);
    void InitMedium(const char* tex);
    void InitEvent(const char* tex);
    void InitPaint(const char* tex);

    // "small trail dust", 512 particles, from all four wheels near the camera.
    PartSys* small;         // offset 0x4
    // Medium dust, from the rear wheels only.
    PartSys* medium;        // offset 0x8
    // "event dust" for impacts and touches.
    PartSys* event;         // offset 0xC
    Paint* paint;      // offset 0x10
    // Per car slot: the rear wheels' paint phases, last impact time and touch phase.
    DustState st[kRaceCarSlots];   // offset 0x14
};

class AsphaltTrail : public TrailSys {
public:
    AsphaltTrail(ValueNode* cfg);
    virtual ~AsphaltTrail(void);
    // Unused: no shipped track has an asphalt trail. Type 2, for CreateTrailSystem's type search.
    virtual u32 GetType(void) { return 2; }
    virtual void Emit(const EfxEntry* racer, int wheel);
    void InitSmall(const char* tex);
    void InitLarge(const char* tex);

    // Unused: no shipped track has an asphalt trail. Small asphalt smoke.
    PartSys* small;  // offset 0x4
    // Unused: large asphalt smoke.
    PartSys* large;  // offset 0x8
};

class GrassTrail : public TrailSys {
public:
    GrassTrail(ValueNode* cfg);
    virtual ~GrassTrail(void);
    // Type 3 (grass), which CreateTrailSystem matches when a later terrain also asks for grass.
    virtual u32 GetType(void) { return 3; }
    virtual void Emit(const EfxEntry* racer, int wheel);
    void Init(const char* tex);

    // The grass particles, from each wheel.
    PartSys* sys;  // offset 0x4
};

class SandTrail : public TrailSys {
public:
    SandTrail(ValueNode* cfg);
    virtual ~SandTrail(void);
    // Unused: no shipped track has a sand trail. Type 4, for CreateTrailSystem's type search.
    virtual u32 GetType(void) { return 4; }
    virtual void Emit(const EfxEntry* racer, int wheel);
    void Init(const char* tex);

    // Unused: no shipped track has a sand trail.
    PartSys* sys;  // offset 0x4
};

class WaterTrail : public TrailSys {
public:
    WaterTrail(ValueNode* cfg);
    virtual ~WaterTrail(void);
    // Unused: no shipped track has a water trail. Type 5, for CreateTrailSystem's type search.
    virtual u32 GetType(void) { return 5; }
    virtual void Emit(const EfxEntry* racer, int wheel);
    void Init(const char* tex);

    // Unused: no shipped track has a water trail.
    PartSys* sys;  // offset 0x4
};

class MudTrail : public TrailSys {
public:
    MudTrail(ValueNode* cfg);
    virtual ~MudTrail(void);
    // Unused: no shipped track has a mud trail. Type 6, for CreateTrailSystem's type search.
    virtual u32 GetType(void) { return 6; }
    virtual void Reset(void);
    virtual void Emit(const EfxEntry* racer, int wheel);
    virtual void Touch(const TrailEvent* trail_event);
    void Init(const char* tex);

    // Unused: no shipped track has a mud trail.
    PartSys* sys;       // offset 0x4
    // Unused: per car touch phase, as DustState::touch.
    f32 touch[kRaceCarSlots];  // offset 0x8
};

struct TrailType {
    const char* name;
    s32 type;
};

PartSys* gPaintTrailParticles;           // paint trail particles
TrailSys* gTerrainTrails[8];  // per terrain

// Turns the point by the car's rotation and moves it by the car's position (car space to world).
static inline void Xform(RVec3* p, const EfxCar* body) {
    MulVecM(p, p, &body->m.rot);
    p->x = p->x + body->m.pos.x;
    p->y = p->y + body->m.pos.y;
    p->z = p->z + body->m.pos.z;
}

TrailSys* CreateTrailSystem(ValueNode* cfg);
void EmitWheelTrails(const EfxEntry* racers, int n);
int HandleTrailSurfaceInteraction(const void* event_data);
void CreatePaintTrailEffects(void);
void FreeTrailParticles(void);

// Clears the table and, for each of the 8 terrain surfaces that has a "trail" node under terrain_<n> in the track
// effects, creates its trail system; then hooks up the wheel trail emitting, creates the paint trail particles and
// hooks up the surface event handler (event type 5).
void InitializeTerrainTrails(void) {
    int i;
    memset(gTerrainTrails, 0, sizeof(gTerrainTrails));
    for (i = 0; i < 8; i++) {
        char buf[32];
        ValueNode* node;
        SafeSprintf(buf, sizeof(buf), "terrain_%d", i);
        node = FindTrackEffectNode(buf);
        if (node) {
            node = node->FindChild("trail");
        }
        if (node) {
            gTerrainTrails[i] = CreateTrailSystem(node);
        }
    }
    RegisterEfxCallback(EmitWheelTrails);
    CreatePaintTrailEffects();
    RegisterEventHandler(HandleTrailSurfaceInteraction, kPhysMsgTrailSurface);
}

// Removes the surface event handler, frees the paint trail particles and deletes each terrain trail system.
void FreeTerrainTrails(void) {
    int i;
    EventUnInstallHandler(HandleTrailSurfaceInteraction);
    FreeTrailParticles();
    for (i = 0; i < 8; i++) {
        if (gTerrainTrails[i]) {
            delete gTerrainTrails[i];
            gTerrainTrails[i] = 0;
        }
    }
}

// Does nothing; the base of every trail destructor, run when FreeTerrainTrails deletes each slot.
inline TrailSys::~TrailSys(void) {}

// ResetAllEfx calls Reset on each occupied terrain trail slot.
void ResetTerrainTrails(void) {
    int i;
    for (i = 0; i < 8; i++) {
        if (gTerrainTrails[i]) {
            gTerrainTrails[i]->Reset();
        }
    }
}

// UpdateAllEfx calls Update on each occupied terrain trail slot.
void UpdateTerrainTrails(void) {
    int i;
    for (i = 0; i < 8; i++) {
        if (gTerrainTrails[i]) {
            gTerrainTrails[i]->Update();
        }
    }
}

// DrawAllEfx passes the mode, but each occupied terrain trail slot gets Draw without it.
void DrawTerrainTrails(int) {
    int i;
    for (i = 0; i < 8; i++) {
        if (gTerrainTrails[i]) {
            gTerrainTrails[i]->Draw();
        }
    }
}

// The trail type number for a name (dust 1, asphalt 2, grass 3, sand 4, water 5, mud 6, ignoring case); an unknown
// name is fatal.
u32 ParseTrailTypeString(const char* name) {
    TrailType types[6] = {
        {"dust", 1}, {"asphalt", 2}, {"grass", 3}, {"sand", 4}, {"water", 5}, {"mud", 6},
    };
    u32 i;
    for (i = 0; i < 6; i++) {
        if (!strcasecmp(name, types[i].name)) {
            return types[i].type;
        }
    }
    GamePanic("trail: invalid system type %s", name);
    return 0;
}

// Makes the trail system of the node's "type". When a terrain already has a system of that type, a virtual trail that
// shares it is made instead.
TrailSys* CreateTrailSystem(ValueNode* cfg) {
    u32 type = ParseTrailTypeString(cfg->GetValue("type"));
    int i;
    for (i = 0; i < 8; i++) {
        if (gTerrainTrails[i] && type == gTerrainTrails[i]->GetType()) {
            return new ("virtual trail sys") VirtualTrail(gTerrainTrails[i]);
        }
    }
    switch (type) {
    case 1:
        return new ("dust trail sys") DustTrail(cfg);
    case 2:
        return new ("apshalt trail sys") AsphaltTrail(cfg);
    case 3:
        return new ("grass trail sys") GrassTrail(cfg);
    case 4:
        return new ("sand trail sys") SandTrail(cfg);
    case 5:
        return new ("water trail sys") WaterTrail(cfg);
    case 6:
        return new ("mud trail sys") MudTrail(cfg);
    default:
        GamePanic("trail: invalid type %d", type);
        return 0;
    }
}

// Unless the world frame time is 0, for each active car and each of its 4 wheels in contact with a surface 0 to 7
// that has a trail system (above the water when there is water), has that system emit for the wheel.
void EmitWheelTrails(const EfxEntry* racers, int n) {
    int i;
    if (NearZero(GetWorldFrameTime())) {
        return;
    }
    for (i = 0; i < n; racers++, i++) {
        if (racers->active) {
            int w;
            for (w = 0; w < 4; w++) {
                EfxWheel* wh = &racers->car->wheels[w];
                if (wh->contact && wh->surface >= 0 && wh->surface < 8 && gTerrainTrails[wh->surface]) {
                    if (!HasWater() || wh->world.y > GetWaterHeight()) {
                        gTerrainTrails[wh->surface]->Emit(racers, w);
                    }
                }
            }
        }
    }
}

// For a surface event on a surface that has a trail system: an impact when the force is above 200, else a touch.
// Returns the event's size.
int HandleTrailSurfaceInteraction(const void* event_data) {
    const TrailEvent* trail_event = (const TrailEvent*)event_data;
    if (trail_event->surface >= 0 && trail_event->surface < 8 && gTerrainTrails[trail_event->surface]) {
        TrailSys* trail_sys = gTerrainTrails[trail_event->surface];
        if (trail_event->force > 200.0f) {
            trail_sys->Impact(trail_event);
        } else {
            trail_sys->Touch(trail_event);
        }
    }
    return sizeof(TrailEvent);
}

// Runs but does nothing: the paint switch stays off, so no yellow spray is created.
// With it on, splash.tex would supply up to 128 yellow particles lasting 0.35 seconds each,
// separate from the large dust clouds.
void CreatePaintTrailEffects(void) {
    const char* tex = "splash.tex";
    if (DbgFlag(8)) {
        PartParams d;
        d.maxParticles = 0x80;
        d.maxLife = 0.35f;
        d.spewRate = 1.0f;
        d.type = 0;
        d.spread.x = 1.0f;
        d.spread.y = 1.0f;
        d.spread.z = 1.0f;
        d.velScale.x = 1.0f;
        d.velScale.y = 1.0f;
        d.velScale.z = 1.0f;
        d.gravity = 0.5f;
        d.priority = 5;
        d.sizeRamp = 1.0f;
        d.sizeConst = 0.75f;
        d.alphaRamp = -0.25f;
        d.alphaConst = 0.25f;
        d.blueRamp = 0.0f;
        d.greenRamp = 0.0f;
        d.redRamp = 0.0f;
        d.greenConst = 1.0f;
        d.redConst = 1.0f;
        d.blueConst = 0.0f;
        gPaintTrailParticles = CreateParticleSystem(&d, "paint trail", tex);
    } else {
        gPaintTrailParticles = 0;
    }
}

// Destroys the paint trail particle system, if there is one.
void FreeTrailParticles(void) {
    if (gPaintTrailParticles) {
        DestroyParticleSystem(gPaintTrailParticles);
        gPaintTrailParticles = 0;
    }
}

// Makes the small, medium, event and paint effects from the node's texture.
DustTrail::DustTrail(ValueNode* cfg) {
    const char* tex = cfg->GetValue("texture");
    InitSmall(tex);
    InitMedium(tex);
    InitEvent(tex);
    InitPaint(tex);
}

// Deletes the paint and destroys the event, medium and small particle systems.
DustTrail::~DustTrail(void) {
    delete paint;
    DestroyParticleSystem(event);
    DestroyParticleSystem(medium);
    DestroyParticleSystem(small);
}

// Sets each car's two phases to 0 and 0.5, its last hit time to 0 and its touch phase to 0, and resets the paint.
void DustTrail::Reset(void) {
    int i;
    for (i = 0; i < GetEfxCarCount(); i++) {
        st[i].phase[0] = 0.0f;
        st[i].phase[1] = 0.5f;
        st[i].lastHit = 0.0f;
        st[i].touch = 0.0f;
    }
    paint->Reset();
}

// Advance each truck's two rear-wheel timers only if a wheel touches ground at or above
// water level. Use the larger of the speed and rear slip terms, capped at 0.1 per update.
// Advance the large dust clouds separately when world time changes.
void DustTrail::Update(void) {
    EfxWheel* wh;
    f32 rate = 0.075f * GetWorldFrameTime();
    int i;
    for (i = 0; i < GetEfxCarCount(); i++) {
        EfxCar* b = GetEfxCar(i);
        f32 slip;
        f32 r;
        if (HasWater()) {
            wh = b->wheels;
            int n = 4;
            int w;
            for (w = 0; w < 4; w++, wh++) {
                if (wh->world.y < GetWaterHeight() || !wh->contact) {
                    n--;
                }
            }
            if (n == 0) {
                continue;
            }
        }
        slip = 0.0005f * MaxF(b->wheels[2].compression, b->wheels[3].compression);
        r = b->speed * rate;
        r = MaxF(r, slip);
        if (0.1f < r) {
            r = 0.1f;
        }
        Wrap(st[i].phase[0], r);
        Wrap(st[i].phase[1], r);
    }
    if (!NearZero(GetWorldFrameTime())) {
        paint->Update();
    }
}

// Draws the dust trail's paint marks; DrawTerrainTrails calls it, directly or through a virtual trail.
void DustTrail::Draw(void) { paint->Draw(); }

// Require a scaled camera distance at most 220 and a wheel spinning at least 10 radians
// per second in either direction. Place the source 0.2 units up and 0.4 back along the
// truck, reversing only the backward offset for reverse spin. The larger rear slip sets opacity from
// one quarter to full. Below 50 scaled units request small dust, plus medium for a rear wheel.
// Above 30 radians per second in either direction, a rear wheel with its timer ready can
// also add a large cloud if the cloud timer and capacity allow, out to the full 220 units.
void DustTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxWheel* wh = &racer->car->wheels[wheel];
    bool rear;
    f32 a;
    if (racer->dist > 48400.0f || Sq(wh->angular_speed) < 100.0f) {
        return;
    }
    rear = wheel == 2 || wheel == 3;
    f32 side = wh->pos.x > 0.0f ? 1.0f : -1.0f;
    f32 back = wh->angular_speed > 0.0f ? 1.0f : -1.0f;
    RVec3 p(wh->pos.x, 0.2f + wh->pos.y, wh->pos.z - 0.4f * back);
    Xform(&p, racer->car);
    a = LerpRange(0.0f, 2.7f, 0.25f, 1.0f,
                  MaxF(racer->car->wheels[2].compression, racer->car->wheels[3].compression));
    if (racer->dist < 2500.0f) {
        EmitDustTrail(small, &p, &racer->car->vel, a);
        if (rear) {
            EmitDustTrail(medium, &p, &racer->car->vel, a);
        }
    }
    if (rear && Sq(wh->angular_speed) > 900.0f) {
        if (Full(st[racer->index].phase[wheel - 2])) {
            paint->Add(&p, &racer->car->vel, a);
        }
    }
}

// For a truck hit above 200 units of normal impulse, require more than 0.01 seconds since
// the previous accepted burst for this truck (initially measured from world time zero).
// Request four puffs per 80 units of impulse, rounding down to whole groups and capping at
// four groups. Turn the axis through half a circle over those groups. Each starts 0.35 above
// the hit with two offsets on either side. Pass half the horizontal hit velocity plus a push
// along that axis scaled by half the absolute vertical speed. The emitter adds scatter and lift.
void DustTrail::Impact(const TrailEvent* trail_event) {
    f32 now = GetWorldTime();
    int count = 0.0125f * trail_event->force;
    int n = MinI(count, 4);
    if (trail_event->who >= 0 && n > 0 && st[trail_event->who].lastHit + 0.01f < now) {
        TBasis m;
        TBasis rot;
        f32 h;
        int i;
        GetEfxCar(trail_event->who);
        h = 0.5f * (f32)__fabs(trail_event->vel.y);
        m.y = trail_event->dir;
        CalculateVectorCrossProduct(&m.x, m.y, RVec3(0.0f, 0.0f, 1.0f));
        PSVECCrossProduct(&m.x, &m.y, &m.z);
        Mat3RotY(&rot, M_PI / n);
        RVec3 half_vel(0.5f * trail_event->vel.x, 0.0f, 0.5f * trail_event->vel.z);
        ValVec3 c = trail_event->pos;
        c.y += 0.35f;
        for (i = 0; i < n; i++) {
            RVec3 v1;
            RVec3 v2;
            RVec3 q;
            AddScaledVec3(&v1, half_vel, m.x, h);
            AddScaledVec3(&v2, half_vel, m.x, -h);
            AddScaledVec3(&q, c, m.x, 0.15f);
            EmitParticles(event, &q, &v1);
            AddScaledVec3(&q, c, m.x, 0.5f);
            EmitParticles(event, &q, &v1);
            AddScaledVec3(&q, c, m.x, -0.15f);
            EmitParticles(event, &q, &v2);
            AddScaledVec3(&q, c, m.x, -0.5f);
            EmitParticles(event, &q, &v2);
            Mat3Mul(&m, &rot, &m);
        }
        st[trail_event->who].lastHit = now;
    }
}

// Emits event dust at the touch point when the car's touch phase is full, then advances that phase by 0.1.
void DustTrail::Touch(const TrailEvent* trail_event) {
    if (Full(st[trail_event->who].touch)) {
        EmitParticles(event, &trail_event->pos, &trail_event->vel);
    }
    Wrap(st[trail_event->who].touch, 0.1f);
}

// Makes the "small trail dust" particle system: 512 particles living 0.25 s, white, fading out and growing.
void DustTrail::InitSmall(const char* tex) {
    PartParams d;
    d.maxParticles = 0x200;
    d.maxLife = 0.25f;
    d.spewRate = 1.0f;
    d.type = 0;
    d.shading = 0.9f;
    d.priority = 4;
    d.spread = ValV3(0.6f, 0.4f, 0.6f);
    d.velScale = ValV3(0.9f, 0.5f, 0.9f);
    d.upKick = 1.0f;
    d.angSpread = 4.25f;
    d.gravity = 0.0f;
    d.drag = 0.25f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.alphaRamp = -1.0f;
    d.alphaConst = 1.0f;
    d.sizeRamp = 2.5f;
    d.sizeConst = 0.5f;
    d.angRamp = -0.2f;
    d.angConst = 0.2f;
    small = CreateParticleSystem(&d, "small trail dust", tex);
}

// Makes the "medium trail dust" particle system: 512 particles living 1 s, white, fading out and growing larger than
// the small dust.
void DustTrail::InitMedium(const char* tex) {
    PartParams d;
    d.maxParticles = 0x200;
    d.maxLife = 1.0f;
    d.spewRate = 0.25f;
    d.type = 0;
    d.shading = 0.9f;
    d.priority = 4;
    d.spread = ValV3(0.6f, 0.4f, 0.6f);
    d.velScale = ValV3(0.9f, 0.5f, 0.9f);
    d.upKick = 2.0f;
    d.angSpread = 4.25f;
    d.gravity = 0.0f;
    d.drag = 0.5f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.alphaRamp = -1.0f;
    d.alphaConst = 1.0f;
    d.sizeRamp = 6.0f;
    d.sizeConst = 0.5f;
    d.angRamp = -0.2f;
    d.angConst = 0.2f;
    medium = CreateParticleSystem(&d, "medium trail dust", tex);
}

// Makes the "event dust" particle system: 256 particles living 1 s, white, fading out.
void DustTrail::InitEvent(const char* tex) {
    PartParams d;
    d.maxParticles = 0x100;
    d.maxLife = 1.0f;
    d.spewRate = 1.0f;
    d.type = 0;
    d.shading = 0.9f;
    d.priority = 4;
    d.spread = ValV3(0.6f, 0.4f, 0.6f);
    d.velScale = ValV3(1.0f, 1.0f, 1.0f);
    d.upKick = 0.65f;
    d.gravity = 0.0f;
    d.drag = 0.75f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.alphaRamp = -0.75f;
    d.alphaConst = 0.75f;
    d.sizeRamp = 1.75f;
    d.sizeConst = 0.75f;
    d.angRamp = -0.2f;
    d.angConst = 0.2f;
    event = CreateParticleSystem(&d, "event dust", tex);
}

// Makes the paint effect (up to 0x834 marks living 3.5 s) from the texture.
void DustTrail::InitPaint(const char* tex) {
    PaintDesc d;
    d.max = 0x834;
    d.life = 3.5f;
    d.rate = 0.8f;
    d.velScale.x = 0.3f;
    d.velScale.y = 0.3f;
    d.velScale.z = 0.3f;
    d.jitter.x = 1.0f;
    d.jitter.y = 0.25f;
    d.jitter.z = 1.0f;
    d.drag = 1.1f;
    d.gravity = 0.0f;
    d.lift = 2.0f;
    d.size0 = 0.5f;
    d.size1 = 3.0f;
    d.size2 = 4.0f;
    d.sizeMid = 0.15f;
    d.alpha0 = 0.25f;
    d.alpha1 = 1.5f;
    d.alpha2 = 0.0f;
    d.alphaMid = 0.3f;
    paint = new ("large dust") Paint(&d, tex);
}

// Makes the small and large effects from the node's texture.
AsphaltTrail::AsphaltTrail(ValueNode* cfg) {
    const char* tex = cfg->GetValue("texture");
    InitSmall(tex);
    InitLarge(tex);
}

// Destroys the large and small particle systems.
AsphaltTrail::~AsphaltTrail(void) {
    DestroyParticleSystem(large);
    DestroyParticleSystem(small);
}

// Unused: asphalt would require slip of at least 5 within 50 scaled units of the camera.
// Request the larger puff above 37.5 slip. Side and wheel speed set the initial spin.
void AsphaltTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxCar* body = racer->car;
    EfxWheel* wh = &body->wheels[wheel];
    if (racer->dist > 2500.0f || wh->compression < 5.0f) {
        return;
    }
    bool left = wh->pos.x < 0.0f;
    ValVec3* vel = &body->vel;
    ValVec3 p = wh->world;
    f32 s;
    p.y += 0.25f;
    s = 0.02f * wh->angular_speed * (left ? 1 : -1);
    if (wh->compression > 37.5f) {
        EmitParticleTrail(large, &p, vel, s);
    } else {
        EmitParticleTrail(small, &p, vel, s);
    }
}

// Makes the "small trail smoke" particle system: 128 particles living 1 s, grey (0.9) turning white, fading out and
// growing.
void AsphaltTrail::InitSmall(const char* tex) {
    PartParams d;
    d.maxParticles = 0x80;
    d.maxLife = 1.0f;
    d.spewRate = 0.5f;
    d.type = 2;
    d.shading = 0.5f;
    d.priority = 4;
    d.spread = ValV3(0.9f, 0.4f, 0.9f);
    d.velScale = ValV3(0.6f, 0.6f, 0.6f);
    d.upKick = 0.35f;
    d.angSpread = 4.5f;
    d.gravity = -0.05f;
    d.drag = 2.0f;
    d.blueRamp = 0.1f;
    d.greenRamp = 0.1f;
    d.redRamp = 0.1f;
    d.blueConst = 0.9f;
    d.greenConst = 0.9f;
    d.redConst = 0.9f;
    d.alphaRamp = -0.8f;
    d.alphaConst = 0.8f;
    d.sizeRamp = 2.5f;
    d.sizeConst = 0.5f;
    d.angRamp = -0.5f;
    d.angConst = 1.0f;
    small = CreateParticleSystem(&d, "small trail smoke", tex);
}

// Makes the "large trail smoke" particle system: 64 particles living 4 s, grey (0.9) turning white, fading out and
// growing faster than the small smoke.
void AsphaltTrail::InitLarge(const char* tex) {
    PartParams d;
    d.maxParticles = 0x40;
    d.maxLife = 4.0f;
    d.spewRate = 0.34f;
    d.type = 2;
    d.shading = 0.5f;
    d.spread = ValV3(0.9f, 0.4f, 0.9f);
    d.velScale = ValV3(0.6f, 0.6f, 0.6f);
    d.upKick = 0.6f;
    d.angSpread = 1.75f;
    d.gravity = -0.05f;
    d.drag = 2.0f;
    d.priority = 4;
    d.blueRamp = 0.1f;
    d.greenRamp = 0.1f;
    d.redRamp = 0.1f;
    d.blueConst = 0.9f;
    d.greenConst = 0.9f;
    d.redConst = 0.9f;
    d.alphaRamp = -0.87f;
    d.alphaConst = 0.87f;
    d.sizeRamp = 7.0f;
    d.sizeConst = 0.65f;
    d.angRamp = -1.0f;
    d.angConst = 1.0f;
    large = CreateParticleSystem(&d, "large trail smoke", tex);
}

// Makes the grass particles from the node's "texture"; CreateTrailSystem builds it for type grass.
GrassTrail::GrassTrail(ValueNode* cfg) { Init(cfg->GetValue("texture")); }

// Destroys the grass particle system; FreeTerrainTrails deletes the trail.
GrassTrail::~GrassTrail(void) { DestroyParticleSystem(sys); }

// With slip of at least 5 and scaled camera distance at most 50, request grass at the wheel.
// Pass 80% of truck velocity plus a push up the truck's axis and horizontal scatter up to
// 10% of speed per axis. The emitter applies its own scaling, spread and lift.
void GrassTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxCar* body = racer->car;
    EfxWheel* wh = &body->wheels[wheel];
    if (racer->dist > 2500.0f || wh->compression < 5.0f) {
        return;
    }
    ValVec3 p = wh->world;
    RVec3 v;
    f32 k;
    ScaleVector(&v, body->m.rot.y, 5.5f);
    AddScaledVec3(&v, v, body->vel, 0.8f);
    k = 0.1f * body->speed;
    v.x = v.x + GetRandomFloatInRange(0, -k, k);
    v.z = v.z + GetRandomFloatInRange(0, -k, k);
    EmitParticleTrail(sys, &p, &v, 5.0f);
}

// Makes the "trail grass" particle system: 300 particles living 0.8 s, white, fading out from alpha 1.5 and growing.
void GrassTrail::Init(const char* tex) {
    PartParams d;
    d.maxParticles = 0x12C;
    d.maxLife = 0.8f;
    d.spewRate = 0.5f;
    d.type = 2;
    d.shading = 0.6f;
    d.priority = 4;
    d.spread = ValV3(2.5f, 1.7f, 2.5f);
    d.velScale = ValV3(1.0f, 0.65f, 1.0f);
    d.upKick = 1.0f;
    d.angSpread = 8.0f;
    d.gravity = 0.7f;
    d.drag = 1.0f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.alphaRamp = -1.5f;
    d.alphaConst = 1.5f;
    d.sizeRamp = 0.6f;
    d.sizeConst = 0.4f;
    d.angRamp = 0.0f;
    d.angConst = 1.0f;
    sys = CreateParticleSystem(&d, "trail grass", tex);
}

// Unused: no shipped track has a sand trail. Would make the sand particles from the node's "texture".
SandTrail::SandTrail(ValueNode* cfg) { Init(cfg->GetValue("texture")); }

// Unused: no shipped track has a sand trail. Destroys its particle system.
SandTrail::~SandTrail(void) { DestroyParticleSystem(sys); }

// Unused: sand would require slip of at least 5 or forward spin of at least 10 radians
// per second within 50 scaled units. Pass 80% of truck velocity plus an outward push.
void SandTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxWheel* wh = &racer->car->wheels[wheel];
    if (racer->dist > 2500.0f || wh->compression < 5.0f && wh->angular_speed < 10.0f) {
        return;
    }
    f32 side = wh->pos.x > 0.0f ? 1.0f : -1.0f;
    RVec3 v;
    f32 k;
    ScaleVector(&v, racer->car->vel, 0.8f);
    k = 0.05f * (side * racer->car->speed);
    AddScaledVec3(&v, v, racer->car->m.rot.x, k);
    EmitParticleTrail(sys, &wh->world, &v, 5.0f);
}

// Makes the "trail sand" particle system: 192 particles living 1.2 s, white, fading out and growing.
void SandTrail::Init(const char* tex) {
    PartParams d;
    d.maxParticles = 0xC0;
    d.maxLife = 1.2f;
    d.spewRate = 0.6f;
    d.type = 2;
    d.shading = 0.5f;
    d.priority = 4;
    d.spread = ValV3(2.2f, 0.75f, 2.2f);
    d.velScale = ValV3(1.0f, 1.0f, 1.0f);
    d.upKick = 2.75f;
    d.angSpread = 4.25f;
    d.gravity = 0.5f;
    d.drag = 0.5f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.alphaRamp = -0.8f;
    d.alphaConst = 0.8f;
    d.sizeRamp = 2.75f;
    d.sizeConst = 1.0f;
    d.angRamp = -0.75f;
    d.angConst = 1.0f;
    sys = CreateParticleSystem(&d, "trail sand", tex);
}

// Unused: no shipped track has a water trail. Would make the water spray from the node's "texture".
WaterTrail::WaterTrail(ValueNode* cfg) { Init(cfg->GetValue("texture")); }

// Unused: no shipped track has a water trail. Destroys its particle system.
WaterTrail::~WaterTrail(void) { DestroyParticleSystem(sys); }

// Emits one particle at p moving at the car's velocity plus kicks along its x axis (by side) and its y axis (at
// most 2.5), with a random spin from 0 to pi that turns against side.
static inline void EmitWheelTrail(PartSys* const& sys, EfxCar* body, RVec3& p, f32 side) {
    RVec3 v;
    f32 k = 0.2f + 0.05f * (side * body->speed);
    AddScaledVec3(&v, body->vel, body->m.rot.x, k);
    f32 up = 0.2f + 0.09f * body->speed;
    up = MinF(2.5f, up);
    AddScaledVec3(&v, v, body->m.rot.y, up);
    EmitParticleTrail(sys, &p, &v, -side * EfxRandomFloat(0.0f, M_PI));
}

// Unused: no terrain requests water spray here. Within 50 scaled units of the camera,
// spin of at least 10 radians per second either way would request spray 0.25 units up and
// 0.4 back from the wheel, reversing the latter offset for reverse spin.
void WaterTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxWheel* wh = &racer->car->wheels[wheel];
    if (racer->dist > 2500.0f || Sq(wh->angular_speed) < 100.0f) {
        return;
    }
    f32 side = wh->pos.x > 0.0f ? 1.0f : -1.0f;
    f32 back = wh->angular_speed > 0.0f ? 1.0f : -1.0f;
    RVec3 p(wh->pos.x, 0.25f + wh->pos.y, wh->pos.z - 0.4f * back);
    Xform(&p, racer->car);
    EmitWheelTrail(sys, racer->car, p, side);
}

// Makes the "trail water" particle system: 256 particles living 0.5 s, white, fading out, size 0.5 with a 0.2 ramp.
void WaterTrail::Init(const char* tex) {
    PartParams d;
    d.type = 2;
    d.maxParticles = 0x100;
    d.maxLife = 0.5f;
    d.spewRate = 0.85f;
    d.spread = ValV3(1.0f, 1.0f, 1.0f);
    d.velScale = ValV3(1.0f, 1.0f, 1.0f);
    d.gravity = 0.75f;
    d.drag = 0.35f;
    d.priority = 5;
    d.shading = 0.75f;
    d.sizeConst = 0.5f;
    d.sizeRamp = 0.2f;
    d.alphaConst = 1.0f;
    d.alphaRamp = -1.0f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.angConst = 1.0f;
    sys = CreateParticleSystem(&d, "trail water", tex);
}

// Unused: no shipped track has a mud trail. Would make the mud particles from the node's "texture".
MudTrail::MudTrail(ValueNode* cfg) { Init(cfg->GetValue("texture")); }

// Unused: no shipped track has a mud trail. Destroys its particle system.
MudTrail::~MudTrail(void) { DestroyParticleSystem(sys); }

// Clears each car's touch phase.
void MudTrail::Reset(void) {
    int i;
    for (i = 0; i < GetEfxCarCount(); i++) {
        touch[i] = 0.0f;
    }
}

// Unused: no terrain requests mud. The wheel test and offsets match water spray.
// Both pass truck velocity plus lift and a sideways push to the emitter. The two sides
// give opposite signs to the requested spin.
void MudTrail::Emit(const EfxEntry* racer, int wheel) {
    EfxWheel* wh = &racer->car->wheels[wheel];
    if (racer->dist > 2500.0f || Sq(wh->angular_speed) < 100.0f) {
        return;
    }
    f32 side = wh->pos.x > 0.0f ? 1.0f : -1.0f;
    f32 back = wh->angular_speed > 0.0f ? 1.0f : -1.0f;
    RVec3 p(wh->pos.x, 0.25f + wh->pos.y, wh->pos.z - 0.4f * back);
    Xform(&p, racer->car);
    EmitWheelTrail(sys, racer->car, p, side);
}

// Emits a particle at the touch point with a random spin when the car's touch phase is full, then advances that phase
// by 0.1.
void MudTrail::Touch(const TrailEvent* trail_event) {
    if (Full(touch[trail_event->who])) {
        EmitParticleTrail(sys, &trail_event->pos, &trail_event->vel, EfxRandomFloat(-M_PI, M_PI));
    }
    Wrap(touch[trail_event->who], 0.1f);
}

// Makes the "trail mud" particle system: as the water one (256 particles living 0.5 s, white, fading out), but with
// size 0.3 and a 0.4 ramp in place of 0.5 and 0.2.
void MudTrail::Init(const char* tex) {
    PartParams d;
    d.type = 2;
    d.maxParticles = 0x100;
    d.maxLife = 0.5f;
    d.spewRate = 0.85f;
    d.spread = ValV3(1.0f, 1.0f, 1.0f);
    d.velScale = ValV3(1.0f, 1.0f, 1.0f);
    d.gravity = 0.75f;
    d.drag = 0.35f;
    d.priority = 5;
    d.shading = 0.75f;
    d.sizeConst = 0.3f;
    d.sizeRamp = 0.4f;
    d.alphaConst = 1.0f;
    d.alphaRamp = -1.0f;
    d.blueConst = 1.0f;
    d.greenConst = 1.0f;
    d.redConst = 1.0f;
    d.angConst = 1.0f;
    sys = CreateParticleSystem(&d, "trail mud", tex);
}

// Allocate the large dust clouds, copy the motion settings, load the texture and start empty.
// Size and opacity each follow two straight segments. Size changes slope at 15% of a cloud's
// lifetime and opacity at 30%. Draw passes a bias based on size at half life, but the
// renderer ignores that request.
Paint::Paint(const PaintDesc* desc, const char* name) {
    marks = new ("bilinear partsys") Mark[desc->max];
    cap = desc->max;
    life = desc->life;
    invLife = 1.0f / desc->life;
    rate = desc->rate;
    velScale = desc->velScale;
    jitter = desc->jitter;
    lift = desc->lift;
    gravity = kGravity * desc->gravity;
    drag = desc->drag;
    sizeCurve.v0 = desc->size0;
    sizeCurve.a = (desc->size1 - desc->size0) / desc->sizeMid;
    sizeCurve.b = (desc->size2 - desc->size1) / (1.0f - desc->sizeMid);
    sizeCurve.mid = desc->sizeMid;
    alphaCurve.v0 = desc->alpha0;
    alphaCurve.a = (desc->alpha1 - desc->alpha0) / desc->alphaMid;
    alphaCurve.b = (desc->alpha2 - desc->alpha1) / (1.0f - desc->alphaMid);
    alphaCurve.mid = desc->alphaMid;
    tex = LoadTextureByName(name, 0);
    pointSize = log2(2.0f / sizeCurve.At(0.5f));
    Reset();
}

// Forgets the texture and frees the marks.
Paint::~Paint(void) {
    gxForgetTexture(tex);
    delete[] marks;
}

// Empties the marks and clears the spawn phase.
void Paint::Reset(void) {
    n = 0;
    accum = 0.0f;
}

// When there is room and the spawn phase is full, adds a mark at the position with the velocity scaled and jittered
// (plus the lift upward), noting the time and alpha.
void Paint::Add(const RVec3* pos, const ValVec3* vel, f32 alpha) {
    if (n < cap && Full(accum)) {
        Mark* m = &marks[n];
        m->pos = *pos;
        m->vel.x = vel->x * velScale.x + EfxRandomFloat(-jitter.x, jitter.x);
        m->vel.y = lift + (vel->y * velScale.y + EfxRandomFloat(-jitter.y, jitter.y));
        m->vel.z = vel->z * velScale.z + EfxRandomFloat(-jitter.z, jitter.z);
        m->born = GetWorldTime();
        m->alpha = alpha;
        n++;
    }
}

// Drops the marks older than life; moves the others by their velocity, which loses drag * frame time of itself and
// gravity downward each call; advances the spawn phase by the rate.
void Paint::Update(void) {
    f32 cutoff = GetWorldTime() - life;
    f32 dt = GetWorldFrameTime();
    f32 g = dt * gravity;
    f32 k = 1.0f - drag * dt;
    Mark* out = marks;
    int i;
    for (i = 0; i < n; i++) {
        Mark* m = &marks[i];
        if (m->born > cutoff) {
            RVec3 v;
            ScaleVector(&v, m->vel, k);
            v.y = v.y - g;
            AddScaledVec3(&out->pos, m->pos, v, dt);
            out->vel.x = v.x;
            out->vel.y = v.y;
            out->vel.z = v.z;
            out->born = m->born;
            out->alpha = m->alpha;
            out++;
        }
    }
    n = out - marks;
    Wrap(accum, rate);
}

// Draws each mark as a billboard of the texture, its size and alpha from the curves at its age as a fraction of life
// (and its own alpha).
void Paint::Draw(void) {
    if (n >= 1) {
        f32 old = SwapTexLodBias(pointSize);
        BeginTexturedDrawWorld(tex);
        if (BeginBillboards(n)) {
            f32 now = GetWorldTime();
            int i;
            for (i = 0; i < n; i++) {
                Mark* m = &marks[i];
                f32 age = invLife * (now - m->born);
                int a;
                u32 color;
                a = ClampByte(255.0f * (m->alpha * alphaCurve.At(age)));
                color = (a << 24) | 0xFFFFFF;
                DrawBillboardQuad(color, 0, sizeCurve.At(age), m->pos.x, m->pos.y, m->pos.z);
            }
            EndBillboards();
        }
        EndTexturedDraw();
        SwapTexLodBias(old);
    }
}
