// Birds (0x802A81F0-0x802A8FEC): flocks from "birds.val". Each flock has a leader boid that wanders around a
// ground point and up to 32 birds that follow it; a boid turns toward its target at a turn rate scaled by its
// distance band and speeds up the farther it is. Drawn with up to four bird models. Names are guesses apart
// from the strings.
// Part of the effects systems (InitBirdFlocks, UpdateFlocks, DrawBirds).
// Talks to: efxman (driven from there), ground, model, valtable.
#include "game/vecmul.h"
#include <string.h>

#include "game/rmtx.h"
#include "game/common.h"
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

extern "C" {
int SnapToGroundWithHint(s16* h, void* pos);
void* mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(void* model);
void DrawWholeModel(void* model, const void* frame);
}

void* operator new(size_t size, const char* name);
void operator delete(void* p);

extern f32 gPhysicsTime;    // time
extern f32 __float_epsilon[];  // FLT_EPSILON

// BirdVec: rvec.h's RVec3.
// Struct boundary unproven: 16-byte copied movement configuration; position is separate.
struct BoidDesc {
    f32 radius;    // offset 0x0
    f32 turn;      // offset 0x4
    f32 speedMin;  // offset 0x8
    f32 speedMax;  // offset 0xC
};

struct Boid {
    RVec3 pos;      // offset 0x0
    RVec3 vel;      // offset 0xC
    BoidDesc desc;  // offset 0x18
};


struct ModelVec {
    ~ModelVec(void) {
        if (this) {
            data = 0;
            n = 0;
            cap = 0;
        }
    }
    void** data;  // offset 0x0
    s32 n;        // offset 0x4
    s32 cap;      // offset 0x8
};

struct BoidVec {
    ~BoidVec(void) {
        if (this) {
            data = 0;
            n = 0;
            cap = 0;
        }
    }
    Boid* data;  // offset 0x0
    s32 n;       // offset 0x4
    s32 cap;     // offset 0x8
};

namespace {
struct Flock {
    Flock(ValueNode* n);
    ~Flock(void);
    void Draw(void);
    void SetXZ(const ValPoint& r) {
        ValPoint p = r;
        pt.x = p.x;
        pt.y = 0.0f;
        pt.z = p.y;
    }
    Boid lead;           // offset 0x0
    ModelVec models;     // offset 0x28
    void* modelBuf[4];   // offset 0x34
    f32 flockRad;        // offset 0x44
    f32 birdRad;         // offset 0x48
    f32 flockSpeed;      // offset 0x4C
    f32 birdSpeedMin;    // offset 0x50
    f32 birdSpeedMax;    // offset 0x54
    f32 flockTurn;       // offset 0x58
    f32 birdTurn;        // offset 0x5C
    RVec3 pt;             // offset 0x60
    BoidVec birds;       // offset 0x6C
    Boid birdBuf[32];    // offset 0x78
};
}

struct FlockList {
    FlockList(void) {
        data = buf;
        cap = 10;
        n = 0;
    }
    ~FlockList(void) {
        if (this) {
            data = 0;
            n = 0;
            cap = 0;
        }
    }
    Flock** data;   // offset 0x0
    s32 n;          // offset 0x4
    s32 cap;        // offset 0x8
    Flock* buf[10]; // offset 0xC
};

FlockList gBirdFlocks;
f32 gBirdFrameTime;  // frame time
f32 gBirdLastTime;  // last time

// Helper signature/name unproven: independent configuration and position input.
static inline void InitBoid(Boid* bird, const BoidDesc* d, const RVec3& pos) {
    memcpy(&bird->desc, d, sizeof(bird->desc));
    bird->pos.x = pos.x;
    bird->pos.y = pos.y;
    bird->pos.z = pos.z;
    bird->vel.Set(EfxRandomFloat(-10.0f, 10.0f), 0.0f, EfxRandomFloat(-10.0f, 10.0f));
    if ((f32)__fabs(PSVECDotProduct(&bird->vel, &bird->vel)) <= __float_epsilon[0]) {
        bird->vel.x = 1.0f;
    }
    PSVECNormalize(&bird->vel, &bird->vel);
    f32 speed = bird->desc.speedMin;
    bird->vel.x *= speed;
    bird->vel.y *= speed;
    bird->vel.z *= speed;
}

