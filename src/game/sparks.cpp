// Sparks and debris (0x8028A664-0x8028CED8): short and long impact sparks drawn as streaks,
// glass shards, terrain chunks thrown up by skidding or fast wheels, the debris chunk system,
// paint splats and the explosion sequences. Names are guesses apart from the allocation tags,
// file names and value keys.
#include "game/common.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "game/vecmatrix.h"
#include "game/math_types.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"

// SparkMtx: vecmatrix.h's VecMatrix.
struct SparkWheel {
    Vec pos;     // offset 0x0
    Vec v0C;     // offset 0xC
    Vec v18;     // offset 0x18
    f32 speed;   // offset 0x24
    f32 slip;    // offset 0x28
    u32 flags;   // offset 0x2C
    u8 ground;   // offset 0x30
    f32 size;    // offset 0x34
    s32 terrain; // offset 0x38
};

struct SparkCar {
    Vec axes[3];  // offset 0x0
    Vec pos;      // offset 0x24
    s16 hint;     // offset 0x30
    Vec vel;      // offset 0x34
    u8 pad40[0x70 - 0x40];
    SparkWheel wheels[4];  // offset 0x70
};

struct SparkEntry {
    SparkCar* car;  // offset 0x0
    s32 index;      // offset 0x4
    f32 dist;       // offset 0x8
    u8 active;      // offset 0xC
};

class Chunks {
public:
    virtual ~Chunks(void) {}
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void Draw(void) = 0;
    virtual void Spawn(const Vec* pos, const Vec* vel, int slot, int a) = 0;
};

class SparkNode {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
    virtual f32 GetFloat(const char* key, f32 def);
    virtual s32 GetIntValue2(const char* key);
    virtual int GetBool(const char* key, int def);
    virtual ValVec3 GetVec3(const char* key);
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);
    virtual void Unk3C(void);
    virtual void Unk40(void);
    virtual void Unk44(void);
    virtual void Unk48(void);
    virtual void Unk4C(void);
    virtual void Unk50(void);
    virtual void Unk54(void);
    virtual void Unk58(void);
    virtual SparkNode* Find(const char* name);
};

#include "game/fxseq.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/vecmul.h"

extern "C" {
double log2(double x);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
}  // extern "C"
f32 Dot(float, float, float, float, float, float);
extern "C" {
int GetCurrentViewIndex(void);
const VecMatrix* GetViewCamera(int view);
int DidViewCut(int view);
f32 GetWorldTime(void);
f32 GetWorldFrameTime(void);
void RegisterEventHandler(int (*h)(const void* ev), u8 type);
void EventUnInstallHandler(int (*h)(const void* ev));
const SparkCar* GetEfxCar(s32 i);
void RegisterEfxCallback(void (*cb)(const SparkEntry* e, int n));
int EfxRandomMod(int n);
int EfxRandomInt(int lo, int hi);
f32 EfxRandomFloat(f32 lo, f32 hi);
void fn_80288A70(const void* ev, const Vec* v, f32 x);
void* CreateParticleSystem(PartParams* desc, const char* name, const char* tex);
void DestroyParticleSystem(void* e);
void fn_8028E584(void* e, const void* p, const void* v);
Chunks* fn_802929D8(int type, const char* base, int inst, const char* remap);
SparkNode* FindTrackEffectNode(const char* name);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
const Vec* GetLightDirection(void);
f32 fn_802C9A4C(f32 lod);
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
double sin(double x);
double cos(double x);
}

void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern f32 __float_epsilon[];  // FLT_EPSILON
extern u32 lbl_8055D430;    // debug flags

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

struct Spark {
    Spark(void);
    Vec pos;  // offset 0x0
    Vec vel;  // offset 0xC
    f32 t;    // offset 0x18
};

struct XVec {
    f32 v[3];
};

struct Explosion {
    f32 t;            // offset 0x0
    XVec pos;         // offset 0x4
    FXSequence* seq;  // offset 0x10
};

struct ExplosionSet {
    Explosion ex[16];  // offset 0x0
    s32 count;         // offset 0x140
};

