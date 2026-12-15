// Fire effects (0x80297D5C-0x8029C1C4): engine fires, ground (ring) fires under burning cars,
// the big ring fires, boost flames from the rear wheels, exhaust backfire torches drawn as
// textured cross quads, and event-driven torch fires. Names are guesses apart from the
// allocation tags, value keys, file names and messages.
// Talks to: efxman, event, partman, mrender, texture, ground.
#include <string.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/random.h"
#include "game/world.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/tadds.h"
#include "game/partparams.h"
#include "game/vecmatrix.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/rvec.h"
#include <math.h>

// Car state as returned per car index.
struct FireCar {
    Mat3 axes;    // offset 0x0
    Vec pos;      // offset 0x24
    s16 hint;     // offset 0x30
    Vec vel;      // offset 0x34
    u8 pad40[0x50 - 0x40];
    f32 speed;  // offset 0x50
    u8 pad54[0x58 - 0x54];
    f32 boost;  // offset 0x58
    s32 state;  // offset 0x5C
    u8 pad60[0x70 - 0x60];
    struct {
        Vec pos;  // offset 0x0
        u8 padC[0x3C - 0xC];
    } wheels[4];  // offset 0x70
};

struct FireCarEntry {
    FireCar* car;  // offset 0x0
    s32 index;     // offset 0x4
    f32 dist;      // offset 0x8
    u8 active;     // offset 0xC
};

// FireMtx: vecmatrix.h's VecMatrix.
// TorchPart: common.h's PlainValMatrix.


struct FireOpts {
    s32 unk0;
    u32 mode;  // offset 0x4
};


#include "game/fxseq.h"
#include "game/clamp01.h"
#include "game/tscale.h"
#include "game/vecmul.h"