extern "C" {

void UpdateBoid(Boid* bird, const RVec3* target);
s32 GetFlockBirdCount(BoidVec* v);
Boid* GetBoidAt(BoidVec* v, int i);

inline Flock::Flock(ValueNode* node) {
    int i;
    models.data = modelBuf;
    models.cap = 4;
    birds.data = birdBuf;
    birds.cap = 32;
    birds.n = 0;
    models.n = 0;
    for (i = 0; i < models.cap; i++) {
        char key[64];
        SafeSprintf(key, 64, "model%d", i);
        if (node->Has(key)) {
            models.data[models.n++] = mrModelLoad(node->GetValue(key), 0, 0);
        }
    }
    birds.n = 0;
    int bird_count = node->GetIntValue("birds");
    for (i = 0; i < bird_count; i++) {
        birds.n++;
    }
    SetXZ(node->GetPoint("pt"));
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

void LoadBirdFlocks(void) {
    int i;
    gBirdFlocks.n = 0;
    ValueTable* table = TryLoadValueTable("birds.val");
    if (table) {
        int next = 0;
        ValueNode* node = table->GetChild(next++);
        int count = 0;
        while (node) {
            if (!strcasecmp(node->GetName(), "flock")) {
                Flock** slot = &gBirdFlocks.data[gBirdFlocks.n++];
                *slot = new ("flock") Flock(node);
                count++;
            }
            node = table->GetChild(next);
            next++;
        }
        DebugPrint("Birds: loaded %d flocks", count);
        FreeValueTable(table);
    }
}

inline Flock::~Flock(void) {
    for (int j = 0; j < models.n; j++) {
        mrModelUnload(models.data[j]);
    }
    models.n = 0;
    birds.n = 0;
}

void FreeFlocks(void) {
    for (int i = 0; i < gBirdFlocks.n; i++) {
        delete gBirdFlocks.data[i];
    }
    gBirdFlocks.n = 0;
}

}


extern "C" {

// Shared flock lookup for initialization, simulation and drawing.
static inline Flock* FlockAt(int i) {
    return gBirdFlocks.data[i];
}

// Helper name unproven: alias-safe vector sum, like MulM below.
static inline void AddPosition(RVec3* out, const RVec3& p, const RVec3& off) {
    f32 x = p.x + off.x;
    f32 y = p.y + off.y;
    f32 z = p.z + off.z;
    out->x = x;
    out->y = y;
    out->z = z;
}

void InitBirdFlocks(void) {
    RVec3 off;
    RVec3 pos;
    // Struct name/layout unproven: actual inner-loop index and current boid.
    struct BirdCursor { int index; Boid* boid; } cursor;
    f32 r;
    int i;
    for (i = 0; i < gBirdFlocks.n; i++) {
        Flock* flock;
        BoidDesc desc;
        flock = FlockAt(i);
        memset(&desc, 0, 0);
        pos = flock->pt;
        desc.turn = flock->flockTurn;
        desc.radius = flock->flockRad;
        desc.speedMax = flock->flockSpeed;
        desc.speedMin = flock->flockSpeed;
        InitBoid(&flock->lead, &desc, pos);
        desc.turn = flock->birdTurn;
        desc.radius = flock->birdRad;
        desc.speedMax = flock->birdSpeedMax;
        desc.speedMin = flock->birdSpeedMin;
        r = flock->birdRad / 4.0f;
        for (cursor.index = 0; cursor.index < flock->birds.n; cursor.index++) {
            cursor.boid = &flock->birds.data[cursor.index];
            off.Set(EfxRandomFloat(-r, r), EfxRandomFloat(-r, r), EfxRandomFloat(-r, r));
            AddPosition(&pos, flock->lead.pos, off);
            InitBoid(cursor.boid, &desc, pos);
        }
    }
}

void UpdateFlocks(void) {
    struct { int j; Flock* f; } cur;  /* Struct unproven: j and f as fields of a small local (MWCC numbers the fields as temps) */
    f32 now = gPhysicsTime;
    gBirdFrameTime = now - gBirdLastTime;
    if (now < gBirdLastTime) {
        gBirdFrameTime = 1.0f / 59.94f;
    }
    gBirdLastTime = now;
    for (int i = 0; i < gBirdFlocks.n; i++) {
        cur.f = FlockAt(i);
        UpdateBoid(&cur.f->lead, &cur.f->pt);
        for (cur.j = 0; cur.j < GetFlockBirdCount(&cur.f->birds); cur.j++) {
            UpdateBoid(GetBoidAt(&cur.f->birds, cur.j), &cur.f->lead.pos);
        }
    }
}

s32 GetFlockBirdCount(BoidVec* v) { return v->n; }

Boid* GetBoidAt(BoidVec* v, int i) { return &v->data[i]; }


void UpdateBoid(Boid* bird, const RVec3* target) {
    f32 dir[2];
    dir[0] = bird->vel.x;
    dir[1] = bird->vel.z;
    f32 inv = 1.0f / (f32)sqrt(dir[0] * dir[0] + dir[1] * dir[1]);
    dir[0] *= inv;
    dir[1] *= inv;
    f32 to[2];
    f32 p[2];
    f32 goal[2];
    p[0] = bird->pos.x;
    p[1] = bird->pos.z;
    goal[0] = target->x;
    goal[1] = target->z;
    to[0] = goal[0] - p[0];
    to[1] = goal[1] - p[1];
    f32 d2 = to[0] * to[0] + to[1] * to[1];
    if (!((f32)__fabs(d2) <= __float_epsilon[0])) {
        f32 k = 1.0f / (f32)sqrt(d2);
        to[0] *= k;
        to[1] *= k;
    }
    f32 steer;
    f32 directionZ = dir[1];
    f32 directionX = dir[0];
    f32 dot = to[0] * directionX + to[1] * directionZ;
    steer = EfxRandomFloat(0.0f, 1.0f);
    f32 half = bird->desc.radius / 2.0f;
    if (d2 > half * half && dot > (f32)cos(DegToRad(3.0f))) {
        steer = 0.0f;
    }
    steer = gBirdFrameTime * (LerpRange(Sq(bird->desc.radius / 3.0f), Sq(bird->desc.radius), 0.0f, steer, d2) * (DegToRad(bird->desc.turn)));
    f32 c = cos(steer);
    f32 s = sin(steer);
    f32 m[9];
    m[0] = c;
    m[1] = 0.0f;
    m[2] = -s;
    m[3] = 0.0f;
    m[4] = 1.0f;
    m[5] = 0.0f;
    m[6] = s;
    m[7] = 0.0f;
    m[8] = c;
    RotateVector(&bird->vel, m, &bird->vel);
    PSVECNormalize(&bird->vel, &bird->vel);
    f32 spd = LerpClamped(bird->desc.speedMin, bird->desc.speedMax, InvLerp(0.0f, Sq(bird->desc.radius), d2));
    bird->vel.x *= spd;
    bird->vel.y *= spd;
    bird->vel.z *= spd;
    f32 dt = gBirdFrameTime;
    bird->pos.x += bird->vel.x * dt;
    bird->pos.y += bird->vel.y * dt;
    bird->pos.z += bird->vel.z * dt;
}

}
inline void Flock::Draw(void) {
    Boid* bird;
    for (int j = 0; j < birds.n; j++) {
        bird = &birds.data[j];
        RMtx frame;
        frame.pos.x = bird->pos.x;
        frame.pos.y = bird->pos.y;
        frame.pos.z = bird->pos.z;
        frame.rot.z.x = bird->vel.x;
        frame.rot.z.y = bird->vel.y;
        frame.rot.z.z = bird->vel.z;
        if ((f32)__fabs(PSVECDotProduct(&frame.rot.z, &frame.rot.z)) <= __float_epsilon[0]) {
            frame.rot.z.x = 0.0f;
            frame.rot.z.y = 0.0f;
            frame.rot.z.z = 1.0f;
        }
        PSVECNormalize(&frame.rot.z, &frame.rot.z);
        frame.rot.y.x = 0.0f;
        frame.rot.y.y = 1.0f;
        frame.rot.y.z = 0.0f;
        PSVECCrossProduct(&frame.rot.y, &frame.rot.z, &frame.rot.x);
        DrawWholeModel(models.data[j % models.n], &frame);
    }
}

extern "C" {
void DrawBirds(void) {
    for (int i = 0; i < gBirdFlocks.n; i++) {
        FlockAt(i)->Draw();
    }
}

}  // extern "C"