struct ImpactEv {
    Vec vel;      // offset 0x0
    Vec pos;      // offset 0xC
    Vec v18;      // offset 0x18
    Vec normal;   // offset 0x24
    s32 car;      // offset 0x30
    s32 terrain;  // offset 0x34
};

struct SparkEv {
    Vec vel;  // offset 0x0
    Vec pos;  // offset 0xC
    u8 pad18[0x20 - 0x18];
};

class SparkSys {
public:
    SparkSys(int n, f32 life);
    ~SparkSys(void);
    void Reset(void);
    void Update(void);
    void Draw(void);
    void Emit(int n, const Vec* pos, const Vec* vel, f32 spread);
    void Step(void);
    void DrawAll(const VecMatrix* cam, const VecMatrix* prev);

    Spark* pts;          // offset 0x0
    s32 count;           // offset 0x4
    s32 max;             // offset 0x8
    f32 life;            // offset 0xC
    f32 invLife;         // offset 0x10
    s32 tex;             // offset 0x14
    f32 lod;             // offset 0x18
    VecMatrix views[4];   // offset 0x1C
};

struct Shard {
    Shard(void);
    Vec pos;   // offset 0x0
    Vec vel;   // offset 0xC
    Vec axis;  // offset 0x18
    f32 t;     // offset 0x24
};

class ShardSys {
public:
    u32 ShadeColor(Mat3& r, Vec& light);
public:
    ShardSys(int n);
    ~ShardSys(void);
    void Reset(void);
    void Step(void);
    void Draw(void);
    void Emit(int n, const Vec* pos, const Vec* vel, f32 spread);

    Shard* pts;  // offset 0x0
    s32 count;   // offset 0x4
    s32 max;     // offset 0x8
    s32 tex;     // offset 0xC
    f32 lod;     // offset 0x10
};

struct TerChunk {
    Chunks* sys;    // offset 0x0
    f32 thresh;     // offset 0x4
    s32 skid;       // offset 0x8
    s32 rnd;        // offset 0xC
};

ModuleTag lbl_8055F6E8;
SparkSys* gShortSparks;    // short sparks
SparkSys* gLongSparks;    // long sparks
ShardSys* gGlassShards;    // glass shards
Chunks* gDebrisChunks;      // debris
FXSequence* gExplosionSequencePtr;  // explosion sequence
void* gPaintSplatParticles;        // paint splat emitter
TerChunk lbl_804B3238[8];
ExplosionSet lbl_804B32B8;