f32 Dot(float, float, float, float, float, float);
extern "C" {
void TransformPointByMtx(Vec* out, const ValVec3* v, const void* m);
FireOpts* GetWorldRaceOpts(void);
void BeginProfileZone(const char* a, const char* b);
void EndProfileZone(void);
int SnapToGroundWithHint(s16* h, Vec* pos);
s32 GetCarSecondLodModel(void* model);
void RegisterEventHandler(int (*h)(const void* ev), u8 type);
void EventUnInstallHandler(int (*h)(const void* ev));
const FireCar* GetEfxCar(s32 i);
void RegisterEfxCallback(void (*cb)(const FireCarEntry* e, int n));
int CheckEffectKeyExists(EfxInfo* model, const char* name);
ValueNode* FindEffectNode(EfxInfo* model, const char* name);
ValVec3 GetEffectNodeVector(const EfxInfo* model, const char* node, const char* key);
ValVec3 GetNodeVector3(const EfxInfo* model, const char* node, const char* key, ValVec3 def);
const PlainValMatrix* GetCarExhaustFrame(EfxInfo* model, int exhaust_index);
EfxInfo* GetEffectInfo(s32 i);
void SpawnLargeFireSmoke(const Vec* p, const Vec* v);
void SpawnSmallFireSmoke(const Vec* p, const Vec* v);
void* CreateParticleSystem(PartParams* desc, const char* name, const char* tex);
void DestroyParticleSystem(void* e);
void EmitParticles(void* e, const Vec* p, const Vec* v);
const VecMatrix* GetCameraMatrix(void);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
f32 SwapTexLodBias(f32 lod);
}
void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern void* gCarModels[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON






#include "game/mat3_inl.h"
#include "game/eventtype.h"

// Ground fire patches: a parallelogram of flames snapped to the ground.
struct FireRing {
    Vec p0;     // offset 0x0
    Vec e1;     // offset 0xC
    Vec e2;     // offset 0x18
    f32 life;   // offset 0x24
    u8 active;  // offset 0x28
};

class RingFireMan {
public:
    ~RingFireMan(void);
    void Reset(void);
    void Update(void);
    int Add(const Vec* p, const Vec* e1, const Vec* e2, s16 hint, f32 life);
    void Remove(int ring_index);
    void Move(int ring_index, const Vec* pos, const Vec* e1, const Vec* e2, s16 hint);
    int Snap(FireRing* ring, const Vec* pos, const Vec* d1, const Vec* d2, s16* hint);
    void Tick(FireRing* ring, f32 dt);
    FireRing* FindFree(void);

    FireRing rings[4];  // offset 0x0
    void* emitter;      // offset 0xB0
};

// The scorch decals left by the ground fires.
struct RingSlot {
    s32 id;      // offset 0x0
    Vec pts[4];  // offset 0x4
    s32 state;   // offset 0x34
    f32 time;    // offset 0x38
    f32 alpha;   // offset 0x3C
};

class RingSlots {
public:
    ~RingSlots(void);
    void Add(int id, const Vec* p, const Vec* e1, const Vec* e2, s16 hint);
    void Remove(int id);
    void Reset(void);
    void Update(void);
    void Draw(void);
    int FindSlot(int* out);
    RingSlot* Find(int id);
    void DrawSlot(int slot_index);

    RingSlot slots[4];  // offset 0x0
    s32 tex;            // offset 0x100
};

struct EngineEntry {
    EngineEntry(void);
    ValVec3 pos;     // offset 0x0
    ValVec3 spread;  // offset 0xC
    u8 has;          // offset 0x18
    u8 on;           // offset 0x19
    f32 t;           // offset 0x1C
};

class EngineFireMan {
public:
    EngineFireMan(void);
    ~EngineFireMan(void);
    void Reset(void);
    void Update(void);
    void Draw(void);
    void Set(int car_index, u8 on);
    void Emit(EngineEntry* engine);

    EngineEntry* cars;  // offset 0x0
    void* emitter;      // offset 0x4
    FXSequence* seq;    // offset 0x8
};

struct BigRing {
    void* emitter;  // offset 0x0
    Vec pts[12];    // offset 0x4
    s32 count;      // offset 0x94
    f32 t;          // offset 0x98
};

class BigRingMan {
public:
    ~BigRingMan(void);
    void Reset(void);
    void Update(void);
    void Spawn(const FireCar* car, f32 radius);
    void Make(BigRing* ring, const FireCar* car, f32 radius);
    void Free(BigRing* ring);
    void Tick(BigRing* ring, f32 now);

    BigRing rings[2];  // offset 0x0
    s32 count;         // offset 0x138
};

class GroundFire {
public:
    ~GroundFire(void) {}
    void Reset(void);
    void Update(void);
    void Toggle(int car_index, int on);
    int Moved(const FireCar* c);
    void Corners(Vec* center, Vec* e1, Vec* e2);
    void Start(int idx);
    void Refresh(const FireCar* c);

    VecMatrix m;  // offset 0x0
    Vec off;    // offset 0x30
    s32 car;    // offset 0x3C
    s32 ring;   // offset 0x40
};

struct BoostEntry {
    Vec pts[2];  // offset 0x0
    u8 pad18[0x24 - 0x18];
    f32 t;      // offset 0x24
    u8 active;  // offset 0x28
};

class BoostFireMan {
public:
    BoostEntry* Entry(int i) { return &entries[i]; }  /* Helper name unproven */
    BoostFireMan(void);
    ~BoostFireMan(void);
    void SetT(int car_index);
    void SetActive(int car_index);
    void Reset(void);
    void Update(int car_index, const FireCar* car, f32 dt, f32 dist);
    void Calc(int car_index, const FireCar* car);

    BoostEntry entries[8];  // offset 0x0
    void* emitter;          // offset 0x160
};

struct TorchEntry {
    Mat3 rot;    // offset 0x0
    Vec pos;     // offset 0x24
    f32 len;     // offset 0x30
    u8 frame;    // offset 0x34
    u8 on;       // offset 0x35
};

class ExhaustTorchMan {
public:
    void TransformTorchPart(int car_index, const PlainValMatrix* part);
public:
public:
    ExhaustTorchMan(void);
    ~ExhaustTorchMan(void);
    void Reset(void);
    void Draw(void);
    void Set(int car_index, const PlainValMatrix* part);
    void CellUV(int idx, f32* u0, f32* u1, f32* v0, f32* v1);
    void Load(void);
    void DrawEdge(const Vec* center, int frame, const Vec* right, const Vec* up, f32 len);
    void DrawFace(const TorchEntry* torch_entry, int frame, f32 len);
    void DrawEdges(void);
    void DrawFaces(void);

    TorchEntry entries[8];  // offset 0x0
    f32 sizes[8];           // offset 0x1C0
    s32 count;              // offset 0x1E0
    s32 faceTex;            // offset 0x1E4
    s32 edgeTex;            // offset 0x1E8
    s32 grid;               // offset 0x1EC
    s32 shift;              // offset 0x1F0
    s32 unk1F4;             // offset 0x1F4
    f32 cell;               // offset 0x1F8
};

struct BackfireEntry {
    u32 state;             // offset 0x0
    f32 a;                 // offset 0x4
    f32 b;                 // offset 0x8
    s32 c;                 // offset 0xC
    const PlainValMatrix* d;    // offset 0x10
};

struct BackfireEvt {
    s32 car;   // offset 0x0
    f32 x;     // offset 0x4
    s32 unk8;  // offset 0x8
    s32 mode;  // offset 0xC
    int Car(void) const { return car; }  /* Helper name unproven */
};

class BackfireMan {
public:
    void Fire(const BackfireEvt* ev);
public:
    BackfireMan(void);
    ~BackfireMan(void);
    void Reset(void);
    void Draw(void);
    void Event(const BackfireEvt* ev);
    void Tick(int car_index, int on);

    ExhaustTorchMan* torch;     // offset 0x0
    BackfireEntry entries[8];   // offset 0x4
};

struct TorchFire {
    ValVec3 pos;  // offset 0x0
    u32 key;      // offset 0xC
    u8 on;        // offset 0x10
};

class TorchFireMan {
public:
    TorchFireMan(void);
    ~TorchFireMan(void);
    void Reset(void);
    void Update(void);
    void Add(const TorchFire* ev);
    void InitEmitter(void);

    void* emitter;          // offset 0x0
    TorchFire entries[8];   // offset 0x4
    s32 count;              // offset 0xA4
};

RingFireMan* gRingFireMan;
RingSlots* gRingSlots;
EngineFireMan* gEngineFireManager;
BigRingMan* gBigRingMan;
GroundFire* gGroundFire;
BoostFireMan* gBoostFireManager;
BackfireMan* gBackfireManager;
TorchFireMan* gTorchFireManager;
void* gTorchFireParticles;  // torch emitter

// Passed with the system name to BeginProfileZone, an empty stub in this build (ground.cpp), so
// "owner" is read from the string itself (a developer's name), not from any use.
const char* gFireOwnerName = "Andrew";
const char* lbl_8055CA7C = "fire";
const char* gFireTextureName = "firefull.tex";
const char* gBigFireFaceTexture = "bfface.tex";
const char* gBigFireEdgeTexture = "bfedge.tex";
// Unused in ET: only its texture name survives in .data.
static const char* FireBaseTex(void) { return "firebase.tex"; }  /* Helper name unproven */
const char* gBoostFireTextureName = "fireboost.tex";

static const int gBackfireFrameOrder[8] = {0, 7, 3, 2, 5, 4, 6, 1};

extern "C" {
int HandleBackfireEvent(const void* ev);
int HandleEventSetT(const void* ev);
int HandleBoostFireEvent(const void* ev);
void UpdateFireCarEffects(const FireCarEntry* car_entry, int n);
int HandleFireEvent(const void* ev);

int GetExactSquareRoot(s32* out, int n) {
    for (int i = 1; i < 16; i++) {
        if (n == i * i) {
            *out = i;
            return 1;
        }
    }
    return 0;
}

int GetExactLog2(s32* out, int n) {
    for (int i = 0; i < 10; i++) {
        if (1 << i == n) {
            *out = i;
            return 1;
        }
    }
    return 0;
}

void InitializeFireParticles(PartParams* e) {
    e->maxParticles = 0xC0;
    e->maxLife = 1.0f;
    e->spewRate = 0.25f;
    e->type = 1;
    e->spread = ValV3(0.5f, 0.25f, 0.5f);
    e->velScale = ValV3(1.0f, 1.0f, 1.0f);
    e->upKick = 0.0f;
    e->gravity = -0.05f;
    e->sizeRamp = 1.0f;
    e->sizeConst = 1.25f;
    e->alphaRamp = -3.0f;
    e->alphaConst = 3.0f;
    e->blueRamp = -0.4f;
    e->greenRamp = -0.4f;
    e->redRamp = -0.4f;
    e->blueConst = 0.6f;
    e->greenConst = 0.6f;
    e->redConst = 0.6f;
    e->animRamp = 1.0f;
    e->frames = 0x40;
    e->randomFrame = 1;
    e->priority = 2;
    e->unk89 = 1;
}

void InitializeTorchFire(void) {
    PartParams particles;
    InitializeFireParticles(&particles);
    gTorchFireParticles = CreateParticleSystem(&particles, "torch fire", gFireTextureName);
}

void fn_80297ED4(void) {}

void InitializeFireSystems(void) {
    gEngineFireManager = new ("EngineFireMan") EngineFireMan;
    gBackfireManager = new ("BackfireMan") BackfireMan;
    gTorchFireManager = new ("TorchFireMan") TorchFireMan;
    gBoostFireManager = new ("BoostFireMan") BoostFireMan;
    if (GetWorldRaceOpts()->mode == kEventZone) {
        InitializeTorchFire();
    } else {
        gTorchFireParticles = 0;
    }
    RegisterEfxCallback(UpdateFireCarEffects);
}

void ReleaseFireResources(void) {
    if (gTorchFireParticles) {
        DestroyParticleSystem(gTorchFireParticles);
        gTorchFireParticles = 0;
    }
    if (gBoostFireManager) {
        delete gBoostFireManager;
        gBoostFireManager = 0;
    }
    if (gGroundFire) {
        delete gGroundFire;
        gGroundFire = 0;
    }
    if (gBigRingMan) {
        delete gBigRingMan;
        gBigRingMan = 0;
    }
    if (gRingSlots) {
        delete gRingSlots;
        gRingSlots = 0;
    }
    if (gRingFireMan) {
        delete gRingFireMan;
        gRingFireMan = 0;
    }
    delete gTorchFireManager;
    gTorchFireManager = 0;
    delete gBackfireManager;
    gBackfireManager = 0;
    delete gEngineFireManager;
    gEngineFireManager = 0;
}

void ResetFireEffects(void) {
    gEngineFireManager->Reset();
    gBackfireManager->Reset();
    gTorchFireManager->Reset();
    if (gRingSlots) {
        gRingSlots->Reset();
    }
    if (gRingFireMan) {
        gRingFireMan->Reset();
    }
    if (gBigRingMan) {
        gBigRingMan->Reset();
    }
    if (gGroundFire) {
        gGroundFire->Reset();
    }
    if (gBoostFireManager) {
        gBoostFireManager->Reset();
    }
}

void DrawFireEffects(int) {
    gEngineFireManager->Draw();
    gBackfireManager->Draw();
    if (gRingSlots) {
        gRingSlots->Draw();
    }
}

void UpdateFireEffects(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    gEngineFireManager->Update();
    gTorchFireManager->Update();
    if (gRingSlots) {
        gRingSlots->Update();
    }
    if (gRingFireMan) {
        gRingFireMan->Update();
    }
    if (gBigRingMan) {
        gBigRingMan->Update();
    }
    if (gGroundFire) {
        gGroundFire->Update();
    }
}

void SpawnBigRing(const FireCar* m, f32 radius) { gBigRingMan->Spawn(m, radius); }

void SpawnFireAt(const Vec* pos) {
    RVec3 velocity(0.0f, 1.0f, 0.0f);
    EmitParticles(gTorchFireParticles, pos, &velocity);
    SpawnLargeFireSmoke(pos, &velocity);
}

// Ground fire manager setup; dead-stripped from the game but its name remains.
void fn_ground_dead(RingFireMan* m) {
    PartParams e;
    m->emitter = CreateParticleSystem(&e, "ground fire", gFireTextureName);
}

}  // extern "C"

RingFireMan::~RingFireMan(void) { DestroyParticleSystem(emitter); }

void RingFireMan::Reset(void) {
    for (int i = 0; i < 4; i++) {
        rings[i].active = 0;
    }
}

void RingFireMan::Update(void) {
    f32 dt = GetWorldFrameTime();
    for (int i = 0; i < 4; i++) {
        if (rings[i].active) {
            Tick(&rings[i], dt);
        }
    }
}

int RingFireMan::Add(const Vec* p, const Vec* e1, const Vec* e2, s16 hint, f32 life) {
    int idx;
    FireRing* ring = FindFree();
    if (ring == 0 || !Snap(ring, p, e1, e2, &hint)) {
        return -1;
    }
    ring->life = life;
    ring->active = 1;
    idx = ring - rings;
    gRingSlots->Add(idx, &ring->p0, &ring->e1, &ring->e2, hint);
    return idx;
}

void RingFireMan::Remove(int ring_index) {
    gRingSlots->Remove(ring_index);
    rings[ring_index].active = 0;
}

void RingFireMan::Move(int ring_index, const Vec* pos, const Vec* e1, const Vec* e2, s16 hint) {
    FireRing* ring = &rings[ring_index];
    if (Snap(ring, pos, e1, e2, &hint)) {
        gRingSlots->Remove(ring_index);
        gRingSlots->Add(ring_index, &ring->p0, &ring->e1, &ring->e2, hint);
    }
}

int RingFireMan::Snap(FireRing* ring, const Vec* pos, const Vec* d1, const Vec* d2, s16* hint) {
    ValVec3 p = *(const ValVec3*)pos;
    Vec first_end;
    Vec second_end;
    Vec e1;
    Vec e2;
    first_end.x = p.x + d1->x;
    first_end.y = p.y + d1->y;
    first_end.z = p.z + d1->z;
    second_end.x = p.x + d2->x;
    second_end.y = p.y + d2->y;
    second_end.z = p.z + d2->z;
    BeginProfileZone(gFireOwnerName, lbl_8055CA7C);
    if (!SnapToGroundWithHint(hint, &p) || !SnapToGroundWithHint(hint, &first_end) || !SnapToGroundWithHint(hint, &second_end)) {
        EndProfileZone();
        return 0;
    }
    EndProfileZone();
    e1.x = first_end.x - p.x;
    e1.y = first_end.y - p.y;
    e1.z = first_end.z - p.z;
    e2.x = second_end.x - p.x;
    e2.y = second_end.y - p.y;
    e2.z = second_end.z - p.z;
    if ((f32)__fabs(PSVECDotProduct(&e1, &e1)) <= __float_epsilon[0] ||
        (f32)__fabs(PSVECDotProduct(&e2, &e2)) <= __float_epsilon[0]) {
        return 0;
    }
    ring->p0.x = p.x;
    ring->p0.y = p.y;
    ring->p0.z = p.z;
    f32 l2 = PSVECDotProduct(&e2, &e2);
    if (PSVECDotProduct(&e1, &e1) > l2) {
        ring->e1 = e1;
        ring->e2 = e2;
    } else {
        ring->e1 = e2;
        ring->e2 = e1;
    }
    return 1;
}

void RingFireMan::Tick(FireRing* ring, f32 dt) {
    if (dt > ring->life) {
        Remove(ring - rings);
        return;
    }
    ring->life = ring->life - dt;
    f32 a = GetRandomFloatInRange(0, -1.0f, 1.0f);
    f32 s = sqrt(1.0f - a * a);
    f32 b = GetRandomFloatInRange(0, -s, s);
    RVec3 velocity(0.0f, 0.0f, 0.0f);
    Vec emit_pos;
    TAddS(&emit_pos, &ring->p0, &ring->e1, a);
    TAddS(&emit_pos, &emit_pos, &ring->e2, b);
    emit_pos.y += 0.125f;
    EmitParticles(emitter, &emit_pos, &velocity);
    SpawnLargeFireSmoke(&emit_pos, &velocity);
}

FireRing* RingFireMan::FindFree(void) {
    for (int i = 0; i < 4; i++) {
        if (!rings[i].active) {
            return &rings[i];
        }
    }
    return 0;
}

extern "C" void CreateEngineFireEmitter(EngineFireMan* m);

EngineFireMan::EngineFireMan(void) {
    int n = GetEfxCarCount();
    cars = new ("EngineFireMan tab") EngineEntry[n];
    for (int i = 0; i < n; i++) {
        EfxInfo* model = GetEffectInfo(i);
        if (CheckEffectKeyExists(model, "engine")) {
            cars[i].pos = GetEffectNodeVector(model, "engine", "arm");
            cars[i].spread = GetNodeVector3(model, "engine", "spread", ValV3(0.0f, 0.0f, 0.0f));
            cars[i].has = 1;
        } else {
            cars[i].has = 0;
        }
        cars[i].on = 0;
        cars[i].t = -1.0f;
    }
    CreateEngineFireEmitter(this);
    seq = FXSequence::Load("expseq.val");
}

EngineEntry::EngineEntry(void) {}

EngineFireMan::~EngineFireMan(void) {
    if (seq) {
        seq->Free();
        seq = 0;
    }
    DestroyParticleSystem(emitter);
    delete[] cars;
    cars = 0;
}

void EngineFireMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        cars[i].on = 0;
    }
}

