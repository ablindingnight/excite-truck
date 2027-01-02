// Collisions can send sparks, broken glass and debris flying. Wheels can also kick up pieces
// of the ground on surfaces that have a chunk effect.
// 1. At race setup, reserve room for 128 short sparks, 96 long sparks and 96 shards. A scrape can
//    request two sparks of each kind. A hard impact uses the strength of the blow to choose how much
//    debris and how many sparks to throw. Breaking a headlight or window can throw glass separately.
// 2. Nearby trucks kick up ground, except one whose view hides its body. Only wheels that are still on
//    and touching the ground count. In split screen, the game adjusts each camera's distance for
//    its field of view and uses the shorter result. A wheel can throw at most one piece per check,
//    first for skidding or, failing that, for spinning fast.
// 3. Short sparks last half a second and long ones a second. Draw their fading trails separately for
//    each view, accounting for camera motion unless the view just cut. Glass spins for two seconds.
// 4. Reset removes the sparks, glass and chunks. Teardown removes the event handlers and frees the effects.
// Unused: explosions (nothing sends the message) and paint splashes (the paint and ball debug switches are off).
// Talks to: efxman, collisionsound, cardmg, event, trkefx, chunks, world, mrender.
#include "game/chunks.h"
#include "game/event.h"
#include "game/dot.h"
#include "game/mem.h"
#include "game/partsys.h"
#include "game/common.h"
#include "game/efxcar.h"
#include "game/efxman.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/strfunc.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "game/math_types.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include "game/trailevent.h"
#include "game/rotvec.h"
#include <math.h>


#include "game/fxseq.h"
#include "game/vecmul.h"
#include "game/trkefx.h"
#include "game/smoke.h"


#include "game/mat3_inl.h"
#include "game/vec3_inl.h"
#include "game/sparks.h"
#include "game/physmsg.h"

struct Spark {
    Spark(void);
    ValVec3 pos;  // offset 0x0
    ValVec3 vel;  // offset 0xC
    // World time it was emitted.
    f32 t;    // offset 0x18
};

struct Explosion {
    f32 t;            // offset 0x0
    ValVec3 pos;      // offset 0x4
    FXSequence* seq;  // offset 0x10
};

struct ExplosionSet {
    // Unused: the US expseq.val has no sequences, so none is ever added.
    Explosion ex[16];  // offset 0x0
    s32 count;         // offset 0x140
};

struct SparkEv {
    // Unused: despite the name, the position, for explosion and paint splat events.
    ValVec3 vel;  // offset 0x0
    // Unused: the paint splat's direction; an explosion passes x as a scale, which is ignored.
    ValVec3 pos;  // offset 0xC
};

class SparkSys {
public:
    SparkSys(int n, f32 lifetime);
    ~SparkSys(void);
    void Reset(void);
    void Update(void);
    void Draw(void);
    void Emit(int n, const ValVec3* pos, const ValVec3* vel, f32 spread);
    void Step(void);
    void DrawAll(const ValMatrix* cam, const ValMatrix* prev);

    Spark* pts;          // offset 0x0
    s32 count;           // offset 0x4
    s32 max;             // offset 0x8
    // Seconds a spark lives.
    f32 life;            // offset 0xC
    f32 invLife;         // offset 0x10
    // spark.tex.
    s32 tex;             // offset 0x14
    // Texture LOD bias while drawing.
    f32 lod;             // offset 0x18
    // Each view's camera matrix from the last draw, for the streaks.
    ValMatrix views[4];   // offset 0x1C
};

struct Shard {
    Shard(void);
    ValVec3 pos;   // offset 0x0
    ValVec3 vel;   // offset 0xC
    // Despite the name, the spin in radians/s about each axis, up to 4 pi either way.
    ValVec3 axis;  // offset 0x18
    // World time it was emitted.
    f32 t;     // offset 0x24
};

class ShardSys {
public:
public:
    ShardSys(int n);
    ~ShardSys(void);
    void Reset(void);
    void Step(void);
    void Draw(void);
    void Emit(int n, const ValVec3* pos, const ValVec3* vel, f32 spread);

    Shard* pts;  // offset 0x0
    s32 count;   // offset 0x4
    s32 max;     // offset 0x8
    // shard.tex.
    s32 tex;     // offset 0xC
    // Texture LOD bias while drawing.
    f32 lod;     // offset 0x10
};

