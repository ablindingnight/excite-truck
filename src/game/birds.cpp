// Bird flocks are a track effect in Excite Race, Challenge, Versus and Tutorial. LoadBirdFlocks looks for
// birds.val. Without it the list stays empty. Each flock node gives a home point (ground at pt plus hit),
// a bird count and movement settings. The seven tables have 3 to 5 flocks each, with 1 to 20 birds per flock.
// Each flock inherits model1 from base_flock. The loader checks model0 through model3, skipping missing keys.
// A new world serial resets the flocks. An invisible leader starts at home. The birds start scattered around
// it, each within bird_rad / 4 on each axis. They keep their starting heights throughout the flight.
// UpdateFlocks moves the leader first at constant speed around home. The birds follow its new position,
// speeding up with squared horizontal distance up to bird_speed_max. They turn one way regardless of which
// side the target is on. Time comes from the physics clock. If it goes backwards, use one tick.
// DrawBirds faces each model along its velocity. FreeFlocks unloads the models and deletes the flocks.
// Talks to: efxman, world, ground, valtable, model, graf, groundvis.
#include "game/mem.h"
#include "game/physics.h"
#include "game/simplearray.h"
#include "game/vecmul.h"
#include <string.h>
#include "game/birds.h"

#include "game/rmtx.h"
#include "game/common.h"
#include "game/v2ops.h"
#include "game/vec3_inl.h"
#include "game/model.h"
#include "game/efxman.h"
#include "game/ground.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/clamp01.h"
#include <math.h>
#include "game/v2.h"



// Four movement parameters copied together as 16 bytes. The position is stored separately.
struct BoidDesc {
    // Horizontal distance scale. Speed uses squared distance. Random turn gain ramps from radius / 3 to radius.
    f32 radius;    // offset 0x0
    // Turn limit in degrees per second. Distance and a random factor scale it. Close alignment can suppress it.
    f32 turn;      // offset 0x4
    // Speed next to the target, and the starting speed.
    f32 speedMin;  // offset 0x8
    // Speed at radius from the target and beyond.
    f32 speedMax;  // offset 0xC
};

struct Boid {
    RVec3 pos;      // offset 0x0
    RVec3 vel;      // offset 0xC
    // Its movement values: the flock_ ones for the leader, the bird_ ones for the rest.
    BoidDesc desc;  // offset 0x18
};

namespace {
struct Flock {
    Flock(ValueNode* n);
    ~Flock(void);
    void Draw(void);
    void Update(void);
    void Init(void);
    // Leader that steers toward pt and that the birds steer toward; not drawn.
    Boid lead;           // offset 0x0
    // Handles of "model0" to "model3", as present; the birds use them in turn.
    FixedSimpleArray<s32, 4> models;  // offset 0x28
    // "flock_rad" (default 100): the leader's radius.
    f32 flockRad;        // offset 0x44
    // "bird_rad" (default 30): the birds' radius; they start within a quarter of it of the leader per axis.
    f32 birdRad;         // offset 0x48
    // "flock_speed" (default 20): the leader's speed, both minimum and maximum.
    f32 flockSpeed;      // offset 0x4C
    // "bird_speed_min" (default 30): the birds' speedMin.
    f32 birdSpeedMin;    // offset 0x50
    // "bird_speed_max" (default 70): the birds' speedMax.
    f32 birdSpeedMax;    // offset 0x54
    // "flock_turn" (default 45): the leader's turn rate in degrees per second.
    f32 flockTurn;       // offset 0x58
    // "bird_turn" (default 180): the birds' turn rate in degrees per second.
    f32 birdTurn;        // offset 0x5C
    // Home point: "pt" on the ground raised by "hit"; the leader starts there and steers toward it.
    RVec3 pt;             // offset 0x60
    FixedSimpleArray<Boid, 32> birds;  // offset 0x6C
};
}

FixedSimpleArray<Flock*, 10> gBirdFlocks;
f32 gBirdFrameTime;  // frame time
f32 gBirdLastTime;  // last time

// Copies the movement settings and starting position separately for the leader and each follower.
static inline void InitBoid(Boid* bird, const BoidDesc* d, const RVec3& pos) {
    memcpy(&bird->desc, d, sizeof(bird->desc));
    bird->pos.x = pos.x;
    bird->pos.y = pos.y;
    bird->pos.z = pos.z;
    bird->vel.Set(EfxRandomFloat(-10.0f, 10.0f), 0.0f, EfxRandomFloat(-10.0f, 10.0f));
    if (FAbs(GetVec3SquaredLength(bird->vel)) <= FLT_EPSILON) {
        bird->vel.x = 1.0f;
    }
    PSVECNormalize(&bird->vel, &bird->vel);
    f32 speed = bird->desc.speedMin;
    ScaleVector(&bird->vel, bird->vel, speed);
}