extern "C" {

void LoadTerrainChunkData(void);
void FreeTerChunkSystems(void);
void CreatePaintSplashEffect(void);
void FreePaintSplatEmitter(void);
void UpdateExplosions(void);
int HandleSparkEvent(const void* ev);
int ProcessImpactEffects(const void* ev);
int HandleExplosionEvent(const void* ev);
int HandleGlassShardEvent(const void* ev);
int HandlePaintSplatEvent(const void* ev);

void InitializeSparkEffects(void) {
    gShortSparks = new ("short sparks") SparkSys(0x80, 0.5f);
    gLongSparks = new ("long sparks") SparkSys(0x60, 1.0f);
    gGlassShards = new ("glass shards") ShardSys(0x60);
    gDebrisChunks = fn_802929D8(1, "debris", 0, 0);
    gExplosionSequencePtr = FXSequence::Load("expseq.val");
    lbl_804B32B8.count = 0;
    LoadTerrainChunkData();
    CreatePaintSplashEffect();
    RegisterEventHandler(HandleSparkEvent, 0);
    RegisterEventHandler(ProcessImpactEffects, 1);
    RegisterEventHandler(HandleExplosionEvent, 2);
    RegisterEventHandler(HandleGlassShardEvent, 7);
    RegisterEventHandler(HandlePaintSplatEvent, 8);
}

void UninstallEventHandlersAndFreeMemory(void) {
    EventUnInstallHandler(HandlePaintSplatEvent);
    EventUnInstallHandler(HandleGlassShardEvent);
    EventUnInstallHandler(HandleExplosionEvent);
    EventUnInstallHandler(ProcessImpactEffects);
    EventUnInstallHandler(HandleSparkEvent);
    FreePaintSplatEmitter();
    FreeTerChunkSystems();
    if (gExplosionSequencePtr) {
        gExplosionSequencePtr->Free();
    }
    gExplosionSequencePtr = 0;
    delete gDebrisChunks;
    gDebrisChunks = 0;
    delete gGlassShards;
    gGlassShards = 0;
    delete gShortSparks;
    gShortSparks = 0;
    delete gLongSparks;
    gLongSparks = 0;
}

void ResetAllSystems(void) {
    gShortSparks->Reset();
    gLongSparks->Reset();
    gGlassShards->Reset();
    gDebrisChunks->Reset();
    for (int i = 0; i < 8; i++) {
        if (lbl_804B3238[i].sys) {
            lbl_804B3238[i].sys->Reset();
        }
    }
}

void UpdateSparkSystems(void) {
    gShortSparks->Update();
    gLongSparks->Update();
    gGlassShards->Step();
    gDebrisChunks->Update();
    for (int i = 0; i < 8; i++) {
        if (lbl_804B3238[i].sys) {
            lbl_804B3238[i].sys->Update();
        }
    }
}

void DrawSparkEffects(int) {
    gShortSparks->Draw();
    gLongSparks->Draw();
    gGlassShards->Draw();
    UpdateExplosions();
}

void DrawAllSystems(void) {
    gDebrisChunks->Draw();
    for (int i = 0; i < 8; i++) {
        if (lbl_804B3238[i].sys) {
            lbl_804B3238[i].sys->Draw();
        }
    }
}

void AddExplosionSequence(const Vec* pos, FXSequence* seq, f32 scale) {
    if (seq && (u32)lbl_804B32B8.count < 16) {
        lbl_804B32B8.ex[lbl_804B32B8.count].t = GetWorldTime();
        *(ValVec3*)&lbl_804B32B8.ex[lbl_804B32B8.count].pos = *(const ValVec3*)pos;
        lbl_804B32B8.ex[lbl_804B32B8.count].seq = seq;
        lbl_804B32B8.count++;
    }
}

void UpdateExplosions(void) {
    f32 now = GetWorldTime();
    for (int i = 0; i < lbl_804B32B8.count;) {
        Explosion* e = &lbl_804B32B8.ex[i];
        if (!e->seq->Play(now - e->t, (const ValVec3*)&e->pos)) {
            *e = lbl_804B32B8.ex[--lbl_804B32B8.count];
        } else {
            i++;
        }
    }
}

void GenerateSkidEffects(const SparkEntry* e, int n);

void LoadTerrainChunkData(void) {
    int n = 0;
    for (int i = 0; i < 8; i++) {
        TerChunk* tc = &lbl_804B3238[i];
        char buf[32];
        SafeSprintf(buf, sizeof(buf), "terrain_%d", i);
        SparkNode* node = FindTrackEffectNode(buf);
        if (node) {
            node = node->Find("chunk");
        }
        if (node) {
            tc->sys = fn_802929D8(2, "terchunk", n, node->GetString("texture", ""));
            tc->thresh = node->GetFloat("skid_thresh", 2.5f);
            int k = node->GetInt("skid_chance", 20);
            k = MAX(k, 0);
            tc->skid = MIN(k, 100);
            k = node->GetInt("random_chance", 2);
            k = MAX(k, 0);
            tc->rnd = MIN(k, 100);
            n++;
        } else {
            tc->sys = 0;
        }
    }
    RegisterEfxCallback(GenerateSkidEffects);
}

void FreeTerChunkSystems(void) {
    for (int i = 0; i < 8; i++) {
        TerChunk* tc = &lbl_804B3238[i];
        if (tc->sys) {
            delete tc->sys;
            tc->sys = 0;
        }
    }
}

void GenerateSkidEffects(const SparkEntry* e, int n) {
    const SparkWheel* w;
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    f32 maxDist = 2500.0f;
    for (int i = 0; i < n; e++, i++) {
        const SparkCar* car = e->car;
        if (!e->active || e->dist > maxDist) {
            continue;
        }
        w = car->wheels;
        for (int j = 0; j < 4; j++, w++) {
            if (!w->ground || w->terrain < 0 || w->terrain >= 8) {
                continue;
            }
            TerChunk* tc = &lbl_804B3238[w->terrain];
            if (!tc->sys || (w->flags & 8)) {
                continue;
            }
            int r = EfxRandomMod(100);
            if (w->slip > tc->thresh && r < tc->skid) {
                Vec p = w->v0C;
                Vec d;
                Vec v;
                TScale(&d, &car->axes[1], EfxRandomFloat(0.2f, 1.0f));
                TAddS(&d, &d, &car->axes[2], EfxRandomFloat(-0.2f, -1.0f));
                PSVECNormalize(&d, &d);
                TScale(&d, &d, w->size);
                p.x = p.x + d.x;
                p.y = p.y + d.y;
                p.z = p.z + d.z;
                TScale(&v, &car->vel, 0.87f);
                v.y += 3.0f;
                TAddS(&v, &v, &car->axes[0], w->pos.x > 0.0f ? 1.0f : -1.0f);
                f32 s = (1.0f / 30.0f) * w->speed;
                v.x = v.x + EfxRandomFloat(-s, s);
                v.z = v.z + EfxRandomFloat(-s, s);
                tc->sys->Spawn(&p, &v, car->hint, i);
            } else if (w->speed > 25.0f && r < tc->rnd) {
                Vec p;
                Vec v;
                p.x = w->pos.x;
                p.y = w->pos.y;
                p.z = w->pos.z - 0.2f;
                MulVec(&p, &p, car->axes);
                p.x = p.x + car->pos.x;
                p.y = p.y + car->pos.y;
                p.z = p.z + car->pos.z;
                TScale(&v, &car->axes[2], -1.0f);
                TAddS(&v, &v, &car->axes[1], EfxRandomFloat(0.5f, 1.0f));
                TScale(&v, &v, w->speed * EfxRandomFloat(0.1f, 0.175f));
                TAddS(&v, &v, &car->vel, 0.65f);
                TAddS(&v, &v, &car->axes[0], w->pos.x > 0.0f ? 1.0f : -1.0f);
                f32 s = (1.0f / 30.0f) * w->speed;
                v.x = v.x + EfxRandomFloat(-s, s);
                v.z = v.z + EfxRandomFloat(-s, s);
                tc->sys->Spawn(&p, &v, car->hint, i);
            }
        }
    }
}

static inline int PaintOn(void) {
    int on = 0;
    if ((lbl_8055D430 & 1) && (lbl_8055D430 & 8)) {
        on = 1;
    }
    return on;
}

void CreatePaintSplashEffect(void) {
    const char* tex = "splash.tex";
    if (PaintOn()) {
        PartParams e;
        e.maxParticles = 0x80;
        e.maxLife = 0.5f;
        e.spewRate = 1.0f;
        e.type = 0;
        e.spread.x = 5.0f;
        e.spread.y = 5.0f;
        e.spread.z = 5.0f;
        e.velScale.x = 0.35f;
        e.velScale.y = 0.35f;
        e.velScale.z = 0.35f;
        e.gravity = 0.5f;
        e.priority = 5;
        e.sizeRamp = 2.5f;
        e.sizeConst = 1.0f;
        e.alphaRamp = -1.5f;
        e.alphaConst = 1.5f;
        e.blueRamp = 0.0f;
        e.greenRamp = 0.0f;
        e.redRamp = 0.0f;
        e.greenConst = 1.0f;
        e.redConst = 1.0f;
        e.blueConst = 0.0f;
        gPaintSplatParticles = CreateParticleSystem(&e, "paint splat", tex);
    } else {
        gPaintSplatParticles = 0;
    }
}

void FreePaintSplatEmitter(void) {
    if (gPaintSplatParticles) {
        DestroyParticleSystem(gPaintSplatParticles);
        gPaintSplatParticles = 0;
    }
}


int ProcessImpactEffects(const void* evp) {
    const ImpactEv* ev = (const ImpactEv*)evp;
    f32 mag = PSVECMag(&ev->v18);
    int n = MinI(MaxI((int)(0.002f * mag), 0), 0x60);
    s16 hint = GetEfxCar(ev->car)->hint;
    if (n > 0) {
        f32 k = 0.0003f * mag;
        f32 lift = MIN(7.0f, k);
        lift = MAX(lift, 3.0f);
        f32 spread = MIN(k, 5.0f);
        f32 cap = 0.0f;
        if (ev->terrain == 0x6E || ev->terrain < 8) {
            cap = 100.0f;
        }
        for (int i = 0; i < n; i++) {
            Vec d;
            TScale(&d, &ev->vel, EfxRandomFloat(-0.25f, 1.0f));
            d.x = d.x + EfxRandomFloat(-spread, spread);
            d.y = d.y + (lift + EfxRandomFloat(-2.5f, 2.5f));
            d.z = d.z + EfxRandomFloat(-spread, spread);
            f32 dot = PSVECDotProduct(&ev->normal, &d);
            f32 s = -dot + EfxRandomFloat(-1.5f, 3.0f);
            s = MIN(cap, s);
            s = MAX(s, 0.0f);
            TAddS(&d, &d, &ev->normal, s);
            gDebrisChunks->Spawn(&ev->pos, &d, hint, ev->car);
        }
        int m = 1.5f * n;
        k = MIN(k, 8.0f);
        Vec v;
        v.x = ev->vel.x / 4.0f;
        v.y = ev->vel.y / 4.0f;
        v.z = ev->vel.z / 4.0f;
        v.y += 0.25f * k;
        gShortSparks->Emit(m, &ev->pos, &v, k);
        gLongSparks->Emit(m, &ev->pos, &v, k);
    }
    int chunkCount;
    Chunks* sys;
    if (ev->terrain >= 0 && ev->terrain < 8 && (sys = lbl_804B3238[ev->terrain].sys) != 0) {
        chunkCount = n / 3;
        f32 spread = MIN(0.0003f * mag, 6.0f);
        f32 zero = 0.0f;
        for (int i = 0; i < chunkCount; i++) {
            Vec d;
            TScale(&d, &ev->vel, EfxRandomFloat(-0.25f, 1.0f));
            d.x = d.x + EfxRandomFloat(-spread, spread);
            d.y = d.y + EfxRandomFloat(-2.5f, 2.5f);
            d.z = d.z + EfxRandomFloat(-spread, spread);
            f32 s = -PSVECDotProduct(&ev->normal, &d);
            s = MAX(zero, s);
            TAddS(&d, &d, &ev->normal, s);
            sys->Spawn(&ev->pos, &d, hint, ev->car);
        }
    }
    return 0x38;
}

int HandleSparkEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    Vec v;
    Vec p;
    TScale(&v, &ev->vel, 0.5f);
    f32 s = 0.05f * PSVECMag(&ev->vel);
    for (int i = 0; i < 2; i++) {
        SetVec(&p, ev->pos.x + EfxRandomFloat(-0.15f, 0.15f), ev->pos.y + EfxRandomFloat(-0.15f, 0.15f),
               ev->pos.z + EfxRandomFloat(-0.15f, 0.15f));
        gShortSparks->Emit(1, &p, &v, s);
        gLongSparks->Emit(1, &p, &v, s);
    }
    return 0x20;
}

int HandleExplosionEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    Vec v;
    SetVec(&v, 0.0f, 0.0f, 0.0f);
    fn_80288A70(ev, &v, ev->pos.x);
    // NOTE (form unproven, verdict: legitimate source): single-use local; it sets the load order. The real form is unknown.
    f32 x = ev->pos.x;
    AddExplosionSequence(&ev->vel, gExplosionSequencePtr, x);
    return 0x14;
}

int HandleGlassShardEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    Vec v;
    TScale(&v, &ev->pos, 0.05f);
    gGlassShards->Emit(EfxRandomInt(0x18, 0x30), &ev->vel, &v, 6.0f);
    return 0x1C;
}

int HandlePaintSplatEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    for (int i = 0; i < 20; i++) {
        fn_8028E584(gPaintSplatParticles, &ev->vel, &ev->pos);
    }
    return 0x18;
}

}  // extern "C"

SparkSys::SparkSys(int n, f32 l) {
    pts = new ("sparks") Spark[n];
    count = 0;
    max = n;
    life = l;
    invLife = 1.0f / l;
    tex = LoadTextureByName("spark.tex", 0);
    lod = log2(40.0f / 3.0f);
}

Spark::Spark(void) {}

SparkSys::~SparkSys(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

void SparkSys::Reset(void) {
    count = 0;
    for (int i = 0; i < 4; i++) {
        views[i].basis[0].x = 1.0f;
        views[i].basis[0].y = 0.0f;
        views[i].basis[0].z = 0.0f;
        views[i].basis[1].x = 0.0f;
        views[i].basis[1].y = 1.0f;
        views[i].basis[1].z = 0.0f;
        views[i].basis[2].x = 0.0f;
        views[i].basis[2].y = 0.0f;
        views[i].basis[2].z = 1.0f;
        views[i].origin.x = 0.0f;
        views[i].origin.y = 0.0f;
        views[i].origin.z = 0.0f;
    }
}

void SparkSys::Update(void) { Step(); }

void SparkSys::Draw(void) {
    VecMatrix cam;
    int view = GetCurrentViewIndex();
    cam = *GetViewCamera(view);
    if (count > 0) {
        f32 old = fn_802C9A4C(lod);
        BeginTexturedDrawWorld(tex);
        if (!DidViewCut(view)) {
            DrawAll(&cam, &views[view]);
        } else {
            DrawAll(&cam, &cam);
        }
        EndTexturedDraw();
        fn_802C9A4C(old);
    }
    views[view] = cam;
}

void SparkSys::Emit(int n, const Vec* pos, const Vec* vel, f32 spread) {
    f32 now = GetWorldTime();
    int room = max - count;
    int m = MAX(n, 0);
    int k = MIN(m, room);
    for (int i = 0; i < k; i++) {
        Spark* s = &pts[count + i];
        s->pos.x = pos->x;
        s->pos.y = pos->y;
        s->pos.z = pos->z;
        SetVec(&s->vel, vel->x + EfxRandomFloat(-spread, spread), vel->y + EfxRandomFloat(-spread, spread),
               vel->z + EfxRandomFloat(-spread, spread));
        s->t = now;
    }
    count += k;
}

void SparkSys::Step(void) {
    f32 age = GetWorldTime() - life;
    f32 dt = GetWorldFrameTime();
    f32 g = 9.81f * dt;
    f32 down = 0.2f * g;
    f32 drag = 1.0f - (0.5f * dt);
    Spark* out = pts;
    for (int i = 0; i < count; i++) {
        Spark* s = &pts[i];
        if (s->t > age) {
            Vec v;
            v.x = s->vel.x * drag;
            v.y = s->vel.y * drag;
            v.z = s->vel.z * drag;
            v.y -= down;
            out->pos.x = s->pos.x + v.x * dt;
            out->pos.y = s->pos.y + v.y * dt;
            out->pos.z = s->pos.z + v.z * dt;
            out->vel = v;
            out->t = s->t;
            out++;
        }
    }
    count = out - pts;
}

void SparkSys::DrawAll(const VecMatrix* cam, const VecMatrix* prev) {
    if (!BeginStripDraw(count * 4)) {
        return;
    }
    f32 now = GetWorldTime();
    f32 dt = GetWorldFrameTime();
    Mat3 m = *(const Mat3*)prev;
    f32 t = m.m[0][1];
    m.m[0][1] = m.m[1][0];
    m.m[1][0] = t;
    t = m.m[0][2];
    m.m[0][2] = m.m[2][0];
    m.m[2][0] = t;
    t = m.m[1][2];
    m.m[1][2] = m.m[2][1];
    m.m[2][1] = t;
    Mat3* pm = &m;  // one named address: retail forms it once, among the copy's words
    MulMat(pm, pm, (const Mat3*)cam);
    for (int i = 0; i < count; i++) {
        Spark* s = &pts[i];
        Vec p;
        Vec d;
        f32 a = invLife * (now - s->t);
        // opaque white with the given alpha; the shared ARGB inline is the boundary (in place: DrawAll 100 -> 99.58)
        u32 color = ARGB((int)(255.0f * (1.0f - a * a)), 0xFF, 0xFF, 0xFF);
        TAddS(&p, &s->pos, &s->vel, 5.0f * -dt);
        p.x -= prev->origin.x;
        p.y -= prev->origin.y;
        p.z -= prev->origin.z;
        MulVec(&p, &p, (const Vec*)&m);
        const Vec& eye = cam->origin;
        p.x = p.x + eye.x;
        p.y = p.y + eye.y;
        p.z = p.z + eye.z;
        d.x = p.x - s->pos.x;
        d.y = p.y - s->pos.y;
        d.z = p.z - s->pos.z;
        f32 sign = PSVECDotProduct(&cam->basis[1], &d) > 0.0f ? 1.0f : -1.0f;
        Vec q[4];
        Vec u;
        u.x = cam->basis[1].x * sign;
        u.y = cam->basis[1].y * sign;
        u.z = cam->basis[1].z * sign;
        TAddS(&q[0], &s->pos, &u, -0.0375f);
        TAddS(&q[0], &q[0], &cam->basis[0], -0.0375f);
        TAddS(&q[1], &q[0], &cam->basis[0], 0.075f);
        q[2].x = q[0].x + d.x;
        q[2].y = q[0].y + d.y;
        q[2].z = q[0].z + d.z;
        TAddS(&q[2], &q[2], &u, 0.075f);
        TAddS(&q[3], &q[2], &cam->basis[0], 0.075f);
        AddStripDrawVertex(q[0].x, q[0].y, q[0].z, 0.0f, 1.0f, color, 0);
        AddStripDrawVertex(q[1].x, q[1].y, q[1].z, 1.0f, 1.0f, color, 0);
        AddStripDrawVertex(q[2].x, q[2].y, q[2].z, 0.0f, 0.0f, color, 1);
        AddStripDrawVertex(q[3].x, q[3].y, q[3].z, 1.0f, 0.0f, color, 1);
    }
    EndStripDraw();
}

ShardSys::ShardSys(int n) {
    pts = new ("shard tab") Shard[n];
    count = 0;
    max = n;
    tex = LoadTextureByName("shard.tex", 0);
    lod = log2(10.0);
}

Shard::Shard(void) {}

ShardSys::~ShardSys(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

void ShardSys::Reset(void) { count = 0; }

void ShardSys::Step(void) {
    f32 age = GetWorldTime() - 2.0f;
    f32 dt = GetWorldFrameTime();
    f32 drag;
    f32 down = 0.75f * (9.81f * dt);
    Shard* out = pts;
    drag = 1.0f;
    for (int i = 0; i < count; i++) {
        Shard* s = &pts[i];
        if (s->t > age) {
            Vec v;
            v.x = s->vel.x * drag;
            v.y = s->vel.y * drag;
            v.z = s->vel.z * drag;
            v.y -= down;
            out->pos.x = s->pos.x + v.x * dt;
            out->pos.y = s->pos.y + v.y * dt;
            out->pos.z = s->pos.z + v.z * dt;
            out->vel = v;
            out->axis = s->axis;
            out->t = s->t;
            out++;
        }
    }
    count = out - pts;
}

/* Helper name unproven: alpha from the light angle, white colour. */
inline u32 ShardSys::ShadeColor(Mat3& r, Vec& light) {
    u32 color;
    f32 d = PSVECDotProduct((const Vec*)r.m[1], &light);
    int al = (int)(192.0f * (d * d));
    al = MAX(al, 0);
    color = MIN(al, 0xFF) << 24 | 0xFFFFFF;
    return color;
}

void ShardSys::Draw(void) {
    // The rotation axis and the sine, declared ahead of everything else: they then take retail's saved registers.
    f32 z;
    f32 y;
    f32 x;
    f32 sn;
    if (count < 1) {
        return;
    }
    f32 old = fn_802C9A4C(lod);
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(count * 3)) {
        Vec light = *GetLightDirection();
        f32 now = GetWorldTime();
        for (int i = 0; i < count; i++) {
            Shard* s = &pts[i];
            Vec a;
            Mat3 r;
            TScale(&a, &s->axis, now - s->t);
            f32 ang = PSVECMag(&a);
            if (ang > 0.0001f) {
                f32 inv = 1.0f / ang;
                x = inv * a.x;
                y = inv * a.y;
                z = inv * a.z;
                sn = sin(ang);
                // The squares are named, t*x and t*y are written in each entry, and the y and z diagonal entries are
                // computed ahead of their rows (rigid RigidBody::Update, FACTS 2026-11-17 13:25).
                f32 t;
                f32 xx;
                f32 yy;
                f32 zz;
                f32 cs = cos(ang);
                xx = x * x;
                yy = y * y;
                zz = z * z;
                t = 1.0f - cs;
                r.m[0][0] = cs + t * xx;
                r.m[0][1] = y * (t * x) + sn * z;
                r.m[0][2] = z * (t * x) - sn * y;
                f32 yDiag = cs + t * yy;
                r.m[1][0] = y * (t * x) - sn * z;
                r.m[1][1] = yDiag;
                r.m[1][2] = z * (t * y) + sn * x;
                f32 zDiag = cs + t * zz;
                r.m[2][0] = z * (t * x) + sn * y;
                r.m[2][1] = z * (t * y) - sn * x;
                r.m[2][2] = zDiag;
            } else {
                r.m[0][0] = 1.0f;
                r.m[0][1] = 0.0f;
                r.m[0][2] = 0.0f;
                r.m[1][0] = 0.0f;
                r.m[1][1] = 1.0f;
                r.m[1][2] = 0.0f;
                r.m[2][0] = 0.0f;
                r.m[2][1] = 0.0f;
                r.m[2][2] = 1.0f;
            }
            u32 color = ShadeColor(r, light);
            Vec p;
            AddStripDrawVertex(s->pos.x, s->pos.y, s->pos.z, 0.0f, 1.0f, color, 0);
            TAddS(&p, &s->pos, (const Vec*)r.m[0], 0.1f);
            AddStripDrawVertex(p.x, p.y, p.z, 1.0f, 1.0f, color, 0);
            TAddS(&p, &s->pos, (const Vec*)r.m[2], 0.1f);
            AddStripDrawVertex(p.x, p.y, p.z, 0.0f, 0.0f, color, 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
    fn_802C9A4C(old);
}

void ShardSys::Emit(int n, const Vec* pos, const Vec* vel, f32 spread) {
    f32 now = GetWorldTime();
    int room = max - count;
    int m = MAX(n, 0);
    int k = MIN(m, room);
    for (int i = 0; i < k; i++) {
        Shard* s = &pts[count + i];
        s->pos.x = pos->x;
        s->pos.y = pos->y;
        s->pos.z = pos->z;
        SetVec(&s->vel, vel->x + EfxRandomFloat(-spread, spread), vel->y + EfxRandomFloat(-spread, spread),
               vel->z + EfxRandomFloat(-spread, spread));
        SetVec(&s->axis, EfxRandomFloat(-2.0f * 6.2831855f, 2.0f * 6.2831855f), EfxRandomFloat(-2.0f * 6.2831855f, 2.0f * 6.2831855f),
               EfxRandomFloat(-2.0f * 6.2831855f, 2.0f * 6.2831855f));
        s->t = now;
    }
    count += k;
}