void EngineFireMan::Update(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (cars[i].on) {
            Emit(&cars[i]);
        }
    }
}

void EngineFireMan::Draw(void) {
    f32 now = GetWorldTime();
    ValVec3 emit_pos;
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (cars[i].t > 0.0f) {
            const FireCar* car = GetEfxCar(i);
            MulVecM(&emit_pos, &cars[i].pos, &car->axes);
            emit_pos.x = emit_pos.x + car->pos.x;
            emit_pos.y = emit_pos.y + car->pos.y;
            emit_pos.z = emit_pos.z + car->pos.z;
            if (!seq->Play(now - cars[i].t, &emit_pos)) {
                cars[i].t = -1.0f;
            }
        }
    }
}

void EngineFireMan::Set(int car_index, u8 on) {
    if (on != cars[car_index].on) {
        if (on) {
            cars[car_index].t = GetWorldTime();
            const FireCar* car = GetEfxCar(car_index);
            Vec emit_pos;
            MulVecM(&emit_pos, &cars[car_index].pos, &car->axes);
            emit_pos.x = emit_pos.x + car->pos.x;
            emit_pos.y = emit_pos.y + car->pos.y;
            emit_pos.z = emit_pos.z + car->pos.z;
        }
        cars[car_index].on = on;
    }
}