// Builds a flock from a "flock" node: up to four models, the "birds" count, pt on the ground raised by "hit", and
// the radius, speed and turn values. (LoadBirdFlocks creates it.)
inline Flock::Flock(ValueNode* node) {
    int i;
    models.Clear();
    for (i = 0; i < models.cap; i++) {
        char key[64];
        SafeSprintf(key, 64, "model%d", i);
        if (node->Has(key)) {
            models.Push(mrModelLoad(node->GetValue(key), 0, 0));
        }
    }
    birds.Clear();
    int bird_count = node->GetIntValue("birds");
    for (i = 0; i < bird_count; i++) {
        birds.Add();
    }
    V2C p = node->GetPoint("pt");
    FromGround(&pt, &p);
    f32 hit = node->GetFloat("hit");
    s16 h[2];
    ResetGroundHint(h);
    SnapToGroundWithHint(h, &pt);
    pt.y = pt.y + hit;
    flockRad = node->GetFloat("flock_rad", 100.0f);
    birdRad = node->GetFloat("bird_rad", 30.0f);
    flockSpeed = node->GetFloat("flock_speed", 20.0f);
    birdSpeedMin = node->GetFloat("bird_speed_min", 30.0f);
    birdSpeedMax = node->GetFloat("bird_speed_max", 70.0f);
    flockTurn = node->GetFloat("flock_turn", 45.0f);
    birdTurn = node->GetFloat("bird_turn", 180.0f);
}

// Empties gBirdFlocks, then fills it with a Flock for each "flock" table in birds.val when that loads
// (LoadAllEffects calls it).
void LoadBirdFlocks(void) {
    gBirdFlocks.Clear();
    ValueTable* table = TryLoadValueTable("birds.val");
    if (table) {
        int next = 0;
        ValueNode* node = table->GetChild(next++);
        int count = 0;
        while (node) {
            if (!strcasecmp(node->GetName(), "flock")) {
                *gBirdFlocks.Add() = new ("flock") Flock(node);
                count++;
            }
            node = table->GetChild(next);
            next++;
        }
        DebugPrint("Birds: loaded %d flocks", count);
        FreeValueTable(table);
    }
}

// FreeFlocks unloads each flock's models here, then clears its model and bird lists.
inline Flock::~Flock(void) {
    for (int j = 0; j < models.count; j++) {
        mrModelUnload(models[j]);
    }
    models.Clear();
    birds.Clear();
}

// Deletes each flock in gBirdFlocks and clears the array.
void FreeFlocks(void) {
    for (int i = 0; i < gBirdFlocks.count; i++) {
        delete gBirdFlocks[i];
    }
    gBirdFlocks.Clear();
}

// Starts the lead boid at pt and each bird within birdRad / 4 of it per axis, each with its flock or bird values
// and a random x-z heading at its speedMin. (InitBirdFlocks calls it.)
inline void Flock::Init(void) {
    Boid* bird;
    BoidDesc desc;
    RVec3 pos;
    memset(&desc, 0, 0);  // size 0: clears nothing; all four fields are set below
    pos = pt;
    desc.turn = flockTurn;
    desc.radius = flockRad;
    desc.speedMax = flockSpeed;
    desc.speedMin = flockSpeed;
    InitBoid(&lead, &desc, pos);
    desc.turn = birdTurn;
    desc.radius = birdRad;
    desc.speedMax = birdSpeedMax;
    desc.speedMin = birdSpeedMin;
    f32 r = birdRad / 4.0f;
    for (int j = 0; j < birds.count; j++) {
        bird = &birds[j];
        RVec3 off(EfxRandomFloat(-r, r), EfxRandomFloat(-r, r), EfxRandomFloat(-r, r));
        AddVec(&pos, &lead.pos, &off);
        InitBoid(bird, &desc, pos);
    }
}

// Reinitializes each loaded flock, placing its birds at random offsets from the leader.
void InitBirdFlocks(void) {
    for (int i = 0; i < gBirdFlocks.count; i++) {
        gBirdFlocks[i]->Init();
    }
}