struct TerChunk {
    // Pieces a wheel can kick up on this surface. Without a chunk effect, wheels throw no pieces here.
    Chunks* sys;    // offset 0x0
    // For an attached wheel on the ground, subtract 1.4 from normalized tire slip and take zero if negative.
    // Throwing a piece for a skid needs this adjusted slip above "skid_thresh" and a roll below the skid percentage.
    // If either test fails and the wheel spins above 25 radians per second, compare the same roll
    // with the spin percentage instead.
    f32 thresh;     // offset 0x4
    // "skid_chance" and "random_chance", percent; the latter when the wheel spins over 25.
    s32 skid;       // offset 0x8
    s32 rnd;        // offset 0xC
};

SparkSys* gShortSparks;    // short sparks
SparkSys* gLongSparks;    // long sparks
ShardSys* gGlassShards;    // glass shards
Chunks* gDebrisChunks;      // debris
FXSequence* gExplosionSequencePtr;  // explosion sequence
PartSys* gPaintSplatParticles;        // paint splat emitter
TerChunk gTerChunkSystems[8];
ExplosionSet gExplosions;

void LoadTerrainChunkData(void);
void FreeTerChunkSystems(void);
void CreatePaintSplashEffect(void);
void FreePaintSplatEmitter(void);
void UpdateExplosions(void);
int HandleSparkEvent(const void* evp);
int ProcessImpactEffects(const void* evp);
int HandleExplosionEvent(const void* evp);
int HandleGlassShardEvent(const void* evp);
int HandlePaintSplatEvent(const void* evp);

// Makes the short (128, life 0.5) and long (96, life 1) spark systems, the glass shards (96), the debris chunks and
// the explosion sequence (expseq.val), loads the terrain chunk data, makes the paint splash effect and hooks up the
// event handlers for sparks (0), impacts (1), explosions (2), glass (7) and paint splats (8).
void InitializeSparkEffects(void) {
    gShortSparks = new ("short sparks") SparkSys(0x80, 0.5f);
    gLongSparks = new ("long sparks") SparkSys(0x60, 1.0f);
    gGlassShards = new ("glass shards") ShardSys(0x60);
    gDebrisChunks = CreateDefaultChunkSystem(CHUNK_TYPE_CAR, "debris", 0, 0);
    gExplosionSequencePtr = FXSequence::Load("expseq.val");
    gExplosions.count = 0;
    LoadTerrainChunkData();
    CreatePaintSplashEffect();
    RegisterEventHandler(HandleSparkEvent, kPhysMsgSpark);
    RegisterEventHandler(ProcessImpactEffects, kPhysMsgImpact);
    RegisterEventHandler(HandleExplosionEvent, kPhysMsgExplosion);
    RegisterEventHandler(HandleGlassShardEvent, kPhysMsgGlassShard);
    RegisterEventHandler(HandlePaintSplatEvent, kPhysMsgPaintSplat);
}

