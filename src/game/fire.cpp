// Fire effects (0x80297D5C-0x8029C1C4): engine fires, ground (ring) fires under burning cars,
// the big ring fires, boost flames from the rear wheels, exhaust backfire torches drawn as
// textured cross quads, and event-driven torch fires. Names are guesses apart from the
// allocation tags, value keys, file names and messages.
#include "game/common.h"
#include "game/tadds.h"
#include "game/partparams.h"
#include "game/vecmatrix.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"

// Car state as returned per car index.
struct FireCar {
    Vec axes[3];  // offset 0x0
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
struct FireModel {
    u8 pad0[0x24];
    s32 nParts;  // offset 0x24
};

struct FireOpts {
    s32 unk0;
    u32 mode;  // offset 0x4
};

struct FColor {
    FColor(void) {}
    FColor(f32 a, f32 b, f32 c) {
        r = a;
        g = b;
        b_ = c;
    }
    f32 r;
    f32 g;
    f32 b_;
};

struct FireVec : ValVec3 {
    FireVec(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

#include "game/fxseq.h"
#include "game/clamp01.h"
#include "game/tscale.h"
#include "game/vecmul.h"

extern "C" {
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
}  // extern "C"
f32 Dot(float, float, float, float, float, float);
extern "C" {
void TransformPointByMtx(Vec* out, const ValVec3* v, const void* m);
f32 GetWorldTime(void);
f32 GetWorldFrameTime(void);
FireOpts* fn_801E87A8(void);
void fn_801E9DD4(const char* a, const char* b);
void fn_801E9DD8(void);
int SnapToGroundWithHint(s16* h, Vec* pos);
s32 GetCarSecondLodModel(void* model);
void RegisterEventHandler(int (*h)(const void* ev), u8 type);
void EventUnInstallHandler(int (*h)(const void* ev));
s32 GetEfxCarCount(void);
const FireCar* GetEfxCar(s32 i);
void RegisterEfxCallback(void (*cb)(const FireCarEntry* e, int n));
int EfxRandomMod(int n);
f32 EfxRandomFloat(f32 lo, f32 hi);
int CheckEffectKeyExists(FireModel* model, const char* name);
ValueNode* FindEffectNode(FireModel* model, const char* name);
ValVec3 GetEffectNodeVector(FireModel* model, const char* node, const char* key);
ValVec3 GetNodeVector3(FireModel* model, const char* node, const char* key, ValVec3 def);
const PlainValMatrix* fn_80288060(FireModel* model, int i);
FireModel* GetEffectInfo(s32 i);
void SpawnLargeFireSmoke(const Vec* p, const Vec* v);
void SpawnSmallFireSmoke(const Vec* p, const Vec* v);
void* CreateParticleSystem(PartParams* desc, const char* name, const char* tex);
void DestroyParticleSystem(void* e);
void fn_8028E584(void* e, const Vec* p, const Vec* v);
void GetModelBox(s32 model, f32* box);
const VecMatrix* GetCameraMatrix(void);
void BeginTexturedDrawWorld(s32 tex);
void fn_802C8D74(void);
int BeginStripDraw(int n);
void fn_802C8E00(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void fn_802C8E48(void);
f32 fn_802C9A4C(f32 lod);
s32 fn_802CAC28(const char* name, int flags);
void gxForgetTexture(s32 tex);
void fn_802E317C(const char* fmt, ...);
double sqrt(double x);
double cos(double x);
double sin(double x);
void* memset(void* dst, int c, size_t n);
}
void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern void* lbl_80488648[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON






// out = b * a, through a temporary when out aliases an input.
static inline void MulMat(Mat3* out, const Mat3* a, const Mat3* b) {
    if (out == b || out == a) {
        f32 m00 = Dot(a->m[0][0], b->m[0][0], a->m[1][0], b->m[0][1], a->m[2][0], b->m[0][2]);
        f32 m10 = Dot(a->m[0][0], b->m[1][0], a->m[1][0], b->m[1][1], a->m[2][0], b->m[1][2]);
        f32 m20 = Dot(a->m[0][0], b->m[2][0], a->m[1][0], b->m[2][1], a->m[2][0], b->m[2][2]);
        f32 m01 = Dot(a->m[0][1], b->m[0][0], a->m[1][1], b->m[0][1], a->m[2][1], b->m[0][2]);
        f32 m11 = Dot(a->m[0][1], b->m[1][0], a->m[1][1], b->m[1][1], a->m[2][1], b->m[1][2]);
        f32 m21 = Dot(a->m[0][1], b->m[2][0], a->m[1][1], b->m[2][1], a->m[2][1], b->m[2][2]);
        f32 m02 = Dot(a->m[0][2], b->m[0][0], a->m[1][2], b->m[0][1], a->m[2][2], b->m[0][2]);
        f32 m12 = Dot(a->m[0][2], b->m[1][0], a->m[1][2], b->m[1][1], a->m[2][2], b->m[1][2]);
        f32 m22 = Dot(a->m[0][2], b->m[2][0], a->m[1][2], b->m[2][1], a->m[2][2], b->m[2][2]);
        out->m[0][0] = m00;
        out->m[1][0] = m10;
        out->m[2][0] = m20;
        out->m[0][1] = m01;
        out->m[1][1] = m11;
        out->m[2][1] = m21;
        out->m[0][2] = m02;
        out->m[1][2] = m12;
        out->m[2][2] = m22;
    } else {
        out->m[0][0] = Dot(a->m[0][0], b->m[0][0], a->m[1][0], b->m[0][1], a->m[2][0], b->m[0][2]);
        out->m[1][0] = Dot(a->m[0][0], b->m[1][0], a->m[1][0], b->m[1][1], a->m[2][0], b->m[1][2]);
        out->m[2][0] = Dot(a->m[0][0], b->m[2][0], a->m[1][0], b->m[2][1], a->m[2][0], b->m[2][2]);
        out->m[0][1] = Dot(a->m[0][1], b->m[0][0], a->m[1][1], b->m[0][1], a->m[2][1], b->m[0][2]);
        out->m[1][1] = Dot(a->m[0][1], b->m[1][0], a->m[1][1], b->m[1][1], a->m[2][1], b->m[1][2]);
        out->m[2][1] = Dot(a->m[0][1], b->m[2][0], a->m[1][1], b->m[2][1], a->m[2][1], b->m[2][2]);
        out->m[0][2] = Dot(a->m[0][2], b->m[0][0], a->m[1][2], b->m[0][1], a->m[2][2], b->m[0][2]);
        out->m[1][2] = Dot(a->m[0][2], b->m[1][0], a->m[1][2], b->m[1][1], a->m[2][2], b->m[1][2]);
        out->m[2][2] = Dot(a->m[0][2], b->m[2][0], a->m[1][2], b->m[2][1], a->m[2][2], b->m[2][2]);
    }
}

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
    void Remove(int i);
    void Move(int i, const Vec* p, const Vec* e1, const Vec* e2, s16 hint);
    int Snap(FireRing* r, const Vec* pos, const Vec* d1, const Vec* d2, s16* hint);
    void Tick(FireRing* r, f32 dt);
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
    void DrawSlot(int i);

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
    void Set(int i, u8 on);
    void Emit(EngineEntry* e);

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
    void Spawn(const FireCar* m, f32 radius);
    void Make(BigRing* r, const FireCar* m, f32 radius);
    void Free(BigRing* r);
    void Tick(BigRing* r, f32 now);

    BigRing rings[2];  // offset 0x0
    s32 count;         // offset 0x138
};

class GroundFire {
public:
    ~GroundFire(void) {}
    void Reset(void);
    void Update(void);
    void Toggle(int idx, int on);
    int Moved(const FireCar* c);
    void Corners(Vec* p, Vec* e1, Vec* e2);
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
    BoostEntry* Entry(int i);
public:
    BoostFireMan(void);
    ~BoostFireMan(void);
    void SetT(int i);
    void SetActive(int i);
    void Reset(void);
    void Update(int i, const FireCar* car, f32 dt, f32 dist);
    void Calc(int i, const FireCar* car);

    BoostEntry entries[8];  // offset 0x0
    void* emitter;          // offset 0x160
};

struct TorchEntry {
    Vec rot[3];  // offset 0x0
    Vec pos;     // offset 0x24
    f32 len;     // offset 0x30
    u8 frame;    // offset 0x34
    u8 on;       // offset 0x35
};

class ExhaustTorchMan {
public:
    void TransformTorchPart(int i, const PlainValMatrix* part);
public:
public:
    ExhaustTorchMan(void);
    ~ExhaustTorchMan(void);
    void Reset(void);
    void Draw(void);
    void Set(int i, const PlainValMatrix* part);
    void CellUV(int idx, f32* u0, f32* u1, f32* v0, f32* v1);
    void Load(void);
    void DrawEdge(const Vec* p, int frame, const Vec* a, const Vec* b, f32 len);
    void DrawFace(const TorchEntry* m, int frame, f32 len);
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
    void Tick(int i, int on);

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

ModuleTag lbl_8055F7B8;
RingFireMan* lbl_8055F7C0;
RingSlots* lbl_8055F7C4;
EngineFireMan* gEngineFireManager;
BigRingMan* lbl_8055F7CC;
GroundFire* lbl_8055F7D0;
BoostFireMan* gBoostFireManager;
BackfireMan* gBackfireManager;
TorchFireMan* gTorchFireManager;
void* gTorchFireParticles;  // torch emitter

const char* lbl_8055CA70 = "Andrew";
const char* lbl_8055CA7C = "fire";
const char* gFireTextureName = "firefull.tex";
const char* gBigFireFaceTexture = "bfface.tex";
const char* gBigFireEdgeTexture = "bfedge.tex";
// Unused in ET: only its texture name survives in .data.
static const char* FireBaseTex(void) { return "firebase.tex"; }  /* Helper name unproven */
const char* gBoostFireTextureName = "fireboost.tex";

static const int lbl_802FA9F0[8] = {0, 7, 3, 2, 5, 4, 6, 1};

extern "C" {
int HandleBackfireEvent(const void* ev);
int HandleEventSetT(const void* ev);
int HandleBoostFireEvent(const void* ev);
void UpdateFireCarEffects(const FireCarEntry* e, int n);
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
    PartParams e;
    InitializeFireParticles(&e);
    gTorchFireParticles = CreateParticleSystem(&e, "torch fire", gFireTextureName);
}

void fn_80297ED4(void) {}

void InitializeFireSystems(void) {
    gEngineFireManager = new ("EngineFireMan") EngineFireMan;
    gBackfireManager = new ("BackfireMan") BackfireMan;
    gTorchFireManager = new ("TorchFireMan") TorchFireMan;
    gBoostFireManager = new ("BoostFireMan") BoostFireMan;
    if (fn_801E87A8()->mode == 0x180201) {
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
    if (lbl_8055F7D0) {
        delete lbl_8055F7D0;
        lbl_8055F7D0 = 0;
    }
    if (lbl_8055F7CC) {
        delete lbl_8055F7CC;
        lbl_8055F7CC = 0;
    }
    if (lbl_8055F7C4) {
        delete lbl_8055F7C4;
        lbl_8055F7C4 = 0;
    }
    if (lbl_8055F7C0) {
        delete lbl_8055F7C0;
        lbl_8055F7C0 = 0;
    }
    delete gTorchFireManager;
    gTorchFireManager = 0;
    delete gBackfireManager;
    gBackfireManager = 0;
    delete gEngineFireManager;
    gEngineFireManager = 0;
}

void ResetAllEffects(void) {
    gEngineFireManager->Reset();
    gBackfireManager->Reset();
    gTorchFireManager->Reset();
    if (lbl_8055F7C4) {
        lbl_8055F7C4->Reset();
    }
    if (lbl_8055F7C0) {
        lbl_8055F7C0->Reset();
    }
    if (lbl_8055F7CC) {
        lbl_8055F7CC->Reset();
    }
    if (lbl_8055F7D0) {
        lbl_8055F7D0->Reset();
    }
    if (gBoostFireManager) {
        gBoostFireManager->Reset();
    }
}

void DrawFireEffects(int) {
    gEngineFireManager->Draw();
    gBackfireManager->Draw();
    if (lbl_8055F7C4) {
        lbl_8055F7C4->Draw();
    }
}

void UpdateFireEffects(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    gEngineFireManager->Update();
    gTorchFireManager->Update();
    if (lbl_8055F7C4) {
        lbl_8055F7C4->Update();
    }
    if (lbl_8055F7C0) {
        lbl_8055F7C0->Update();
    }
    if (lbl_8055F7CC) {
        lbl_8055F7CC->Update();
    }
    if (lbl_8055F7D0) {
        lbl_8055F7D0->Update();
    }
}

void fn_802981EC(const FireCar* m, f32 radius) { lbl_8055F7CC->Spawn(m, radius); }

void SpawnFireAt(const Vec* p) {
    Vec v;
    v.x = 0.0f;
    v.y = 1.0f;
    v.z = 0.0f;
    fn_8028E584(gTorchFireParticles, p, &v);
    SpawnLargeFireSmoke(p, &v);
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
    FireRing* r = FindFree();
    if (r == 0 || !Snap(r, p, e1, e2, &hint)) {
        return -1;
    }
    r->life = life;
    r->active = 1;
    idx = r - rings;
    lbl_8055F7C4->Add(idx, &r->p0, &r->e1, &r->e2, hint);
    return idx;
}

void RingFireMan::Remove(int i) {
    lbl_8055F7C4->Remove(i);
    rings[i].active = 0;
}

void RingFireMan::Move(int i, const Vec* p, const Vec* e1, const Vec* e2, s16 hint) {
    FireRing* r = &rings[i];
    if (Snap(r, p, e1, e2, &hint)) {
        lbl_8055F7C4->Remove(i);
        lbl_8055F7C4->Add(i, &r->p0, &r->e1, &r->e2, hint);
    }
}

int RingFireMan::Snap(FireRing* r, const Vec* pos, const Vec* d1, const Vec* d2, s16* hint) {
    ValVec3 p = *(const ValVec3*)pos;
    Vec a;
    Vec b;
    Vec e1;
    Vec e2;
    a.x = p.x + d1->x;
    a.y = p.y + d1->y;
    a.z = p.z + d1->z;
    b.x = p.x + d2->x;
    b.y = p.y + d2->y;
    b.z = p.z + d2->z;
    fn_801E9DD4(lbl_8055CA70, lbl_8055CA7C);
    if (!SnapToGroundWithHint(hint, (Vec*)&p) || !SnapToGroundWithHint(hint, &a) || !SnapToGroundWithHint(hint, &b)) {
        fn_801E9DD8();
        return 0;
    }
    fn_801E9DD8();
    e1.x = a.x - p.x;
    e1.y = a.y - p.y;
    e1.z = a.z - p.z;
    e2.x = b.x - p.x;
    e2.y = b.y - p.y;
    e2.z = b.z - p.z;
    if ((f32)__fabs(PSVECDotProduct(&e1, &e1)) <= __float_epsilon[0] ||
        (f32)__fabs(PSVECDotProduct(&e2, &e2)) <= __float_epsilon[0]) {
        return 0;
    }
    r->p0.x = p.x;
    r->p0.y = p.y;
    r->p0.z = p.z;
    f32 l2 = PSVECDotProduct(&e2, &e2);
    if (PSVECDotProduct(&e1, &e1) > l2) {
        r->e1 = e1;
        r->e2 = e2;
    } else {
        r->e1 = e2;
        r->e2 = e1;
    }
    return 1;
}

void RingFireMan::Tick(FireRing* r, f32 dt) {
    if (dt > r->life) {
        Remove(r - rings);
        return;
    }
    r->life = r->life - dt;
    f32 a = GetRandomFloatInRange(0, -1.0f, 1.0f);
    f32 s = sqrt(1.0f - a * a);
    f32 b = GetRandomFloatInRange(0, -s, s);
    Vec v;
    Vec p;
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 0.0f;
    TAddS(&p, &r->p0, &r->e1, a);
    TAddS(&p, &p, &r->e2, b);
    p.y += 0.125f;
    fn_8028E584(emitter, &p, &v);
    SpawnLargeFireSmoke(&p, &v);
}

FireRing* RingFireMan::FindFree(void) {
    for (int i = 0; i < 4; i++) {
        if (!rings[i].active) {
            return &rings[i];
        }
    }
    return 0;
}

extern "C" void fn_802991BC(EngineFireMan* m);

EngineFireMan::EngineFireMan(void) {
    int n = GetEfxCarCount();
    cars = new ("EngineFireMan tab") EngineEntry[n];
    for (int i = 0; i < n; i++) {
        FireModel* model = GetEffectInfo(i);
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
    fn_802991BC(this);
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
    Vec p;
    for (int i = 0; i < GetEfxCarCount(); i++) {
        if (cars[i].t > 0.0f) {
            const FireCar* c = GetEfxCar(i);
            MulVec(&p, (const Vec*)&cars[i].pos, c->axes);
            p.x = p.x + c->pos.x;
            p.y = p.y + c->pos.y;
            p.z = p.z + c->pos.z;
            if (!seq->Play(now - cars[i].t, (const ValVec3*)&p)) {
                cars[i].t = -1.0f;
            }
        }
    }
}

void EngineFireMan::Set(int i, u8 on) {
    if (on != cars[i].on) {
        if (on) {
            cars[i].t = GetWorldTime();
            const FireCar* c = GetEfxCar(i);
            Vec p;
            MulVec(&p, (const Vec*)&cars[i].pos, c->axes);
            p.x = p.x + c->pos.x;
            p.y = p.y + c->pos.y;
            p.z = p.z + c->pos.z;
        }
        cars[i].on = on;
    }
}

void EngineFireMan::Emit(EngineEntry* e) {
    const FireCar* c = GetEfxCar(e - cars);
    Vec p;
    MulVec(&p, (const Vec*)&e->pos, c->axes);
    p.x = p.x + c->pos.x;
    p.y = p.y + c->pos.y;
    p.z = p.z + c->pos.z;
    p.x = p.x + GetRandomFloatInRange(0, -e->spread.x, e->spread.x);
    p.y = p.y + GetRandomFloatInRange(0, -e->spread.y, e->spread.y);
    p.z = p.z + GetRandomFloatInRange(0, -e->spread.z, e->spread.z);
    fn_8028E584(emitter, &p, &c->vel);
}

/* Helper unproven: retail creates 0.1f and 0.05f BEFORE the literals of fn_802991BC, although their first users in
   the code are BoostFireMan's constructor and BackfireMan::Event much later. An unused static function with those
   two literals was compiled here (the linker drops it; its constants stay in .sdata2). */
static f32 SparkFade(f32 a) {
    f32 d = 0.1f * a;
    return d + 0.05f;
}

extern "C" void fn_802991BC(EngineFireMan* m) {
    PartParams e;
    e.maxParticles = 0x80;
    e.maxLife = 0.4f;
    e.spewRate = 0.5f;
    e.type = 1;
    e.priority = 2;
    e.spread = ValV3(0.4f, 0.4f, 0.4f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.3f;
    e.gravity = -0.1f;
    e.drag = 0.0f;
    e.sizeRamp = 0.25f;
    e.sizeConst = 0.5f;
    e.alphaRamp = -1.0f;
    e.alphaConst = 1.0f;
    e.blueRamp = -0.4f;
    e.greenRamp = -0.4f;
    e.redRamp = -0.4f;
    e.blueConst = 0.85f;
    e.greenConst = 0.85f;
    e.redConst = 0.85f;
    e.animRamp = 0.5f;
    e.frames = 0x40;
    e.randomFrame = 1;
    e.unk89 = 1;
    m->emitter = CreateParticleSystem(&e, "engine fire", gFireTextureName);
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
        RingSlot* s = &slots[idx];
        s->id = id;
        s->state = 1;
        s->time = GetWorldTime();
        s->alpha = 0.0f;
        Vec c[4];
        c[0].x = p->x + e1->x;
        c[0].y = p->y + e1->y;
        c[0].z = p->z + e1->z;
        c[0].x += e2->x;
        c[0].y += e2->y;
        c[0].z += e2->z;
        TAddS(&c[1], &c[0], e1, -2.0f);
        TAddS(&c[2], &c[0], e2, -2.0f);
        TAddS(&c[3], &c[2], e1, -2.0f);
        fn_801E9DD4(lbl_8055CA70, lbl_8055CA7C);
        for (int i = 0; i < 4; i++) {
            SnapToGroundWithHint(&hint, &c[i]);
            c[i].y += 0.03f;
            s->pts[i] = c[i];
        }
        fn_801E9DD8();
    }
}

void RingSlots::Remove(int id) {
    RingSlot* s = Find(id);
    s->id = -1;
    s->state = 2;
    s->time = GetWorldTime();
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
        RingSlot* s = &slots[i];
        if (s->state == 1) {
            s->alpha = Clamp01(s->alpha + dt / 4.0f);
        } else if (s->state == 2) {
            s->alpha = Clamp01(s->alpha + -dt / 4.0f);
            if ((int)(255.0f * s->alpha) < 1) {
                s->state = 0;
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
        fn_802C8E48();
    }
    fn_802C8D74();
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

void RingSlots::DrawSlot(int i) {
    RingSlot* s = &slots[i];
    int a = (int)(255.0f * s->alpha);
    if (a >= 1) {
        u32 color = a << 24;
        for (int j = 0; j < 4; j++) {
            f32 u = (j & 1) ? 1.0f : 0.0f;
            f32 v = (j & 2) ? 0.0f : 1.0f;
            fn_802C8E00(s->pts[j].x, s->pts[j].y, s->pts[j].z, u, v, color, j > 1);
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

void BigRingMan::Spawn(const FireCar* m, f32 radius) {
    if (count >= 2) {
        fn_802E317C("fire: exceeded ring fire limit");
    }
    Make(&rings[count], m, radius);
    count++;
}

void BigRingMan::Make(BigRing* r, const FireCar* m, f32 radius) {
    PartParams e;
    Mat3 rot;
    e.maxParticles = 0xA0;
    e.maxLife = 1.0f;
    e.spewRate = 1.0f;
    e.type = 1;
    e.spread = ValV3(0.2f, 0.2f, 0.2f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.0f;
    e.gravity = -0.05f;
    e.sizeRamp = 0.75f;
    e.sizeConst = 0.35f;
    e.alphaRamp = -3.0f;
    e.alphaConst = 3.0f;
    e.blueRamp = -0.4f;
    e.greenRamp = -0.4f;
    e.redRamp = -0.4f;
    e.blueConst = 0.6f;
    e.greenConst = 0.6f;
    e.redConst = 0.6f;
    e.animRamp = 1.0f;
    e.frames = 0x40;
    e.randomFrame = 1;
    e.priority = 2;
    e.unk89 = 1;
    r->emitter = CreateParticleSystem(&e, "ring fire", gFireTextureName);
    int n = MIN((int)(4.0f * radius), 12);
    n = MAX(n, 1);
    Mat3* rp = &rot;
    f32 c = cos(6.2831855f / n);
    f32 s = sin(6.2831855f / n);
    rot.m[0][0] = c;
    rot.m[0][1] = s;
    rot.m[0][2] = 0.0f;
    rot.m[1][0] = -s;
    rot.m[1][1] = c;
    rot.m[1][2] = 0.0f;
    rot.m[2][0] = 0.0f;
    rot.m[2][1] = 0.0f;
    rot.m[2][2] = 1.0f;
    Mat3 basis = *(const Mat3*)m->axes;
    // MATCHING-AID: named byte walker over the ring points; the compiler walker ranks below rp.
    u8* q;
    int i = 0;
    if (n > 0) {
        q = (u8*)r;
        for (; i < n; q += 12, i++) {
            *(f32*)(q + 4) = m->pos.x + basis.m[1][0] * radius;
            *(f32*)(q + 8) = m->pos.y + basis.m[1][1] * radius;
            *(f32*)(q + 12) = m->pos.z + basis.m[1][2] * radius;
            MulMat(&basis, &basis, rp);
        }
    }
    r->count = n;
    r->t = 0.0f;
}

void BigRingMan::Free(BigRing* r) {
    DestroyParticleSystem(r->emitter);
    r->emitter = 0;
}

static inline void MixVec(Vec* o, const Vec* a, const Vec* b, f32 t) {
    SetVec(o, LerpT(t, a->x, b->x), LerpT(t, a->y, b->y), LerpT(t, a->z, b->z));
}

void BigRingMan::Tick(BigRing* r, f32 now) {
    if (r->t > 1.0f - __float_epsilon[0]) {
        Vec v;
        v.x = 0.0f;
        v.y = 0.0f;
        v.z = 0.0f;
        for (int i = 0; i < r->count; i++) {
            f32 f = GetRandomFloatInRange(0, 0.0f, 1.0f);
            Vec p;
            MixVec(&p, &r->pts[i], &r->pts[(i + 1) % r->count], f);
            fn_8028E584(r->emitter, &p, &v);
            SpawnSmallFireSmoke(&p, &v);
        }
        r->t += -0.75f;
    } else {
        r->t += 0.25f;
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
    *(FireVec*)&off = FireVec(0.0f, 0.0f, 0.0f);
    car = -1;
    ring = -1;
}

void GroundFire::Update(void) {
    if (ring != -1) {
        if (lbl_8055F7C0->rings[ring].active) {
            const FireCar* c = GetEfxCar(car);
            if (Moved(c)) {
                Refresh(c);
            }
        } else {
            ring = -1;
        }
    }
}

void GroundFire::Toggle(int idx, int on) {
    if (on && ring == -1) {
        Start(idx);
    } else if (!on && idx == car && ring != -1) {
        if (lbl_8055F7C0->rings[ring].active) {
            lbl_8055F7C0->Remove(ring);
        }
        ring = -1;
    }
}


// The car turned more than 15 degrees from axis a.
static inline int Turned(const Vec* a, const Vec* b) { return PSVECDotProduct(a, b) < 0.9659f; }

int GroundFire::Moved(const FireCar* c) {
    f32 lim = 0.25f;
    int moved = 1;
    if (!(PSVECSquareDistance(&m.origin, &c->pos) > lim) && !Turned(&m.basis[0], &c->axes[0])) {
        moved = 0;
    }
    return moved;
}

void GroundFire::Corners(Vec* p, Vec* e1, Vec* e2) {
    const Vec* rows = m.basis;
    MulVec(p, &off, rows);
    p->x = p->x + m.origin.x;
    p->y = p->y + m.origin.y;
    p->z = p->z + m.origin.z;
    TScale(e1, &rows[0], 0.4f);
    TScale(e2, &rows[2], 0.75f);
}

void GroundFire::Start(int idx) {
    f32 box[6];
    const FireCar* c = GetEfxCar(idx);
    GetModelBox(GetCarSecondLodModel((u32)idx < 8 ? lbl_80488648[idx] : 0), box);
    m = *(const VecMatrix*)c;
    *(FireVec*)&off = FireVec(box[0], box[2], box[4]);
    car = idx;
    Vec p;
    Vec e1;
    Vec e2;
    p.x = 0.0f;
    p.y = 0.0f;
    p.z = 0.0f;
    e1.x = 0.0f;
    e1.y = 0.0f;
    e1.z = 0.0f;
    e2.x = 0.0f;
    e2.y = 0.0f;
    e2.z = 0.0f;
    Corners(&p, &e1, &e2);
    ring = lbl_8055F7C0->Add(&p, &e1, &e2, c->hint, 20.0f);
}

void GroundFire::Refresh(const FireCar* c) {
    Vec p;
    Vec e1;
    Vec e2;
    p.x = 0.0f;
    p.y = 0.0f;
    p.z = 0.0f;
    e1.x = 0.0f;
    e1.y = 0.0f;
    e1.z = 0.0f;
    e2.x = 0.0f;
    e2.y = 0.0f;
    e2.z = 0.0f;
    m = *(const VecMatrix*)c;
    Corners(&p, &e1, &e2);
    lbl_8055F7C0->Move(ring, &p, &e1, &e2, c->hint);
}

BoostFireMan::BoostFireMan(void) {
    Reset();
    PartParams e;
    memset(&e, 0, sizeof(e));
    e.type = 1;
    e.maxParticles = 500;
    e.maxLife = 0.5f;
    e.spewRate = 1.0f;
    e.spread = ValV3(0.0f, 0.0f, 0.0f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.gravity = -1.0f;
    e.drag = 0.1f;
    e.priority = 2;
    e.sizeRamp = 1.0f;
    e.sizeConst = 1.0f;
    e.alphaRamp = -1.0f;
    e.alphaConst = 1.0f;
    e.blueRamp = -1.0f;
    e.greenRamp = -1.0f;
    e.redRamp = -1.0f;
    e.blueConst = 1.0f;
    e.greenConst = 1.0f;
    e.redConst = 1.0f;
    e.animRamp = 2.0f;
    e.frames = 0x40;
    e.randomFrame = 1;
    e.unk89 = 1;
    emitter = CreateParticleSystem(&e, "boost fire", gBoostFireTextureName);
    RegisterEventHandler(HandleBoostFireEvent, 14);
    RegisterEventHandler(HandleEventSetT, 13);
}

BoostFireMan::~BoostFireMan(void) {
    EventUnInstallHandler(HandleEventSetT);
    EventUnInstallHandler(HandleBoostFireEvent);
    DestroyParticleSystem(emitter);
}

void BoostFireMan::SetT(int i) { entries[i].t = 1.0f; }

void BoostFireMan::SetActive(int i) { entries[i].active = 1; }

void BoostFireMan::Reset(void) {
    for (int i = 0; i < 8; i++) {
        entries[i].t = -1.0f;
        entries[i].active = 0;
    }
}


/* Helper name unproven: the i-th boost entry. */
inline BoostEntry* BoostFireMan::Entry(int i) {
    return &entries[i];
}

// Helper names unproven.
static inline void AddV(Vec* o, const Vec* a, const Vec* b) {
    o->x = a->x + b->x;
    o->y = a->y + b->y;
    o->z = a->z + b->z;
}
static inline void AddR(Vec* o, const Vec& a, const Vec& b) {
    o->x = a.x + b.x;
    o->y = a.y + b.y;
    o->z = a.z + b.z;
}
void BoostFireMan::Update(int i, const FireCar* car, f32 dt, f32 dist) {
    BoostEntry* e = Entry(i);
    if (!((f32)__fabs(car->boost) <= __float_epsilon[0])) {
        e->active = 0;
        e->t = 0.0f;
    }
    if (e->active || e->t > 0.0f) {
        if (dist < 40000.0f) {
            Calc(i, car);
            const Vec* vel = &car->vel;
            int n = (int)(dt * car->speed);
            n = MAX(n, 1);
            n = MIN(n, 4);
            f32 step = dt / n;
            for (int k = 0; k < n; k++) {
                f32 f = -k * step;
                Vec off;
                SetVec(&off, vel->x * f, vel->y * f + -0.5f * Sq(f), vel->z * f);
                for (u32 j = 0; j < 2; j++) {
                    Vec p;
                    AddV(&p, &e->pts[j], &off);
                    fn_8028E584(emitter, &p, vel);
                }
            }
        }
        e->active = 0;
        e->t = e->t - dt;
    }
}

void BoostFireMan::Calc(int i, const FireCar* car) {
    BoostEntry* e = &entries[i];
    GetEffectInfo(i);
    MulVec(&e->pts[0], &car->wheels[2].pos, car->axes);
    e->pts[0].x = e->pts[0].x + car->pos.x;
    e->pts[0].y = e->pts[0].y + car->pos.y;
    e->pts[0].z = e->pts[0].z + car->pos.z;
    e->pts[0].y += 0.5f;
    MulVec(&e->pts[1], &car->wheels[3].pos, car->axes);
    e->pts[1].x = e->pts[1].x + car->pos.x;
    e->pts[1].y = e->pts[1].y + car->pos.y;
    e->pts[1].z = e->pts[1].z + car->pos.z;
    e->pts[1].y += 0.5f;
}

ExhaustTorchMan::ExhaustTorchMan(void) {
    Load();
    int n = GetEfxCarCount();
    for (int i = 0; i < n; i++) {
        FireModel* model = GetEffectInfo(i);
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
                total += GetEffectInfo(i)->nParts;
            }
        }
        f32 old = fn_802C9A4C(-grid / 0.325f);
        BeginTexturedDrawWorld(edgeTex);
        if (BeginStripDraw(total * 4)) {
            DrawEdges();
            fn_802C8E48();
        }
        fn_802C8D74();
        BeginTexturedDrawWorld(faceTex);
        if (BeginStripDraw(total * 8)) {
            DrawFaces();
            fn_802C8E48();
        }
        fn_802C8D74();
        fn_802C9A4C(old);
    }
}

void ExhaustTorchMan::Set(int i, const PlainValMatrix* part) {
    const FireCar* c;
    TorchEntry* e = &entries[i];
    if (part) {
        c = GetEfxCar(i);
        TransformPointByMtx(&e->pos, &part->origin, c);
        Mat3Mul((Mat3*)e->rot, &part->Mat(), (const Mat3*)c);
        e->len = 0.1625f * sizes[i] * (1.0f + EfxRandomFloat(-0.35f, 0.35f));
        e->frame = EfxRandomMod(16);
        if (!e->on) {
            e->on = 1;
            count++;
        }
    } else if (e->on) {
        e->on = 0;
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
    faceTex = fn_802CAC28(gBigFireFaceTexture, 0);
    edgeTex = fn_802CAC28(gBigFireEdgeTexture, 0);
    if (!GetExactSquareRoot(&grid, 16) || !GetExactLog2(&shift, grid)) {
        fn_802E317C("fire: numerical error with backfire textures");
    }
    unk1F4 = 16 - (shift << 1);
    cell = 1.0f / grid;
}

static inline void Vertex(u32 c, int idx, const Vec& p, f32 u, f32 v) { fn_802C8E00(p.x, p.y, p.z, u, v, c, idx); }  /* Helper name unproven */

void ExhaustTorchMan::DrawEdge(const Vec* p, int frame, const Vec* a, const Vec* b, f32 len) {
    Vec c[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    TAddS(&c[0], p, a, -len);
    TAddS(&c[0], &c[0], b, len);
    TAddS(&c[1], &c[0], a, 2.0f * len);
    TAddS(&c[2], &c[0], b, -2.0f * len);
    TAddS(&c[3], &c[1], b, -2.0f * len);
    Vertex(0xC0FFFFFF, 0, c[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, c[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, c[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, c[3], u1, v1);
}

void ExhaustTorchMan::DrawFace(const TorchEntry* m, int frame, f32 len) {
    Vec c[4];
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    CellUV(frame, &u0, &u1, &v0, &v1);
    TAddS(&c[0], &m->pos, &m->rot[2], -len);
    TAddS(&c[1], &c[0], &m->rot[1], 2.0f * len);
    TAddS(&c[2], &c[0], &m->rot[2], 2.0f * len);
    TAddS(&c[3], &c[1], &m->rot[2], 2.0f * len);
    Vertex(0xC0FFFFFF, 0, c[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, c[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, c[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, c[3], u1, v1);
    TAddS(&c[0], &m->pos, &m->rot[0], -len);
    TAddS(&c[1], &c[0], &m->rot[1], 2.0f * len);
    TAddS(&c[2], &c[0], &m->rot[0], 2.0f * len);
    TAddS(&c[3], &c[1], &m->rot[0], 2.0f * len);
    Vertex(0xC0FFFFFF, 0, c[0], u0, v0);
    Vertex(0xC0FFFFFF, 0, c[1], u1, v0);
    Vertex(0xC0FFFFFF, 1, c[2], u0, v1);
    Vertex(0xC0FFFFFF, 1, c[3], u1, v1);
}

/* Helper name unproven: o = a + v * k; the boundary is needed (in place: DrawEdges 100 -> 96.58, DrawFaces -> 99.57) */
/* Helper name unproven */
inline void ExhaustTorchMan::TransformTorchPart(int i, const PlainValMatrix* part) {
    const FireCar* c = GetEfxCar(i);
    TransformPointByMtx(&entries[i].pos, &part->origin, c);
    Mat3Mul((Mat3*)entries[i].rot, &part->Mat(), (const Mat3*)c);
}

void ExhaustTorchMan::DrawEdges(void) {
    const Vec* right = GetCameraMatrix()->basis;
    const Vec* up = &GetCameraMatrix()->basis[1];
    int i;
    for (i = 0; i < GetEfxCarCount(); ++i) {
        const TorchEntry* entry = &entries[i];
        if (entry->on) {
            FireModel* model = GetEffectInfo(i);
            int n = model->nParts;
            for (int k = 0; k < n; k++) {
                const PlainValMatrix* part = fn_80288060(model, k);
                TransformTorchPart(i, part);
                Vec p;
                TAddS(&p, &entries[i].pos, &entries[i].rot[1], entry->len);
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
            FireModel* model = GetEffectInfo(i);
            int n = model->nParts;
            for (int k = 0; k < n; k++) {
                const PlainValMatrix* part = fn_80288060(model, k);
                TransformTorchPart(i, part);
                Vec p;
                const f32 length = entry->len;
                TAddS(&p, &entries[i].pos, &entries[i].rot[1], length);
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
        if (GetEffectInfo(i)->nParts > 0) {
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
    FireModel* model = GetEffectInfo(car);
    int n;
    n = model->nParts;
    BackfireEntry* e = &entries[ev->Car()];
    if (ev->mode < 0) {
        e->state = 2;
        e->a = ev->x;
        e->b = EfxRandomFloat(0.5f, 1.0f);
        e->c = EfxRandomMod(n);
        e->d = fn_80288060(model, lbl_802FA9F0[e->c] % n);
    } else {
        e->state = 0x12;
        e->a = ev->x;
        e->b = EfxRandomFloat(0.05f, 0.1f);
        e->c = 0;
        e->d = fn_80288060(model, ev->mode % n);
    }
}

void BackfireMan::Event(const BackfireEvt* ev) {
    Fire(ev);
}

void BackfireMan::Tick(int i, int on) {
    BackfireEntry* e = &entries[i];
    if (!on) {
        if (e->state != 0) {
            e->state = 3;
        }
        e->d = 0;
    } else if (e->state == 3) {
        e->state = 1;
    } else if ((e->state & 0xF) == 2) {
        e->b = e->b - GetWorldFrameTime();
        if (e->b < 0.0f) {
            e->state = 1;
            e->b = 0.0f;
            e->d = 0;
        } else if (!(e->state & 0x10) && EfxRandomMod(40) == 0) {
            FireModel* model = GetEffectInfo(i);
            int n = model->nParts;
            e->c = (e->c + 1) % 8;
            e->d = fn_80288060(model, lbl_802FA9F0[e->c] % n);
        }
    }
    torch->Set(i, e->d);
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
    Vec v;
    v.x = 0.0f;
    v.y = 0.0f;
    v.z = 0.0f;
    TorchFire* t = entries;
    for (int i = 0; i < count; t++, i++) {
        if (t->on) {
            SpawnSmallFireSmoke((const Vec*)&t->pos, &v);
            fn_8028E584(emitter, (const Vec*)&t->pos, &v);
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
    PartParams e;
    e.maxParticles = 0xC0;
    e.maxLife = 0.5f;
    e.spewRate = 1.0f;
    e.type = 1;
    e.spread = ValV3(0.2f, 0.2f, 0.2f);
    e.velScale = ValV3(1.0f, 1.0f, 1.0f);
    e.upKick = 0.0f;
    e.gravity = -0.05f;
    e.sizeRamp = 0.5f;
    e.sizeConst = 0.2f;
    e.alphaRamp = -3.0f;
    e.alphaConst = 3.0f;
    e.blueRamp = -0.4f;
    e.greenRamp = -0.4f;
    e.redRamp = -0.4f;
    e.blueConst = 0.6f;
    e.greenConst = 0.6f;
    e.redConst = 0.6f;
    e.animRamp = 1.0f;
    e.frames = 0x40;
    e.randomFrame = 1;
    e.priority = 2;
    e.unk89 = 1;
    emitter = CreateParticleSystem(&e, "torch fire", gFireTextureName);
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

void UpdateFireCarEffects(const FireCarEntry* e, int n) {
    f32 dt = GetWorldFrameTime();
    if ((f32)__fabs(dt) <= __float_epsilon[0]) {
        return;
    }
    for (int i = 0; i < n; e++, i++) {
        FireCar* car;
        s32 idx;
        u8 on;
        on = e->active;
        idx = e->index;
        car = e->car;
        gEngineFireManager->Set(idx, on && car->state == 11);
        gBackfireManager->Tick(idx, on);
        if (lbl_8055F7D0) {
            lbl_8055F7D0->Toggle(idx, on && car->state == 12);
        }
        if (gBoostFireManager) {
            gBoostFireManager->Update(idx, car, dt, e->dist);
        }
    }
}

int HandleFireEvent(const void* ev) {
    gTorchFireManager->Add((const TorchFire*)ev);
    return 0x14;
}

}  // extern "C"