void EngineFireMan::Emit(EngineEntry* engine) {
    const FireCar* car = GetEfxCar(engine - cars);
    Vec emit_pos;
    MulVecM(&emit_pos, &engine->pos, &car->axes);
    emit_pos.x = emit_pos.x + car->pos.x;
    emit_pos.y = emit_pos.y + car->pos.y;
    emit_pos.z = emit_pos.z + car->pos.z;
    emit_pos.x = emit_pos.x + GetRandomFloatInRange(0, -engine->spread.x, engine->spread.x);
    emit_pos.y = emit_pos.y + GetRandomFloatInRange(0, -engine->spread.y, engine->spread.y);
    emit_pos.z = emit_pos.z + GetRandomFloatInRange(0, -engine->spread.z, engine->spread.z);
    EmitParticles(emitter, &emit_pos, &car->vel);
}

/* Helper unproven: retail creates 0.1f and 0.05f BEFORE the literals of CreateEngineFireEmitter, although their first users in
   the code are BoostFireMan's constructor and BackfireMan::Event much later. An unused static function with those
   two literals was compiled here (the linker drops it; its constants stay in .sdata2). */
static f32 SparkFade(f32 a) {
    f32 d = 0.1f * a;
    return d + 0.05f;
}

extern "C" void CreateEngineFireEmitter(EngineFireMan* m) {
    PartParams particles;
    particles.maxParticles = 0x80;
    particles.maxLife = 0.4f;
    particles.spewRate = 0.5f;
    particles.type = 1;
    particles.priority = 2;
    particles.spread = ValV3(0.4f, 0.4f, 0.4f);
    particles.velScale = ValV3(1.0f, 1.0f, 1.0f);
    particles.upKick = 0.3f;
    particles.gravity = -0.1f;
    particles.drag = 0.0f;
    particles.sizeRamp = 0.25f;
    particles.sizeConst = 0.5f;
    particles.alphaRamp = -1.0f;
    particles.alphaConst = 1.0f;
    particles.blueRamp = -0.4f;
    particles.greenRamp = -0.4f;
    particles.redRamp = -0.4f;
    particles.blueConst = 0.85f;
    particles.greenConst = 0.85f;
    particles.redConst = 0.85f;
    particles.animRamp = 0.5f;
    particles.frames = 0x40;
    particles.randomFrame = 1;
    particles.unk89 = 1;
    m->emitter = CreateParticleSystem(&particles, "engine fire", gFireTextureName);
}

RingSlots::~RingSlots(void) {
    for (int i = 0; i < 4; i++) {
        slots[i].state = 0;
    }
    gxForgetTexture(tex);
    tex = -1;
}

void RingSlots::Add(int id, const Vec* p, const Vec* e1, const Vec* e2, s16 hint) {
    int idx;
    if (FindSlot(&idx)) {
        RingSlot* slot = &slots[idx];
        slot->id = id;
        slot->state = 1;
        slot->time = GetWorldTime();
        slot->alpha = 0.0f;
        Vec corners[4];
        corners[0].x = p->x + e1->x;
        corners[0].y = p->y + e1->y;
        corners[0].z = p->z + e1->z;
        corners[0].x += e2->x;
        corners[0].y += e2->y;
        corners[0].z += e2->z;
        TAddS(&corners[1], &corners[0], e1, -2.0f);
        TAddS(&corners[2], &corners[0], e2, -2.0f);
        TAddS(&corners[3], &corners[2], e1, -2.0f);
        BeginProfileZone(gFireOwnerName, lbl_8055CA7C);
        for (int i = 0; i < 4; i++) {
            SnapToGroundWithHint(&hint, &corners[i]);
            corners[i].y += 0.03f;
            slot->pts[i] = corners[i];
        }
        EndProfileZone();
    }
}

void RingSlots::Remove(int id) {
    RingSlot* slot = Find(id);
    slot->id = -1;
    slot->state = 2;
    slot->time = GetWorldTime();
}