// Turns a bird in the x-z plane and moves it; the turn is always the same way, whichever side the target is on. The
// turn is a random fraction (none when pointing within 3 degrees of the target and farther than half the radius),
// scaled by the squared distance (from 0 at (radius / 3) squared up to full at radius squared), times the turn rate
// and the frame time; speed goes from speedMin to speedMax as the squared distance goes from 0 to radius squared.
inline void UpdateBoid(Boid* bird, const RVec3* target) {
    V2 dir;
    dir.x = bird->vel.x;
    dir.y = bird->vel.z;
    f32 inv = 1.0f / (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    dir.x *= inv;
    dir.y *= inv;
    V2 to;
    f32 p[2];
    f32 goal[2];
    p[0] = bird->pos.x;
    p[1] = bird->pos.z;
    goal[0] = target->x;
    goal[1] = target->z;
    to.x = goal[0] - p[0];
    to.y = goal[1] - p[1];
    f32 d2 = to.x * to.x + to.y * to.y;
    if (!(FAbs(d2) <= FLT_EPSILON)) {
        f32 k = 1.0f / (f32)sqrt(d2);
        to.x *= k;
        to.y *= k;
    }
    f32 steer;
    f32 dot = Dot(&to, &dir);
    steer = EfxRandomFloat(0.0f, 1.0f);
    f32 half = bird->desc.radius / 2.0f;
    if (d2 > Sq(half) && dot > (f32)cos(DegToRad(3.0f))) {
        steer = 0.0f;
    }
    steer = gBirdFrameTime * (LerpRange(Sq(bird->desc.radius / 3.0f), Sq(bird->desc.radius), 0.0f, steer, d2) *
                              (DegToRad(bird->desc.turn)));
    f32 c = cos(steer);
    f32 s = sin(steer);
    Mat3 m;
    m.x.x = c;
    m.x.y = 0.0f;
    m.x.z = -s;
    m.y.x = 0.0f;
    m.y.y = 1.0f;
    m.y.z = 0.0f;
    m.z.x = s;
    m.z.y = 0.0f;
    m.z.z = c;
    MulVecM(&bird->vel, &bird->vel, &m);
    PSVECNormalize(&bird->vel, &bird->vel);
    f32 spd = LerpRange(0.0f, Sq(bird->desc.radius), bird->desc.speedMin, bird->desc.speedMax, d2);
    ScaleVector(&bird->vel, bird->vel, spd);
    f32 dt = gBirdFrameTime;
    bird->pos.AddScaled(bird->vel, dt);
}

// Updates the leader with pt as its target, then uses the leader's new position as each bird's target.
inline void Flock::Update(void) {
    UpdateBoid(&lead, &pt);
    for (int j = 0; j < birds.Count(); j++) {
        UpdateBoid(birds.At(j), &lead.pos);
    }
}

// UpdateAllEfx steps each flock by elapsed physics time, or one frame if the clock went back.
// The leader uses pt and flies at flockSpeed. Followers use the leader's position and vary speed with
// squared horizontal distance. For both, this distance scales a one-way random turn from zero at radius/3
// to full at radius. Beyond half the radius, facing within 3 degrees of the target stops the turn.
void UpdateFlocks(void) {
    f32 now = gPhysicsTime;
    gBirdFrameTime = now - gBirdLastTime;
    if (now < gBirdLastTime) {
        gBirdFrameTime = kFrameTime;
    }
    gBirdLastTime = now;
    for (int i = 0; i < gBirdFlocks.count; i++) {
        gBirdFlocks[i]->Update();
    }
}

// Draws each bird's model (the models are used in turn) facing along its velocity, with up as (0, 1, 0).
inline void Flock::Draw(void) {
    Boid* bird;
    for (int j = 0; j < birds.count; j++) {
        bird = &birds[j];
        ValMatrix frame;
        frame.pos.x = bird->pos.x;
        frame.pos.y = bird->pos.y;
        frame.pos.z = bird->pos.z;
        frame.rot.z.x = bird->vel.x;
        frame.rot.z.y = bird->vel.y;
        frame.rot.z.z = bird->vel.z;
        if (FAbs(GetVec3SquaredLength(frame.rot.z)) <= FLT_EPSILON) {
            frame.rot.z.x = 0.0f;
            frame.rot.z.y = 0.0f;
            frame.rot.z.z = 1.0f;
        }
        PSVECNormalize(&frame.rot.z, &frame.rot.z);
        frame.rot.y.x = 0.0f;
        frame.rot.y.y = 1.0f;
        frame.rot.y.z = 0.0f;
        PSVECCrossProduct(&frame.rot.y, &frame.rot.z, &frame.rot.x);
        DrawWholeModel(models[j % models.count], &frame);
    }
}

// Draws every flock, cycling through its models in bird order.
void DrawBirds(void) {
    for (int i = 0; i < gBirdFlocks.count; i++) {
        gBirdFlocks[i]->Draw();
    }
}