// Removes the event handlers, frees the paint splat emitter, the terrain chunk systems, the explosion sequence and
// the debris, glass and spark systems (the terrain chunk emitting hook and the explosion list are left as they are).
void FreeSparkEffects(void) {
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

// Resets the spark, shard and debris systems and each terrain chunk system.
void ResetSparkSystems(void) {
    gShortSparks->Reset();
    gLongSparks->Reset();
    gGlassShards->Reset();
    gDebrisChunks->Reset();
    for (int i = 0; i < 8; i++) {  // terrain surface slots
        if (gTerChunkSystems[i].sys) {
            gTerChunkSystems[i].sys->Reset();
        }
    }
}

// Updates the spark, shard and debris systems and each terrain chunk system.
void UpdateSparkSystems(void) {
    gShortSparks->Update();
    gLongSparks->Update();
    gGlassShards->Step();
    gDebrisChunks->Update();
    for (int i = 0; i < 8; i++) {
        if (gTerChunkSystems[i].sys) {
            gTerChunkSystems[i].sys->Update();
        }
    }
}

// Draws the short sparks, long sparks and glass shards, and runs the explosion sequences.
void DrawSparkEffects(int) {
    gShortSparks->Draw();
    gLongSparks->Draw();
    gGlassShards->Draw();
    UpdateExplosions();
}

// Draws the debris chunks and each terrain chunk system.
void DrawAllSystems(void) {
    gDebrisChunks->Draw();
    for (int i = 0; i < 8; i++) {
        if (gTerChunkSystems[i].sys) {
            gTerChunkSystems[i].sys->Draw();
        }
    }
}

// Starts the sequence at the position, noting the time; ignored without a sequence or when 16 are already running.
void AddExplosionSequence(const ValVec3* pos, FXSequence* seq, f32 scale) {
    if (seq && gExplosions.count < sizeof(gExplosions.ex) / sizeof(gExplosions.ex[0])) {
        gExplosions.ex[gExplosions.count].t = GetWorldTime();
        gExplosions.ex[gExplosions.count].pos = *pos;
        gExplosions.ex[gExplosions.count].seq = seq;
        gExplosions.count++;
    }
}

// Plays each running explosion sequence at its age; a sequence that is finished is replaced by the last one in the
// list.
void UpdateExplosions(void) {
    f32 now = GetWorldTime();
    for (int i = 0; i < gExplosions.count;) {
        Explosion* e = &gExplosions.ex[i];
        if (!e->seq->Play(now - e->t, &e->pos)) {
            *e = gExplosions.ex[--gExplosions.count];
        } else {
            i++;
        }
    }
}

void EmitTerrainChunks(const EfxEntry* car_entry, int n);

// For each of the 8 terrain surfaces that has a "chunk" node under terrain_<n>, makes a chunk system with its texture
// and reads skid_thresh, skid_chance and random_chance (defaults 2.5, 20 and 2; the chances held between 0 and 100).
// Always hooks up the terrain chunk emitting.
void LoadTerrainChunkData(void) {
    int n = 0;
    for (int i = 0; i < 8; i++) {
        TerChunk* tc = &gTerChunkSystems[i];
        char buf[32];
        SafeSprintf(buf, sizeof(buf), "terrain_%d", i);
        ValueNode* node = FindTrackEffectNode(buf);
        if (node) {
            node = node->FindChild("chunk");
        }
        if (node) {
            tc->sys = CreateDefaultChunkSystem(CHUNK_TYPE_TERRAIN, "terchunk", n, node->GetString("texture", ""));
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
    RegisterEfxCallback(EmitTerrainChunks);
}

// Deletes each terrain chunk system.
void FreeTerChunkSystems(void) {
    for (int i = 0; i < 8; i++) {
        TerChunk* tc = &gTerChunkSystems[i];
        if (tc->sys) {
            delete tc->sys;
            tc->sys = 0;
        }
    }
}

// Skip a frame with effectively no elapsed time. Reject trucks hidden by a view following them or
// farther than 50 units after scaling distance by each view's aspect scale and taking the minimum.
// For each attached wheel touching a surface with chunks, roll once from 0 to 99. If slip exceeds
// the threshold and the roll is below the skid percentage, throw from the tire edge at 87% of truck velocity
// plus an upward push. Otherwise a spin above 25 radians per second and a roll below the surface's spin chance
// give a backward and upward kick proportional to spin plus 65% of truck velocity.
// Both throws add an outward push and random horizontal motion.
void EmitTerrainChunks(const EfxEntry* car_entry, int n) {
    const EfxWheel* w;
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    f32 maxDist = 2500.0f;
    for (int i = 0; i < n; car_entry++, i++) {
        const EfxCar* car = car_entry->car;
        if (!car_entry->active || car_entry->dist > maxDist) {
            continue;
        }
        w = car->wheels;
        for (int j = 0; j < 4; j++, w++) {
            if (!w->contact || w->surface < 0 || w->surface >= 8) {
                continue;
            }
            TerChunk* tc = &gTerChunkSystems[w->surface];
            if (!tc->sys || (w->flags & 8)) {
                continue;
            }
            int r = EfxRandomMod(100);
            if (w->compression > tc->thresh && r < tc->skid) {
                ValVec3 p = w->world;
                ValVec3 d;
                ValVec3 v;
                ScaleVector(&d, car->m.rot.y, EfxRandomFloat(0.2f, 1.0f));
                AddScaledVec3(&d, d, car->m.rot.z, EfxRandomFloat(-0.2f, -1.0f));
                PSVECNormalize(&d, &d);
                ScaleVector(&d, d, w->tire_radius);
                AddVec3(&p, p, d);
                ScaleVector(&v, car->vel, 0.87f);
                v.y += 3.0f;
                AddScaledVec3(&v, v, car->m.rot.x, w->pos.x > 0.0f ? 1.0f : -1.0f);
                f32 s = (1.0f / 30.0f) * w->angular_speed;
                v.x = v.x + EfxRandomFloat(-s, s);
                v.z = v.z + EfxRandomFloat(-s, s);
                tc->sys->Spawn(&p, &v, car->hint, i);
            } else if (w->angular_speed > 25.0f && r < tc->rnd) {
                ValVec3 p;
                ValVec3 v;
                p.x = w->pos.x;
                p.y = w->pos.y;
                p.z = w->pos.z - 0.2f;
                MulVecM(&p, &p, &car->m.rot);
                AddVec3(&p, p, car->m.pos);
                ScaleVector(&v, car->m.rot.z, -1.0f);
                AddScaledVec3(&v, v, car->m.rot.y, EfxRandomFloat(0.5f, 1.0f));
                ScaleVector(&v, v, w->angular_speed * EfxRandomFloat(0.1f, 0.175f));
                AddScaledVec3(&v, v, car->vel, 0.65f);
                AddScaledVec3(&v, v, car->m.rot.x, w->pos.x > 0.0f ? 1.0f : -1.0f);
                f32 s = (1.0f / 30.0f) * w->angular_speed;
                v.x = v.x + EfxRandomFloat(-s, s);
                v.z = v.z + EfxRandomFloat(-s, s);
                tc->sys->Spawn(&p, &v, car->hint, i);
            }
        }
    }
}

// When debug flag 8 is set, creates the "paint splat" particle system (128 particles living 0.5 s, yellow, from
// splash.tex); otherwise there is none.
void CreatePaintSplashEffect(void) {
    const char* tex = "splash.tex";
    if (DbgFlag(8)) {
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

// Destroys the paint splat particle system, if there is one.
void FreePaintSplatEmitter(void) {
    if (gPaintSplatParticles) {
        DestroyParticleSystem(gPaintSplatParticles);
        gPaintSplatParticles = 0;
    }
}


// Request one piece of debris per 500 units of impulse, up to 96. Give each a random share of
// impact velocity, sideways scatter, lift and, on some surfaces, a push along the contact normal.
// Request half again as many sparks of each kind, rounding down, with a quarter of the impact velocity
// plus lift and scatter. On a surface with chunks, also request one piece of ground for every three
// pieces of debris, with no inward speed along the normal. Each system stops adding pieces when full.
int ProcessImpactEffects(const void* evp) {
    const CollisionMessage* ev = (const CollisionMessage*)evp;
    f32 mag = PSVECMag(&ev->impulse);
    int n = MinI(MaxI((int)(0.002f * mag), 0), 0x60);
    s16 hint = GetEfxCar(ev->car)->hint;
    if (n > 0) {
        f32 k = 0.0003f * mag;
        f32 lift = Clamp(k, 3.0f, 7.0f);
        f32 spread = MinF(k, 5.0f);
        f32 cap = 0.0f;
        if (ev->kind == 0x6E || ev->kind < 8) {
            cap = 100.0f;
        }
        for (int i = 0; i < n; i++) {
            ValVec3 d;
            ScaleVector(&d, ev->velocity, EfxRandomFloat(-0.25f, 1.0f));
            d.x = d.x + EfxRandomFloat(-spread, spread);
            d.y = d.y + (lift + EfxRandomFloat(-2.5f, 2.5f));
            d.z = d.z + EfxRandomFloat(-spread, spread);
            f32 dot = PSVECDotProduct(&ev->normal, &d);
            f32 s = -dot + EfxRandomFloat(-1.5f, 3.0f);
            s = Clamp(s, 0.0f, cap);
            AddScaledVec3(&d, d, ev->normal, s);
            gDebrisChunks->Spawn(&ev->position, &d, hint, ev->car);
        }
        int m = 1.5f * n;
        k = MinF(k, 8.0f);
        ValVec3 v;
        v.x = ev->velocity.x / 4.0f;
        v.y = ev->velocity.y / 4.0f;
        v.z = ev->velocity.z / 4.0f;
        v.y += 0.25f * k;
        gShortSparks->Emit(m, &ev->position, &v, k);
        gLongSparks->Emit(m, &ev->position, &v, k);
    }
    int chunkCount;
    Chunks* sys;
    if (ev->kind >= 0 && ev->kind < 8 && (sys = gTerChunkSystems[ev->kind].sys) != 0) {
        chunkCount = n / 3;
        f32 spread = MinF(0.0003f * mag, 6.0f);
        for (int i = 0; i < chunkCount; i++) {
            ValVec3 d;
            ScaleVector(&d, ev->velocity, EfxRandomFloat(-0.25f, 1.0f));
            d.x = d.x + EfxRandomFloat(-spread, spread);
            d.y = d.y + EfxRandomFloat(-2.5f, 2.5f);
            d.z = d.z + EfxRandomFloat(-spread, spread);
            f32 s = -PSVECDotProduct(&ev->normal, &d);
            s = MaxF(0.0f, s);
            AddScaledVec3(&d, d, ev->normal, s);
            sys->Spawn(&ev->position, &d, hint, ev->car);
        }
    }
    return sizeof(CollisionMessage);
}

// Request two sparks of each kind. Each starts within 0.15 of the point on each axis and moves at half the
// reported velocity, give or take up to 5% of that velocity's speed on each axis.
int HandleSparkEvent(const void* evp) {
    const SurfaceMessage* ev = (const SurfaceMessage*)evp;
    ValVec3 v;
    ValVec3 p;
    ScaleVector(&v, ev->velocity, 0.5f);
    f32 s = 0.05f * PSVECMag(&ev->velocity);
    for (int i = 0; i < 2; i++) {
        SetVec(&p, ev->position.x + EfxRandomFloat(-0.15f, 0.15f), ev->position.y + EfxRandomFloat(-0.15f, 0.15f),
               ev->position.z + EfxRandomFloat(-0.15f, 0.15f));
        gShortSparks->Emit(1, &p, &v, s);
        gLongSparks->Emit(1, &p, &v, s);
    }
    return sizeof(SurfaceMessage);
}

// Unused: nothing sends message 2 (kPhysMsgExplosion). Would start the explosion sequence at the event's vel
// (SpawnExplosionSmoke is called but does nothing). Returns 0x14.
int HandleExplosionEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    ValVec3 v;
    SetVec(&v, 0.0f, 0.0f, 0.0f);
    SpawnExplosionSmoke(ev, &v, ev->pos.x);
    // The position X goes in as the scale, which AddExplosionSequence ignores. The US expseq.val has no sequences.
    f32 x = ev->pos.x;
    AddExplosionSequence(&ev->vel, gExplosionSequencePtr, x);
    return 0x14;
}

// Request 24 to 47 shards with 5% of the broken part's velocity plus up to 6 either way on each axis.
// Each shard gets a random spin. A full pool drops the excess.
int HandleGlassShardEvent(const void* evp) {
    const GlassMsg* ev = (const GlassMsg*)evp;
    ValVec3 v;
    ScaleVector(&v, ev->vel, 0.05f);
    gGlassShards->Emit(EfxRandomInt(0x18, 0x30), &ev->pos, &v, 6.0f);
    return sizeof(GlassMsg);
}

// Unused: only an exploding ball sends message 8, and no ball is ever launched (DbgFlag is always false). Would emit
// 20 paint splat particles, with the event's vel as the position and its pos as the direction (the emitter exists
// only with debug flag 8, and this does not check). Returns the message size.
int HandlePaintSplatEvent(const void* evp) {
    const SparkEv* ev = (const SparkEv*)evp;
    for (int i = 0; i < 20; i++) {
        EmitParticles(gPaintSplatParticles, &ev->vel, &ev->pos);
    }
    return sizeof(SparkEv);
}

// Makes room for n sparks with the lifetime and loads spark.tex.
SparkSys::SparkSys(int n, f32 lifetime) {
    pts = new ("sparks") Spark[n];
    count = 0;
    max = n;
    life = lifetime;
    invLife = 1.0f / lifetime;
    tex = LoadTextureByName("spark.tex", 0);
    lod = log2(40.0f / 3.0f);
}

// Leaves a pooled spark for Emit to fill with a position, velocity and birth time.
Spark::Spark(void) {}

// Drops the spark texture reference and deletes the spark array.
SparkSys::~SparkSys(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

// Removes all sparks and sets the four saved view matrices to the identity.
void SparkSys::Reset(void) {
    count = 0;
    for (int i = 0; i < 4; i++) {
        views[i].Identity();
    }
}

// Advances live sparks with drag and gravity and compacts the array, dropping sparks at or past their lifetime.
void SparkSys::Update(void) { Step(); }

// Draws the sparks for the current view as streaks, each reaching back along its velocity by 5 frame times (shifted
// for the camera's change since the last draw, taken from the view's saved camera unless the view was cut), then
// saves the camera.
void SparkSys::Draw(void) {
    ValMatrix cam;
    int view = GetCurrentViewIndex();
    cam = *GetViewCamera(view);
    if (count > 0) {
        f32 old = SwapTexLodBias(lod);
        BeginTexturedDrawWorld(tex);
        if (!DidViewCut(view)) {
            DrawAll(&cam, &views[view]);
        } else {
            DrawAll(&cam, &cam);
        }
        EndTexturedDraw();
        SwapTexLodBias(old);
    }
    views[view] = cam;
}

// Adds up to n sparks (as many as there is room for) at the position, each with the velocity plus a random amount up
// to the spread on each axis, stamped with the time.
void SparkSys::Emit(int n, const ValVec3* pos, const ValVec3* vel, f32 spread) {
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

// Drop sparks at or past their lifetime. Multiply the remaining velocities by (1 - 0.5 * frame time),
// apply one fifth of gravity and advance the positions.
void SparkSys::Step(void) {
    f32 age = GetWorldTime() - life;
    f32 dt = GetWorldFrameTime();
    f32 g = kGravity * dt;
    f32 down = 0.2f * g;
    f32 drag = 1.0f - (0.5f * dt);
    Spark* out = pts;
    for (int i = 0; i < count; i++) {
        Spark* s = &pts[i];
        if (s->t > age) {
            ValVec3 v;
            ScaleVector(&v, s->vel, drag);
            v.y -= down;
            AddScaledVec3(&out->pos, s->pos, v, dt);
            out->vel = v;
            out->t = s->t;
            out++;
        }
    }
    count = out - pts;
}

// Draws each spark as a strip quad from its position back along its velocity by 5 frame times, that end shifted by the
// camera's change from prev to cam, 0.075 wide across cam's x axis; white, alpha 255 * (1 - a^2) for age fraction a.
// Draws nothing when the strip draw cannot start.
void SparkSys::DrawAll(const ValMatrix* cam, const ValMatrix* prev) {
    if (!BeginStripDraw(count * 4)) {
        return;
    }
    f32 now = GetWorldTime();
    f32 dt = GetWorldFrameTime();
    Mat3 m = prev->rot;
    Mat3Mul(&m, &cam->rot, &m.Transpose());
    for (int i = 0; i < count; i++) {
        Spark* s = &pts[i];
        ValVec3 p;
        ValVec3 d;
        f32 a = invLife * (now - s->t);
        // White, with the given alpha.
        u32 color = ARGB((int)(255.0f * (1.0f - Sq(a))), 0xFF, 0xFF, 0xFF);
        AddScaledVec3(&p, s->pos, s->vel, 5.0f * -dt);
        const ValVec3& origin = prev->pos;
        p.x -= origin.x;
        p.y -= origin.y;
        p.z -= origin.z;
        MulVecM(&p, &p, &m);
        AddVec3(&p, p, cam->pos);
        SubtractVec3(&d, p, s->pos);
        f32 sign = PSVECDotProduct(&cam->rot.y, &d) > 0.0f ? 1.0f : -1.0f;
        ValVec3 q[4];
        ValVec3 u;
        ScaleVector(&u, cam->rot.y, sign);
        AddScaledVec3(&q[0], s->pos, u, -0.0375f);
        AddScaledVec3(&q[0], q[0], cam->rot.x, -0.0375f);
        AddScaledVec3(&q[1], q[0], cam->rot.x, 0.075f);
        AddVec3(&q[2], q[0], d);
        AddScaledVec3(&q[2], q[2], u, 0.075f);
        AddScaledVec3(&q[3], q[2], cam->rot.x, 0.075f);
        AddStripDrawVertex(q[0].x, q[0].y, q[0].z, 0.0f, 1.0f, color, 0);
        AddStripDrawVertex(q[1].x, q[1].y, q[1].z, 1.0f, 1.0f, color, 0);
        AddStripDrawVertex(q[2].x, q[2].y, q[2].z, 0.0f, 0.0f, color, 1);
        AddStripDrawVertex(q[3].x, q[3].y, q[3].z, 1.0f, 0.0f, color, 1);
    }
    EndStripDraw();
}

// Makes room for n shards and loads shard.tex.
ShardSys::ShardSys(int n) {
    pts = new ("shard tab") Shard[n];
    count = 0;
    max = n;
    tex = LoadTextureByName("shard.tex", 0);
    lod = log2(10.0);
}

// Leaves a glass shard slot for Emit to fill with position, velocity, spin axis and birth time.
Shard::Shard(void) {}

// Drops the shard texture reference and deletes the shard array.
ShardSys::~ShardSys(void) {
    gxForgetTexture(tex);
    delete[] pts;
}

// Drops all active glass shards by zeroing the count, keeping the array and texture for reuse.
void ShardSys::Reset(void) { count = 0; }

// Drops the shards older than 2 s and moves the others by their velocity, which falls under 0.75 of gravity (no
// drag).
void ShardSys::Step(void) {
    f32 age = GetWorldTime() - 2.0f;
    f32 dt = GetWorldFrameTime();
    f32 down = 0.75f * (kGravity * dt);
    Shard* out = pts;
    for (int i = 0; i < count; i++) {
        Shard* s = &pts[i];
        if (s->t > age) {
            ValVec3 v;
            ScaleVector(&v, s->vel, 1.0f);
            v.y -= down;
            AddScaledVec3(&out->pos, s->pos, v, dt);
            out->vel = v;
            out->axis = s->axis;
            out->t = s->t;
            out++;
        }
    }
    count = out - pts;
}



// Draws each shard as a triangle spinning about its own axis for as long as it has lived, its alpha 192 times the
// squared dot of its rotated y axis with the light direction.
void ShardSys::Draw(void) {
    if (count < 1) {
        return;
    }
    f32 old = SwapTexLodBias(lod);
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(count * 3)) {
        ValVec3 light = *GetLightDirection();
        f32 now = GetWorldTime();
        for (int i = 0; i < count; i++) {
            Shard* s = &pts[i];
            ValVec3 a;
            Mat3 r;
            ScaleVector(&a, s->axis, now - s->t);
            SetRotVec(&r, a);
            f32 d = PSVECDotProduct(&r.y, &light);
            int al = (int)(192.0f * Sq(d));
            u32 color = ARGB(ClampByte(al), 0xFF, 0xFF, 0xFF);
            ValVec3 p;
            AddStripDrawVertex(s->pos.x, s->pos.y, s->pos.z, 0.0f, 1.0f, color, 0);
            AddScaledVec3(&p, s->pos, r.x, 0.1f);
            AddStripDrawVertex(p.x, p.y, p.z, 1.0f, 1.0f, color, 0);
            AddScaledVec3(&p, s->pos, r.z, 0.1f);
            AddStripDrawVertex(p.x, p.y, p.z, 0.0f, 0.0f, color, 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
    SwapTexLodBias(old);
}

// Adds up to n shards (as many as there is room for) at the position, each with the velocity plus a random amount up
// to the spread on each axis and a random spin vector (each component within plus or minus 4 pi), stamped with the
// time.
void ShardSys::Emit(int n, const ValVec3* pos, const ValVec3* vel, f32 spread) {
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
        SetVec(&s->axis, EfxRandomFloat(-2.0f * (2.0f * M_PI), 2.0f * (2.0f * M_PI)),
               EfxRandomFloat(-2.0f * (2.0f * M_PI), 2.0f * (2.0f * M_PI)),
               EfxRandomFloat(-2.0f * (2.0f * M_PI), 2.0f * (2.0f * M_PI)));
        s->t = now;
    }
    count += k;
}