void RingSlots::Reset(void) {
    for (int i = 0; i < 4; i++) {
        slots[i].id = -1;
        slots[i].state = 0;
        slots[i].time = 0.0f;
    }
}

void RingSlots::Update(void) {
    f32 dt = GetWorldFrameTime();
    for (int i = 0; i < 4; i++) {
        RingSlot* slot = &slots[i];
        if (slot->state == 1) {
            slot->alpha = Clamp01(slot->alpha + dt / 4.0f);
        } else if (slot->state == 2) {
            slot->alpha = Clamp01(slot->alpha + -dt / 4.0f);
            if ((int)(255.0f * slot->alpha) < 1) {
                slot->state = 0;
            }
        }
    }
}

void RingSlots::Draw(void) {
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(20)) {
        for (int i = 0; i < 4; i++) {
            if (slots[i].state) {
                DrawSlot(i);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

int RingSlots::FindSlot(int* out) {
    int best = -1;
    int found = 0;
    for (int i = 0; i < 4; i++) {
        if (slots[i].state == 0) {
            *out = i;
            return 1;
        }
        if (slots[i].state == 2 && (!found || slots[i].time < slots[best].time)) {
            best = i;
            found = 1;
        }
    }
    if (found) {
        *out = best;
    }
    return found;
}

RingSlot* RingSlots::Find(int id) {
    for (int i = 0; i < 4; i++) {
        if (id == slots[i].id) {
            return &slots[i];
        }
    }
    return 0;
}

void RingSlots::DrawSlot(int slot_index) {
    RingSlot* slot = &slots[slot_index];
    int a = (int)(255.0f * slot->alpha);
    if (a >= 1) {
        u32 color = a << 24;
        for (int j = 0; j < 4; j++) {
            f32 u = (j & 1) ? 1.0f : 0.0f;
            f32 v = (j & 2) ? 0.0f : 1.0f;
            AddStripDrawVertex(slot->pts[j].x, slot->pts[j].y, slot->pts[j].z, u, v, color, j > 1);
        }
    }
}

BigRingMan::~BigRingMan(void) {
    for (int i = 0; i < count; i++) {
        Free(&rings[i]);
    }
    count = 0;
}

void BigRingMan::Reset(void) {}

void BigRingMan::Update(void) {
    f32 now = GetWorldTime();
    for (int i = 0; i < count; i++) {
        Tick(&rings[i], now);
    }
}

void BigRingMan::Spawn(const FireCar* car, f32 radius) {
    if (count >= 2) {
        GamePanic("fire: exceeded ring fire limit");
    }
    Make(&rings[count], car, radius);
    count++;
}

void BigRingMan::Make(BigRing* ring, const FireCar* car, f32 radius) {
    PartParams particles;
    Mat3 rot;
    particles.maxParticles = 0xA0;
    particles.maxLife = 1.0f;
    particles.spewRate = 1.0f;
    particles.type = 1;
    particles.spread = ValV3(0.2f, 0.2f, 0.2f);
    particles.velScale = ValV3(1.0f, 1.0f, 1.0f);
    particles.upKick = 0.0f;
    particles.gravity = -0.05f;
    particles.sizeRamp = 0.75f;
    particles.sizeConst = 0.35f;
    particles.alphaRamp = -3.0f;
    particles.alphaConst = 3.0f;
    particles.blueRamp = -0.4f;
    particles.greenRamp = -0.4f;
    particles.redRamp = -0.4f;
    particles.blueConst = 0.6f;
    particles.greenConst = 0.6f;
    particles.redConst = 0.6f;
    particles.animRamp = 1.0f;
    particles.frames = 0x40;
    particles.randomFrame = 1;
    particles.priority = 2;
    particles.unk89 = 1;
    ring->emitter = CreateParticleSystem(&particles, "ring fire", gFireTextureName);
    int n = MIN((int)(4.0f * radius), 12);
    n = MAX(n, 1);
    Mat3* rp = &rot;
    rot.SetRotZ(6.2831855f / n);
    Mat3 basis = car->axes;
    // MATCHING-AID: named byte walker over the ring points; the compiler walker ranks below rp.
    u8* q;
    int i = 0;
    if (n > 0) {
        q = (u8*)ring;
        for (; i < n; q += 12, i++) {
            *(f32*)(q + 4) = car->pos.x + basis.y.x * radius;
            *(f32*)(q + 8) = car->pos.y + basis.y.y * radius;
            *(f32*)(q + 12) = car->pos.z + basis.y.z * radius;
            Mat3Mul(&basis, rp, &basis);
        }
    }
    ring->count = n;
    ring->t = 0.0f;
}

void BigRingMan::Free(BigRing* ring) {
    DestroyParticleSystem(ring->emitter);
    ring->emitter = 0;
}

static inline void MixVec(Vec* o, const Vec* a, const Vec* b, f32 t) {
    SetVec(o, Lerp(a->x, b->x, t), Lerp(a->y, b->y, t), Lerp(a->z, b->z, t));
}

void BigRingMan::Tick(BigRing* ring, f32 now) {
    if (ring->t > 1.0f - __float_epsilon[0]) {
        RVec3 velocity(0.0f, 0.0f, 0.0f);
        for (int i = 0; i < ring->count; i++) {
            f32 f = GetRandomFloatInRange(0, 0.0f, 1.0f);
            Vec emit_pos;
            MixVec(&emit_pos, &ring->pts[i], &ring->pts[(i + 1) % ring->count], f);
            EmitParticles(ring->emitter, &emit_pos, &velocity);
            SpawnSmallFireSmoke(&emit_pos, &velocity);
        }
        ring->t += -0.75f;
    } else {
        ring->t += 0.25f;
    }
}

void GroundFire::Reset(void) {
    m.basis[0].x = 1.0f;
    m.basis[0].y = 0.0f;
    m.basis[0].z = 0.0f;
    m.basis[1].x = 0.0f;
    m.basis[1].y = 1.0f;
    m.basis[1].z = 0.0f;
    m.basis[2].x = 0.0f;
    m.basis[2].y = 0.0f;
    m.basis[2].z = 1.0f;
    m.origin.x = 0.0f;
    m.origin.y = 0.0f;
    m.origin.z = 0.0f;
    off = ValV3(0.0f, 0.0f, 0.0f);
    car = -1;
    ring = -1;
}

void GroundFire::Update(void) {
    if (ring != -1) {
        if (gRingFireMan->rings[ring].active) {
            const FireCar* c = GetEfxCar(car);
            if (Moved(c)) {
                Refresh(c);
            }
        } else {
            ring = -1;
        }
    }
}

void GroundFire::Toggle(int car_index, int on) {
    if (on && ring == -1) {
        Start(car_index);
    } else if (!on && car_index == car && ring != -1) {
        if (gRingFireMan->rings[ring].active) {
            gRingFireMan->Remove(ring);
        }
        ring = -1;
    }
}


// The car turned more than 15 degrees from axis a.
static inline int Turned(const Vec* a, const Vec* b) { return PSVECDotProduct(a, b) < 0.9659f; }

int GroundFire::Moved(const FireCar* c) {
    f32 lim = 0.25f;
    int moved = 1;
    if (!(PSVECSquareDistance(&m.origin, &c->pos) > lim) && !Turned(&m.basis[0], &c->axes.x)) {
        moved = 0;
    }
    return moved;
}

void GroundFire::Corners(Vec* center, Vec* e1, Vec* e2) {
    const Vec* rows = m.basis;
    MulVec(center, &off, rows);
    center->x = center->x + m.origin.x;
    center->y = center->y + m.origin.y;
    center->z = center->z + m.origin.z;
    TScale(e1, &rows[0], 0.4f);
    TScale(e2, &rows[2], 0.75f);
}

void GroundFire::Start(int idx) {
    f32 box[6];
    const FireCar* c = GetEfxCar(idx);
    GetModelBox(GetCarSecondLodModel((u32)idx < 8 ? gCarModels[idx] : 0), box);
    m = *(const VecMatrix*)c;
    off = ValV3(box[0], box[2], box[4]);
    car = idx;
    Vec center;
    Vec e1;
    Vec e2;
    center.x = 0.0f;
    center.y = 0.0f;
    center.z = 0.0f;
    e1.x = 0.0f;
    e1.y = 0.0f;
    e1.z = 0.0f;
    e2.x = 0.0f;
    e2.y = 0.0f;
    e2.z = 0.0f;
    Corners(&center, &e1, &e2);
    ring = gRingFireMan->Add(&center, &e1, &e2, c->hint, 20.0f);
}

void GroundFire::Refresh(const FireCar* c) {
    Vec center;
    Vec e1;
    Vec e2;
    center.x = 0.0f;
    center.y = 0.0f;
    center.z = 0.0f;
    e1.x = 0.0f;
    e1.y = 0.0f;
    e1.z = 0.0f;
    e2.x = 0.0f;
    e2.y = 0.0f;
    e2.z = 0.0f;
    m = *(const VecMatrix*)c;
    Corners(&center, &e1, &e2);
    gRingFireMan->Move(ring, &center, &e1, &e2, c->hint);
}

BoostFireMan::BoostFireMan(void) {
    Reset();
    PartParams particles;
    memset(&particles, 0, sizeof(particles));
    particles.type = 1;
    particles.maxParticles = 500;
    particles.maxLife = 0.5f;
    particles.spewRate = 1.0f;
    particles.spread = ValV3(0.0f, 0.0f, 0.0f);
    particles.velScale = ValV3(1.0f, 1.0f, 1.0f);
    particles.gravity = -1.0f;
    particles.drag = 0.1f;
    particles.priority = 2;
    particles.sizeRamp = 1.0f;
    particles.sizeConst = 1.0f;
    particles.alphaRamp = -1.0f;
    particles.alphaConst = 1.0f;
    particles.blueRamp = -1.0f;
    particles.greenRamp = -1.0f;
    particles.redRamp = -1.0f;
    particles.blueConst = 1.0f;
    particles.greenConst = 1.0f;
    particles.redConst = 1.0f;
    particles.animRamp = 2.0f;
    particles.frames = 0x40;
    particles.randomFrame = 1;
    particles.unk89 = 1;
    emitter = CreateParticleSystem(&particles, "boost fire", gBoostFireTextureName);
    RegisterEventHandler(HandleBoostFireEvent, 14);
    RegisterEventHandler(HandleEventSetT, 13);
}

BoostFireMan::~BoostFireMan(void) {
    EventUnInstallHandler(HandleEventSetT);
    EventUnInstallHandler(HandleBoostFireEvent);
    DestroyParticleSystem(emitter);
}

void BoostFireMan::SetT(int car_index) { Entry(car_index)->t = 1.0f; }

void BoostFireMan::SetActive(int car_index) { Entry(car_index)->active = 1; }

void BoostFireMan::Reset(void) {
    for (int i = 0; i < 8; i++) {
        entries[i].t = -1.0f;
        entries[i].active = 0;
    }
}


void BoostFireMan::Update(int car_index, const FireCar* car, f32 dt, f32 dist) {
    BoostEntry* boost_entry = Entry(car_index);
    if (!((f32)__fabs(car->boost) <= __float_epsilon[0])) {
        boost_entry->active = 0;
        boost_entry->t = 0.0f;
    }
    if (boost_entry->active || boost_entry->t > 0.0f) {
        if (dist < 40000.0f) {
            Calc(car_index, car);
            const Vec* vel = &car->vel;
            int n = (int)(dt * car->speed);
            n = MAX(n, 1);
            n = MIN(n, 4);
            f32 step = dt / n;
            for (int k = 0; k < n; k++) {
                f32 time_offset = -k * step;
                Vec off;
                SetVec(&off, vel->x * time_offset, vel->y * time_offset + -0.5f * Sq(time_offset), vel->z * time_offset);
                for (u32 j = 0; j < 2; j++) {
                    Vec emit_pos;
                    AddVec(&emit_pos, &boost_entry->pts[j], &off);
                    EmitParticles(emitter, &emit_pos, vel);
                }
            }
        }
        boost_entry->active = 0;
        boost_entry->t = boost_entry->t - dt;
    }
}

void BoostFireMan::Calc(int car_index, const FireCar* car) {
    BoostEntry* boost_entry = Entry(car_index);
    GetEffectInfo(car_index);
    MulVecM(&boost_entry->pts[0], &car->wheels[2].pos, &car->axes);
    boost_entry->pts[0].x = boost_entry->pts[0].x + car->pos.x;
    boost_entry->pts[0].y = boost_entry->pts[0].y + car->pos.y;
    boost_entry->pts[0].z = boost_entry->pts[0].z + car->pos.z;
    boost_entry->pts[0].y += 0.5f;
    MulVecM(&boost_entry->pts[1], &car->wheels[3].pos, &car->axes);
    boost_entry->pts[1].x = boost_entry->pts[1].x + car->pos.x;
    boost_entry->pts[1].y = boost_entry->pts[1].y + car->pos.y;
    boost_entry->pts[1].z = boost_entry->pts[1].z + car->pos.z;
    boost_entry->pts[1].y += 0.5f;
}

ExhaustTorchMan::ExhaustTorchMan(void) {
    Load();
    int n = GetEfxCarCount();
    for (int i = 0; i < n; i++) {
        EfxInfo* model = GetEffectInfo(i);
        sizes[i] = 1.0f;
        if (CheckEffectKeyExists(model, "engine")) {
            sizes[i] = FindEffectNode(model, "engine")->GetFloat("exhaust_torch_size", sizes[i]);
        }
    }
    Reset();
}

ExhaustTorchMan::~ExhaustTorchMan(void) {
    gxForgetTexture(faceTex);
    gxForgetTexture(edgeTex);
}

void ExhaustTorchMan::Reset(void) {
    memset(this, 0, sizeof(entries));
    count = 0;
}

void ExhaustTorchMan::Draw(void) {
    if (count >= 1) {
        int total = 0;
        for (int i = 0; i < GetEfxCarCount(); i++) {
            if (entries[i].on) {
                total += GetEffectInfo(i)->n;
            }
        }
        f32 old = SwapTexLodBias(-grid / 0.325f);
        BeginTexturedDrawWorld(edgeTex);
        if (BeginStripDraw(total * 4)) {
            DrawEdges();
            EndStripDraw();
        }
        EndTexturedDraw();
        BeginTexturedDrawWorld(faceTex);
        if (BeginStripDraw(total * 8)) {
            DrawFaces();
            EndStripDraw();
        }
        EndTexturedDraw();
        SwapTexLodBias(old);
    }
}

/* Helper name unproven */
inline void ExhaustTorchMan::TransformTorchPart(int car_index, const PlainValMatrix* part) {
    const FireCar* car = GetEfxCar(car_index);
    TransformPointByMtx(&entries[car_index].pos, &part->origin, car);
    Mat3Mul(&entries[car_index].rot, &part->basis, &car->axes);
}

void ExhaustTorchMan::Set(int car_index, const PlainValMatrix* part) {
    TorchEntry* torch_entry = &entries[car_index];
    if (part) {
        TransformTorchPart(car_index, part);
        torch_entry->len = 0.1625f * sizes[car_index] * (1.0f + EfxRandomFloat(-0.35f, 0.35f));
        torch_entry->frame = EfxRandomMod(16);
        if (!torch_entry->on) {
            torch_entry->on = 1;
            count++;
        }
    } else if (torch_entry->on) {
        torch_entry->on = 0;
        count--;
    }
}

void ExhaustTorchMan::CellUV(int idx, f32* u0, f32* u1, f32* v0, f32* v1) {
    *u0 = cell * (idx & (grid - 1));
    *u1 = *u0 + cell;
    *v0 = cell * (idx >> shift);
    *v1 = *v0 - cell;
}

void ExhaustTorchMan::Load(void) {
    faceTex = LoadTextureByName(gBigFireFaceTexture, 0);
    edgeTex = LoadTextureByName(gBigFireEdgeTexture, 0);
    if (!GetExactSquareRoot(&grid, 16) || !GetExactLog2(&shift, grid)) {
        GamePanic("fire: numerical error with backfire textures");
    }
    unk1F4 = 16 - (shift << 1);
    cell = 1.0f / grid;
}

static inline void Vertex(u32 color, int idx, const Vec& pos, f32 u, f32 v) { AddStripDrawVertex(pos.x, pos.y, pos.z, u, v, color, idx); }  /* Helper name unproven */

void ExhaustTorchMan::DrawEdge(const Vec* center, int frame, const Vec* right, const Vec* up, f32 len) {
    Vec corners[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    TAddS(&corners[0], center, right, -len);
    TAddS(&corners[0], &corners[0], up, len);
    TAddS(&corners[1], &corners[0], right, 2.0f * len);
    TAddS(&corners[2], &corners[0], up, -2.0f * len);
    TAddS(&corners[3], &corners[1], up, -2.0f * len);
    Vertex(0xC0FFFFFF, 0, corners[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, corners[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, corners[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, corners[3], u1, v1);
}

void ExhaustTorchMan::DrawFace(const TorchEntry* torch_entry, int frame, f32 len) {
    Vec corners[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    TAddS(&corners[0], &torch_entry->pos, &torch_entry->rot.z, -len);
    TAddS(&corners[1], &corners[0], &torch_entry->rot.y, 2.0f * len);
    TAddS(&corners[2], &corners[0], &torch_entry->rot.z, 2.0f * len);
    TAddS(&corners[3], &corners[1], &torch_entry->rot.z, 2.0f * len);
    Vertex(0xC0FFFFFF, 0, corners[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, corners[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, corners[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, corners[3], u1, v1);
    TAddS(&corners[0], &torch_entry->pos, &torch_entry->rot.x, -len);
    TAddS(&corners[1], &corners[0], &torch_entry->rot.y, 2.0f * len);
    TAddS(&corners[2], &corners[0], &torch_entry->rot.x, 2.0f * len);
    TAddS(&corners[3], &corners[1], &torch_entry->rot.x, 2.0f * len);
    Vertex(0xC0FFFFFF, 0, corners[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, corners[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, corners[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, corners[3], u1, v1);
}

/* Helper name unproven: o = a + v * k; the boundary is needed (in place: DrawEdges 100 -> 96.58, DrawFaces -> 99.57) */
void ExhaustTorchMan::DrawEdges(void) {
    const Vec* right = GetCameraMatrix()->basis;
    const Vec* up = &GetCameraMatrix()->basis[1];
    int i;
    for (i = 0; i < GetEfxCarCount(); ++i) {
        const TorchEntry* entry = &entries[i];
        if (entry->on) {
            EfxInfo* model = GetEffectInfo(i);
            int n = model->n;
            for (int k = 0; k < n; k++) {
                const PlainValMatrix* part = GetCarExhaustFrame(model, k);
                TransformTorchPart(i, part);
                Vec p;
                TAddS(&p, &entries[i].pos, &entries[i].rot.y, entry->len);
                DrawEdge(&p, entry->frame, right, up, 0.4f * entry->len);
            }
        }
    }
}

void ExhaustTorchMan::DrawFaces(void) {
    int i;
    TorchEntry* entry;
    for (i = 0, entry = entries; i < GetEfxCarCount(); ++entry, ++i) {
        if (entry->on) {
            EfxInfo* model = GetEffectInfo(i);
            int n = model->n;
            for (int k = 0; k < n; k++) {
                const PlainValMatrix* part = GetCarExhaustFrame(model, k);
                TransformTorchPart(i, part);
                Vec p;
                const f32 length = entry->len;
                TAddS(&p, &entries[i].pos, &entries[i].rot.y, length);
                DrawFace(entry, entry->frame, length);
            }
        }
    }
}

BackfireMan::BackfireMan(void) {
    torch = new ("ExhaustTorchMan") ExhaustTorchMan;
    RegisterEventHandler(HandleBackfireEvent, 4);
    Reset();
}

BackfireMan::~BackfireMan(void) {
    EventUnInstallHandler(HandleBackfireEvent);
    delete torch;
}

void BackfireMan::Reset(void) {
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (GetEffectInfo(i)->n > 0) {
            entries[i].state = 1;
        } else {
            entries[i].state = 0;
        }
        entries[i].d = 0;
    }
    torch->Reset();
}

void BackfireMan::Draw(void) { torch->Draw(); }

// Event's body is this inline member: its early returns join at the inline's end, which retail's branch layout
// needs (written directly in Event: 19 rows; Event EXACT this way, aids audit 2 2026-11-17). Name unproven.
inline void BackfireMan::Fire(const BackfireEvt* ev) {
    if (ev->Car() < 0) {
        return;
    }
    int cnt = GetEfxCarCount();
    int car = ev->car;
    if (car >= cnt) {
        return;
    }
    // Retail keeps this three-way chain's branch shape (beq +8; b end) with an unsigned compare; a plain
    // `if (st != 1) return;` or a one-case switch folds or compares signed (Process review, FACTS 2026-11-15).
    u32 st = entries[car].state & 0xF;
    if (st == 1) {
    } else if (st != 1) {
        return;
    } else {
        return;
    }
    EfxInfo* model = GetEffectInfo(car);
    int n;
    n = model->n;
    BackfireEntry* backfire_entry = &entries[ev->Car()];
    if (ev->mode < 0) {
        backfire_entry->state = 2;
        backfire_entry->a = ev->x;
        backfire_entry->b = EfxRandomFloat(0.5f, 1.0f);
        backfire_entry->c = EfxRandomMod(n);
        backfire_entry->d = GetCarExhaustFrame(model, gBackfireFrameOrder[backfire_entry->c] % n);
    } else {
        backfire_entry->state = 0x12;
        backfire_entry->a = ev->x;
        backfire_entry->b = EfxRandomFloat(0.05f, 0.1f);
        backfire_entry->c = 0;
        backfire_entry->d = GetCarExhaustFrame(model, ev->mode % n);
    }
}

void BackfireMan::Event(const BackfireEvt* ev) {
    Fire(ev);
}

void BackfireMan::Tick(int car_index, int on) {
    BackfireEntry* backfire_entry = &entries[car_index];
    if (!on) {
        if (backfire_entry->state != 0) {
            backfire_entry->state = 3;
        }
        backfire_entry->d = 0;
    } else if (backfire_entry->state == 3) {
        backfire_entry->state = 1;
    } else if ((backfire_entry->state & 0xF) == 2) {
        backfire_entry->b = backfire_entry->b - GetWorldFrameTime();
        if (backfire_entry->b < 0.0f) {
            backfire_entry->state = 1;
            backfire_entry->b = 0.0f;
            backfire_entry->d = 0;
        } else if (!(backfire_entry->state & 0x10) && EfxRandomMod(40) == 0) {
            EfxInfo* model = GetEffectInfo(car_index);
            int n = model->n;
            backfire_entry->c = (backfire_entry->c + 1) % 8;
            backfire_entry->d = GetCarExhaustFrame(model, gBackfireFrameOrder[backfire_entry->c] % n);
        }
    }
    torch->Set(car_index, backfire_entry->d);
}

TorchFireMan::TorchFireMan(void) {
    InitEmitter();
    RegisterEventHandler(HandleFireEvent, 9);
}

TorchFireMan::~TorchFireMan(void) {
    EventUnInstallHandler(HandleFireEvent);
    DestroyParticleSystem(emitter);
}

void TorchFireMan::Reset(void) { count = 0; }

void TorchFireMan::Update(void) {
    Vec velocity;
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    velocity.z = 0.0f;
    TorchFire* torch_entry = entries;
    for (int i = 0; i < count; torch_entry++, i++) {
        if (torch_entry->on) {
            SpawnSmallFireSmoke(&torch_entry->pos, &velocity);
            EmitParticles(emitter, &torch_entry->pos, &velocity);
        }
    }
}

void TorchFireMan::Add(const TorchFire* ev) {
    for (int i = 0; i < count; i++) {
        if (ev->key == entries[i].key) {
            entries[i] = *ev;
            return;
        }
    }
    entries[count] = *ev;
    count++;
}

void TorchFireMan::InitEmitter(void) {
    PartParams particles;
    particles.maxParticles = 0xC0;
    particles.maxLife = 0.5f;
    particles.spewRate = 1.0f;
    particles.type = 1;
    particles.spread = ValV3(0.2f, 0.2f, 0.2f);
    particles.velScale = ValV3(1.0f, 1.0f, 1.0f);
    particles.upKick = 0.0f;
    particles.gravity = -0.05f;
    particles.sizeRamp = 0.5f;
    particles.sizeConst = 0.2f;
    particles.alphaRamp = -3.0f;
    particles.alphaConst = 3.0f;
    particles.blueRamp = -0.4f;
    particles.greenRamp = -0.4f;
    particles.redRamp = -0.4f;
    particles.blueConst = 0.6f;
    particles.greenConst = 0.6f;
    particles.redConst = 0.6f;
    particles.animRamp = 1.0f;
    particles.frames = 0x40;
    particles.randomFrame = 1;
    particles.priority = 2;
    particles.unk89 = 1;
    emitter = CreateParticleSystem(&particles, "torch fire", gFireTextureName);
}

extern "C" {

int HandleBackfireEvent(const void* ev) {
    gBackfireManager->Event((const BackfireEvt*)ev);
    return 0x10;
}

int HandleEventSetT(const void* ev) {
    gBoostFireManager->SetT(*(const int*)ev);
    return 4;
}

int HandleBoostFireEvent(const void* ev) {
    gBoostFireManager->SetActive(*(const int*)ev);
    return 4;
}

void UpdateFireCarEffects(const FireCarEntry* car_entry, int n) {
    f32 dt = GetWorldFrameTime();
    if ((f32)__fabs(dt) <= __float_epsilon[0]) {
        return;
    }
    for (int i = 0; i < n; car_entry++, i++) {
        FireCar* car;
        s32 idx;
        u8 on;
        on = car_entry->active;
        idx = car_entry->index;
        car = car_entry->car;
        gEngineFireManager->Set(idx, on && car->state == 11);
        gBackfireManager->Tick(idx, on);
        if (gGroundFire) {
            gGroundFire->Toggle(idx, on && car->state == 12);
        }
        if (gBoostFireManager) {
            gBoostFireManager->Update(idx, car, dt, car_entry->dist);
        }
    }
}

int HandleFireEvent(const void* ev) {
    gTorchFireManager->Add((const TorchFire*)ev);
    return 0x14;
}

}  // extern "C"
